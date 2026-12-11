/**
 * @file family-comparison.cpp
 * @brief Every constant-space predictive search, measured together.
 * @date 2026-11-05
 *
 * WHAT THIS SETTLES
 * -----------------
 * Until now this project claimed to be "fastest in the predictive family"
 * while never having measured the two most relevant recent members: SIP and
 * TIP (Van Sandt, Chronis & Patel, SIGMOD 2019), whose entire thesis is that
 * interpolation search beats binary search on modern hardware, and ITP
 * (Oliveira & Takahashi, JCSS 2026), which holds the optimal ceil(log2 n)
 * worst case. Both are now in. This file decides the claim from data.
 *
 * SCOPE: SOSD group A only -- "on-the-fly" search, Theta(1) auxiliary space,
 * operating directly on the unmodified sorted array with no build phase.
 * Eytzinger is deliberately EXCLUDED: it needs a reordered copy of the keys
 * plus a permutation array (2.40 GB at n = 2e8) and a 1072 ms build, so it is
 * not in this group. Its number is in results/eytzinger-baseline.txt and the
 * paper must quote it anyway -- it is faster than everything here.
 *
 * FAIRNESS, which decides whether this comparison is worth anything:
 *   - SIP's slope is precomputed ONCE per dataset, outside the timed region,
 *     exactly as section 4.1.2 specifies. It is a per-dataset constant by
 *     design, not a per-query cost.
 *   - SIP uses fixed-point arithmetic (section 3.4). Omitting it would cost
 *     SIP up to 5.5x and rig the result our way.
 *   - guard_size is swept for BOTH SIP and TIP and their BEST is reported.
 *     The paper derives it empirically per dataset; pinning it arbitrarily
 *     would handicap them.
 *   - k and C are likewise swept for SPC and its best reported.
 *   - Every algorithm is charged through keyed:: so probes, reads and
 *     comparisons are counted identically.
 *   - Every answer is verified against std::lower_bound. A nonzero wrong
 *     count voids the row.
 *
 * ITP CAVEAT: itp::search keeps its own Stats. Its header defines probes the
 * same way ours does -- "one per array element compared against the target to
 * decide the search" -- so the counts are comparable, but it does not run
 * through keyed::detail::probe. Timing is unaffected.
 *
 * WORST-CASE COLUMN. SIP and TIP have NO bound: their guard falls back to a
 * sequential scan, and their own evaluation reports SIP "more than 6000X
 * slower than Binary Search" on adversarial data. That, not speed, is the
 * axis on which SPC differs from them.
 *
 * PROBE DISTRIBUTION (added 2026-12-05). Section 6.2 argues the mean conceals
 * the tail while Table 4 is a table of means, and the headline probe ratio was
 * quoted without an interval. Neither was obtainable from this file: the query
 * seed was a
 * literal, and every per-query probe count was folded into a running sum at
 * the point of measurement and then discarded. Two optional TRAILING
 * arguments fix that without disturbing anything already published:
 *
 *   argv[6]  query seed, default 20261105 -- the value that was hardcoded,
 *            so a five-argument call is byte-identical to before.
 *   argv[7]  distribution flag, default 0 (off).
 *
 * With the flag on, a second table reports mean / p50 / p99 / max of the
 * per-query probe count. See run_all() for why the capture is a pass of its
 * own and emit_dist() for what the columns mean.
 *
 */

#include "../core/keyed-search.h"
#include "../core/itp-baseline.h"
#include "../utils/sosd-loader.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>
#include <functional>
#include <vector>

