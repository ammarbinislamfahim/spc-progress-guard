/**
 * @file adaptive-k.cpp
 * @brief Can the binary prefix length k be derived from the data?
 * @date 2026-11-05
 *
 * THE PROBLEM. SPC-hybrid's prefix length k is hand-tuned per dataset:
 * books 12, wiki_ts 16, fb 22. That is a free parameter a referee will
 * object to, and fb -- which needs the longest prefix -- is the one dataset
 * where the hybrid still loses to plain binary search. If k can be derived,
 * the objection and possibly the loss both go away.
 *
 * WHY THREE POINTS ARE NOT ENOUGH. Optimal k tracks gap dispersion in the
 * right direction (CV 1.08/1.32/3.13 -> k 12/16/22) but no fit on three
 * points is credible, and the obvious theory is wrong: Ferragina, Lillo &
 * Vinciguerra's kappa*eps^2 result says one optimal-slope line covers
 * kappa*eps^2 keys within error eps, so "bisect until the expected error is
 * one cache line" gives k ~ 22 on books where the measured optimum is 12.
 *
 * THE EXPERIMENT. Gaps drawn i.i.d. from Gamma(shape, mu/shape), for which
 * CV = 1/sqrt(shape) EXACTLY. That makes dispersion a controlled variable --
 * the same generator that established gap CV as causal in cv-sweep.cpp --
 * so optimal k can be measured against it over many points rather than three.
 *
 * MEASURED IN TIME, NOT PROBES -- and the first version of this file got that
 * wrong. Measuring probes gave best-k = 0 at EVERY dispersion level, because
 * binary probes are still probes: a k-level prefix adds exactly k of them. The
 * prefix trades MORE probes for CHEAPER probes, so probe count cannot locate
 * its optimum even in principle. Time is machine-dependent, which is
 * unavoidable here precisely because the effect being measured IS a property
 * of the memory hierarchy. The CPU is pinned (see the Makefile) so the numbers
 * are at least reproducible on this machine.
 *
 * WHAT THE HARDWARE PREDICTS. The top k levels of a binary search touch 2^k
 * scattered positions, i.e. 2^k cache lines. They stay resident while
 * 2^k * 64 B fits L3; at 12 MB that is k <~ 17. So there should be a hardware
 * ceiling near 17 independent of the data, with the data deciding where below
 * it to stop -- a better predictor stopping earlier. The measured optima
 * (books 12, wiki_ts 16, fb 22) are consistent with that, fb being the case
 * whose predictor is so weak that even uncached binary beats it.
 *
 * READ IT AS: if k*(CV) is a clean monotone function, fit it and make k
 * self-tuning from one cheap pass over the array. If it is flat or noisy,
 * then k is not determined by dispersion alone and the paper must say so and
 * keep k as a stated tuning parameter.
 *
 */

#include "../core/keyed-search.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <chrono>
#include <random>
#include <string>
#include <vector>

namespace {

/** Sorted keys whose consecutive gaps are i.i.d. Gamma with the given CV. */
std::vector<int64_t> gamma_keys(size_t n, double cv, double mean_gap,
                                uint64_t seed, double* realised_cv) {
    const double shape = 1.0 / (cv * cv);
    std::mt19937_64 rng(seed);
    std::gamma_distribution<double> g(shape, mean_gap / shape);
    std::vector<int64_t> a(n);
    long double s = 0, s2 = 0;
    int64_t cur = 0;
    for (size_t i = 0; i < n; ++i) {
        double gap = g(rng);
        if (gap < 1.0) gap = 1.0;
        s += gap; s2 += static_cast<long double>(gap) * gap;
        cur += static_cast<int64_t>(gap);
        a[i] = cur;
    }
    const long double mu = s / n;
    const long double var = s2 / n - mu * mu;
    *realised_cv = static_cast<double>(std::sqrt(var > 0 ? var : 0) / mu);
    return a;
}

}  // namespace

