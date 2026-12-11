/**
 * @file cv-sweep.cpp
 * @brief Does key-gap dispersion CAUSE SPC's probe count? Controlled test.
 * @date 2026-11-05
 *
 * WHY THIS EXISTS
 * ---------------
 * results/gap-dispersion.txt found that the median gap coefficient of
 * variation inside a 512-key window orders the three SOSD datasets exactly as
 * SPC's probe count orders them:
 *
 *     books   CV 1.08   kappa 0.857   SPC  9.17 probes
 *     wiki_ts CV 1.32   kappa 0.578   SPC 10.80 probes
 *     fb      CV 3.13   kappa 0.102   SPC 20.38 probes
 *
 * That is a perfect rank match -- on THREE points. Three points agree by
 * chance one time in six, so on its own it is an observation, not a result,
 * and a referee would say so. This file settles it by making gap dispersion a
 * CONTROLLED variable instead of an observed one.
 *
 * THE DESIGN
 * ----------
 * Gaps are drawn i.i.d. from a Gamma(shape k, scale theta) distribution, for
 * which the coefficient of variation is exactly
 *
 *     CV = sigma/mu = 1/sqrt(k)
 *
 * so sweeping k sweeps CV directly and analytically, with the mean gap held
 * fixed at mu = 100 (theta = mu/k). Gamma is the right family here because it
 * is positive, spans CV from near 0 to arbitrarily large, contains the
 * exponential (k = 1, CV = 1) as the memoryless reference point, and is one
 * of the five distributions Ferragina, Lillo & Vinciguerra instantiate in
 * their Corollary 1 -- so the comparison is against theory on its own terms.
 *
 * Their Theorem 1 predicts the expected number of keys a single optimal-slope
 * line covers to within error eps:
 *
 *     E[keys covered] = kappa * eps^2,   kappa = mu^2/sigma^2 = 1/CV^2
 *
 * The testable consequence for SPC, which is a fixed-slope linear predictor
 * over its current interval, is that probe count must rise monotonically with
 * CV and fall with kappa. This file measures whether it does, over three
 * orders of magnitude of CV.
 *
 * WHAT IS CONTROLLED, AND WHAT IS NOT
 * -----------------------------------
 * Held fixed: n, mean gap, query count, RNG seed per row, SPC parameters
 * (alpha 0, clamp off, C = 3, rho 0.5, beta 0.5), and the comparison-charging
 * model -- SPC and binary search both run through keyed:: so both pay the
 * minimum. Varied: ONLY the gap CV. Binary search is included as the control:
 * it does not look at key values, so its probe count must stay flat at
 * ~log2(n) across every row. If binary search moves, the harness is faulty
 * and the row is not evidence of anything.
 *
 * The realised CV of each generated array is measured and printed next to the
 * target, because rounding gaps to integers and the finite sample both perturb
 * it; if realised and target diverge, the independent variable is not what the
 * label says.
 *
 * Every answer is verified against std::lower_bound. A nonzero "wrong" column
 * voids the row.
 *
 */

#include "../core/keyed-search.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <random>
#include <vector>

namespace {

/** Realised gap dispersion of a generated array, to check the control. */
struct Realised {
    long double mu = 0, sigma = 0, cv = 0, kappa = 0;
};

Realised realised_cv(const std::vector<int64_t>& a) {
    Realised r;
    const size_t m = a.size() - 1;
    r.mu = static_cast<long double>(a.back() - a.front()) /
           static_cast<long double>(m);
    long double ss = 0;
    for (size_t i = 1; i < a.size(); ++i) {
        const long double g = static_cast<long double>(a[i] - a[i - 1]);
        const long double d = g - r.mu;
        ss += d * d;
    }
    r.sigma = std::sqrt(ss / static_cast<long double>(m));
    r.cv = (r.mu > 0) ? r.sigma / r.mu : 0;
    r.kappa = (r.cv > 0) ? 1.0L / (r.cv * r.cv) : 0;
    return r;
}

/**
 * @brief Sorted array of n keys whose gaps are Gamma(shape, mu/shape).
 *
 * Gaps are rounded up to at least 1 so the array is strictly increasing and
 * duplicate handling cannot confound the measurement. At very large CV the
 * Gamma mass concentrates near zero, so this flooring is what makes the
 * realised CV fall below the target; that is why realised CV is reported.
 */
std::vector<int64_t> make_array(size_t n, double shape, double mu,
                                uint64_t seed) {
    std::mt19937_64 rng(seed);
    std::gamma_distribution<double> gap(shape, mu / shape);
    std::vector<int64_t> a;
    a.reserve(n);
    int64_t x = 0;
    for (size_t i = 0; i < n; ++i) {
        a.push_back(x);
        double g = gap(rng);
        if (!(g >= 1.0)) g = 1.0;
        // Guard the accumulator: a heavy tail at tiny shape can produce
        // enormous draws, and overflowing int64 would silently unsort.
        const double step = (g > 1e15) ? 1e15 : g;
        x += static_cast<int64_t>(step);
    }
    return a;
}

struct Row {
    double probes = 0, cmps = 0;
    long long wrong = 0;
};

template <typename F>
Row measure(const std::vector<int64_t>& a, const std::vector<int64_t>& qs,
            const std::vector<int>& want, F&& f) {
    Row r;
    long long p = 0, c = 0;
    for (size_t i = 0; i < qs.size(); ++i) {
        keyed::Stats s;
        const int got = f(a, qs[i], &s);
        if (got != want[i]) ++r.wrong;
        p += s.probes;
        c += s.cmps;
    }
    const double q = static_cast<double>(qs.size());
    r.probes = p / q;
    r.cmps = c / q;
    return r;
}

keyed::SpcParams g_P;   // alpha 0, clamp off, C=3, rho .5, beta .5

}  // namespace

