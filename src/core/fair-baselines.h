/**
 * @file fair-baselines.h
 * @brief Baseline searches that solve the SAME problem as SPC, counted the same way.
 * @date 2026-11-03
 *
 * Replaces corrected-baselines.h, which had two defects that inflated every
 * baseline comparison count:
 *
 *   1. Its first-occurrence pass always binary-searched [0, found_idx], even
 *      when the key had no duplicates. That added ~log2(found_idx) phantom
 *      comparisons to every query. SPC does not pay this: it peeks at
 *      arr[i-1] and only scans when a duplicate is actually present.
 *      Measured effect on the Bangladesh sets: +3.7 to +13.7 comparisons,
 *      e.g. NID binary 30.37 reported vs 16.69 correct at n = 100,000.
 *
 *   2. Its interpolation search incremented the counter twice per iteration
 *      while performing one decisive array probe, roughly doubling the count
 *      (linear data: 13.53 reported vs 1.05 actual).
 *
 * Counting conventions, applied identically to every algorithm here:
 *
 *   probes - one per array element whose value is compared against the
 *            target to decide the next step. This is the convention the
 *            project README states.
 *   reads  - every arr[] subscript the implementation evaluates, including
 *            the endpoint reads an interpolating method needs for its slope.
 *            Reported because probe counts alone understate the work done by
 *            methods that read interval endpoints each iteration.
 *
 * Both binary variants are provided on purpose:
 *
 *   binary_lower_bound        - pure lower_bound. Always ~ceil(log2(n+1))
 *                               probes, always returns the first occurrence.
 *   binary_earlyexit_firstocc - stops early on a match, then resolves
 *                               duplicates in O(log d) only when they exist.
 *                               This is the apples-to-apples match to SPC's
 *                               control flow and the honest baseline for
 *                               distinct-key data.
 */

#ifndef FAIR_BASELINES_H
#define FAIR_BASELINES_H

#include <vector>
#include <cstdint>
#include <cstdlib>
#include <cmath>
#include <algorithm>