int main(int argc, char** argv) {
    const size_t n  = (argc > 1) ? std::strtoull(argv[1], nullptr, 10) : 20000000;
    const size_t nq = (argc > 2) ? std::strtoull(argv[2], nullptr, 10) : 5000;
    const int    C  = (argc > 3) ? std::atoi(argv[3]) : 3;

    std::printf("=========================================================\n");
    std::printf(" CAN k BE DERIVED FROM GAP DISPERSION?\n");
    std::printf(" n = %zu  %zu queries  C = %d   ns/query, CPU pinned\n", n, nq, C);
    std::printf(" gaps ~ Gamma(shape, mu/shape), so CV = 1/sqrt(shape) exactly\n");
    std::printf("=========================================================\n");

    const int ks[] = {0, 4, 8, 10, 12, 14, 16, 18, 20, 22};
    std::printf("  %7s %9s", "CV", "realised");
    for (int k : ks) std::printf("   k=%-2d", k);
    std::printf("   %6s\n", "best k");
    std::printf("  %s\n", std::string(18 + 7 * 10 + 9, '-').c_str());

    for (double cv : {0.25, 0.5, 0.75, 1.0, 1.5, 2.0, 3.0, 4.0, 6.0, 10.0}) {
        double rcv = 0;
        std::vector<int64_t> a = gamma_keys(n, cv, 100.0, 20261105ULL, &rcv);

        std::mt19937_64 rng(7);
        std::uniform_int_distribution<size_t> pick(0, n - 1);
        std::vector<int64_t> qs(nq);
        std::vector<int> want(nq);
        for (size_t i = 0; i < nq; ++i) qs[i] = a[pick(rng)];
        for (size_t i = 0; i < nq; ++i)
            want[i] = static_cast<int>(
                std::lower_bound(a.begin(), a.end(), qs[i]) - a.begin());

        std::printf("  %7.2f %9.3f", cv, rcv);
        double best = 1e30; int bestk = -1; long long wrong_total = 0;
        for (int k : ks) {
            keyed::SpcParams P; P.cycle_length = C; P.binary_prefix = k;
            long long wr = 0;
            double mean = 1e30;
            for (int rep = 0; rep < 3; ++rep) {          // best of 3
                wr = 0;
                const auto t0 = std::chrono::steady_clock::now();
                for (size_t i = 0; i < nq; ++i) {
                    keyed::Stats s;
                    const int g = keyed::spc(a, qs[i], P, &s);
                    if (g != want[i]) ++wr;
                }
                const auto t1 = std::chrono::steady_clock::now();
                const double ns = std::chrono::duration_cast<
                    std::chrono::nanoseconds>(t1 - t0).count() / (double)nq;
                if (ns < mean) mean = ns;
            }
            wrong_total += wr;
            std::printf(" %6.0f", mean);
            if (wr == 0 && mean < best) { best = mean; bestk = k; }
        }
        std::printf("   %6d%s\n", bestk, wrong_total ? "  VOID" : "");
        std::fflush(stdout);
    }

    std::printf("\n  HOW TO READ THIS\n");
    std::printf("    If best-k rises monotonically with CV, k is determined by\n"
                "    dispersion and can be made self-tuning from one cheap pass.\n"
                "    If it is flat, k is NOT set by dispersion alone and the\n"
                "    paper must keep it as a stated tuning parameter, and say so.\n");
    std::printf("    Real-data reference (median local gap CV at W=512, and the\n"
                "    k measured optimal in results/family-comparison.txt):\n");
    std::printf("      books   CV 1.08 -> k 12\n");
    std::printf("      wiki_ts CV 1.32 -> k 16\n");
    std::printf("      fb      CV 3.13 -> k 22\n");
    std::printf("    NOTE n here is %zu, not 2e8, so k is shifted by\n"
                "    log2(2e8/n) = %.1f relative to the real-data numbers.\n",
                n, std::log2(2e8 / (double)n));
    return 0;
}
