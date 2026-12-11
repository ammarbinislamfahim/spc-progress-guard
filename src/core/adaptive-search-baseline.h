/**
 * @file adaptive-search-baseline.h
 * @brief Adaptive Search (AS) - Bonasera, Ferrara, Fiumara, Pagano, Provetti.
 * @date 2026-11-04
 *
 * Reference implementation of the Adaptive Search method from
 *
 *   B. Bonasera, E. Ferrara, G. Fiumara, F. Pagano, A. Provetti,
 *   "Adaptive search over sorted sets", Journal of Discrete Algorithms 30,
 *   2015, pp. 128-133. doi:10.1016/j.jda.2014.12.007.
 *   Transcribed from the preprint arXiv:1502.03845v1, Section 2,
 *   "The Adaptive Search algorithm".
 *
 * WHY THIS EXISTS
 * ---------------
 * AS is the closest published relative of SPC, closer than ITP. Both are
 * constant-space, both take an interpolation step and both fall back to a
 * binary probe when the interpolation step fails to make enough progress.
 * The single mechanistic difference claimed for SPC is that its progress
 * check is WINDOWED over C probes, whereas AS checks every iteration.
 * src/tests/adaptive-verify.cpp and the ablation in
 * src/tests/window-ablation.cpp exist to test whether that window earns its
 * place.
 *
 * ALGORITHM, VERBATIM FROM THE PAPER (Section 2)
 * ----------------------------------------------
 * With A[bot] the minimum of the current subset, A[top] the maximum,
 * A[next] the interpolation element and A[med] the midpoint:
 *
 *   next = bot + floor( (key - A[bot]) / (A[top] - A[bot]) * (top - bot) )
 *
 * The instance is then "clipped" to the side containing key:
 *
 *   S' = {A[bot], ..., A[next]}  if A[bot] <= key <= A[next]
 *        {A[next], ..., A[top]}  otherwise
 *
 *   top = next  if A[bot] <= key <= A[next]
 *   bot = next  otherwise
 *
 * "The computation is now restricted to the segment that would have been
 * considered by IS. Next, the median point is computed over such restricted
 * segment, rather than on the whole input. Vice versa, if interpolation
 * returns a shorter interval than BS would have, we keep the result of the
 * interpolation step:"
 *
 *   if |S'| > |S|/2 then next = med = bot + (top-bot)/2;
 *   elseif key = A[next] then key is found and we terminate;
 *   elseif key > A[next] then bot = next + 1;
 *   else top = next - 1  (must be key < A[next]).
 *
 * "At the end of the iteration, S' = {A[bot], ..., A[top]}, and, clearly,
 * |S'| < |S|/2."
 *
 * Note that med is the midpoint of the CLIPPED segment, not of the original
 * one - the paper is explicit about this ("rather than on the whole input"),
 * and it is why bot/top are updated before med is computed.
 *
 * COST, AS THE PAPER STATES IT
 * ----------------------------
 * Each iteration at least halves the interval, so there are at most
 * ceil(log2 n) iterations. An iteration costs one probe when the
 * interpolation clip is already short enough, and two when the median
 * fallback fires - "our algorithm may spend up to double number of
 * operations than IS". The paper's conclusion 2 states the cost lies
 * "between log n and 2 log n accesses", and it closes by asking whether the
 * 2 log n worst case is reachable in practice. adaptive-verify.cpp asserts
 * probes <= 2*ceil(log2 n) plus duplicate-resolution cost.
 *
 * ADAPTATIONS, AND WHY THEY ARE FAIR
 * ----------------------------------
 * 1. The paper assumes "n distinct, sorted elements" and answers a
 *    membership question. Every method in this project returns the FIRST
 *    occurrence of key, or -1. AS is therefore run as the bracketing stage
 *    and handed to fair::resolve_first_occurrence - the identical O(log d)
 *    galloping scan used by SPC, ITP, binary and interpolation search here.
 *    Duplicate handling is byte-identical across all methods and cannot bias
 *    the comparison.
 *
 * 2. A[top] == A[bot] makes the interpolation formula undefined. The paper
 *    does not arise at this case because it assumes distinct keys; we fall
 *    back to the midpoint, which is what every other interpolating method in
 *    this project does on a flat bracket.
 *
 * 3. EARLY EXIT, in AS's favour. The paper's if/elseif chain tests the
 *    size condition before testing key = A[next], so when the median
 *    fallback fires a hit at A[next] is not reported until a later
 *    iteration. Since A[next] must be read anyway to decide which side to
 *    clip, testing equality there costs nothing. We take the early exit in
 *    both branches. This can only REDUCE AS's probe count, so the comparison
 *    against SPC stays conservative in AS's favour - which is the correct
 *    direction for a baseline.
 *
 * Accounting matches fair-baselines.h and itp-baseline.h exactly:
 *   probes - one per array element compared against the target to decide the
 *            next step: A[next] always, A[med] when the fallback fires.
 *   reads  - every arr[] subscript, including the two endpoint reads each
 *            iteration needs for the interpolation formula. As in
 *            itp-baseline.h those endpoints are re-read rather than cached,
 *            so the reads column stays directly comparable across methods.
 */