int main(int argc, char** argv) {
    const size_t n  = (argc > 1) ? static_cast<size_t>(std::atoll(argv[1]))
                                 : 10000000;
    const size_t kQ = (argc > 2) ? static_cast<size_t>(std::atoll(argv[2]))
                                 : 20000;
    const double mu = 100.0;

    std::printf("=========================================================\n");
    std::printf(" CONTROLLED CV SWEEP -- is gap dispersion the CAUSE?\n");
    std::printf(" n = %zu   log2n = %.2f   queries = %zu   mean gap = %.0f\n",
                n, std::log2(static_cast<double>(n)), kQ, mu);
    std::printf(" gaps ~ Gamma(k, mu/k), so target CV = 1/sqrt(k) exactly\n");
    std::printf(" SPC: alpha=0, clamp off, C=3, rho=0.5, beta=0.5  (bound %.2f*log2n)\n",
                g_P.bound_multiplier());
    std::printf(" binary search is the CONTROL: it ignores key values, so its\n");
    std::printf(" probe count must stay flat across every row.\n");
    std::printf("=========================================================\n\n");

    std::printf("  %8s %9s %9s %9s %10s %10s %9s %7s\n",
                "target", "realised", "kappa", "SPC", "binary", "advantage",
                "SPC cmps", "wrong");
    std::printf("  %8s %9s %9s %9s %10s %10s %9s %7s\n",
                "CV", "CV", "1/CV^2", "probes", "probes", "x", "", "");
    std::printf("  %s\n", std::string(80, '-').c_str());

    // k chosen so target CV = 1/sqrt(k) lands on round values 0.1 .. 10
    const double shapes[] = {100.0, 25.0, 11.111111, 6.25, 4.0, 1.0,
                             0.25, 0.111111, 0.0625, 0.01};

    for (double k : shapes) {
        const double target_cv = 1.0 / std::sqrt(k);
        const std::vector<int64_t> a = make_array(n, k, mu, 20261105u);

        // sortedness guard: a silent unsort would invalidate everything
        if (!std::is_sorted(a.begin(), a.end())) {
            std::printf("  %8.3f  ARRAY NOT SORTED -- row discarded\n", target_cv);
            continue;
        }
        const Realised rz = realised_cv(a);

        std::mt19937_64 qr(424242u);
        std::uniform_int_distribution<size_t> pick(0, n - 1);
        std::vector<int64_t> qs(kQ);
        for (auto& q : qs) q = a[pick(qr)];
        std::vector<int> want(kQ);
        for (size_t i = 0; i < kQ; ++i) {
            auto it = std::lower_bound(a.begin(), a.end(), qs[i]);
            want[i] = (it == a.end() || *it != qs[i])
                          ? -1 : static_cast<int>(it - a.begin());
        }

        const Row sp = measure(a, qs, want,
            [](const std::vector<int64_t>& v, const int64_t& t, keyed::Stats* s) {
                return keyed::spc(v, t, g_P, s);
            });
        const Row bi = measure(a, qs, want,
            [](const std::vector<int64_t>& v, const int64_t& t, keyed::Stats* s) {
                return keyed::binary(v, t, s);
            });

        std::printf("  %8.3f %9.3Lf %9.4Lf %9.2f %10.2f %10.2fx %9.2f %7lld%s\n",
                    target_cv, rz.cv, rz.kappa, sp.probes, bi.probes,
                    sp.probes > 0 ? bi.probes / sp.probes : 0.0,
                    sp.cmps, sp.wrong + bi.wrong,
                    (sp.wrong || bi.wrong) ? "  VOID" : "");
        std::fflush(stdout);
    }

    std::printf("\n  Reference points from results/gap-dispersion.txt (real data,\n");
    std::printf("  median CV in a 512-key window, SPC mean probes at n=2e8):\n");
    std::printf("    books   CV 1.08  kappa 0.857   9.17 probes\n");
    std::printf("    wiki_ts CV 1.32  kappa 0.578  10.80 probes\n");
    std::printf("    fb      CV 3.13  kappa 0.102  20.38 probes\n");
    std::printf("\n  Read the SPC column against the binary column. If SPC rises\n");
    std::printf("  monotonically with CV while binary stays flat, gap dispersion\n");
    std::printf("  is established as the controlling variable, and the ordering\n");
    std::printf("  of the three real datasets stops being a coincidence.\n");
    return 0;
}
