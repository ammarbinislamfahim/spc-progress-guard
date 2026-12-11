/**
 * @file hybrid-prefix.cpp
 * @brief The hardware inversion: descend while it is free, interpolate when
 *        interpolation is accurate.
 * @date 2026-11-05
 *
 * THE IDEA, AND THE TWO MEASUREMENTS IT COMES FROM
 * ------------------------------------------------
 * Every algorithm in the predictive family -- Peterson, Santoro & Sidney,
 * Willard, Adaptive Search, SPC as shipped -- OPENS with interpolation,
 * because interpolation is the point of them. Two measurements from this
 * project say that is backwards on modern hardware.
 *
 *   1. Binary search's first ~15 levels are nearly FREE. They touch the same
 *      <= 2^15 positions on every query -- about 2 MB, inside L2/L3 -- so
 *      they are cached and prefetchable. results/out-of-core-querysweep.txt
 *      shows it directly: binary's major faults decay 11.94 -> 7.01 as
 *      queries accumulate while its probe count stays at 26.7.
 *
 *   2. Interpolation's first ~3 probes are WORTHLESS. Median error on books
 *      runs 1,678,683 -> 1,097,036 -> 6,590 keys
 *      (results/prediction-error-profile.txt), each costing a full cold miss
 *      at 146.5 ns (results/eytzinger-baseline.txt).
 *
 * So the predictive family spends its most expensive probes exactly when its
 * predictor is least accurate, and skips the part of the search that is free.
 * Invert it: run k plain binary levels first, then interpolate between the
 * two PROBED bracket endpoints, which by then are close enough together that
 * local gaps are regular.
 *
 * It costs nothing in space -- the "cached prefix" is the array itself, there
 * is no index to build or store -- and it IMPROVES the worst case, since k
 * binary levels cost k probes and leave n/2^k for the guard:
 *     k + C*ceil((log2 n - k)/log2(1/max(1-rho,1-beta))) + 1
 * which is smaller than the pure bound for every k > 0.
 *
 * WHAT THIS MEASURES. For each k, the minimum over `reps` timed runs, against
 * pure SPC (k = 0) and against every related algorithm, on the same keys and
 * queries, all verified. The minimum is used because timing noise is
 * one-sided: interference only ever makes a run slower.
 *
 * HONEST FRAMING FOR THE PAPER. The comparison that matters here is against
 * the PREDICTIVE family, which is the family this algorithm belongs to.
 * Optimised binary search (branchless / Eytzinger, ~431 ns) remains faster
 * than all of them; see results/eytzinger-baseline.txt and do not hide it.
 *
 */

#include "../core/keyed-search.h"
#include "../utils/sosd-loader.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>
#include <vector>
#include <functional>