namespace {

volatile long long g_sink = 0;

// ---- X6: per-query probe capture ---------------------------------------
// The probe count of one query used to die at `*p += s.probes`. It is
// retained now, but only while g_capture is set, and g_capture is set only in
// the dedicated pass at the end of run_all() -- never inside a timed region,
// so no ns column can move because of a push_back.
bool g_capture = false;
std::vector<uint32_t>* g_probe_sink = nullptr;

/** Accumulate a query's probes, and retain it if a capture pass is running. */
inline void probe_tick(long long* total, long long probes) {
    *total += probes;
    if (g_capture) g_probe_sink->push_back(static_cast<uint32_t>(probes));
}

struct Row {
    std::string name;
    std::string bound;
    double ns = 0, probes = 0, reads = 0;
    long long wrong = 0;
    double capped_pct = 0;
};

using Once = std::function<void(long long*, long long*, long long*, long long*)>;

struct Entry { Row row; Once fn; std::vector<uint32_t> dist; };
std::vector<Entry> g_entries;
std::vector<Row> g_rows;

/** Register only. Timing happens later, REP-MAJOR. */
template <typename F>
Row measure(const std::string& name, const std::string& bound, int /*reps*/,
            size_t /*nq*/, F&& once) {
    Row r; r.name = name; r.bound = bound; r.ns = 1e30;
    g_entries.push_back(Entry{r, Once(once), {}});
    return r;   // placeholder; real values filled by run_all()
}

/**
 * @brief Time every registered algorithm REP-MAJOR, not algorithm-major.
 *
 * WHY THIS MATTERS AND IS NOT A DETAIL. Running all repeats of one algorithm
 * before starting the next makes position in the table correlate with
 * accumulated heat. On a 15 W laptop part that throttles under sustained
 * load, the algorithm registered LAST is measured hottest -- which in the
 * first version of this file was SPC, i.e. the bias ran against the result we
 * were trying to establish. An earlier algorithm-major run reported branchless
 * binary at 279 ns and SPC-hybrid at 388; a later one, after hours of load,
 * reported 411 and 745 for the same code. Interleaving by repeat spreads any
 * drift across every row instead of concentrating it in the last.
 *
 * A discarded warm-up pass precedes the timed repeats so no algorithm pays
 * the cost of a cold instruction cache or an un-warmed frequency state.
 *
 * X6's CAPTURE PASS, and why it is a pass of its own (two reasons, both of
 * which are defects if ignored):
 *   1. SAMPLE COUNT. This function runs every entry `reps` times and
 *      OVERWRITES row.probes each rep. Capturing inside the timed loop would
 *      collect nq * reps samples while the header said nq, so every
 *      percentile would be computed over a sample three times too large and
 *      look perfectly well-formed. The capture is therefore confined to one
 *      pass, and emit_dist() prints the sample count it actually got.
 *   2. TIMING. push_back inside the timed region would charge the
 *      distribution's bookkeeping to the algorithm being measured. The pass
 *      runs AFTER the last timed repeat, so the ns columns of a run with the
 *      flag on and one with it off differ only by ordinary run-to-run noise.
 * Probe counts are deterministic for a fixed query set (results/README.md),
 * so one pass is not a sample of the distribution -- it IS the distribution.
 */
void run_all(int reps, size_t nq, bool dist) {
    for (auto& e : g_entries) {            // warm-up, discarded
        long long w = 0, p = 0, rd = 0, cap = 0;
        e.fn(&w, &p, &rd, &cap);
    }
    for (int r = 0; r < reps; ++r) {
        for (auto& e : g_entries) {
            long long wrong = 0, p = 0, rd = 0, cap = 0;
            const auto t0 = std::chrono::steady_clock::now();
            e.fn(&wrong, &p, &rd, &cap);
            const auto t1 = std::chrono::steady_clock::now();
            const double ns =
                std::chrono::duration_cast<std::chrono::nanoseconds>(t1 - t0).count()
                / static_cast<double>(nq);
            if (ns < e.row.ns) e.row.ns = ns;
            e.row.wrong = wrong;
            e.row.probes = p / static_cast<double>(nq);
            e.row.reads  = rd / static_cast<double>(nq);
            e.row.capped_pct = 100.0 * cap / static_cast<double>(nq);
        }
    }
    for (auto& e : g_entries) g_rows.push_back(e.row);

    if (!dist) return;
    for (auto& e : g_entries) {            // capture, untimed, one pass only
        e.dist.clear();
        e.dist.reserve(nq);
        g_probe_sink = &e.dist;
        g_capture = true;
        long long wrong = 0, p = 0, rd = 0, cap = 0;
        e.fn(&wrong, &p, &rd, &cap);
        g_capture = false;
        g_probe_sink = nullptr;
    }
}

/**
 * @brief Nearest-rank percentile: the ceil(q*N)-th value of a sorted sample.
 *
 * Stated rather than assumed because the choice is visible in the output: on
 * a discrete count with a long tail, nearest-rank returns a value that some
 * query actually incurred, where an interpolating definition would report a
 * probe count no search ever performed.
 */
uint32_t pct(const std::vector<uint32_t>& sorted, double q) {
    if (sorted.empty()) return 0;
    size_t k = static_cast<size_t>(std::ceil(q * sorted.size()));
    if (k == 0) k = 1;
    if (k > sorted.size()) k = sorted.size();
    return sorted[k - 1];
}

/**
 * @brief X6's second table: the shape of the probe count, not just its mean.
 *
 * SCOPE NOTE, which belongs beside the numbers rather than in a write-up:
 * queries are drawn from keys PRESENT in the array, so these are hit-only
 * tails. That is the same query set as the table above, so the two are
 * comparable -- but p99 and max invite the question, so the header answers it.
 *
 * The row layout deliberately carries no `...x` ratio column. The parser in
 * generate_figures.py that reads this file is anchored on the RIGHT, on the
 * three fields every row of the main table ends with, one of which is that
 * ratio -- so no row printed here can be mistaken for an algorithm row of
 * Table 4.
 */
void emit_dist(size_t nq, unsigned long long seed) {
    std::printf("\n PROBE DISTRIBUTION PER QUERY   seed %llu   %zu queries\n", seed, nq);
    std::printf(" One capture pass, untimed, after every timed repeat. Percentiles are\n");
    std::printf(" nearest-rank. Queries are present keys, so these are hit-only tails.\n");
    std::printf("  %-30s %9s %7s %7s %7s %9s\n",
                "algorithm", "mean", "p50", "p99", "max", "samples");
    std::printf("  %s\n", std::string(74, '-').c_str());
    for (auto& e : g_entries) {
        std::vector<uint32_t> v = e.dist;
        if (v.empty()) continue;
        std::sort(v.begin(), v.end());
        double sum = 0;
        for (uint32_t x : v) sum += x;
        std::printf("  %-30s %9.2f %7u %7u %7u %9zu\n",
                    e.row.name.c_str(), sum / v.size(), pct(v, 0.50),
                    pct(v, 0.99), v.back(), v.size());
        if (v.size() != nq)
            std::printf("  !! %s captured %zu samples, expected %zu -- the capture "
                        "leaked across repeats; percentiles above are void\n",
                        e.row.name.c_str(), v.size(), nq);
    }
}

void emit(const Row& r, double ref_ns) {
    char rel[16] = "--";
    if (ref_ns > 0 && r.ns > 0) std::snprintf(rel, sizeof rel, "%.2fx", r.ns / ref_ns);
    char cp[16] = "-";
    if (r.capped_pct > 0) std::snprintf(cp, sizeof cp, "%.1f%%", r.capped_pct);
    std::printf("  %-30s %17s %9.2f %9.2f %9.0f %8s %7s %6lld\n",
                r.name.c_str(), r.bound.c_str(), r.probes, r.reads, r.ns,
                rel, cp, r.wrong);
}

bool unbounded(const Row& r) {
    return r.bound.rfind("none", 0) == 0;
}

/** Branchless binary on the UNCHANGED array -- Theta(1) space, so in scope. */
inline int branchless_lb(const int64_t* a, size_t n, int64_t x) {
    const int64_t* base = a;
    size_t len = n;
    while (len > 1) {
        const size_t half = len / 2;
        __builtin_prefetch(base + half / 2);
        __builtin_prefetch(base + half + half / 2);
        base += (base[half - 1] < x) ? half : 0;
        len -= half;
    }
    size_t pos = static_cast<size_t>(base - a);
    if (pos < n && a[pos] < x) ++pos;
    return (pos < n) ? static_cast<int>(pos) : -1;
}

}  // namespace

