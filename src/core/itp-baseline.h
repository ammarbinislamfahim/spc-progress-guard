/**
 * @file itp-baseline.h
 * @brief ITP (Interpolate, Truncate, Project) search - Oliveira & Takahashi.
 * @date 2026-11-04
 *
 * Reference implementation of the ITP searching method from
 *
 *   I. F. D. Oliveira and R. H. C. Takahashi, "Minmax optimal list searching
 *   with log2log2 n average cost", J. Comput. Syst. Sci. 156, Art. no. 103719,
 *   2026. doi:10.1016/j.jcss.2025.103719. Transcribed from the preprint,
 *   arXiv:2105.11919v1, Section 2.1 "The ITP Method".
 *
 * WHY THIS EXISTS
 * ---------------
 * ITP is the closest competitor to SPC: constant auxiliary space, a worst-case
 * guarantee, and O(log2 log2 n) average queries under a uniform assumption.
 * Its bound, ceil(log2 n), is tighter than SPC's. Until now this project
 * compared SPC only against binary search and interpolation search, i.e.
 * against methods from 1946 and 1957. This header supplies the missing
 * baseline.
 *
 * ALGORITHM, VERBATIM FROM THE PAPER
 * ----------------------------------
 * Algorithm 0 (the bracketing algorithm, Section 1): maintain a < b, probe
 * some k in (a, b), and update a or b by comparing v_k with z. ITP specifies
 * only how k is chosen. With x_half and x_f as in equations (2) and (4):
 *
 *   x_half = (a + b) / 2                                               (2)
 *   x_f    = (b*(v_a - z) - a*(v_b - z)) / (v_a - v_b)                 (4)
 *
 * Interpolate, Truncate, Project - equations (9) to (12):
 *
 *   sigma = sign(x_half - x_f),   delta = kappa1 * |b - a|^kappa2      (9)
 *   x_t   = x_f + sigma*delta   if delta <= |x_half - x_f|
 *         = x_half              otherwise                             (10)
 *   r_j   = 2^(N - j - 1) - (b - a)/2
 *   I_j   = [x_half - r_j, x_half + r_j]                               (11)
 *   x_itp = x_t                 if |x_t - x_half| <= r_j
 *         = x_half - sigma*r_j  otherwise                              (12)
 *
 * and "k_ITP [is] the closest integer to x_itp that lies between x_itp and
 * x_half", i.e. round x_itp toward the midpoint.
 *
 * The budget N is ceil(log2 n) for the strict minmax variant (equation 6).
 * This implementation uses the relaxed variant of equation (7),
 * N_max = N_half + 1, which the authors themselves use in their experiments
 * ("compare the minmax ITP method with the relaxed version where
 * Nmax = N1/2 + 1", Section 3). The strict variant degenerates to pure
 * bisection when n is a power of two, because r_j collapses to zero.
 *
 * Parameters kappa1 = 0.01 and kappa2 = 0.83 are the authors' empirically
 * optimal values from Table 1 of the paper, where they minimised the average
 * query count over 10^4 Monte Carlo runs at n = 2*10^5.
 *
 * ADAPTATIONS, AND WHY THEY ARE FAIR
 * ----------------------------------
 * The paper solves problem (1): find k* with v_{k*} <= z < v_{k*+1}, a
 * predecessor query on a list with sentinels v_0 = 0 and v_n = 1. Every
 * method in this project instead returns the FIRST occurrence of z, or -1 if
 * absent. ITP is therefore run as the bracketing stage and then handed to
 * fair::resolve_first_occurrence - the identical O(log d) galloping scan used
 * by SPC, binary search and interpolation search here. Duplicate handling is
 * thus byte-identical across all four methods and cannot bias the comparison.
 *
 * Accounting matches fair-baselines.h exactly:
 *   probes - one per array element compared against the target to decide the
 *            next step. Equals the ITP iteration count plus any duplicate
 *            resolution.
 *   reads  - every arr[] subscript evaluated, including the two endpoint
 *            reads each iteration needs for equation (4).
 *
 * Note on endpoint reads: like fair::interpolation, this implementation
 * re-reads arr[a] and arr[b] every iteration rather than caching the endpoint
 * that did not move. Both methods could cache one of them and save a read per
 * iteration. They are left uncached so that the "reads" column stays directly
 * comparable between ITP and interpolation search; the probe counts are
 * unaffected either way.
 *
 * `iterations` is reported separately because it, not `probes`, is the
 * quantity Theorem 1 bounds. src/tests/itp-verify.cpp asserts
 * iterations <= ceil(log2 n) + 1 on every query.
 */

#ifndef ITP_BASELINE_H
#define ITP_BASELINE_H

#include "fair-baselines.h"

#include <vector>
#include <cstdint>
#include <cmath>
#include <algorithm>
#include <type_traits>   // X20: deduce the key type from a generic container