namespace {

volatile long long g_sink = 0;

/**
 * @brief Rep-major timing. REPLACED the algorithm-major best_of() on
 *        2026-11-05 (second session) -- the old one was measuring wrong.
 *
 * WHAT WAS WRONG. best_of() ran all `reps` timed passes of ONE configuration
 * back-to-back before moving to the next. That is exactly confound 3 in the
 * Makefile's timing-methodology header -- "algorithm-major timing" -- which
 * was identified and fixed in family-comparison.cpp but never here. This was
 * the last harness in the project still doing it. Two effects, both real:
 *
 *   1. Reps 2..N of a configuration read a cache and TLB already warmed to
 *      THAT configuration's own access pattern. This flatters whichever
 *      configuration has the most scattered probes, because repeated
 *      identical passes are the only circumstance in which scattered lines
 *      stay resident. SPC at C = 3 is the most scattered configuration here.
 *   2. Position in the table correlates with accumulated heat.
 *
 * HOW IT WAS FOUND. This file reported SPC C=3 pure FASTER than C=2 on books
 * where the rep-major family-comparison harness, same code and IDENTICAL probe
 * counts, reported it SLOWER.
 *
 * IMPORTANT: FIXING THIS DID NOT FLIP THAT SIGN. The loop order was a genuine
 * defect and is fixed here, but the C=2/C=3 disagreement turned out to be
 * caused by the NUMBER OF INTERLEAVED ALGORITHMS sharing the cache between
 * repeats (23 here against 44 there), not by loop order. See SESSION-STATE
 * item 6a: C > 1 pays only when the search has the cache largely to itself.
 * Do not read this file's C=2/C=3 ordering as universal.
 *
 * Now the same discipline as family-comparison.cpp: register first, then
 * interleave by repeat, with one discarded warm-up pass. The minimum over
 * repeats is still taken -- timing noise is one-sided, interference only ever
 * makes a run slower -- but it is a minimum over INTERLEAVED repeats.
 */
struct Row {
    std::string name;
    std::string bound;
    double ns = 1e30, probes = 0, reads = 0;
    long long wrong = 0;
};

using Once = std::function<void(long long*, long long*, long long*)>;
struct Entry { Row row; Once fn; };
std::vector<Entry> g_entries;

template <typename F>
void measure(const std::string& name, const std::string& bound, F&& once) {
    Row r; r.name = name; r.bound = bound;
    g_entries.push_back(Entry{r, Once(once)});
}

void run_all(int reps, size_t nq) {
    for (auto& e : g_entries) {                 // warm-up, discarded
        long long w = 0, p = 0, rd = 0;
        e.fn(&w, &p, &rd);
    }
    for (int r = 0; r < reps; ++r) {
        for (auto& e : g_entries) {
            long long wrong = 0, p = 0, rd = 0;
            const auto t0 = std::chrono::steady_clock::now();
            e.fn(&wrong, &p, &rd);
            const auto t1 = std::chrono::steady_clock::now();
            const double ns =
                std::chrono::duration_cast<std::chrono::nanoseconds>(t1 - t0).count()
                / static_cast<double>(nq);
            if (ns < e.row.ns) e.row.ns = ns;
            e.row.wrong = wrong;
            e.row.probes = p / static_cast<double>(nq);
            e.row.reads  = rd / static_cast<double>(nq);
        }
    }
}

}  // namespace

