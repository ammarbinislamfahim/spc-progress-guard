/**
 * @file eytzinger-baseline.cpp
 * @brief Is our binary-search baseline naive? Khuong & Morin say yes.
 * @date 2026-11-05
 *
 * WHY THIS DECIDES WHETHER THE PROJECT HAS A SPEED STORY AT ALL
 * -------------------------------------------------------------
 * Every wall-clock number in this project compares against a textbook
 * `std::lower_bound` on a sorted array -- 1025 ns/query on books at n = 2e8.
 * Khuong & Morin, "Array Layouts for Comparison-Based Searching" (ACM JEA 22,
 * 2017), exists precisely to say that this is the WRONG baseline: for arrays
 * past L2 the Eytzinger (BFS) layout with an explicit prefetch is the method
 * of choice, and the gains come mostly from the prefetch.
 *
 * If optimised binary search is ~10x faster than the naive one, then SPC at
 * 1366 ns is not 1.33x off the pace, it is an order of magnitude off, and no
 * reduction in probe count can close that. "You compared against naive binary
 * search" is a one-line reviewer rejection and it currently applies to every
 * timing claim this project makes.
 *
 * WHAT IS COMPARED, all on the same keys, same queries, all verified
 *   std::lower_bound             the current baseline
 *   keyed::binary                same algorithm, with our Stats instrumentation
 *                                -- the gap to std::lower_bound IS the
 *                                instrumentation cost, which is otherwise a
 *                                confound in every comparison we report
 *   branchless binary            Khuong & Morin's branch-free variant on the
 *                                plain sorted array (no layout change)
 *   Eytzinger + prefetch         the layout they recommend
 *   keyed::adaptive_search       the 2015 prior art
 *   keyed::spc (C=2)             ours, at the headline configuration
 *
 * COSTS THAT MUST BE REPORTED WITH THE SPEEDUP. Eytzinger is not free:
 *   - it needs an O(n) build and a full copy of the keys in BFS order;
 *   - to return an INDEX into the original array (which every other method
 *     here does, and which lower_bound semantics require) it needs a parallel
 *     permutation array, 4 bytes/key at this n.
 * So it spends ~1.5x the array's own size in auxiliary space, against SPC's
 * Theta(1). That is the honest trade and the paper must state it either way.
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

namespace {

volatile long long g_sink = 0;

// ---------------------------------------------------------------------------
//  Eytzinger (BFS) layout.
//
//  b[1] is the root, children of b[k] are b[2k] and b[2k+1]. An in-order walk
//  of that tree visits the sorted array in order, which is what the build
//  below does. The point is that the first few levels -- the nodes EVERY query
//  touches -- are contiguous at the front of the array and stay cached, which
//  is exactly the "locality of reuse" the out-of-core run measured binary
//  search winning with.
// ---------------------------------------------------------------------------
struct Eytzinger {
    std::vector<int64_t>  key;   // 1-based; key[0] unused
    std::vector<uint32_t> idx;   // original sorted-array index of key[k]
    size_t n = 0;

    void build(const std::vector<int64_t>& a) {
        n = a.size();
        key.assign(n + 1, 0);
        idx.assign(n + 1, 0);
        size_t i = 0;
        // Iterative in-order walk. Depth is log n so recursion would be safe,
        // but the explicit stack keeps the mapping obvious.
        std::vector<size_t> stack;
        stack.reserve(64);
        size_t k = 1;
        while (true) {
            while (k <= n) { stack.push_back(k); k = 2 * k; }
            if (stack.empty()) break;
            k = stack.back(); stack.pop_back();
            key[k] = a[i];
            idx[k] = static_cast<uint32_t>(i);
            ++i;
            k = 2 * k + 1;
        }
    }

    /** Branch-free descent with an explicit prefetch, then recover the rank. */
    int lower_bound(int64_t x) const {
        size_t k = 1;
        while (k <= n) {
            // Prefetch the line we will need two levels down. This is the
            // optimisation Khuong & Morin report as the real win.
            __builtin_prefetch(key.data() + k * 16);
            k = 2 * k + (key[k] < x);
        }
        // k now encodes the path taken; the last left turn is the successor.
        k >>= __builtin_ffs(static_cast<int>(~static_cast<unsigned>(k)));
        if (k == 0) return -1;                 // x is greater than every key
        return static_cast<int>(idx[k]);
    }
};