int main(int argc, char** argv) {
    const std::string path = (argc > 1) ? argv[1]
                                        : "benchmarks/data/books_full_uint64.bin";
    const std::string label = (argc > 2) ? argv[2] : "books";
    const size_t cap  = (argc > 3) ? std::strtoull(argv[3], nullptr, 10) : 0;
    const size_t nq   = (argc > 4) ? std::strtoull(argv[4], nullptr, 10) : 100000;
    const int    reps = (argc > 5) ? std::atoi(argv[5]) : 5;
    // X6. The default is the value this file used to hardcode, so a call with
    // five arguments reproduces the published query set exactly.
    const unsigned long long seed =
        (argc > 6) ? std::strtoull(argv[6], nullptr, 10) : 20261105ULL;
    const bool   dist = (argc > 7) ? (std::atoi(argv[7]) != 0) : false;

    std::vector<int64_t> a;
    auto res = spc::data::load_sosd<int64_t>(path, a, cap);
    if (!res.ok) res = spc::data::load_sosd<int64_t>(path, a, spc::data::kFbRealKeys);
    if (!res.ok) { std::fprintf(stderr, "load failed\n"); return 1; }
    const int64_t* ap = a.data();
    const size_t an = a.size();

    std::mt19937_64 rng(seed);
    std::uniform_int_distribution<size_t> pick(0, an - 1);
    std::vector<int64_t> qs(nq);
    for (auto& q : qs) q = a[pick(rng)];
    std::vector<int> want(nq);
    for (size_t i = 0; i < nq; ++i) {
        auto it = std::lower_bound(a.begin(), a.end(), qs[i]);
        want[i] = (it == a.end() || *it != qs[i]) ? -1
                                                  : static_cast<int>(it - a.begin());
    }

    // SIP's slope: ONE per dataset, built outside every timed region.
    const auto slope = keyed::SipSlope::build(a);
    // Willard's [0,1] key normalisation, likewise per-dataset and untimed.
    // Equation (2.5) adds an index offset to a sqrt(key span) term, so it is
    // only dimensionally meaningful on the bounded key interval his regularity
    // assumption (1.1)-(1.3) presumes. See keyed::willard for the full note.
    const auto wscale = keyed::WillardScale::build(a);
    const int clog2n = static_cast<int>(std::ceil(std::log2((double)an)));

    std::printf("\n=================================================================\n");
    std::printf(" PREDICTIVE FAMILY -- %s   n = %zu   %zu queries, best of %d\n",
                label.c_str(), an, nq, reps);
    std::printf(" SOSD group A only: Theta(1) space, unmodified array, no build.\n");
    std::printf(" Eytzinger excluded (2.40 GB aux + 1072 ms build); it is faster\n");
    std::printf(" than everything here -- see results/eytzinger-baseline.txt.\n");
    std::printf(" query seed %llu%s\n", seed,
                dist ? "   probe distribution: ON (second table below)" : "");
    std::printf("=================================================================\n");
    std::printf("  %-30s %17s %9s %9s %9s %8s %7s %6s\n",
                "algorithm", "worst case", "probes", "reads", "ns/query",
                "vs best", "capped", "wrong");
    std::printf("  %s\n", std::string(96, '-').c_str());

    char bb[64];

    std::snprintf(bb, sizeof bb, "%d", clog2n);
    measure("binary search", bb, reps, nq,
        [&](long long* wr, long long* p, long long* rd, long long* cap) { (void)cap;
            for (size_t i = 0; i < nq; ++i) { keyed::Stats s;
                const int g = keyed::binary(a, qs[i], &s);
                if (g != want[i]) { ++*wr; }
                probe_tick(p, s.probes); *rd += s.reads; g_sink += g; } });

    measure("binary, branchless", bb, reps, nq,
        [&](long long* wr, long long* p, long long* rd, long long* cap) { (void)cap;
            for (size_t i = 0; i < nq; ++i) {
                int g = branchless_lb(ap, an, qs[i]);
                if (g >= 0 && ap[g] != qs[i]) g = -1;
                if (g != want[i]) { ++*wr; }
                probe_tick(p, clog2n); *rd += clog2n; g_sink += g; } });

    measure("interpolation (unguarded)", "none / Theta(n)",
        reps, nq,
        [&](long long* wr, long long* p, long long* rd, long long* cap) { (void)cap;
            for (size_t i = 0; i < nq; ++i) { keyed::Stats s;
                const int g = keyed::interpolation(a, qs[i], &s);
                if (s.capped) { ++*cap; } else if (g != want[i]) { ++*wr; }
                probe_tick(p, s.probes); *rd += s.reads; g_sink += g; } });

    std::snprintf(bb, sizeof bb, "3*%d = %d", clog2n, 3 * clog2n);
    measure("Santoro & Sidney 1985", bb, reps, nq,
        [&](long long* wr, long long* p, long long* rd, long long* cap) { (void)cap;
            for (size_t i = 0; i < nq; ++i) { keyed::Stats s;
                const int g = keyed::santoro_sidney(a, qs[i], &s);
                if (g != want[i]) { ++*wr; }
                probe_tick(p, s.probes); *rd += s.reads; g_sink += g; } });

    std::snprintf(bb, sizeof bb, "2*%d = %d", clog2n, 2 * clog2n);
    measure("Adaptive Search 2015", bb, reps, nq,
        [&](long long* wr, long long* p, long long* rd, long long* cap) { (void)cap;
            for (size_t i = 0; i < nq; ++i) { keyed::Stats s;
                const int g = keyed::adaptive_search(a, qs[i], &s);
                if (g != want[i]) { ++*wr; }
                probe_tick(p, s.probes); *rd += s.reads; g_sink += g; } });

    // ---- completeness members of group A -------------------------------
    // FAMILY-COMPARISON-PLAN.md section 2 items 10-12. They are here so the
    // table is an inventory rather than a selection. Two of them are not
    // decorative: IBS carries the SAME bound as Adaptive Search (2*ceil(log2
    // n)), so it belongs in the matched-bound comparison; IOBS carries the
    // TIGHTEST bound of any predictive method measured. Bounds verified in
    // src/tests/completeness-correctness.cpp -- 168,000 checks, 0 breaches.

    std::snprintf(bb, sizeof bb, "%d", clog2n + 1);
    measure("IOBS 2024 (Lin)", bb, reps, nq,
        [&](long long* wr, long long* p, long long* rd, long long* cap) { (void)cap;
            for (size_t i = 0; i < nq; ++i) { keyed::Stats s;
                const int g = keyed::iobs(a, qs[i], &s);
                if (g != want[i]) { ++*wr; }
                probe_tick(p, s.probes); *rd += s.reads; g_sink += g; } });

    std::snprintf(bb, sizeof bb, "2*%d+1 = %d", clog2n, 2 * clog2n + 1);
    measure("IBS 2021 (Mohammed)", bb, reps, nq,
        [&](long long* wr, long long* p, long long* rd, long long* cap) { (void)cap;
            for (size_t i = 0; i < nq; ++i) { keyed::Stats s;
                const int g = keyed::ibs(a, qs[i], &s);
                if (g != want[i]) { ++*wr; }
                probe_tick(p, s.probes); *rd += s.reads; g_sink += g; } });

    std::snprintf(bb, sizeof bb, "3*%d = %d", clog2n, 3 * clog2n);
    measure("Willard 1985 (SIMPLE.RETR)", bb, reps, nq,
        [&](long long* wr, long long* p, long long* rd, long long* cap) { (void)cap;
            for (size_t i = 0; i < nq; ++i) { keyed::Stats s;
                const int g = keyed::willard(a, qs[i], wscale, &s);
                if (g != want[i]) { ++*wr; }
                probe_tick(p, s.probes); *rd += s.reads; g_sink += g; } });

    measure("Interpolation-Sequential", "none / Theta(n)", reps, nq,
        [&](long long* wr, long long* p, long long* rd, long long* cap) { (void)cap;
            for (size_t i = 0; i < nq; ++i) { keyed::Stats s;
                const int g = keyed::interpolation_sequential(a, qs[i], &s);
                if (s.capped) { ++*cap; } else if (g != want[i]) { ++*wr; }
                probe_tick(p, s.probes); *rd += s.reads; g_sink += g; } });

    std::snprintf(bb, sizeof bb, "%d (optimal)", clog2n + 1);
    measure("ITP 2026", bb, reps, nq,
        [&](long long* wr, long long* p, long long* rd, long long* cap) { (void)cap;
            for (size_t i = 0; i < nq; ++i) { itp::Stats s;
                const int g = itp::search(a, qs[i], &s);
                if (g != want[i]) { ++*wr; }
                probe_tick(p, s.probes); *rd += s.probes; g_sink += g; } });

    {
        for (int gs : {4, 8, 16, 32, 64, 128}) {
            measure("SIP 2019 (guard=" + std::to_string(gs) + ")",
                    "none (seq scan)", reps, nq,
                // gs BY VALUE: these closures outlive the loop body.
                [&, gs](long long* wr, long long* p, long long* rd, long long* cap) { (void)cap;
                    for (size_t i = 0; i < nq; ++i) { keyed::Stats s;
                        const int g = keyed::sip(a, qs[i], slope, gs, &s);
                        if (s.capped) { ++*cap; } else if (g != want[i]) { ++*wr; }
                        probe_tick(p, s.probes); *rd += s.reads; g_sink += g; } });
        }
    }
    {
        for (int gs : {4, 8, 16, 32, 64, 128}) {
            measure("TIP 2019 (guard=" + std::to_string(gs) + ")",
                    "none (seq scan)", reps, nq,
                // gs BY VALUE: these closures outlive the loop body.
                [&, gs](long long* wr, long long* p, long long* rd, long long* cap) { (void)cap;
                    for (size_t i = 0; i < nq; ++i) { keyed::Stats s;
                        const int g = keyed::tip(a, qs[i], gs, &s);
                        if (s.capped) { ++*cap; } else if (g != want[i]) { ++*wr; }
                        probe_tick(p, s.probes); *rd += s.reads; g_sink += g; } });
        }
    }

    {
        // C = 2 is the HEADLINE configuration: its bound 2*ceil(log2 n)+1 = 57
        // is one probe from Adaptive Search's 2*ceil(log2 n) = 56, so the
        // comparison is at a MATCHED worst case and needs no concession. It
        // must be measured in this run, against AS on the same query set --
        // quoting it from keyed-crossover while taking AS from here would be
        // the same two-sources error that cost us the fb verdict once.
        keyed::SpcParams P2; P2.cycle_length = 2;
        std::snprintf(bb, sizeof bb, "%lld", P2.probe_budget(an));
        measure("SPC pure (C=2)  <-- headline", bb, reps, nq,
            [&, P2](long long* wr, long long* p, long long* rd, long long* cap) { (void)cap;
                for (size_t i = 0; i < nq; ++i) { keyed::Stats s;
                    const int g = keyed::spc(a, qs[i], P2, &s);
                    if (g != want[i]) { ++*wr; }
                    probe_tick(p, s.probes); *rd += s.reads; g_sink += g; } });

        keyed::SpcParams P0; P0.cycle_length = 3;
        std::snprintf(bb, sizeof bb, "%lld", P0.probe_budget(an));
        measure("SPC pure (C=3)", bb, reps, nq,
            [&](long long* wr, long long* p, long long* rd, long long* cap) { (void)cap;
                for (size_t i = 0; i < nq; ++i) { keyed::Stats s;
                    const int g = keyed::spc(a, qs[i], P0, &s);
                    if (g != want[i]) { ++*wr; }
                    probe_tick(p, s.probes); *rd += s.reads; g_sink += g; } });

        for (int C : {2, 3}) for (int k : {10, 12, 14, 15, 16, 18, 20, 22}) {
            keyed::SpcParams P; P.cycle_length = C; P.binary_prefix = k;
            char nmb[64];
            std::snprintf(nmb, sizeof nmb, "SPC hybrid (k=%d C=%d)", k, C);
            char bdb[32];
            std::snprintf(bdb, sizeof bdb, "%lld", P.probe_budget(an));
            measure(nmb, bdb, reps, nq,
                // P BY VALUE: it is loop-local and these closures outlive it.
                [&, P](long long* wr, long long* p, long long* rd, long long* cap) { (void)cap;
                    for (size_t i = 0; i < nq; ++i) { keyed::Stats s;
                        const int g = keyed::spc(a, qs[i], P, &s);
                        if (g != want[i]) { ++*wr; }
                        probe_tick(p, s.probes); *rd += s.reads; g_sink += g; } });
        }
    }

    run_all(reps, nq, dist);

    double ref = 1e30;
    for (const auto& r : g_rows)
        if (r.wrong == 0 && r.capped_pct == 0 && r.ns < ref) ref = r.ns;
    for (const auto& r : g_rows) emit(r, ref);

    std::printf("\n  FASTEST IN GROUP A OVERALL:\n");
    for (const auto& r : g_rows)
        if (r.wrong == 0 && r.ns == ref)
            std::printf("    %s at %.0f ns\n", r.name.c_str(), r.ns);
    { double b = 1e30; std::string nm;
      for (const auto& r : g_rows)
          if (r.wrong == 0 && !unbounded(r) && r.ns < b) { b = r.ns; nm = r.name; }
      std::printf("  FASTEST WITH A PROVED WORST CASE:\n    %s at %.0f ns\n",
                  nm.c_str(), b); }
    if (dist) emit_dist(nq, seed);
    std::fflush(stdout);
    return 0;
}