int main(int argc, char** argv) {
    const std::string path = (argc > 1) ? argv[1]
                                        : "benchmarks/data/books_full_uint64.bin";
    const std::string label = (argc > 2) ? argv[2] : "books";
    const size_t cap  = (argc > 3) ? std::strtoull(argv[3], nullptr, 10) : 0;
    const size_t nq   = (argc > 4) ? std::strtoull(argv[4], nullptr, 10) : 100000;
    const int    reps = (argc > 5) ? std::atoi(argv[5]) : 5;

    std::vector<int64_t> a;
    auto res = spc::data::load_sosd<int64_t>(path, a, cap);
    if (!res.ok) res = spc::data::load_sosd<int64_t>(path, a, spc::data::kFbRealKeys);
    if (!res.ok) { std::fprintf(stderr, "load failed\n"); return 1; }

    std::mt19937_64 rng(20261105ULL);
    std::uniform_int_distribution<size_t> pick(0, a.size() - 1);
    std::vector<int64_t> qs(nq);
    for (auto& q : qs) q = a[pick(rng)];
    std::vector<int> want(nq);
    for (size_t i = 0; i < nq; ++i) {
        auto it = std::lower_bound(a.begin(), a.end(), qs[i]);
        want[i] = (it == a.end() || *it != qs[i]) ? -1
                                                  : static_cast<int>(it - a.begin());
    }

    std::printf("\n=========================================================\n");
    std::printf(" HYBRID PREFIX -- %s   n = %zu   %zu queries, best of %d\n",
                label.c_str(), a.size(), nq, reps);
    std::printf(" k plain binary levels, THEN interpolate the probed bracket\n");
    std::printf("=========================================================\n");
    std::printf("  %-26s %9s %9s %10s %8s %6s\n",
                "configuration", "probes", "reads", "ns/query", "bound", "wrong");
    std::printf("  %s\n", std::string(76, '-').c_str());

    // ---- REGISTER ONLY. Timing happens in run_all(), rep-major. ----------
    measure("binary (keyed)", "-",
        [&](long long* wr, long long* p, long long* rd) {
            for (size_t i = 0; i < nq; ++i) { keyed::Stats s;
                const int g = keyed::binary(a, qs[i], &s);
                if (g != want[i]) { ++*wr; }
                *p += s.probes; *rd += s.reads; g_sink += g; } });

    measure("Santoro-Sidney 1985", "-",
        [&](long long* wr, long long* p, long long* rd) {
            for (size_t i = 0; i < nq; ++i) { keyed::Stats s;
                const int g = keyed::santoro_sidney(a, qs[i], &s);
                if (g != want[i]) { ++*wr; }
                *p += s.probes; *rd += s.reads; g_sink += g; } });

    measure("Adaptive Search 2015", "-",
        [&](long long* wr, long long* p, long long* rd) {
            for (size_t i = 0; i < nq; ++i) { keyed::Stats s;
                const int g = keyed::adaptive_search(a, qs[i], &s);
                if (g != want[i]) { ++*wr; }
                *p += s.probes; *rd += s.reads; g_sink += g; } });

    for (int C : {2, 3}) {
        for (int k : {0, 8, 10, 12, 14, 15, 16, 18, 20, 22}) {
            keyed::SpcParams P; P.cycle_length = C; P.binary_prefix = k;
            char nm[40];
            std::snprintf(nm, sizeof nm, "SPC C=%d k=%-2d%s", C, k,
                          k == 0 ? " (pure)" : "");
            char bd[32];
            std::snprintf(bd, sizeof bd, "%lld", P.probe_budget(a.size()));
            // P BY VALUE: it is loop-local and these closures outlive it.
            measure(nm, bd,
                [&, P](long long* wr, long long* p, long long* rd) {
                    for (size_t i = 0; i < nq; ++i) { keyed::Stats s;
                        const int g = keyed::spc(a, qs[i], P, &s);
                        if (g != want[i]) { ++*wr; }
                        *p += s.probes; *rd += s.reads; g_sink += g; } });
        }
    }

    run_all(reps, nq);

    // ---- report ----------------------------------------------------------
    double ns_bin = 0, ns_as = 0, ns_ss = 0;
    double best_ns = 1e30; int best_k = -1, best_C = 0; long long best_bound = 0;
    double pure_ns[2] = {1e30, 1e30};

    for (const auto& e : g_entries) {
        const Row& r = e.row;
        std::printf("  %-26s %9.2f %9.2f %10.0f %8s %6lld\n",
                    r.name.c_str(), r.probes, r.reads, r.ns,
                    r.bound.c_str(), r.wrong);
        if (r.name == "binary (keyed)")        ns_bin = r.ns;
        else if (r.name == "Santoro-Sidney 1985") ns_ss = r.ns;
        else if (r.name == "Adaptive Search 2015") ns_as = r.ns;
        else {
            int C = 0, k = 0;
            if (std::sscanf(r.name.c_str(), "SPC C=%d k=%d", &C, &k) == 2) {
                if (k == 0 && C >= 2 && C <= 3) pure_ns[C - 2] = r.ns;
                if (r.wrong == 0 && r.ns < best_ns) {
                    best_ns = r.ns; best_k = k; best_C = C;
                    best_bound = std::strtoll(r.bound.c_str(), nullptr, 10);
                }
            }
        }
    }
    std::printf("  %s\n", std::string(76, '-').c_str());

    const double pure_best = std::min(pure_ns[0], pure_ns[1]);
    std::printf("\n  VERDICT for %s\n", label.c_str());
    std::printf("    best hybrid: k=%d C=%d at %.0f ns, bound %lld probes\n",
                best_k, best_C, best_ns, best_bound);
    std::printf("    vs pure SPC          %7.0f ns  ->  %.2fx faster\n",
                pure_best, pure_best / best_ns);
    std::printf("    vs Adaptive Search   %7.0f ns  ->  %.2fx faster\n",
                ns_as, ns_as / best_ns);
    std::printf("    vs Santoro & Sidney  %7.0f ns  ->  %.2fx faster\n",
                ns_ss, ns_ss / best_ns);
    std::printf("    vs binary (keyed)    %7.0f ns  ->  %.2fx\n",
                ns_bin, ns_bin / best_ns);
    std::printf("    NOTE optimised binary (branchless/Eytzinger) is ~431-467 ns\n"
                "         on this machine and remains faster than all of these;\n"
                "         see results/eytzinger-baseline.txt. Do not hide it.\n");
    std::fflush(stdout);
    return 0;
}