namespace itp {

struct Params {
    double kappa1 = 0.01;    // Table 1 optimum
    double kappa2 = 0.83;    // Table 1 optimum; paper requires kappa2 in (1/2, 1)
    int    extra_iterations = 1;   // N_max = ceil(log2 n) + extra; equation (7)
};

struct Stats {
    int probes = 0;
    int reads = 0;
    bool found = false;
    int result_idx = -1;
    int iterations = 0;      // ITP bracketing iterations; bounded by Theorem 1
    int budget = 0;          // N_max for this n
};

/** Worst-case iteration budget N_max for a list of n elements. */
inline int budget_for(size_t n, const Params& P = {}) {
    if (n <= 1) return 0;
    return static_cast<int>(std::ceil(std::log2(static_cast<double>(n))))
           + P.extra_iterations;
}

/**
 * @brief ITP search. Returns the index of the first occurrence, or -1.
 *
 * CONTAINER-GENERIC as of revision item X20 (2026-12-04). This took a
 * `const std::vector<T>&`, which is the only reason ITP was absent from
 * decoded-blocks.cpp's encoded-column comparison while every member of
 * keyed-search.h was present: that harness searches a compressed column
 * through a proxy container, not a vector. The body is UNCHANGED and the
 * container and key types are simply deduced separately, so a std::vector
 * call site instantiates the identical code and no published ITP figure moves.
 *
 * NOTE ON READS, for anyone comparing this header's Stats against Table 4.
 * `s->reads` is a CHARGING convention, not a count of memory touches: lines
 * below charge 2 endpoint reads per iteration on the same basis as
 * fair::interpolation, but `va` and `vb` are carried from the previous probe
 * and no array access occurs. family-comparison.cpp therefore reports ITP's
 * reads as `s->probes` (which is why Table 4's ITP cells read `21.71 / 21.71`),
 * and decoded-blocks.cpp does the same. On the encoded column the honest
 * measure of memory traffic is the harness's own decodes/q column, which
 * counts block decodes actually performed and cannot be charged incorrectly.
 */
template <typename Arr, typename K>
inline int search(const Arr& arr, K target, Stats* s = nullptr,
                  const Params& P = {}) {
    using T = typename std::decay<decltype(arr[0])>::type;
    Stats local;
    if (!s) s = &local;
    *s = Stats{};

    const int n = static_cast<int>(arr.size());
    if (n == 0) return -1;

    s->budget = budget_for(arr.size(), P);

    int a = 0, b = n - 1;

    // Endpoint values. Equation (4) needs both every iteration.
    s->reads += 2;
    T va = arr[a], vb = arr[b];
    if (target < va || target > vb) return -1;

    int j = 0;
    while (b - a > 1) {
        const double A = static_cast<double>(a);
        const double B = static_cast<double>(b);
        const double delta_width = B - A;
        const double x_half = 0.5 * (A + B);                         // (2)

        // (4) Interpolate. va == vb means a flat bracket: the formula is
        // undefined, so fall back to the midpoint.
        double x_f;
        if (va == vb) {
            x_f = x_half;
        } else {
            const double dva = static_cast<double>(va) - static_cast<double>(target);
            const double dvb = static_cast<double>(vb) - static_cast<double>(target);
            x_f = (B * dva - A * dvb) / (static_cast<double>(va) - static_cast<double>(vb));
            if (!std::isfinite(x_f)) x_f = x_half;
        }

        // (9) Truncate.
        const double diff = x_half - x_f;
        const double sigma = (diff > 0.0) ? 1.0 : ((diff < 0.0) ? -1.0 : 0.0);
        const double delta = P.kappa1 * std::pow(delta_width, P.kappa2);
        const double x_t = (delta <= std::fabs(diff)) ? (x_f + sigma * delta)   // (10)
                                                      : x_half;

        // (11) Minmax radius. Clamped at zero: once the budget is exhausted
        // the interval collapses to the midpoint, i.e. ITP bisects.
        const double r = std::max(0.0,
            std::ldexp(1.0, s->budget - j - 1) - 0.5 * delta_width);

        // (12) Project onto I_j.
        const double x_itp = (std::fabs(x_t - x_half) <= r) ? x_t
                                                            : (x_half - sigma * r);

        // "closest integer to x_itp that lies between x_itp and x_half":
        // round toward the midpoint.
        int k;
        if (x_itp < x_half)      k = static_cast<int>(std::ceil(x_itp));
        else if (x_itp > x_half) k = static_cast<int>(std::floor(x_itp));
        else                     k = static_cast<int>(std::llround(x_itp));
        k = std::clamp(k, a + 1, b - 1);   // Algorithm 0 requires k in (a, b)

        ++s->probes;
        ++s->reads;
        ++s->iterations;
        ++j;
        const T vk = arr[k];

        if (vk < target)      { a = k; va = vk; }
        else if (vk > target) { b = k; vb = vk; }
        else {
            fair::Stats f;
            const int first = fair::resolve_first_occurrence(arr, target, k, &f);
            s->probes += f.probes;
            s->reads  += f.reads;
            s->found = true;
            s->result_idx = first;
            return first;
        }

        // Endpoint reads for the next iteration's equation (4), charged on the
        // same basis as fair::interpolation.
        if (b - a > 1) s->reads += 2;
    }

    // Bracket reduced to two adjacent candidates; both values are already in
    // hand from the reads charged above.
    int hit = -1;
    if (va == target)      hit = a;
    else if (vb == target) hit = b;
    if (hit < 0) return -1;

    fair::Stats f;
    const int first = fair::resolve_first_occurrence(arr, target, hit, &f);
    s->probes += f.probes;
    s->reads  += f.reads;
    s->found = true;
    s->result_idx = first;
    return first;
}

}  // namespace itp

#endif  // ITP_BASELINE_H