/** Khuong & Morin's branch-free binary search on the UNCHANGED sorted array. */
inline int branchless_lower_bound(const int64_t* a, size_t n, int64_t x) {
    const int64_t* base = a;
    size_t len = n;
    while (len > 1) {
        const size_t half = len / 2;
        // Branch-free: the pointer advances or does not, with no mispredicted
        // branch. Prefetch both candidate continuations.
        __builtin_prefetch(base + half / 2);
        __builtin_prefetch(base + half + half / 2);
        base += (base[half - 1] < x) ? half : 0;
        len -= half;
    }
    size_t pos = static_cast<size_t>(base - a);
    if (pos < n && a[pos] < x) ++pos;
    return (pos < n) ? static_cast<int>(pos) : -1;
}

struct Row {
    const char* name = "";
    double ns = 0;
    double probes = 0;
    long long wrong = 0;
};

template <typename F>
Row time_it(const char* name, const std::vector<int64_t>& qs,
            const std::vector<int>& want, double probes, F&& f) {
    Row r; r.name = name; r.probes = probes;
    const auto t0 = std::chrono::steady_clock::now();
    for (size_t i = 0; i < qs.size(); ++i) {
        const int got = f(qs[i]);
        if (got != want[i]) ++r.wrong;
        g_sink += got;
    }
    const auto t1 = std::chrono::steady_clock::now();
    r.ns = std::chrono::duration_cast<std::chrono::nanoseconds>(t1 - t0).count()
           / static_cast<double>(qs.size());
    return r;
}

void emit(const Row& r, double base_ns) {
    char spd[16] = "--", perprobe[16] = "--";
    if (base_ns > 0 && r.ns > 0) std::snprintf(spd, sizeof spd, "%.2fx", base_ns / r.ns);
    if (r.probes > 0) std::snprintf(perprobe, sizeof perprobe, "%.1f", r.ns / r.probes);
    std::printf("  %-28s %10.0f %9.2f %11s %9s %7lld\n",
                r.name, r.ns, r.probes, perprobe, spd, r.wrong);
}

}  // namespace

