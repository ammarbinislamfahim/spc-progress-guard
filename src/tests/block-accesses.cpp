/**
 * @file block-accesses.cpp
 * @brief Distinct blocks touched per query: the cost that matters off-DRAM.
 * @date 2026-11-05
 *
 * WHY THIS IS THE RIGHT METRIC FOR THIS ALGORITHM
 * -----------------------------------------------
 * Established so far, at n = 2e8 on books with every algorithm implemented to
 * charge the minimum (results/keyed-crossover.txt):
 *
 *                  probes   cmps   reads
 *   SPC v4           9.17   12.17   14.17
 *   S&S 1985        21.07   24.07   26.07
 *   binary          26.65   27.65   27.65
 *
 * and that SPC is nonetheless 1.5x SLOWER than binary search in wall clock on
 * 8-byte integers in RAM, because binary's access pattern is predictable and
 * prefetches while SPC's does not.
 *
 * But `reads` counts every array subscript, and several of SPC's reads land on
 * locations it has already fetched -- the duplicate-resolution peek at
 * arr[i-1], the Lagrange anchors at 0 and n-1 which the entry-bounds test
 * already touched, and probes falling in the same neighbourhood as an earlier
 * probe. On any storage where data moves in BLOCKS -- a 64-byte cache line, a
 * 4 KiB SSD page, a 16 KiB database page, a network fetch -- a repeat touch
 * inside an already-fetched block is free. What you pay for is DISTINCT blocks.
 *
 * That is the cost model interpolation search was invented for. Peterson
 * (1957), the paper that introduced it, was about addressing for random-access
 * STORAGE, where each fetch dominated and comparisons were noise. Unlike the
 * expensive-comparison framing, this one does not require keys whose
 * comparisons are costly, so it never meets the conflict that sank the
 * string-key experiment (expensive comparisons need long shared prefixes;
 * prediction needs early divergence).
 *
 * METHOD. No algorithm is modified or instrumented. TracedKey wraps an int64_t
 * and its KeyOps specialisation records the index of any operand whose address
 * lies inside the array, recovered by pointer arithmetic against the array
 * base. That captures EVERY real touch -- including any the hand-maintained
 * `reads` counters miss -- because it observes the actual memory operands the
 * algorithm uses rather than a count it chose to increment.
 *
 * Reported per query, for several block sizes:
 *   distinct keys    block = 1 key   (cross-check against the reads counter)
 *   64 B             8 keys          a CPU cache line
 *   512 B            64 keys         a small I/O unit
 *   4 KiB            512 keys        an SSD / OS page
 *   16 KiB           2048 keys       a typical database page
 *
 * Every answer is verified against std::lower_bound.
 */

#include "../core/keyed-search.h"
#include "../utils/sosd-loader.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>
#include <vector>

volatile long long g_sink = 0;

namespace {

struct TracedKey {
    int64_t v = 0;
    TracedKey() = default;
    explicit TracedKey(int64_t x) : v(x) {}
};

const TracedKey* g_base = nullptr;
size_t g_n = 0;
std::vector<uint32_t>* g_trace = nullptr;

/** Record a touch if this operand actually lives in the array. */
inline void note(const TracedKey* p) {
    if (g_trace && p >= g_base && p < g_base + g_n)
        g_trace->push_back(static_cast<uint32_t>(p - g_base));
}

}  // namespace

template <>
struct keyed::KeyOps<TracedKey> {
    static int cmp(const TracedKey& a, const TracedKey& b) {
        note(&a); note(&b);
        return (a.v < b.v) ? -1 : ((a.v > b.v) ? 1 : 0);
    }
    static int64_t num(const TracedKey& a) {
        note(&a);
        return a.v;
    }
};