namespace fair {

struct Stats {
    int probes = 0;
    int reads = 0;
    bool found = false;
    bool capped = false;      // interpolation hit PROBE_CAP and gave up
    int result_idx = -1;
};

/**
 * @brief Iteration cap for interpolation search.
 *
 * Unguarded interpolation is Theta(n) in the worst case. On the full 200M-key
 * fb dataset a single query can run for minutes, so an uncapped baseline does
 * not terminate in practical time. Oliveira & Takahashi (JCSS 156, 2026) hit
 * the same wall and capped at 1,000 iterations, reporting how often the cap
 * was reached; we follow that convention.
 *
 * A capped query is reported as `capped` and contributes PROBE_CAP probes,
 * which UNDERSTATES interpolation's true cost. Always report the cap-hit
 * count alongside the mean, or the mean is meaningless.
 */
constexpr int PROBE_CAP = 1000;

/**
 * @brief Resolve the first occurrence of target, given arr[hit] == target.
 *
 * Mirrors SPC's duplicate handling exactly: a free peek at arr[i-1] (SPC does
 * not charge a comparison for it either), then an exponential galloping probe
 * followed by a binary search, costing O(log d) for a run of d duplicates.
 * Returns hit unchanged when no duplicate precedes it.
 *
 * CONTAINER-GENERIC as of revision item X20 (2026-12-04): the first parameter
 * was `const std::vector<T>&`, which is why ITP -- its only caller outside this
 * header -- could not run against decoded-blocks.cpp's compressed EncodedColumn
 * while every member of keyed-search.h could. The body is UNCHANGED; only the
 * container and key types are deduced separately now. Call sites passing a
 * std::vector deduce Arr = std::vector<T>, K = T and instantiate the identical
 * code, so no measured baseline figure moves. Verified by re-running the ITP
 * and Adaptive Search probe counts.
 */
template <typename Arr, typename K>
inline int resolve_first_occurrence(const Arr& arr, K target,
                                    int hit, Stats* s) {
    if (hit <= 0) return hit;

    ++s->reads;                       // peek at arr[hit-1]; uncharged probe, as in SPC
    if (arr[hit - 1] != target) return hit;

    int step = 1;
    int known_eq = hit;
    int lo_bound = 0;
    while (step <= known_eq) {
        ++s->probes;
        ++s->reads;
        if (arr[known_eq - step] == target) {
            known_eq -= step;
            step *= 2;
        } else {
            lo_bound = known_eq - step + 1;
            break;
        }
    }

    int l = lo_bound, h = known_eq;
    while (l < h) {
        int mid = l + (h - l) / 2;
        ++s->probes;
        ++s->reads;
        if (arr[mid] == target) h = mid; else l = mid + 1;
    }
    return l;
}

/**
 * @brief Pure lower_bound binary search. Returns first occurrence or -1.
 *
 * Distribution-independent: always ceil(log2(n+1)) probes. Any baseline whose
 * reported binary-search cost varies with the data distribution at fixed n is
 * measuring an implementation artifact, not the algorithm.
 */
template <typename T>
inline int binary_lower_bound(const std::vector<T>& arr, T target, Stats* s = nullptr) {
    Stats local;
    if (!s) s = &local;
    *s = Stats{};

    int lo = 0, hi = static_cast<int>(arr.size());   // half-open [lo, hi)
    while (lo < hi) {
        int mid = lo + (hi - lo) / 2;
        ++s->probes;
        ++s->reads;
        if (arr[mid] < target) lo = mid + 1; else hi = mid;
    }

    if (lo < static_cast<int>(arr.size())) {
        ++s->reads;
        if (arr[lo] == target) {
            s->found = true;
            s->result_idx = lo;
            return lo;
        }
    }
    return -1;
}

/**
 * @brief Binary search with early exit on match, then O(log d) first-occurrence.
 */
template <typename T>
inline int binary_earlyexit_firstocc(const std::vector<T>& arr, T target, Stats* s = nullptr) {
    Stats local;
    if (!s) s = &local;
    *s = Stats{};

    int lo = 0, hi = static_cast<int>(arr.size()) - 1;
    while (lo <= hi) {
        int mid = lo + (hi - lo) / 2;
        ++s->probes;
        ++s->reads;
        if (arr[mid] < target) {
            lo = mid + 1;
        } else if (arr[mid] > target) {
            hi = mid - 1;
        } else {
            int first = resolve_first_occurrence(arr, target, mid, s);
            s->found = true;
            s->result_idx = first;
            return first;
        }
    }
    return -1;
}

/**
 * @brief Interpolation search, one probe per decisive array read.
 *
 * Falls back to the midpoint when the bracketing values are equal, which would
 * otherwise divide by zero on a plateau. Resolves duplicates the same way SPC
 * does, and only when they are present.
 */
template <typename T>
inline int interpolation(const std::vector<T>& arr, T target, Stats* s = nullptr) {
    Stats local;
    if (!s) s = &local;
    *s = Stats{};

    if (arr.empty()) return -1;

    int lo = 0, hi = static_cast<int>(arr.size()) - 1;

    while (lo <= hi) {
        if (s->probes >= PROBE_CAP) {        // see PROBE_CAP: unguarded
            s->capped = true;                // interpolation is Theta(n)
            return -1;
        }
        s->reads += 2;                       // arr[lo], arr[hi] for the bounds test and slope
        if (target < arr[lo] || target > arr[hi]) break;

        int pos;
        if (arr[hi] == arr[lo]) {
            pos = lo + (hi - lo) / 2;        // plateau: midpoint, avoids divide-by-zero
        } else {
            const double p = static_cast<double>(target - arr[lo]) /
                             static_cast<double>(arr[hi] - arr[lo]);
            pos = lo + static_cast<int>(p * (hi - lo));
            pos = std::clamp(pos, lo, hi);
        }

        ++s->probes;
        ++s->reads;
        if (arr[pos] < target) {
            lo = pos + 1;
        } else if (arr[pos] > target) {
            hi = pos - 1;
        } else {
            int first = resolve_first_occurrence(arr, target, pos, s);
            s->found = true;
            s->result_idx = first;
            return first;
        }
    }
    return -1;
}

/**
 * @brief Default parameters for Santoro & Sidney interpolation-binary search.
 *
 * The paper fixes theta > 1 and S = theta^2 / 2, then proves its headline
 * average-case result (Theorem 2.4) for theta = 2, giving S = 2. Those are the
 * only concrete values it recommends, so the baseline is parameter-free in
 * practice and there is no tuning for us to do on its behalf.
 */
constexpr double SS_THETA = 2.0;

/**
 * @brief Santoro & Sidney (1985) interpolation-binary search.
 *
 * Nicola Santoro and Jeffrey B. Sidney, "Interpolation-binary search",
 * Information Processing Letters 20(4):179-181, 1985.
 * doi:10.1016/0020-0190(85)90046-8
 *
 * WHY THIS BASELINE EXISTS. This is SPC's direct structural ancestor and the
 * fairest comparison available to us. It is the same architecture -- predict,
 * then force a halving so the worst case cannot degrade -- and its Theorem 2.1
 * is the same bound argument SPC uses: because steps (4)-(5) halve the interval
 * unconditionally on every iteration, N_k <= N / 2^k, so the algorithm cannot
 * exceed floor(log2 n) iterations however badly the predictor behaves.
 *
 * The one mechanistic difference is therefore the whole comparison:
 *
 *   Santoro & Sidney - the guard is UNCONDITIONAL. One binary probe is paid
 *                      every iteration, whether or not the interpolation step
 *                      needed correcting.
 *   SPC              - the guard is CONDITIONAL. Halving is forced only when
 *                      the windowed proportional-progress invariant reports
 *                      that progress fell short, so an accurate predictor runs
 *                      unpenalised.
 *
 * Measuring the two side by side isolates exactly what conditional guarding
 * buys, which is SPC's actual contribution once slope blending is set aside.
 *
 * Cost accounting, in the project's conventions: one iteration charges up to
 * 2 probes for the interpolation window ends plus exactly 1 for the binary
 * step, and 2 reads for arr[lo], arr[hi] to form y. So the paper's "at most
 * floor(log2 n) iterations" is up to ~3*log2(n) probes -- a distinction the
 * paper does not draw, because it never counts probes at all.
 *
 * FAITHFULNESS NOTES. Three deliberate adaptations, each of which can only
 * help this baseline, never handicap it:
 *
 *   1. The paper works over real values in (0,1) with exclusive bounds and a
 *      virtual X_L = 0 sentinel. We use inclusive integer bounds [lo, hi] and
 *      form y from the live endpoints arr[lo], arr[hi], which is the standard
 *      translation and keeps the window arithmetic identical.
 *   2. Step (3) probes both window ends before deciding. We short-circuit: if
 *      the target lies below the low end we skip the high-end probe entirely.
 *      That makes this implementation CHEAPER than the published algorithm.
 *   3. On a plateau (arr[hi] == arr[lo]) y is undefined, so the interpolation
 *      step is skipped and only the binary step runs -- matching how the
 *      interpolation baseline above avoids the same divide-by-zero.
 *
 * Duplicates are resolved through resolve_first_occurrence, identically to SPC
 * and to every other baseline here, so first-occurrence cost is never a
 * confound. No PROBE_CAP is needed or applied: unlike unguarded interpolation,
 * Theorem 2.1 guarantees termination in O(log n) iterations.
 */
template <typename T>
inline int santoro_sidney(const std::vector<T>& arr, T target,
                          Stats* s = nullptr, double theta = SS_THETA) {
    Stats local;
    if (!s) s = &local;
    *s = Stats{};

    if (arr.empty()) return -1;

    int lo = 0, hi = static_cast<int>(arr.size()) - 1;
    const double S = 0.5 * theta * theta;        // the paper's S = theta^2 / 2

    while (lo <= hi) {
        const int N = hi - lo + 1;

        // ---- steps (2)-(3): one interpolation step, skipped once N < S ----
        if (static_cast<double>(N) >= S) {
            s->reads += 2;                        // arr[lo], arr[hi]: bounds test and y
            if (target < arr[lo] || target > arr[hi]) return -1;

            if (arr[hi] != arr[lo]) {             // else plateau: fall through to binary
                double y = static_cast<double>(target - arr[lo]) /
                           static_cast<double>(arr[hi] - arr[lo]);
                y = std::clamp(y, 0.0, 1.0);

                // sigma is the standard deviation of the binomial position
                // estimate; the window is theta sigma wide either side.
                const double sigma  = std::sqrt(static_cast<double>(N) * y * (1.0 - y));
                const double centre = static_cast<double>(lo) +
                                      y * static_cast<double>(N - 1);
                const double half   = theta * sigma;

                int lo_hat = static_cast<int>(std::ceil(centre - half));
                int hi_hat = static_cast<int>(std::floor(centre + half));
                lo_hat = std::clamp(lo_hat, lo, hi);
                hi_hat = std::clamp(hi_hat, lo, hi);
                if (lo_hat > hi_hat) std::swap(lo_hat, hi_hat);

                ++s->probes;
                ++s->reads;
                if (arr[lo_hat] == target) {
                    const int first = resolve_first_occurrence(arr, target, lo_hat, s);
                    s->found = true;
                    s->result_idx = first;
                    return first;
                }

                if (target < arr[lo_hat]) {
                    hi = lo_hat - 1;              // paper: if alpha < X_Lhat, H := Lhat
                } else if (hi_hat != lo_hat) {
                    ++s->probes;
                    ++s->reads;
                    if (arr[hi_hat] == target) {
                        const int first = resolve_first_occurrence(arr, target, hi_hat, s);
                        s->found = true;
                        s->result_idx = first;
                        return first;
                    }
                    if (target > arr[hi_hat]) {
                        lo = hi_hat + 1;          // paper: if X_Hhat < alpha, L := Hhat
                    } else {
                        lo = lo_hat + 1;          // paper: bracketed, L := Lhat, H := Hhat
                        hi = hi_hat - 1;
                    }
                } else {
                    lo = lo_hat + 1;
                }

                if (lo > hi) return -1;
            }
        }

        // ---- steps (4)-(5): the UNCONDITIONAL binary halving ----
        // This is what makes Theorem 2.1 hold, and what SPC makes conditional.
        const int mid = lo + (hi - lo) / 2;
        ++s->probes;
        ++s->reads;
        if (arr[mid] == target) {
            const int first = resolve_first_occurrence(arr, target, mid, s);
            s->found = true;
            s->result_idx = first;
            return first;
        }
        if (target < arr[mid]) hi = mid - 1; else lo = mid + 1;
    }
    return -1;
}

}  // namespace fair

#endif  // FAIR_BASELINES_H