int main(int argc, char** argv) {
    const std::string path = (argc > 1) ? argv[1]
                                        : "benchmarks/data/books_full_uint64.bin";
    const std::string label = (argc > 2) ? argv[2] : "books";
    const size_t cap = (argc > 3) ? std::strtoull(argv[3], nullptr, 10) : 0;
    const size_t nq  = (argc > 4) ? std::strtoull(argv[4], nullptr, 10) : 200000;
    const int    C   = (argc > 5) ? std::atoi(argv[5]) : 2;

    std::vector<int64_t> a;
    auto res = spc::data::load_sosd<int64_t>(path, a, cap);
    if (!res.ok) res = spc::data::load_sosd<int64_t>(path, a, spc::data::kFbRealKeys);
    if (!res.ok) { std::fprintf(stderr, "load failed: %s\n", res.error.c_str()); return 1; }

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
    std::printf(" OPTIMISED BASELINES -- %s   n = %zu   %zu queries\n",
                label.c_str(), a.size(), nq);
    std::printf(" is our binary-search baseline naive? (Khuong & Morin, JEA 2017)\n");
    std::printf("=========================================================\n");

    Eytzinger e;
    {
        const auto t0 = std::chrono::steady_clock::now();
        e.build(a);
        const auto t1 = std::chrono::steady_clock::now();
        const double ms =
            std::chrono::duration_cast<std::chrono::milliseconds>(t1 - t0).count();
        std::printf(" Eytzinger build: %.0f ms, extra space %.2f GB "
                    "(keys %.2f + index %.2f) vs SPC's Theta(1)\n", ms,
                    (a.size() * 12.0) / 1e9, (a.size() * 8.0) / 1e9,
                    (a.size() * 4.0) / 1e9);
    }
    std::printf("\n  %-28s %10s %9s %11s %9s %7s\n",
                "method", "ns/query", "probes", "ns/probe", "speedup", "wrong");
    std::printf("  %s\n", std::string(80, '-').c_str());

    const int64_t* ap = a.data();
    const size_t an = a.size();

    // Probe counts from the instrumented runs; the uninstrumented variants
    // execute the identical algorithm so they share the count.
    double p_bin = 0, p_as = 0, p_spc = 0;
    {
        keyed::Stats s;
        const size_t m = std::min<size_t>(2000, nq);
        long long t = 0;
        for (size_t i = 0; i < m; ++i) { keyed::binary(a, qs[i], &s); t += s.probes; }
        p_bin = static_cast<double>(t) / m;
        t = 0;
        for (size_t i = 0; i < m; ++i) { keyed::adaptive_search(a, qs[i], &s); t += s.probes; }
        p_as = static_cast<double>(t) / m;
        keyed::SpcParams P; P.cycle_length = C;
        t = 0;
        for (size_t i = 0; i < m; ++i) { keyed::spc(a, qs[i], P, &s); t += s.probes; }
        p_spc = static_cast<double>(t) / m;
    }

    const Row lb = time_it("std::lower_bound", qs, want, p_bin, [&](int64_t x) {
        auto it = std::lower_bound(a.begin(), a.end(), x);
        return (it == a.end() || *it != x) ? -1 : static_cast<int>(it - a.begin());
    });
    emit(lb, lb.ns);

    const Row kb = time_it("keyed::binary (instrumented)", qs, want, p_bin,
                           [&](int64_t x) { keyed::Stats t; return keyed::binary(a, x, &t); });
    emit(kb, lb.ns);

    const Row bl = time_it("branchless binary (sorted)", qs, want, p_bin,
                           [&](int64_t x) {
        const int r = branchless_lower_bound(ap, an, x);
        return (r >= 0 && ap[r] == x) ? r : -1;
    });
    emit(bl, lb.ns);

    const Row ey = time_it("Eytzinger + prefetch", qs, want, p_bin, [&](int64_t x) {
        const int r = e.lower_bound(x);
        return (r >= 0 && ap[r] == x) ? r : -1;
    });
    emit(ey, lb.ns);

    const Row as = time_it("Adaptive Search 2015", qs, want, p_as,
                           [&](int64_t x) { keyed::Stats t; return keyed::adaptive_search(a, x, &t); });
    emit(as, lb.ns);

    char nm[32];
    std::snprintf(nm, sizeof nm, "SPC (C=%d)", C);
    keyed::SpcParams P; P.cycle_length = C;
    const Row sp = time_it(nm, qs, want, p_spc,
                           [&](int64_t x) { keyed::Stats t; return keyed::spc(a, x, P, &t); });
    emit(sp, lb.ns);

    const double best_bin = std::min(bl.ns, ey.ns);
    std::printf("\n  VERDICT\n");
    std::printf("    instrumentation overhead (keyed::binary vs std::lower_bound): %.2fx\n",
                lb.ns > 0 ? kb.ns / lb.ns : 0.0);
    std::printf("    best optimised binary: %.0f ns (%s)\n",
                best_bin, bl.ns < ey.ns ? "branchless" : "Eytzinger");
    if (sp.ns > 0 && best_bin > 0) {
        const double gap = sp.ns / best_bin;
        std::printf("    SPC vs BEST binary:  %s %.2fx\n",
                    gap > 1.0 ? "SPC SLOWER by" : "SPC FASTER by",
                    gap > 1.0 ? gap : 1.0 / gap);
        std::printf("    SPC vs NAIVE binary: %s %.2fx   <-- what the paper currently quotes\n",
                    sp.ns > lb.ns ? "SPC slower by" : "SPC faster by",
                    sp.ns > lb.ns ? sp.ns / lb.ns : lb.ns / sp.ns);
    }
    std::fflush(stdout);
    return 0;
}