#ifndef ADAPTIVE_SEARCH_BASELINE_H
#define ADAPTIVE_SEARCH_BASELINE_H

#include "fair-baselines.h"

#include <vector>
#include <cstdint>
#include <cmath>
#include <algorithm>

namespace adaptive {

struct Stats {
    int probes = 0;
    int reads = 0;
    bool found = false;
    int result_idx = -1;
    int iterations = 0;       // AS while-cycle iterations
    int median_fallbacks = 0; // iterations where |S'| > |S|/2 fired
    int budget = 0;           // 2*ceil(log2 n), the paper's stated worst case
};

/** The paper's stated worst case: "between log n and 2 log n accesses". */
inline int budget_for(size_t n) {
    if (n <= 1) return 1;
    return 2 * static_cast<int>(std::ceil(std::log2(static_cast<double>(n))));
}

/**
 * @brief Adaptive Search. Returns the index of the first occurrence, or -1.
 */
template <typename T>
inline int search(const std::vector<T>& arr, T target, Stats* s = nullptr) {
    Stats local;
    if (!s) s = &local;
    *s = Stats{};

    const int n = static_cast<int>(arr.size());
    if (n == 0) return -1;

    s->budget = budget_for(arr.size());

    int bot = 0, top = n - 1;

    // Endpoint values; the interpolation formula needs both.
    s->reads += 2;
    T vbot = arr[bot], vtop = arr[top];

    // Footnote 3: out-of-range keys exit in constant time.
    if (target < vbot || target > vtop) return -1;

    auto finish = [&](int hit) {
        fair::Stats f;
        const int first = fair::resolve_first_occurrence(arr, target, hit, &f);
        s->probes += f.probes;
        s->reads += f.reads;
        s->found = true;
        s->result_idx = first;
        return first;
    };

    while (bot <= top) {
        ++s->iterations;
        const int size_S = top - bot + 1;

        // Interpolation step. Evaluated in double, as elsewhere in this
        // project, so that wide integer keys cannot overflow the product.
        int next;
        if (vtop == vbot) {
            next = bot + (top - bot) / 2;       // flat bracket; see adaptation 2
        } else {
            const double frac = static_cast<double>(target - vbot) /
                                static_cast<double>(vtop - vbot);
            next = bot + static_cast<int>(std::floor(frac * (top - bot)));
            next = std::clamp(next, bot, top);
        }

        ++s->probes;
        ++s->reads;
        const T vnext = arr[next];
        if (vnext == target) return finish(next);   // adaptation 3

        // Clip to the side containing key, and move bot/top onto it so that
        // med below is the midpoint of the CLIPPED segment.
        if (target < vnext) { top = next; vtop = vnext; }
        else                { bot = next; vbot = vnext; }

        const int size_prime = top - bot + 1;
        const int med = bot + (top - bot) / 2;

        // The fallback fires when interpolation failed to halve the interval.
        // The `med != next` guard matters only on intervals of one or two
        // elements, where the clip cannot shrink and the midpoint coincides
        // with the element just probed; re-probing it would waste an access
        // and push the cost past the paper's 2 log n worst case for no
        // information. Skipping it can only reduce AS's probe count, so it
        // stays conservative in AS's favour (cf. adaptation 3).
        if (2 * size_prime > size_S && med != next) {
            // Use the median of the clipped segment.
            ++s->median_fallbacks;

            ++s->probes;
            ++s->reads;
            const T vmed = arr[med];
            if (vmed == target) return finish(med);

            if (target > vmed) bot = med + 1; else top = med - 1;
        } else {
            // Keep the interpolation result; key != A[next] is already known.
            if (target > vnext) bot = next + 1; else top = next - 1;
        }

        if (bot > top) break;

        // Endpoints for the next iteration's interpolation formula.
        s->reads += 2;
        vbot = arr[bot];
        vtop = arr[top];
        if (target < vbot || target > vtop) return -1;
    }

    return -1;
}

}  // namespace adaptive

#endif  // ADAPTIVE_SEARCH_BASELINE_H