namespace {

std::vector<int64_t> subsample(const std::vector<int64_t>& full, size_t n) {
    std::vector<int64_t> out;
    out.reserve(n);
    const double stride = static_cast<double>(full.size()) / static_cast<double>(n);
    for (size_t i = 0; i < n; ++i) {
        size_t idx = static_cast<size_t>(static_cast<double>(i) * stride);
        if (idx >= full.size()) idx = full.size() - 1;
        out.push_back(full[idx]);
    }
    return out;
}

// keys per block, for 8-byte keys
const std::vector<size_t> kBlocks = {1, 8, 64, 512, 2048};
const std::vector<const char*> kBlockNames = {
    "keys", "64B line", "512B", "4KiB page", "16KiB page"};

struct Res {
    std::vector<double> distinct;    // one per block size
    double touches = 0;              // total traced touches
    double probes = 0, cmps = 0, reads = 0;
    double workingset = 0;   // distinct 64B lines over the WHOLE stream
    long long wrong = 0;
};

template <typename F>
Res measure(const std::vector<TracedKey>& keys,
            const std::vector<TracedKey>& qs,
            const std::vector<int>& want, F&& f) {
    Res r;
    r.distinct.assign(kBlocks.size(), 0.0);
    std::vector<uint32_t> trace;
    trace.reserve(256);
    std::vector<uint64_t> blk;
    blk.reserve(256);

    long long tot_touch = 0, tot_p = 0, tot_c = 0, tot_rd = 0;
    std::vector<long long> tot_distinct(kBlocks.size(), 0);
    std::vector<uint32_t> all_lines;      // union across the whole stream

    g_trace = &trace;
    for (size_t i = 0; i < qs.size(); ++i) {
        trace.clear();
        keyed::Stats s;
        const int got = f(keys, qs[i], &s);
        if (got != want[i]) ++r.wrong;
        g_sink += got;
        tot_touch += static_cast<long long>(trace.size());
        tot_p += s.probes; tot_c += s.cmps; tot_rd += s.reads;

        for (uint32_t idx : trace) all_lines.push_back(idx / 8);   // 64B lines
        for (size_t b = 0; b < kBlocks.size(); ++b) {
            const size_t per = kBlocks[b];
            blk.clear();
            for (uint32_t idx : trace) blk.push_back(idx / per);
            std::sort(blk.begin(), blk.end());
            blk.erase(std::unique(blk.begin(), blk.end()), blk.end());
            tot_distinct[b] += static_cast<long long>(blk.size());
        }
    }
    g_trace = nullptr;

    const double q = static_cast<double>(qs.size());
    r.touches = tot_touch / q;
    r.probes = tot_p / q; r.cmps = tot_c / q; r.reads = tot_rd / q;
    for (size_t b = 0; b < kBlocks.size(); ++b)
        r.distinct[b] = tot_distinct[b] / q;
    std::sort(all_lines.begin(), all_lines.end());
    all_lines.erase(std::unique(all_lines.begin(), all_lines.end()), all_lines.end());
    r.workingset = static_cast<double>(all_lines.size());
    return r;
}

keyed::SpcParams g_P;

int spc_f(const std::vector<TracedKey>& a, const TracedKey& t, keyed::Stats* s) {
    return keyed::spc(a, t, g_P, s);
}
int ss_f(const std::vector<TracedKey>& a, const TracedKey& t, keyed::Stats* s) {
    return keyed::santoro_sidney(a, t, s);
}
/**
 * Adaptive Search (Bonasera et al. 2015) -- SPC's CLOSEST relative and the
 * one this file previously lacked. It uses the same conditional,
 * progress-triggered guard as SPC but checks it every iteration rather than
 * over a window of C cycles (see litreview/guard-ablation-finding.md). Since
 * the paper's PRIMARY claim is distinct block accesses, omitting it left that
 * claim with no number against its nearest competitor.
 */
int as_f(const std::vector<TracedKey>& a, const TracedKey& t, keyed::Stats* s) {
    return keyed::adaptive_search(a, t, s);
}
int bin_f(const std::vector<TracedKey>& a, const TracedKey& t, keyed::Stats* s) {
    return keyed::binary(a, t, s);
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: %s <sosd_full.bin> <label> [n] [queries]\n",
                     argv[0]);
        return 1;
    }
    const std::string path = argv[1], label = argv[2];
    const size_t n_want = (argc > 3) ? std::strtoull(argv[3], nullptr, 10) : 200000000;
    const size_t kQ     = (argc > 4) ? std::strtoull(argv[4], nullptr, 10) : 20000;
    // Fraction of queries that are ABSENT keys. Real workloads miss, and a
    // miss behaves differently: there is no exact target to land on, so the
    // search must narrow to an empty interval instead of terminating early.
    const double miss   = (argc > 5) ? std::strtod(argv[5], nullptr) : 0.0;
    // Probability a query targets the HOT SET: 1% of the keys, chosen at
    // random so hot keys are SCATTERED rather than positionally clustered.
    // Positional skew (e.g. recent timestamps) would hand binary search a
    // consistent, highly cacheable path and is not the neutral test.
    const double hotp   = (argc > 6) ? std::strtod(argv[6], nullptr) : 0.0;
    // Hot-set SIZE in keys. An earlier version used 1% of n, which at n=2e8 is
    // 2 million scattered keys -- far too large to create any locality, so skew
    // appeared to have no effect. Real hot-key workloads concentrate on
    // hundreds or thousands of keys.
    const size_t hotn   = (argc > 7) ? std::strtoull(argv[7], nullptr, 10) : 1000;
    // How a smaller n is drawn from the full dataset:
    //   0 = stride subsample. Preserves the GLOBAL CDF shape but SMOOTHS local
    //       irregularity, which flatters a predicting algorithm. Do not quote.
    //   1 = contiguous random WINDOW keys[start, start+n). Real adjacent data
    //       with its local structure intact, from a real region of the
    //       distribution. This is the methodologically correct choice.
    const int    mode   = (argc > 8) ? std::atoi(argv[8]) : 1;
    const uint64_t seed = (argc > 9) ? std::strtoull(argv[9], nullptr, 10) : 20261105ULL;
    // Window length C. Added 2026-11-05: the headline block-access result was
    // only ever measured at C = 3, so there was no way to tell whether it
    // survives at C = 2 -- the configuration whose BOUND matches Adaptive
    // Search's. A claim made at one C and a bound quoted at another would be
    // the same harness-mixing error as before, one level up.
    if (argc > 10) g_P.cycle_length = std::atoi(argv[10]);

    std::vector<int64_t> raw;
    {
        std::vector<int64_t> full;
        // Cap at LOAD time, not after. fb's last 5 of 200M keys exceed INT64_MAX
        // and break sortedness, so loading the whole file then trimming fails.
        // Load more than we need in window mode so a window can be carved out.
        const uint64_t load_cap = (mode == 1) ? 0 : n_want;
        auto res = spc::data::load_sosd<int64_t>(path, full, load_cap);
        if (!res.ok && mode == 1) {
            // fb's last 5 of 200M keys exceed INT64_MAX; fall back to a cap.
            res = spc::data::load_sosd<int64_t>(path, full, spc::data::kFbRealKeys);
        }
        if (!res.ok) { std::fprintf(stderr, "load failed: %s\n", res.error.c_str()); return 1; }
        if (n_want >= full.size()) {
            raw = std::move(full);
        } else if (mode == 1) {
            std::mt19937_64 wr(seed ^ 0x5DEECE66DULL);
            std::uniform_int_distribution<size_t> st(0, full.size() - n_want);
            const size_t start = st(wr);
            raw.assign(full.begin() + static_cast<long>(start),
                       full.begin() + static_cast<long>(start + n_want));
        } else {
            raw = subsample(full, n_want);
        }
    }
    std::vector<TracedKey> keys;
    keys.reserve(raw.size());
    for (int64_t v : raw) keys.emplace_back(v);
    const size_t n = keys.size();
    raw.clear(); raw.shrink_to_fit();

    g_base = keys.data();
    g_n = n;

    std::mt19937_64 rng(seed);
    std::vector<TracedKey> qs(kQ);
    size_t absent = 0;
    {
        std::uniform_int_distribution<size_t> pick(0, n - 1);
        std::uniform_real_distribution<double> coin(0.0, 1.0);
        // scattered hot set: 1% of key positions
        std::vector<size_t> hot;
        if (hotp > 0.0) {
            const size_t hn = std::min(std::max<size_t>(1, hotn), n);
            hot.reserve(hn);
            for (size_t k = 0; k < hn; ++k) hot.push_back(pick(rng));
        }
        std::uniform_int_distribution<size_t> hpick(0, hot.empty() ? 0 : hot.size() - 1);
        for (auto& q : qs) {
            const size_t src = (!hot.empty() && coin(rng) < hotp)
                                   ? hot[hpick(rng)] : pick(rng);
            const TracedKey base = keys[src];
            if (coin(rng) < miss) {
                // A value strictly between two neighbours is guaranteed absent.
                q = TracedKey(base.v - 1);
                auto it = std::lower_bound(keys.begin(), keys.end(), q,
                    [](const TracedKey& a, const TracedKey& b){ return a.v < b.v; });
                if (it != keys.end() && it->v == q.v) q = base;   // was present
                else ++absent;
            } else {
                q = base;
            }
        }
    }
    std::vector<int> want(kQ);
    for (size_t i = 0; i < kQ; ++i) {
        keyed::Stats s;
        want[i] = keyed::binary(keys, qs[i], &s);
    }

    std::printf("=========================================================\n");
    std::printf(" DISTINCT BLOCKS TOUCHED PER QUERY -- %s\n", label.c_str());
    std::printf(" n = %zu   log2n = %.2f   %zu queries (%zu absent, %.0f%%)\n",
                n, std::log2(static_cast<double>(n)), kQ, absent,
                100.0 * static_cast<double>(absent) / static_cast<double>(kQ));
    std::printf(" query skew: %.0f%% of queries into a scattered hot set of %zu keys\n",
                100.0 * hotp, hotp > 0.0 ? hotn : 0);
    std::printf(" sampling: %s\n", mode == 1 ? "contiguous random window (local structure intact)"
                                             : "stride subsample (SMOOTHS local structure -- do not quote)");
    std::printf(" traced by pointer identity on real operands; algorithms unmodified\n");
    std::printf(" a repeat touch inside an already-fetched block is FREE off-DRAM\n");
    std::printf("=========================================================\n");

    const Res b = measure(keys, qs, want, bin_f);
    const Res t = measure(keys, qs, want, ss_f);
    const Res g = measure(keys, qs, want, as_f);
    const Res s = measure(keys, qs, want, spc_f);

    std::printf("\n  %-22s %8s %8s", "algorithm", "probes", "touches");
    for (auto nm : kBlockNames) std::printf(" %11s", nm);
    std::printf(" %7s\n", "wrong");
    std::printf("  %s\n", std::string(22 + 18 + 12 * kBlockNames.size() + 8, '-').c_str());

    auto row = [&](const char* nm, const Res& r) {
        std::printf("  %-22s %8.2f %8.2f", nm, r.probes, r.touches);
        for (double d : r.distinct) std::printf(" %11.2f", d);
        std::printf(" %7lld%s\n", r.wrong, r.wrong ? "  VOID" : "");
    };
    row("Binary (lower_bound)", b);
    row("Santoro-Sidney 1985", t);
    row("Adaptive Search 2015", g);
    row(g_P.cycle_length == 3 ? "SPC v4 (C=3)" : (g_P.cycle_length == 2 ? "SPC v4 (C=2)" : "SPC v4 (C=?)"), s);

    std::printf("\n  working set over the whole query stream (distinct 64B lines):\n");
    std::printf("    binary %9.0f   S&S %9.0f   AS %9.0f   SPC %9.0f\n",
                b.workingset, t.workingset, g.workingset, s.workingset);
    // Report the direction explicitly. A ratio below 1 means SPC's resident
    // set is LARGER, which happens on fb under uniform queries, and phrasing
    // it as "0.70x smaller" would read as an advantage when it is the
    // opposite.
    auto ws = [&](const char* vs, double other) {
        if (s.workingset <= 0) return;
        const double ratio = other / s.workingset;
        if (ratio >= 1.0)
            std::printf("    -> SPC %.2fx SMALLER than %s\n", ratio, vs);
        else
            std::printf("    -> SPC %.2fx LARGER than %s   <-- SPC loses here\n",
                        1.0 / ratio, vs);
    };
    ws("binary", b.workingset);
    ws("S&S", t.workingset);
    ws("AS", g.workingset);

    std::printf("\n  SPC advantage in DISTINCT BLOCKS:\n");
    for (size_t i = 0; i < kBlocks.size(); ++i) {
        std::printf("    %-11s  %6.2fx vs binary  %6.2fx vs S&S  %6.2fx vs AS\n",
                    kBlockNames[i],
                    s.distinct[i] > 0 ? b.distinct[i] / s.distinct[i] : 0.0,
                    s.distinct[i] > 0 ? t.distinct[i] / s.distinct[i] : 0.0,
                    s.distinct[i] > 0 ? g.distinct[i] / s.distinct[i] : 0.0);
    }
    std::printf("\n(sink %lld)\n", g_sink);
    return 0;
}
