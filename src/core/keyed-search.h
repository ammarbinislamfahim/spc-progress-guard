/**
 * @file keyed-search.h
 * @brief All three algorithms rewritten to charge the MINIMUM expensive key
 *        comparisons, so the comparison-count claim is fair and measurable.
 * @date 2026-11-05
 *
 * WHY THIS FILE EXISTS
 * --------------------
 * An earlier sweep found that our headline metric was not honest.
 * Charging every key-comparison operator invocation at n = 2e7 on books:
 *
 *     reported "probes":            SPC  8.38   S&S 17.28   binary 24.31
 *     actual comparison operations: SPC 29.29   S&S 52.70   binary 25.31
 *     operations per probe:         SPC  3.50   S&S  3.05   binary  1.04
 *
 * So SPC executes MORE real comparison work than binary search, and the "2.5x
 * fewer probes" claim is an artifact of a convention that charges SPC for about
 * one in every 3.5 comparisons it performs while binary's convention is nearly
 * exact. A referee who instruments the code finds this immediately.
 *
 * The excess has two avoidable causes:
 *
 *   (a) TWO-OPERATOR PROBES. The loop does `arr[i] == target` and then
 *       `arr[i] < target` -- two comparisons to learn one thing. A single
 *       3-way comparison (memcmp/strcmp semantics: <0, 0, >0) yields hit and
 *       direction in one call.
 *
 *   (b) FULL-KEY BOOKKEEPING. The plateau test arr[hi] == arr[lo] and the
 *       slope-validity test arr[i] != arr[i_old] exist only to protect slope
 *       arithmetic. They never need exact key equality -- a cheap numeric view
 *       of the key suffices, because a wrong answer there costs at most a
 *       slightly worse prediction, which the progress guard already absorbs.
 *
 * THE ABSTRACTION. KeyOps<K> splits the two distinct things a search does with
 * a key:
 *
 *   cmp(a, b) -> int      the ONE expensive operation: exact 3-way ordering.
 *                         Charged. A full strcmp/memcmp on real keys.
 *   num(k)    -> int64_t  a cheap monotone numeric view, used for ALL
 *                         arithmetic and all bookkeeping. Free. On string keys
 *                         this is the first 8 bytes read big-endian, which is
 *                         exactly how interpolation-style and learned indexes
 *                         are applied to strings in practice.
 *
 * num() must be monotone non-decreasing with respect to cmp(). It need not be
 * injective -- distinct keys may share a numeric view. Nothing here relies on
 * num() distinguishing keys; it is used only for prediction and for
 * divide-by-zero avoidance, never for a correctness decision. Every
 * correctness decision goes through cmp().
 *
 * FAIRNESS
 * --------
 * All THREE algorithms below get the same treatment. It would be trivial to
 * minimise only SPC's comparisons and declare victory; that result would be
 * rigged and worthless. In particular Santoro & Sidney starts at 3.05 ops per
 * probe -- its published step (2)-(3) tests `target < arr[lo] || target >
 * arr[hi]` every iteration and probes two window ends -- so it has MORE to gain
 * from this treatment than SPC does. It gets it.
 *
 * After the rewrite each algorithm pays, exactly:
 *
 *     2                     entry bounds test (target vs arr[0], arr[n-1])
 *   + one cmp per probe     the decisive 3-way comparison
 *   + O(log d)              first-occurrence resolution, only when the key
 *                           actually has duplicates
 *
 * which is the floor for each: you cannot decide which side of a probe the
 * target lies on without comparing against it. So the measured comparison
 * counts now differ ONLY by how many probes each algorithm needs, which is the
 * quantity the paper is actually about.
 *
 */

#ifndef KEYED_SEARCH_H
#define KEYED_SEARCH_H

#include <vector>
#include <cstdint>
#include <cstdlib>
#include <cmath>
#include <algorithm>
#include <array>
#include <limits>
#include <type_traits>

namespace keyed {

/**
 * @brief Traits a key type must provide. Specialise for your key type.
 *
 * The default works for any arithmetic type.
 */
template <typename K>
struct KeyOps {
    /** Exact 3-way ordering. THE expensive operation. */
    static int cmp(const K& a, const K& b) {
        return (a < b) ? -1 : ((b < a) ? 1 : 0);
    }
    /** Cheap monotone numeric view. Must be free. */
    static int64_t num(const K& a) { return static_cast<int64_t>(a); }
};

/**
 * @brief Where binary_branchless() sends its prefetch hints. Specialise for an
 *        array whose subscript is not a plain memory read.
 *
 * ADDED FOR REVISION ITEM T3, and it exists to protect a BASELINE, not SPC.
 *
 * binary_branchless() is the strongest rival in the paper, and part of its
 * strength is Khuong & Morin's two speculative prefetches of the next two
 * candidate positions. Written literally that is `__builtin_prefetch(&arr[i])`,
 * which assumes `arr[i]` is a memory read whose address can be taken for free.
 *
 * On T3's compressed column it is not: there `operator[]` DECODES a block, so
 * the literal form would turn two free hints per level into two full block
 * decodes per level -- uncounted by Stats, because a prefetch is not a probe --
 * and would hand SPC a win manufactured entirely out of the baseline's own
 * optimisation. The trait lets that harness point the hint at the compressed
 * bytes of the block instead, which is what a real columnar reader prefetches.
 *
 * The default is the literal form, so for any plain container this is the same
 * instruction at the same place: verified by diffing the generated assembly of
 * keyed-crossover before and after this trait was introduced (identical), and
 * by re-running that harness's counters unchanged.
 */
template <typename Arr>
struct Prefetcher {
    static void at(const Arr& a, int i) { __builtin_prefetch(&a[i]); }
};

struct Stats {
    long long cmps = 0;      // expensive 3-way comparisons -- the metric
    long long probes = 0;    // decisive array probes (one cmp each)
    long long reads = 0;     // arr[] subscripts, including cheap num() reads
    long long guard_fires = 0;
    bool found = false;
    bool capped = false;     // unguarded interpolation only: gave up at PROBE_CAP
    int result_idx = -1;
};

/**
 * @brief Probe cap for UNGUARDED interpolation search. Nothing else uses it.
 *
 * Interpolation search without a guard is Theta(n) in the worst case, and on
 * the fb dataset at n = 2e8 a single query runs for minutes. Oliveira &
 * Takahashi (2026) hit the same wall and cap at 1,000 probes; we follow that
 * convention so the numbers are comparable to theirs.
 *
 * A capped query returns -1 with Stats::capped set, and contributes exactly
 * PROBE_CAP probes to the mean. That UNDERSTATES interpolation's true cost, so
 * every reported interpolation mean is a LOWER BOUND and must be quoted with
 * its cap-hit count beside it. A capped query is not a wrong answer -- the
 * algorithm declined to finish, it did not finish incorrectly -- and the test
 * harness counts the two separately.
 */
constexpr long long PROBE_CAP = 1000;

namespace detail {

/** 3-way compare of arr[i] against target, charged and counted as a probe. */
template <typename Arr, typename K>
inline int probe(const Arr& arr, int i, const K& target, Stats* s) {
    ++s->cmps;
    ++s->probes;
    ++s->reads;
    return KeyOps<K>::cmp(arr[i], target);     // <0, 0, >0
}

/**
 * @brief First occurrence of target given arr[hit] == target, in O(log d).
 *
 * Charges one cmp per comparison, and runs at all only when a duplicate
 * actually precedes the hit. Identical in structure for all three algorithms,
 * so duplicate handling is never a confound.
 */
template <typename Arr, typename K>
inline int first_occurrence(const Arr& arr, const K& target,
                            int hit, Stats* s) {
    if (hit <= 0) return hit;

    ++s->cmps; ++s->reads;
    if (KeyOps<K>::cmp(arr[hit - 1], target) != 0) return hit;

    int step = 1, known_eq = hit, lo_bound = 0;
    while (step <= known_eq) {
        ++s->cmps; ++s->reads;
        if (KeyOps<K>::cmp(arr[known_eq - step], target) == 0) {
            known_eq -= step; step *= 2;
        } else { lo_bound = known_eq - step + 1; break; }
    }
    int l = lo_bound, h = known_eq;
    while (l < h) {
        const int mid = l + (h - l) / 2;
        ++s->cmps; ++s->reads;
        if (KeyOps<K>::cmp(arr[mid], target) == 0) h = mid; else l = mid + 1;
    }
    return l;
}

/**
 * @brief Entry bounds test, shared by all three algorithms. Costs exactly 2.
 *
 * @return 0 continue, 1 target absent, 2 target found at index 0
 */
template <typename Arr, typename K>
inline int entry_bounds(const Arr& arr, const K& target, Stats* s) {
    const int n = static_cast<int>(arr.size());
    ++s->cmps; ++s->reads;
    const int c0 = KeyOps<K>::cmp(target, arr[0]);
    if (c0 < 0) return 1;
    if (c0 == 0) return 2;
    ++s->cmps; ++s->reads;
    if (KeyOps<K>::cmp(target, arr[n - 1]) > 0) return 1;
    return 0;
}

}  // namespace detail

// ===========================================================================
//  Binary search (lower_bound semantics). Already minimal; included so every
//  algorithm is measured through the identical harness and counter.
// ===========================================================================
template <typename Arr, typename K>
inline int binary(const Arr& arr, const K& target, Stats* s) {
    *s = Stats{};
    if (arr.empty()) return -1;

    // NO entry_bounds call here, deliberately. An earlier version had one for
    // symmetry of the comparison accounting, and it HANDICAPPED binary search:
    // reading arr[0] and arr[n-1] costs two far-apart cache misses per query
    // that a real lower_bound never pays. (An earlier version of this comment
    // quoted per-query nanosecond figures for that handicap; no harness in the
    // repo measures handicapped-vs-unhandicapped binary, so they are struck.)
    // SPC and Santoro & Sidney need those
    // (Lagrange anchors / the interpolation bracket), so they read them anyway;
    // binary does not, and must not be charged for them. Out-of-range targets
    // fall out of the loop naturally.
    int lo = 0, hi = static_cast<int>(arr.size()) - 1;
    while (lo <= hi) {
        const int mid = lo + (hi - lo) / 2;
        const int c = detail::probe(arr, mid, target, s);
        if (c == 0) {
            const int first = detail::first_occurrence(arr, target, mid, s);
            s->found = true; s->result_idx = first; return first;
        }
        if (c < 0) lo = mid + 1; else hi = mid - 1;
    }
    return -1;
}

// ===========================================================================
//  Binary search, BRANCH-FREE (Khuong & Morin 2017), on the UNCHANGED array.
//
//  WHY THIS EXISTS, and why it is not src/tests/family-comparison.cpp's copy.
//  family-comparison.cpp:147 has a branchless_lb() that runs on raw int64_t
//  and then *asserts* its cost: `*p += clog2n; *rd += clog2n;`. That is where
//  the "flat 28.00 probes" in results/family-comparison.txt comes from -- it is
//  a hardcoded ceil(log2 n), not a count. It also charges nothing for the two
//  comparisons that version really does perform outside the loop: the trailing
//  lower_bound fixup (`a[pos] < x`) and the caller's membership test
//  (`ap[g] != qs[i]`). Against an EXPENSIVE comparison those two are not
//  rounding error, so a crossover measured against that baseline would be
//  measured against an undercharged rival.
//
//  This version charges every comparison through KeyOps<K>::cmp, so it is
//  commensurable with binary(), santoro_sidney() and spc() in the same Stats.
//
//  Two structural notes, both of which FAVOUR this baseline over binary():
//    * The loop tests `arr[base+half-1] < target` -- strict, so it never
//      steps over an equal run. The landing slot is already the FIRST
//      occurrence, so no first_occurrence() walk is needed and the O(log d)
//      duplicate cost binary() pays is simply absent here.
//    * There is no early exit on equality. The loop always runs
//      ceil(log2 n) iterations, where binary() can stop early. On a present
//      key that makes this baseline do MORE comparisons on average, which is
//      exactly why it wins on wall clock: no mispredicted branch, and the
//      two candidate continuations are prefetched.
//
//  Returns the first occurrence of target, or -1 if absent (binary()'s
//  contract, not std::lower_bound's position-of-insertion contract).
// ===========================================================================
template <typename Arr, typename K>
inline int binary_branchless(const Arr& arr, const K& target, Stats* s) {
    *s = Stats{};
    const int n = static_cast<int>(arr.size());
    if (n == 0) return -1;

    // No entry_bounds call, for the same reason binary() has none: a real
    // branch-free lower_bound never reads arr[0] and arr[n-1].
    int base = 0, len = n;
    while (len > 1) {
        const int half = len / 2;
        // Via Prefetcher<Arr> (see the trait above): identical instruction for
        // any plain container, and T3's compressed column redirects it to the
        // compressed bytes so the hint stays free there too.
        Prefetcher<Arr>::at(arr, base + half / 2);
        Prefetcher<Arr>::at(arr, base + half + half / 2);
        ++s->cmps; ++s->probes; ++s->reads;
        // Branch-free: the base advances or does not. The comparison is the
        // expensive one and is charged; the cmov that consumes it is free.
        base += (KeyOps<K>::cmp(arr[base + half - 1], target) < 0) ? half : 0;
        len -= half;
    }

    // Invariant on exit: lower_bound(target) is base or base+1. Resolving it
    // costs one comparison, and it is a real array probe, so it is charged as
    // one. This is the comparison family-comparison.cpp's copy does not count.
    ++s->cmps; ++s->probes; ++s->reads;
    const int c = KeyOps<K>::cmp(arr[base], target);
    if (c == 0) { s->found = true; s->result_idx = base; return base; }
    if (c > 0) return -1;                        // arr[base] > target: absent

    const int pos = base + 1;                    // arr[base] < target
    if (pos >= n) return -1;                     // target past the last key
    ++s->cmps; ++s->probes; ++s->reads;
    if (KeyOps<K>::cmp(arr[pos], target) != 0) return -1;
    s->found = true; s->result_idx = pos; return pos;
}

// ===========================================================================
//  Santoro & Sidney (1985), IPL 20(4):179-181.
//  Interpolation step + UNCONDITIONAL binary halving per iteration.
//  Rewritten so the window arithmetic and bracket maintenance use num() only,
//  and each window end costs exactly one 3-way comparison.
// ===========================================================================
template <typename Arr, typename K>
inline int santoro_sidney(const Arr& arr, const K& target,
                          Stats* s, double theta = 2.0) {
    *s = Stats{};
    if (arr.empty()) return -1;

    const int bounds = detail::entry_bounds(arr, target, s);
    if (bounds == 1) return -1;
    if (bounds == 2) { s->found = true; s->result_idx = 0; return 0; }

    using Ops = KeyOps<K>;
    const int64_t tv = Ops::num(target);
    int lo = 0, hi = static_cast<int>(arr.size()) - 1;
    const double S = 0.5 * theta * theta;

    // SAME no-redundant-read treatment as keyed::spc, applied for FAIRNESS.
    // The published step (2) forms y from the interval endpoints X_L, X_H,
    // re-reading arr[lo] and arr[hi] every iteration. Those values are already
    // known: whenever a probe reports "too small" that index becomes a lower
    // bound with its value in hand. Tracking the tightest probed bounds gives
    // the same information for free. Without this the comparison against SPC
    // would be rigged, since SPC gets exactly this optimisation.
    int i_lo = 0, i_hi = static_cast<int>(arr.size()) - 1;
    int64_t v_lo = 0, v_hi = 0;
    { ++s->reads; v_lo = Ops::num(arr[i_lo]); }
    { ++s->reads; v_hi = Ops::num(arr[i_hi]); }

    const auto note = [&](int idx, int64_t val, bool below) {
        if (below) { i_lo = idx; v_lo = val; } else { i_hi = idx; v_hi = val; }
    };

    while (lo <= hi) {
        const int N = hi - lo + 1;

        // ---- steps (2)-(3): one interpolation step, skipped once N < S ----
        if (static_cast<double>(N) >= S) {
            const int64_t lv = v_lo, hv = v_hi;  // free: already fetched
            if (hv != lv) {                      // cheap plateau test
                double y = static_cast<double>(tv - lv) /
                           static_cast<double>(hv - lv);
                y = std::clamp(y, 0.0, 1.0);
                const double sigma  = std::sqrt(static_cast<double>(N) * y * (1.0 - y));
                const double span   = static_cast<double>(i_hi - i_lo);
                const double centre = static_cast<double>(i_lo) + y * span;
                const double half   = theta * sigma;

                int lo_hat = std::clamp(static_cast<int>(std::ceil(centre - half)), lo, hi);
                int hi_hat = std::clamp(static_cast<int>(std::floor(centre + half)), lo, hi);
                if (lo_hat > hi_hat) std::swap(lo_hat, hi_hat);

                const int64_t vlh = Ops::num(arr[lo_hat]);
                const int cl = detail::probe(arr, lo_hat, target, s);
                if (cl == 0) {
                    const int f = detail::first_occurrence(arr, target, lo_hat, s);
                    s->found = true; s->result_idx = f; return f;
                }
                if (cl > 0) {                      // arr[lo_hat] > target
                    hi = lo_hat - 1; note(lo_hat, vlh, false);
                } else if (hi_hat != lo_hat) {
                    note(lo_hat, vlh, true);
                    const int64_t vhh = Ops::num(arr[hi_hat]);
                    const int ch = detail::probe(arr, hi_hat, target, s);
                    if (ch == 0) {
                        const int f = detail::first_occurrence(arr, target, hi_hat, s);
                        s->found = true; s->result_idx = f; return f;
                    }
                    if (ch < 0) { lo = hi_hat + 1; note(hi_hat, vhh, true); }
                    else { lo = lo_hat + 1; hi = hi_hat - 1; note(hi_hat, vhh, false); }
                } else {
                    lo = lo_hat + 1; note(lo_hat, vlh, true);
                }
                if (lo > hi) return -1;
            }
        }

        // ---- steps (4)-(5): the UNCONDITIONAL binary halving ----
        const int mid = lo + (hi - lo) / 2;
        const int64_t vm = Ops::num(arr[mid]);
        const int c = detail::probe(arr, mid, target, s);
        if (c == 0) {
            const int f = detail::first_occurrence(arr, target, mid, s);
            s->found = true; s->result_idx = f; return f;
        }
        if (c < 0) { lo = mid + 1; note(mid, vm, true); }
        else       { hi = mid - 1; note(mid, vm, false); }
    }
    return -1;
}

// ===========================================================================
//  Adaptive Search (Bonasera, Ferrara, Fiumara, Pagano & Provetti, 2015),
//  J. Discrete Algorithms 30:128-133, doi:10.1016/j.jda.2014.12.007.
//
//  WHY THIS IS THE MOST IMPORTANT BASELINE IN THE PROJECT.
//  AS is SPC's guard, published in 2015. It takes an interpolation step and
//  adds a midpoint probe ONLY WHEN the interpolation step failed to halve the
//  interval -- a conditional, progress-triggered guard whose corrective action
//  is a halving, which is exactly what SPC does. Lin (2024, note 31) states
//  the rule plainly: "The second probe is added only when the first probe is
//  ineffective in reducing the search range by more than half."
//
//  The ONLY mechanistic difference SPC has left is that its progress check is
//  WINDOWED over C cycles whereas AS checks every iteration, so AS is SPC's
//  guard family at C = 1. That makes this head-to-head the measurement the
//  paper's whole contribution rests on.
//
//  WHY A PORT WAS NEEDED. src/core/adaptive-search-baseline.h is a faithful
//  transcription of the paper, but it re-reads arr[bot] and arr[top] every
//  iteration for the interpolation formula, and it counts comparisons the way
//  the older spc_v2:: suite did. keyed::spc and keyed::santoro_sidney both get
//  the no-redundant-read treatment. Comparing against the old header would
//  therefore charge AS for reads its competitor does not pay, and would mix
//  two comparison-accounting models in one table. Every current figure in the
//  paper comes from this harness; AS has to be measured inside it.
//
//  FAITHFULNESS. The algorithm is unchanged: interpolate, probe, clip to the
//  side holding the target, take the midpoint OF THE CLIPPED SEGMENT, and
//  probe it only if the clip failed to halve. Both early exits from
//  adaptive-search-baseline.h are kept, and both can only LOWER AS's probe
//  count, so the comparison stays conservative in AS's favour:
//    - a hit at arr[next] returns immediately rather than on a later iteration;
//    - the midpoint is not re-probed when it coincides with the element just
//      probed, which happens only on intervals of one or two elements.
//
//  Worst case, as the paper states it: every iteration at least halves the
//  interval and costs at most two probes, so at most 2*ceil(log2 n) probes --
//  BETTER than SPC's 3.00*log2(n) at C = 3. That concession belongs in the
//  paper; see litreview/THESIS-CORRECTIONS.md E5.
// ===========================================================================
template <typename Arr, typename K>
inline int adaptive_search(const Arr& arr, const K& target,
                           Stats* s) {
    *s = Stats{};
    if (arr.empty()) return -1;

    // The paper's footnote 3: out-of-range keys exit in constant time. AS
    // genuinely needs both endpoint values for its interpolation formula, so
    // unlike binary search it is charged for them -- same as SPC and S&S.
    const int bounds = detail::entry_bounds(arr, target, s);
    if (bounds == 1) return -1;
    if (bounds == 2) { s->found = true; s->result_idx = 0; return 0; }

    using Ops = KeyOps<K>;
    const int64_t tv = Ops::num(target);
    int lo = 0, hi = static_cast<int>(arr.size()) - 1;

    // Tightest PROBED bounds, tracked for free, exactly as in keyed::spc and
    // keyed::santoro_sidney. Whenever a probe reports "too small" that index
    // becomes a lower bound with its value already in hand.
    int i_lo = 0, i_hi = static_cast<int>(arr.size()) - 1;
    int64_t v_lo = 0, v_hi = 0;
    { ++s->reads; v_lo = Ops::num(arr[i_lo]); }
    { ++s->reads; v_hi = Ops::num(arr[i_hi]); }

    const auto note = [&](int idx, int64_t val, bool below) {
        if (below) { i_lo = idx; v_lo = val; } else { i_hi = idx; v_hi = val; }
    };

    while (lo <= hi) {
        const int size_S = hi - lo + 1;

        // ---- the interpolation step ----
        int next;
        if (v_hi == v_lo) {
            next = lo + (hi - lo) / 2;          // flat bracket: adaptation 2
        } else {
            double frac = static_cast<double>(tv - v_lo) /
                          static_cast<double>(v_hi - v_lo);
            frac = std::clamp(frac, 0.0, 1.0);
            next = i_lo + static_cast<int>(
                              std::floor(frac * static_cast<double>(i_hi - i_lo)));
            next = std::clamp(next, lo, hi);
        }

        const int64_t vnext = Ops::num(arr[next]);
        const int cn = detail::probe(arr, next, target, s);
        if (cn == 0) {
            const int f = detail::first_occurrence(arr, target, next, s);
            s->found = true; s->result_idx = f; return f;
        }

        // ---- clip to the side containing the target, so that the midpoint
        //      below is taken over the CLIPPED segment, as the paper requires
        //      ("rather than on the whole input") ----
        if (cn > 0) { hi = next; note(next, vnext, false); }   // arr[next] > target
        else        { lo = next; note(next, vnext, true); }

        const int size_prime = hi - lo + 1;
        const int med = lo + (hi - lo) / 2;

        if (2 * size_prime > size_S && med != next) {
            // The guard fires: interpolation failed to halve the interval.
            ++s->guard_fires;
            const int64_t vm = Ops::num(arr[med]);
            const int cm = detail::probe(arr, med, target, s);
            if (cm == 0) {
                const int f = detail::first_occurrence(arr, target, med, s);
                s->found = true; s->result_idx = f; return f;
            }
            if (cm < 0) { lo = med + 1; note(med, vm, true); }
            else        { hi = med - 1; note(med, vm, false); }
        } else {
            // Keep the interpolation result. arr[next] != target is known.
            if (cn < 0) lo = next + 1; else hi = next - 1;
        }
    }
    return -1;
}

// ===========================================================================
//  Unguarded interpolation search (Peterson, 1957). The thing every guard in
//  this file exists to prevent.
//
//  WHY THIS PORT EXISTS. The paper's headline sentence puts SPC's probe count
//  next to interpolation's in one breath -- "SPC is the only method tested
//  that is never catastrophic while also never losing to binary search". Until
//  now SPC's figure came from this harness and interpolation's came from
//  src/core/fair-baselines.h, where binary search was charged 27.65 probes
//  rather than 26.65. Two accounting models in one sentence is precisely what
//  a referee checks, so interpolation is measured here instead.
//
//  CHARGED CONSERVATIVELY IN INTERPOLATION'S FAVOUR. The fair-baselines
//  version re-reads arr[lo] and arr[hi] every iteration for the slope. This
//  one gets the same free probed-bounds tracking that keyed::spc,
//  keyed::adaptive_search and keyed::santoro_sidney get: a probe that reports
//  "too small" becomes the lower bracket with its value already in hand, at no
//  charge. That makes this interpolation STRICTLY CHEAPER than the one the
//  earlier results reported. If it still degrades catastrophically -- and it
//  does -- the degradation cannot be an artifact of how it was charged.
//
//  NO GUARD, deliberately. lo = pos + 1 / hi = pos - 1 guarantees termination
//  but only one element per iteration in the worst case, which is the Theta(n)
//  behaviour under study. See PROBE_CAP.
// ===========================================================================
template <typename Arr, typename K>
inline int interpolation(const Arr& arr, const K& target,
                         Stats* s) {
    *s = Stats{};
    if (arr.empty()) return -1;

    const int bounds = detail::entry_bounds(arr, target, s);
    if (bounds == 1) return -1;
    if (bounds == 2) { s->found = true; s->result_idx = 0; return 0; }

    using Ops = KeyOps<K>;
    const int64_t tv = Ops::num(target);
    int lo = 0, hi = static_cast<int>(arr.size()) - 1;

    int i_lo = 0, i_hi = hi;
    int64_t v_lo = 0, v_hi = 0;
    { ++s->reads; v_lo = Ops::num(arr[i_lo]); }
    { ++s->reads; v_hi = Ops::num(arr[i_hi]); }

    while (lo <= hi) {
        if (s->probes >= PROBE_CAP) { s->capped = true; return -1; }

        int pos;
        if (v_hi == v_lo) {
            pos = lo + (hi - lo) / 2;      // plateau: no slope to interpolate
        } else {
            double frac = static_cast<double>(tv - v_lo) /
                          static_cast<double>(v_hi - v_lo);
            frac = std::clamp(frac, 0.0, 1.0);
            pos = i_lo + static_cast<int>(
                             std::floor(frac * static_cast<double>(i_hi - i_lo)));
            pos = std::clamp(pos, lo, hi);
        }

        const int64_t vp = Ops::num(arr[pos]);
        const int c = detail::probe(arr, pos, target, s);
        if (c == 0) {
            const int f = detail::first_occurrence(arr, target, pos, s);
            s->found = true; s->result_idx = f; return f;
        }
        if (c < 0) { lo = pos + 1; i_lo = pos; v_lo = vp; }
        else       { hi = pos - 1; i_hi = pos; v_hi = vp; }
    }
    return -1;
}

// ===========================================================================
//  SIP and TIP -- Van Sandt, Chronis & Patel, SIGMOD 2019,
//  "Efficiently Searching In-Memory Sorted Arrays: Revenge of the
//   Interpolation Search?"
//
//  WHY THESE MATTER MORE THAN ANY OTHER BASELINE HERE. That paper's entire
//  thesis is that interpolation search BEATS binary search on modern
//  hardware. It is the most recent, highest-profile member of exactly our
//  family, and until now this project had never measured it. Any claim that
//  SPC is "fastest in the predictive family" is unsupported without it.
//
//  Transcribed from Algorithms 2 and 3 and sections 3-4. Implemented as
//  published, including all three optimisations, because leaving any of them
//  out would understate SIP by up to 5.5x and rig the comparison in our
//  favour:
//      Guard               both      proximity to an endpoint -> sequential scan
//      Slope reuse         SIP       one slope for the whole dataset
//      3-point interp.     TIP       Jarratt & Nudds / Ridders
//      Fixed-point mult.   SIP       mulhi64 against a 2^64-scaled slope
//
//  NOTE ON THE BOUND. Neither has one. The guard's corrective action is a
//  SEQUENTIAL SCAN, which bounds nothing -- the paper's own evaluation
//  reports SIP "more than 6000X slower than Binary Search" on fal-1.05 and
//  freq1. That is the axis on which SPC differs, not speed.
//
// ===========================================================================

/**
 * @brief Slope reused across every query, precomputed once per dataset.
 *
 * Section 4.1.2: "SIP reuses the slope of the line fitted during the first
 * iteration for every subsequent iteration. This slope does not change when
 * searching for different values over the same dataset, as it only depends on
 * the search interval and for the first iteration, this search interval is
 * the whole dataset, thus allowing us to precompute this slope for each
 * dataset." Building it is therefore not charged to any query -- doing so
 * would misrepresent the algorithm.
 */
struct SipSlope {
    uint64_t scaled = 0;      // ceil(2^64 * (n-1) / (V[n-1]-V[0])), section 3.4
    double   plain  = 0.0;    // the same slope in floating point
    bool     ok     = false;

    template <typename Arr>
    static SipSlope build(const Arr& arr) {
        SipSlope s;
        const size_t n = arr.size();
        if (n < 2) return s;
        using K = typename std::decay<decltype(arr[0])>::type;
        const int64_t v0 = KeyOps<K>::num(arr[0]);
        const int64_t vn = KeyOps<K>::num(arr[n - 1]);
        if (vn <= v0) return s;
        const uint64_t p = static_cast<uint64_t>(n - 1);
        const uint64_t q = static_cast<uint64_t>(vn - v0);
        s.plain = static_cast<double>(p) / static_cast<double>(q);
        // Eq 3: p' = ceil(2^64 * p / q). Valid while slope < 1, which the
        // paper assumes and which holds whenever the key span exceeds n.
        if (p < q) {
            const __uint128_t num = (static_cast<__uint128_t>(p) << 64);
            s.scaled = static_cast<uint64_t>(num / q);
            s.ok = true;
        }
        return s;
    }
};

namespace detail {

/** Eq 4: y (x) s', the high word of a 128-bit product. Section 3.4. */
inline uint64_t fx_mul(uint64_t y, uint64_t scaled) {
    return static_cast<uint64_t>(
        (static_cast<__uint128_t>(y) * static_cast<__uint128_t>(scaled)) >> 64);
}

/**
 * @brief The guard's corrective action in SIP and TIP: a sequential scan.
 *
 * Walks outward from `from` toward the target. Section 3.1 optimises this
 * with loop unrolling and sentinels; those are constant-factor code-layout
 * tricks that do not change the comparison count, which is what Stats tracks.
 */
template <typename Arr, typename K>
inline int sequential_from(const Arr& arr, const K& target, int from, Stats* s) {
    const int n = static_cast<int>(arr.size());
    if (from < 0) from = 0;
    if (from >= n) from = n - 1;
    int c = probe(arr, from, target, s);
    if (c == 0) return first_occurrence(arr, target, from, s);
    // The scan is capped on the same PROBE_CAP budget as the caller's loop.
    // This is where SIP's cost actually lands on non-uniform data -- 225,457
    // probes per query on wiki_ts before capping -- because a guard that
    // fires early hands a long walk to a linear scan.
    if (c < 0) {
        for (int i = from + 1; i < n; ++i) {
            if (s->probes >= PROBE_CAP) { s->capped = true; return -1; }
            c = probe(arr, i, target, s);
            if (c == 0) return first_occurrence(arr, target, i, s);
            if (c > 0) return -1;
        }
    } else {
        for (int i = from - 1; i >= 0; --i) {
            if (s->probes >= PROBE_CAP) { s->capped = true; return -1; }
            c = probe(arr, i, target, s);
            if (c == 0) return first_occurrence(arr, target, i, s);
            if (c < 0) return -1;
        }
    }
    return -1;
}

}  // namespace detail

/**
 * @brief SIP: Slope reuse Interpolation Search. Algorithm 2, verbatim.
 *
 * The one deviation, and it is defensive only: `expected` is clamped into
 * [left, right] before it indexes the array. Algorithm 2 as printed computes
 * `expected` at line 3 and dereferences it at line 5 with no range check, so
 * a fixed-point rounding overshoot on the first iteration would read out of
 * bounds. The clamp cannot change behaviour on any in-range prediction.
 */
template <typename Arr, typename K>
inline int sip(const Arr& arr, const K& target, const SipSlope& sl,
               int guard_size, Stats* s) {
    *s = Stats{};
    const int n = static_cast<int>(arr.size());
    if (n == 0) return -1;
    if (!sl.ok) return binary(arr, target, s);

    using Ops = KeyOps<K>;
    const int64_t tv = Ops::num(target);

    int left = 0, right = n - 1;
    ++s->reads;
    const int64_t vleft0 = Ops::num(arr[left]);
    if (tv < vleft0) { /* below the array; the loop below settles it */ }

    int expected = left + static_cast<int>(
        detail::fx_mul(static_cast<uint64_t>(tv - vleft0), sl.scaled));
    expected = std::clamp(expected, left, right);

    while (true) {
        // Same PROBE_CAP convention as unguarded interpolation, and for the
        // same reason. SIP's slope reuse assumes the global slope is the local
        // slope; where that fails badly it creeps, closing only ~11% of the
        // remaining distance per step, and a single query on fb runs for
        // minutes. Oliveira & Takahashi cap at 1,000 probes for exactly this
        // case. A capped query sets Stats::capped, returns -1, contributes
        // PROBE_CAP probes, and is not a wrong answer -- so every SIP mean on
        // such data is a LOWER BOUND and must be quoted with its cap-hit rate.
        if (s->probes >= PROBE_CAP) { s->capped = true; return -1; }
        const int c = detail::probe(arr, expected, target, s);
        if (c < 0)      { left  = expected + 1; }
        else if (c > 0) { right = expected - 1; }
        else {
            const int f = detail::first_occurrence(arr, target, expected, s);
            s->found = true; s->result_idx = f; return f;
        }
        if (left >= right) {
            if (left > right) return -1;
            return detail::sequential_from(arr, target, left, s);
        }
        ++s->reads;
        const int64_t ve = Ops::num(arr[expected]);
        const int64_t d  = tv - ve;
        const uint64_t step = detail::fx_mul(
            static_cast<uint64_t>(d < 0 ? -d : d), sl.scaled);
        expected = expected + (d < 0 ? -static_cast<int>(step)
                                     :  static_cast<int>(step));
        // DO NOT clamp here. The guard below is what handles an overshoot, and
        // clamping first defeats it: pinning expected to `right` makes
        // `expected + guard_size >= right` fire on every iteration and turns
        // the algorithm into a full sequential scan -- measured at 11,382
        // probes per query on books before this was fixed. Dereferencing
        // expected is safe without a clamp precisely because the guard
        // returns whenever it is within guard_size of either endpoint, so by
        // the time control reaches the probe it is strictly interior.
        if (expected + guard_size >= right) {
            ++s->guard_fires;
            return detail::sequential_from(arr, target, right, s);
        }
        if (expected - guard_size <= left) {
            ++s->guard_fires;
            return detail::sequential_from(arr, target, left, s);
        }
    }
}

/**
 * @brief TIP: Three Point Interpolation Search. Algorithm 3, verbatim.
 *
 * Eq 2 (Jarratt & Nudds) in the core loop, Eq 8 (Ridders) for the first
 * interpolation only -- Ridders requires the middle point to be equidistant
 * from left and right, which holds at initialisation and not afterwards.
 *
 * Section 4.2.2's duplicate protection is implemented and matters here: the
 * endpoints are not moved when V[mid] == V[expected], because otherwise two
 * of the three points would share a value and the curve cannot be fitted.
 * wiki_ts is 54.78% duplicates, so omitting this would cripple TIP on it.
 */
template <typename Arr, typename K>
inline int tip(const Arr& arr, const K& target, int guard_size, Stats* s) {
    *s = Stats{};
    const int n = static_cast<int>(arr.size());
    if (n == 0) return -1;
    if (n < 4) return binary(arr, target, s);

    using Ops = KeyOps<K>;
    const int64_t tv = Ops::num(target);

    int left = 0, right = n - 1, mid = n / 2;
    ++s->reads; const double y0 = static_cast<double>(Ops::num(arr[left])  - tv);
    ++s->reads; double       y1 = static_cast<double>(Ops::num(arr[mid])   - tv);
    ++s->reads; const double y2 = static_cast<double>(Ops::num(arr[right]) - tv);
    int64_t v_mid = Ops::num(arr[mid]);   // cached; line 17 reuses it

    const auto clampi = [&](double e) {
        if (!std::isfinite(e)) return left + (right - left) / 2;
        return static_cast<int>(std::clamp(e, static_cast<double>(left),
                                              static_cast<double>(right)));
    };

    // Eq 8, Ridders: valid only because mid is equidistant at initialisation.
    int expected;
    {
        const double x0 = left, x1 = mid, x2 = right;
        (void)x2;
        const double r = (y1 - y2);
        const double ratio = (r != 0.0) ? (y0 - y1) / r : 0.0;
        const double den = y0 - y2 * ratio;
        expected = clampi(den != 0.0
            ? x1 + (y1 * (x1 - x0) * (1.0 + ratio)) / den
            : static_cast<double>(left + (right - left) / 2));
    }

    while (true) {
        if (std::abs(expected - mid) < guard_size) {
            ++s->guard_fires;
            return detail::sequential_from(arr, target, expected, s);
        }
        const int c = detail::probe(arr, expected, target, s);
        ++s->reads;
        const int64_t v_exp = Ops::num(arr[expected]);
        if (c == 0) {
            const int f = detail::first_occurrence(arr, target, expected, s);
            s->found = true; s->result_idx = f; return f;
        }
        // Section 4.2.2: only move an endpoint when the two values differ.
        if (v_mid != v_exp) {
            if (mid < expected) left = mid; else right = mid;
        }
        if (expected + guard_size >= right) {
            ++s->guard_fires;
            return detail::sequential_from(arr, target, right, s);
        }
        if (expected - guard_size <= left) {
            ++s->guard_fires;
            return detail::sequential_from(arr, target, left, s);
        }
        if (left >= right) return detail::sequential_from(arr, target, left, s);

        mid = expected; v_mid = v_exp;
        y1 = static_cast<double>(v_mid - tv);

        // Eq 2, Jarratt & Nudds. Recomputes the two outer residuals from the
        // live endpoints; those values are already in hand from the probes
        // that set them, so no additional array read is charged.
        const double x0 = left, x1 = mid, x2 = right;
        ++s->reads; const double ny0 = static_cast<double>(Ops::num(arr[left])  - tv);
        ++s->reads; const double ny2 = static_cast<double>(Ops::num(arr[right]) - tv);
        const double den = ny2 * (x1 - x2) * (ny0 - y1)
                         + ny0 * (x1 - x0) * (y1 - ny2);
        expected = clampi(den != 0.0
            ? x1 + (y1 * (x1 - x2) * (x1 - x0) * (ny2 - ny0)) / den
            : static_cast<double>(left + (right - left) / 2));
    }
}

// ===========================================================================
//  COMPLETENESS MEMBERS OF GROUP A.
//
//  The four remaining Theta(1)-space predictive methods named in
//  litreview/FAMILY-COMPARISON-PLAN.md section 2. None of them is expected to
//  win; they are here so the family table is an inventory rather than a
//  selection, which is the first thing a referee checks. Each is transcribed
//  from its own source, cited inline, and charged through detail::probe like
//  everything else.
//
//  One of them is not merely decorative -- see keyed::ibs. Its bound is
//  2*ceil(log2 n), identical to Adaptive Search's, so it belongs in the
//  matched-bound comparison the headline claim rests on.
// ===========================================================================

// ---------------------------------------------------------------------------
//  Interpolation-Sequential search. Folklore; the form used here is the one
//  described by Lin (2024) section 1 and attributed there to reference [8]:
//  "uses interpolation to determine the first pivot element and then applies
//  Sequential Search to find the exact location of the search key".
//
//  NO BOUND. One interpolation step followed by an unbounded linear walk is
//  Theta(n) in the worst case, exactly like unguarded interpolation, so it is
//  charged on the same PROBE_CAP convention and its mean is a LOWER BOUND
//  whenever the cap is hit. It is in the table to show what the guard is for.
// ---------------------------------------------------------------------------
template <typename Arr, typename K>
inline int interpolation_sequential(const Arr& arr, const K& target, Stats* s) {
    *s = Stats{};
    if (arr.empty()) return -1;

    const int bounds = detail::entry_bounds(arr, target, s);
    if (bounds == 1) return -1;
    if (bounds == 2) { s->found = true; s->result_idx = 0; return 0; }

    using Ops = KeyOps<K>;
    const int64_t tv = Ops::num(target);
    const int hi = static_cast<int>(arr.size()) - 1;

    ++s->reads; const int64_t v_lo = Ops::num(arr[0]);
    ++s->reads; const int64_t v_hi = Ops::num(arr[hi]);

    int pos;
    if (v_hi == v_lo) {
        pos = hi / 2;
    } else {
        double frac = static_cast<double>(tv - v_lo) /
                      static_cast<double>(v_hi - v_lo);
        frac = std::clamp(frac, 0.0, 1.0);
        pos = static_cast<int>(std::floor(frac * static_cast<double>(hi)));
        pos = std::clamp(pos, 0, hi);
    }
    const int r = detail::sequential_from(arr, target, pos, s);
    if (r >= 0) { s->found = true; s->result_idx = r; }
    return r;
}

// ---------------------------------------------------------------------------
//  IOBS -- Interpolation Once Binary Search.
//  Lin, J.-L., Mathematics 12(9):1394 (2024), doi:10.3390/math12091394.
//  Algorithm 4, transcribed verbatim.
//
//      1  low = 1, high = n
//      2  calculate p by interpolation (Eq 2)
//      3  do
//      4      if x = a_p, return p
//      5      else if x > a_p, low = p + 1
//      6      else high = p - 1
//      7      calculate p by bisection (Eq 1)
//      8  while low <= high
//      9  return -1
//
//  ONE interpolation, at the very first probe; every subsequent probe is a
//  plain bisection. Lin's argument (sections 2 and 4) is that interpolation's
//  arithmetic cost is high and its benefit concentrated in the first step, so
//  the right number of interpolations is one.
//
//  WORST CASE ceil(log2 n) + 1 -- the TIGHTEST of any predictive method in
//  this file, binary search plus the single interpolated probe. That makes
//  IOBS the interesting adversary on the bound axis rather than the speed
//  axis, and the paper should present it that way.
//
//  This is independently a measurement of our own binary-prefix result read
//  backwards: IOBS puts its one interpolation FIRST and bisects after, where
//  SPC-hybrid bisects k times FIRST and interpolates after. Our prediction-
//  error profile (results/prediction-error-profile.txt) says the first
//  interpolation on books is off by 1.68 million positions at the median,
//  which predicts that IOBS's single interpolation buys it very little.
// ---------------------------------------------------------------------------
template <typename Arr, typename K>
inline int iobs(const Arr& arr, const K& target, Stats* s) {
    *s = Stats{};
    if (arr.empty()) return -1;

    const int bounds = detail::entry_bounds(arr, target, s);
    if (bounds == 1) return -1;
    if (bounds == 2) { s->found = true; s->result_idx = 0; return 0; }

    using Ops = KeyOps<K>;
    const int64_t tv = Ops::num(target);
    int lo = 0, hi = static_cast<int>(arr.size()) - 1;

    ++s->reads; const int64_t v_lo = Ops::num(arr[lo]);
    ++s->reads; const int64_t v_hi = Ops::num(arr[hi]);

    // Line 2: Eq 2, the single interpolated pivot.
    int p;
    if (v_hi == v_lo) {
        p = lo + (hi - lo) / 2;
    } else {
        double frac = static_cast<double>(tv - v_lo) /
                      static_cast<double>(v_hi - v_lo);
        frac = std::clamp(frac, 0.0, 1.0);
        p = lo + static_cast<int>(std::floor(frac *
                                             static_cast<double>(hi - lo)));
        p = std::clamp(p, lo, hi);
    }

    // Lines 3-8: do/while, so the interpolated pivot is probed before the
    // first bisection is computed.
    do {
        const int c = detail::probe(arr, p, target, s);
        if (c == 0) {
            const int f = detail::first_occurrence(arr, target, p, s);
            s->found = true; s->result_idx = f; return f;
        }
        if (c < 0) lo = p + 1; else hi = p - 1;
        p = lo + (hi - lo) / 2;              // Eq 1, every subsequent probe
    } while (lo <= hi);
    return -1;
}

// ---------------------------------------------------------------------------
//  IBS -- Interpolated Binary Search.
//  Mohammed, Amrahov & Celebi, Engineering Science and Technology, an
//  International Journal 24(5):1072-1079 (2021), doi:10.1016/j.jestch.2021.02.009.
//  Algorithm 1, transcribed verbatim (lines 6-31).
//
//  PRIMARY SOURCE, DELIBERATELY. Lin (2024) Algorithm 2 gives a "concise
//  version" of IBS that simply ALTERNATES an interpolation probe and a
//  bisection probe over the full live interval. That is not what Mohammed et
//  al. published, and the difference is not cosmetic: the real algorithm takes
//  its midpoint over the segment that SURVIVED the interpolation probe
//  (Mid = (Inter + right)/2 or (Inter + left)/2), which is what makes the
//  halving argument work. Implementing Lin's paraphrase would have measured an
//  algorithm nobody published. The paraphrase is cited in the paper; the
//  transcription follows the original.
//
//  THE STRUCTURE, and why it matters to our claim. Each iteration is an
//  interpolation probe followed by an UNCONDITIONAL bisection of whichever
//  side survived. So IBS sits in the taxonomy exactly where Santoro & Sidney
//  does -- unconditional guard, halving correction, bounded -- but it halves
//  the POST-interpolation segment rather than the pre-interpolation one.
//
//  WORST CASE 2*ceil(log2 n). Each iteration costs exactly two probes and the
//  surviving interval is at most half the segment left by the interpolation
//  probe, which is itself contained in the interval the iteration started
//  with. That is 56 at n = 2e8 -- IDENTICAL to Adaptive Search's bound, so IBS
//  is a second matched-bound competitor for the headline comparison and not a
//  decorative row. Lin (2024) section 3 reports IBS beating Adaptive Search.
//
//  Lines 28-29 of the original (the post-loop check of array[left]) are kept:
//  the while condition is `left < right`, so a one-element interval exits the
//  loop unprobed and must be tested afterwards.
// ---------------------------------------------------------------------------
template <typename Arr, typename K>
inline int ibs(const Arr& arr, const K& target, Stats* s) {
    *s = Stats{};
    if (arr.empty()) return -1;

    const int bounds = detail::entry_bounds(arr, target, s);
    if (bounds == 1) return -1;
    if (bounds == 2) { s->found = true; s->result_idx = 0; return 0; }

    using Ops = KeyOps<K>;
    const int64_t tv = Ops::num(target);
    int left = 0, right = static_cast<int>(arr.size()) - 1;

    // Probed-bracket tracking, the same concession every other algorithm in
    // this file gets: a probe that reports "too small" becomes the lower
    // bracket with its value already in hand, so the slope costs no extra
    // read. Algorithm 1 re-reads array[left] and array[right] every iteration.
    int i_lo = left, i_hi = right;
    int64_t v_lo = 0, v_hi = 0;
    { ++s->reads; v_lo = Ops::num(arr[i_lo]); }
    { ++s->reads; v_hi = Ops::num(arr[i_hi]); }

    while (left < right) {                                    // line 6
        // Line 7: Inter = left + (X - a[left])/(a[right] - a[left]) * (right - left)
        int inter;
        if (v_hi == v_lo) {
            inter = left + (right - left) / 2;
        } else {
            double frac = static_cast<double>(tv - v_lo) /
                          static_cast<double>(v_hi - v_lo);
            frac = std::clamp(frac, 0.0, 1.0);
            inter = i_lo + static_cast<int>(
                               std::floor(frac * static_cast<double>(i_hi - i_lo)));
            inter = std::clamp(inter, left, right);
        }

        const int64_t v_inter = Ops::num(arr[inter]);
        const int ci = detail::probe(arr, inter, target, s);

        if (ci < 0) {                                         // line 8: X > a[Inter]
            i_lo = inter; v_lo = v_inter;
            const int mid = inter + (right - inter) / 2;      // line 9
            if (mid == inter) { left = inter + 1; continue; }
            ++s->guard_fires;
            const int64_t v_mid = Ops::num(arr[mid]);
            const int cm = detail::probe(arr, mid, target, s);
            if (cm == 0) {
                const int f = detail::first_occurrence(arr, target, mid, s);
                s->found = true; s->result_idx = f; return f;
            }
            if (cm > 0) {                                     // line 10: X <= a[Mid]
                left = inter + 1; right = mid;                // lines 11-12
                i_hi = mid; v_hi = v_mid;
            } else {
                left = mid + 1;                               // line 14
                i_lo = mid; v_lo = v_mid;
            }
        } else if (ci > 0) {                                  // line 16: X < a[Inter]
            i_hi = inter; v_hi = v_inter;
            const int mid = left + (inter - left) / 2;        // line 17
            if (mid == inter) { right = inter - 1; continue; }
            ++s->guard_fires;
            const int64_t v_mid = Ops::num(arr[mid]);
            const int cm = detail::probe(arr, mid, target, s);
            if (cm == 0) {
                const int f = detail::first_occurrence(arr, target, mid, s);
                s->found = true; s->result_idx = f; return f;
            }
            if (cm < 0) {                                     // line 18: X >= a[Mid]
                left = mid; right = inter - 1;                // lines 19-20
                i_lo = mid; v_lo = v_mid;
            } else {
                right = mid - 1;                              // line 22
                i_hi = mid; v_hi = v_mid;
            }
        } else {                                              // line 25
            const int f = detail::first_occurrence(arr, target, inter, s);
            s->found = true; s->result_idx = f; return f;
        }
    }

    if (left == right) {                                      // lines 28-29
        const int c = detail::probe(arr, left, target, s);
        if (c == 0) {
            const int f = detail::first_occurrence(arr, target, left, s);
            s->found = true; s->result_idx = f; return f;
        }
    }
    return -1;                                                // line 31
}

// ---------------------------------------------------------------------------
//  SIMPLE.RETRIEVE -- Willard's log log N algorithm for nonuniform files.
//  Willard, D. E., "Searching unindexed and nonuniformly generated files in
//  log log N time", SIAM J. Comput. 14(4):1013-1029 (1985),
//  doi:10.1137/0214071.
//
//  CITATION CORRECTED. FAMILY-COMPARISON-PLAN.md section 2 lists this as
//  "Willard, IPL 1985". It is not; it is SIAM J. Comput. 14(4), November 1985.
//  Verified from the title page of litreview/papers/willard-1985.pdf. The
//  IPL 1985 slot in that row belongs to Santoro & Sidney. Fix the bibliography.
//
//  THE +/- SIGN, which the plan flagged as unverified and which is now read
//  off page 1015 of the original. With N_i = R_i - L_i the live interval size
//  and l_i = Y_{R_i} - Y_{L_i} its key span:
//
//      (2.5)  Delta_i = theta * N_i * l_i^alpha + phi * sqrt(N_i)
//      (2.6)  C_i^+   = ceil(  C_i^INT + Delta_i )
//      (2.7)  C_i^-   = floor( C_i^INT - Delta_i )
//
//  and the cut index on iteration i is
//
//      I)    min(C_i^+,     R_i - 1)   when i = 1 (mod 3)
//      II)   max(C_{i-1}^-, L_i + 1)   when i = 2 (mod 3)
//      III)  C_i^BIN                   when i = 0 (mod 3)
//
//  SIMPLE.RETRIEVE is RETRIEVE(alpha = 1/2, theta = phi = 1), giving (2.8)
//  Delta_i = N_i*sqrt(l_i) + sqrt(N_i). That is the configuration Willard
//  analyses, so it is the one implemented.
//
//  So the probe is placed DELIBERATELY PAST the interpolation estimate -- above
//  it on the first step of each 3-cycle, below it on the second. Section 3
//  gives the reason: it is the "modified" method of regula falsi, where
//  numerical analysts found that forcing symmetric two-sided convergence on
//  the root beats letting the secant creep in from one side. The overshoot
//  Delta is the relaxation term.
//
//  KEY NORMALISATION IS REQUIRED AND IS NOT A LIBERTY. Equation (2.5) adds an
//  index offset to a term carrying sqrt(key span), so it is only dimensionally
//  meaningful when keys live on a bounded interval -- which is precisely
//  Willard's standing assumption (1.1)-(1.3): a density bounded below on
//  [b3, b4], with Y_0 = b3 and Y_{N+1} = b4 padding the file (Appendix A).
//  SOSD keys are uint64 spanning up to ~1.8e19, where raw l_i makes
//  N_i*sqrt(l_i) exceed the file size on every iteration and both clamps bind
//  forever, degenerating the algorithm into "probe R-1, probe L+1, bisect".
//  We therefore map keys to [0,1] against the full array's span once, outside
//  the query, exactly as the padding assumption intends. This is the most
//  favourable reading of the paper, not the least.
//
//  WORST CASE 3*ceil(log2 n). Rule III bisects unconditionally on every third
//  iteration, so the interval at least halves every 3 probes -- 84 at
//  n = 2e8, the same bound as Santoro & Sidney.
//
//  A TAXONOMY NOTE THE PAPER MUST NOT GET WRONG. Rule III is a halving on a
//  FIXED WINDOW OF THREE ITERATIONS. That is a windowed guard, published in
//  1985, and it is closer to SPC than Santoro & Sidney's every-iteration
//  halving is. What separates SPC is that its check is PROGRESS-TRIGGERED
//  (the halving happens only if the interval failed to shrink by rho over the
//  window) where Willard's fires unconditionally, and that the window is a
//  tunable C with a bound linear in it. Do not write "first to use a window".
// ---------------------------------------------------------------------------

/**
 * @brief Willard's [0,1] key normalisation, built once per dataset.
 *
 * Built outside the query, like keyed::SipSlope, because it depends only on
 * the array. Charging it per query would misrepresent the algorithm.
 */
struct WillardScale {
    double v0 = 0.0;      ///< num(arr[0])
    double span = 1.0;    ///< num(arr[n-1]) - num(arr[0]), as a double
    bool ok = false;

    template <typename Arr>
    static WillardScale build(const Arr& arr) {
        WillardScale w;
        const size_t n = arr.size();
        if (n < 2) return w;
        using K = typename std::decay<decltype(arr[0])>::type;
        const double lo = static_cast<double>(KeyOps<K>::num(arr[0]));
        const double hi = static_cast<double>(KeyOps<K>::num(arr[n - 1]));
        if (!(hi > lo)) return w;
        w.v0 = lo; w.span = hi - lo; w.ok = true;
        return w;
    }
};

template <typename Arr, typename K>
inline int willard(const Arr& arr, const K& target, const WillardScale& w,
                   Stats* s) {
    *s = Stats{};
    if (arr.empty()) return -1;
    if (!w.ok) return binary(arr, target, s);

    const int bounds = detail::entry_bounds(arr, target, s);
    if (bounds == 1) return -1;
    if (bounds == 2) { s->found = true; s->result_idx = 0; return 0; }

    using Ops = KeyOps<K>;
    const double tv = (static_cast<double>(Ops::num(target)) - w.v0) / w.span;

    int L = 0, R = static_cast<int>(arr.size()) - 1;
    double vL = 0.0, vR = 0.0;
    { ++s->reads; vL = (static_cast<double>(Ops::num(arr[L])) - w.v0) / w.span; }
    { ++s->reads; vR = (static_cast<double>(Ops::num(arr[R])) - w.v0) / w.span; }

    // Rule II uses C^-_{i-1}, the value computed on the PREVIOUS iteration.
    // Willard section 5 notes a subscript of i would be more efficient but
    // that i-1 is what the proof of (1.4) is stated over, so i-1 is what is
    // implemented. Seeded to L+1 so the first 3-cycle is well defined.
    int c_minus_prev = L + 1;

    for (int i = 1; L <= R; ++i) {
        const int N_i = R - L;                       // (2.2)
        const double l_i = vR - vL;                  // (2.3), normalised

        // (2.4) C^INT: interpolation cut over the live interval.
        int c_int;
        if (!(l_i > 0.0)) {
            c_int = L + (R - L) / 2;
        } else {
            double frac = (tv - vL) / l_i;
            frac = std::clamp(frac, 0.0, 1.0);
            c_int = L + static_cast<int>(
                            std::llround(frac * static_cast<double>(N_i)));
            c_int = std::clamp(c_int, L, R);
        }

        // (2.8) Delta_i = N_i*sqrt(l_i) + sqrt(N_i), saturated at the interval
        // size so the ceil/floor below cannot overflow int.
        const double dn = static_cast<double>(N_i);
        double delta = dn * std::sqrt(std::max(0.0, l_i)) + std::sqrt(dn);
        delta = std::min(delta, dn + 1.0);

        int cut;
        const int phase = i % 3;
        if (phase == 1) {
            // Rule I: min(C^+, R-1), with C^+ = ceil(C^INT + Delta).   (2.6)
            const double cp = std::ceil(static_cast<double>(c_int) + delta);
            cut = std::min(static_cast<int>(std::min(cp, static_cast<double>(R))),
                           R - 1);
            // Record C^- for rule II on the NEXT iteration.            (2.7)
            const double cm = std::floor(static_cast<double>(c_int) - delta);
            c_minus_prev = static_cast<int>(std::max(cm, -1.0e9));
        } else if (phase == 2) {
            // Rule II: max(C^-_{i-1}, L+1).
            cut = std::max(c_minus_prev, L + 1);
        } else {
            // Rule III: unconditional bisection.
            cut = L + (R - L) / 2;
        }
        cut = std::clamp(cut, L, R);
        if (phase == 0) ++s->guard_fires;

        const double vc = (static_cast<double>(Ops::num(arr[cut])) - w.v0) / w.span;
        const int c = detail::probe(arr, cut, target, s);
        if (c == 0) {
            const int f = detail::first_occurrence(arr, target, cut, s);
            s->found = true; s->result_idx = f; return f;
        }
        if (c < 0) { L = cut + 1; vL = vc; } else { R = cut - 1; vR = vc; }
    }
    return -1;
}

// ===========================================================================
//  SPC v3: the v2 algorithm (clamp off, lazy slope, conditional guard) with
//  every comparison that is not a decisive probe moved onto num().
// ===========================================================================
struct SpcParams {
    double alpha        = 0.0;
    double m_min        = 0.0;
    double m_max        = 1e18;
    double rho          = 0.5;
    double guard_slack  = 0.5;
    int    cycle_length = 3;
    // Number of equally spaced Lagrange anchors for the INITIAL prediction
    // only; the polynomial is never re-evaluated during refinement. Degree is
    // anchors-1, so 4 means a cubic. Clamped to [2,8] at use. See the comment
    // at the anchor-construction site in spc().
    int    anchors      = 4;

    /**
     * @brief Run this many plain binary levels BEFORE interpolating. 0 = off.
     *
     * THE HARDWARE INVERSION, added 2026-11-05.
     *
     * Two measurements from this project, side by side:
     *
     *   - Binary search's first ~15 levels are nearly FREE. They touch the
     *     same <= 2^15 positions on every query -- about 2 MB, which fits L2
     *     or L3 -- so they are cached and prefetchable. The out-of-core run
     *     shows it: binary's major faults decay 11.94 -> 7.01 as queries
     *     accumulate while its probe count stays at 26.7.
     *
     *   - Interpolation's first ~3 probes are WORTHLESS. Median error on
     *     books runs 1,678,683 -> 1,097,036 -> 6,590 keys
     *     (results/prediction-error-profile.txt). It pays full cold-miss
     *     price, 146.5 ns a probe, for predictions off by ~1% of the array.
     *
     * Every algorithm in this family -- Santoro & Sidney, Willard, Adaptive
     * Search, SPC as shipped -- opens with interpolation, because that is the
     * point of them. On modern hardware that is backwards: they spend their
     * most expensive probes exactly when the predictor is least accurate.
     *
     * So invert it. Descend while descending is free, and interpolate once
     * interpolation is accurate. After k levels the bracket is n/2^k keys --
     * at n = 2e8 and k = 15 that is ~6,100 keys, a span over which local gaps
     * are regular enough for one interpolation probe to land close.
     *
     * Costs nothing in space (the "cached prefix" is the array itself; there
     * is no index) and nothing in the worst case: k binary levels plus the
     * guard's own bound on the remainder is still O(log n), and probe_budget
     * accounts for it exactly.
     */
    int    binary_prefix = 0;

    /**
     * @brief Optional pre-fitted model for the INITIAL prediction. Null = off.
     *
     * THE CEILING EXPERIMENT, added 2026-11-10 at Ammar's suggestion.
     *
     * The question behind it: "if we know the equation a dataset follows, can
     * we use that equation to make the graph and predict the first
     * prediction?" The shipped predictor always fits the SAME form -- a degree
     * A-1 polynomial through A equally spaced anchors -- so it cannot express
     * a key distribution whose inverse is not polynomial. Note the direction:
     * interpolation search predicts INDEX FROM KEY, so the form that matters
     * is the inverse of the key-generating law. For A[i] = i^2 the right model
     * is a square root, not a quadratic.
     *
     * When this is set it REPLACES the anchor fit for the first probe only.
     * Refinement, the guard, the cycle accounting and probe_budget() are all
     * untouched, so the bound still holds exactly as proved.
     *
     * It is deliberately an UPPER BOUND and not a proposed algorithm: the
     * model is fitted outside, over the whole array, and handed in free. No
     * anchor reads are charged because none happen. Whatever this
     * configuration cannot achieve, no query-time predictor of the same family
     * can achieve either -- which is the point. A real implementation would
     * have to estimate these coefficients from a handful of probed points and
     * would land strictly worse.
     *
     * Returns a predicted index as a double; non-finite falls back to n/2.
     */
    double (*first_probe_model)(int64_t key, void* ctx) = nullptr;
    void*  first_probe_ctx = nullptr;

    /**
     * @brief Per-window guaranteed interval shrink factor.
     *
     * CORRECTED 2026-11-11. This used to be max(1-rho, 1-guard_slack), which
     * is WRONG when guard_slack > 0.5: the guard BISECTS in that regime (see
     * the guard_slack >= 0.5 branch in spc()), so the corrective probe can
     * only ever guarantee a factor of 0.5, not 1-guard_slack. The old form
     * credited the guard with more than the code delivers.
     *
     * The defect was latent, not active. The two forms agree whenever
     * rho <= 0.5 OR guard_slack <= 0.5, and every harness pins one of them at
     * 0.5, so no reported figure ever came from the divergent quadrant. The
     * proof that it was a defect and not a misreading: guard_slack = 0.5 and
     * guard_slack = 0.9 are BEHAVIOURALLY IDENTICAL -- same branch, same
     * L_before update -- yet at rho = 0.9 the old form returned a budget of 57
     * for one and 19 for the other.
     *
     * Consequence worth knowing: this is >= 0.5 for every parameter setting,
     * so probe_budget() is never tighter than C*ceil(log2 n) + 1, and raising
     * rho above 0.5 buys nothing in the worst case. The tightest bound the
     * family admits needs guard_slack >= 0.5 and rho >= 0.5, which the
     * evaluated rho = guard_slack = 0.5 attains with equality on both.
     *
     * CORRECTED 2026-12-12: that second condition read rho <= 0.5 here, in
     * the manuscript and in the flowchart's constants box, which is the wrong
     * direction. Below 0.5 it is rho that binds: at rho = 0.25 this returns
     * 0.75 and probe_budget(2e8) is 135 probes, not 57. No reported figure
     * came from it -- every harness pins rho at 0.5, where both readings
     * agree -- so the defect was in what the three documents claimed about
     * the parameter space, not in any measurement.
     */
    double shrink_factor() const {
        return std::max(1.0 - rho, 1.0 - std::min(guard_slack, 0.5));
    }

    // Coefficient on log2(n) only. This is not a probe budget on its own --
    // see probe_budget() for the one the paper states and the tests check.
    double bound_multiplier() const {
        const double shrink = shrink_factor();
        if (shrink >= 1.0) return 1e18;
        return static_cast<double>(cycle_length) / std::log2(1.0 / shrink);
    }

    /**
     * @brief Worst-case probes for an array of n elements.
     *
     * probes <= C * ceil( log2(n) / log2(1/max(1-rho, 1-beta)) ) + 1
     *
     * THE "+ 1" IS LOAD-BEARING AND WAS MISSING UNTIL 2026-11-05.
     * The derivation counts the WINDOWS needed to drive the interval below one
     * element. After the last of them a single candidate survives, and spc()
     * still probes it to decide whether it holds the target. That probe is
     * outside the windows and has to be counted.
     *
     * Omitting it makes the bound FALSE at its tightest point: at C = 1 the
     * old form claims ceil(log2 n) probes, and guard-ablation measured 29
     * against a stated 28 on 7-12% of queries on all three SOSD datasets.
     * The shipped C = 3 configuration never breached either form, so no
     * measurement changed -- but a bound shown to be violated is fatal in a
     * way that a bound stated one probe looser is not.
     *
     * Consequence worth knowing: at C = 1 this is ceil(log2 n) + 1, which is
     * one probe WORSE than binary search. The family approaches the
     * comparison-based optimum from above and does not contain it.
     */
    long long probe_budget(size_t n) const {
        if (n <= 1) return 1;
        const double shrink = shrink_factor();   // corrected 2026-11-11
        if (shrink >= 1.0) return std::numeric_limits<long long>::max();
        // A binary prefix of k levels costs exactly k probes and leaves an
        // interval of n/2^k, so the guard's bound applies to the remainder.
        // Total stays O(log n): k + C*ceil((log2 n - k)/log2(1/s)) + 1.
        const int k = (binary_prefix > 0) ? binary_prefix : 0;
        double rem = std::log2(static_cast<double>(n)) - k;
        if (rem < 0) rem = 0;
        const double windows = std::ceil(rem / std::log2(1.0 / shrink));
        return static_cast<long long>(k) +
               static_cast<long long>(cycle_length) *
               static_cast<long long>(windows) + 1;
    }
};

#ifdef SPC_TRACE
/**
 * @brief Per-probe trace of one SPC query. COMPILED OUT unless SPC_TRACE.
 *
 * This exists so the paper's guard-mechanism figure is a MEASUREMENT of the
 * evaluated algorithm rather than a drawing of it. Chapter 3's pseudocode once
 * described v1 and was wrong about reads; a hand-drawn timeline would be the
 * same defect in picture form, and a separate tracer that mirrors the loop
 * below would drift from it the same way. So the trace is taken from this
 * function, on this code path, and from nothing else.
 *
 * It is behind #ifdef rather than a null-checked pointer so that every timed
 * binary compiles byte-identically to what produced the published wall-clock
 * numbers. No timing target defines SPC_TRACE.
 */
struct TraceStep {
    int probe = 0;          // 1-based probe index within the query
    int idx = 0;            // index actually probed
    int lo = 0, hi = 0;     // live interval AFTER this probe narrowed it
    int width = 0;          // hi - lo + 1
    int cycle_count = 0;    // the guard's counter after this probe
    int l_before = 0;       // interval width at the last checkpoint
    int checkpoint = 0;     // 1 if the guard evaluated (6) at this probe
    int fired = 0;          // 1 if it fired and forced a correction
    int hit = 0;            // 1 if this probe terminated the search
    double reduction = 0.0; // (6) at a checkpoint; 0 otherwise
    int next_idx = -1;      // index of the next probe, -1 if none
};

/** Trace destination. Non-null enables recording. */
inline std::vector<TraceStep>* g_trace = nullptr;
#endif

/**
 * @brief SPC v4: the same algorithm, but it never re-reads a key it already has.
 *
 * WHY THIS MATTERS MORE THAN ANYTHING ELSE MEASURED SO FAR.
 * v3 needed 9.16 decisive probes against binary search's 26.65 -- a genuine
 * 2.9x reduction -- yet its TOTAL array accesses were 24.81 against binary's
 * 27.65, barely 1.1x better. Nearly 16 of those accesses were SPC re-reading
 * keys it had already fetched: arr[lo] and arr[hi] every iteration for the
 * global slope, and arr[i_old] for the local slope. (Worse, the read of
 * arr[cur] inside the old slope_step was never counted at all, so the published
 * read figures were understated.)
 *
 * None of those reads is necessary. The moment a probe reports "arr[i] <
 * target", index i becomes a known lower bound and its numeric value is already
 * in a register. Tracking the tightest probed bounds (i_lo, v_lo) and
 * (i_hi, v_hi) therefore gives the interpolation bracket for FREE, and gives a
 * strictly better one than arr[lo], arr[hi] do, because probed bounds sit
 * closer to the target than the interval endpoints.
 *
 * Accounting after the change, per query:
 *     2                 entry bounds, arr[0] and arr[n-1]      (values kept)
 *   + 2                 the two interior Lagrange anchors      (0 and n-1 reused)
 *   + 1 per probe       the decisive comparison
 *   + O(log d)          first-occurrence, only when duplicates exist
 *
 * so reads ~= probes + 4 rather than probes + 16. This is a pure deletion of
 * redundant work: it cannot increase the probe count, cannot change any
 * answer, and keeps Theta(1) space -- four remembered integers. The prediction
 * quality does not drop; it improves.
 *
 * "Fewer array accesses" is a cost-model-independent claim. It holds
 * whenever touching the array is expensive --
 * disk, SSD, network, compressed blocks -- and unlike the comparison-cost
 * framing it does not require keys whose comparisons are expensive, so it does
 * not run into the conflict that sank the string-key experiment (expensive
 * comparisons need long shared prefixes; prediction needs early divergence).
 * It is also the original motivation for interpolation search: Peterson (1957)
 * introduced it for random-access storage, where fetches, not comparisons, are
 * what cost.
 */
/**
 * @brief spc()'s speculative-prefetch policy. REVISION ITEM X10.
 *
 * WHY A TEMPLATE PARAMETER AND NOT A FIELD OF SpcParams. What is under test is
 * worth a few nanoseconds per query, so the measurement is only meaningful if
 * the no-prefetch case is the code every table in the paper was already
 * measured from. A runtime field would put a branch in the probe loop of the
 * PUBLISHED configuration. Defaulted to kPfNone, every existing call site
 * instantiates the same body as before -- verified the way the Prefetcher
 * trait above was, by compiling family-comparison before and after this change
 * and comparing the binary (identical, md5 c64daf4f3851bdac56f7e34da1220562).
 *
 * Hints go through Prefetcher<Arr>::at for the reason documented there: on
 * T3's compressed column a literal &arr[i] would decode a block.
 *
 * THE VARIANTS:
 *   kPfPredicted     (a) the predicted index alone.
 *   kPfPredictedMid  (b) predicted + the midpoint of the live interval. In
 *                        every configuration this paper publishes
 *                        (guard_slack = 0.5) that midpoint is EXACTLY where
 *                        the guard probes when it fires, so (b) is the variant
 *                        that prefetches the corrective probe.
 *   kPfBracket       (c) two candidates either side of the current index at
 *                        the last observed step, plus the midpoint, issued
 *                        BEFORE the probe's own load. This is the only variant
 *                        with a window to hide latency in: the step the next
 *                        prediction will take depends on arr[i], which is the
 *                        value being waited for, so (c) speculates from the
 *                        step the previous prediction took instead.
 *
 * Variant (a) is expected to do almost nothing -- the load it names follows
 * the hint by a handful of instructions -- and is measured anyway. Decision D4
 * pre-accepts a negative outcome as publishable; the ordering of the three
 * variants is what makes a negative outcome interpretable rather than merely
 * disappointing.
 *
 * No variant can change an answer or a counter. A prefetch is a hint, it is
 * charged to neither probes nor reads, and every index handed to it is clamped
 * into [lo, hi], so none of them can touch a line outside the live interval.
 */
enum SpcPrefetch {
    kPfNone = 0,
    kPfPredicted = 1,
    kPfPredictedMid = 2,
    kPfBracket = 3
};

/**
 * @brief spc()'s two historical behaviours, made switchable. ITEMS X8 and X9.
 *
 * WHY A SECOND TEMPLATE PARAMETER, for the same reason SpcPrefetch is one: at
 * kAbNone every existing call site instantiates the body that produced every
 * number in the paper, with no runtime branch added to the probe loop. Verified
 * the way X10's was -- family-comparison compiled before and after this change
 * and the binary compared (identical, md5 c64daf4f3851bdac56f7e34da1220562).
 *
 * A BITMASK, not an enum of exclusive cases, because the two ablations are
 * independent and the cross term is the interesting one: if either alone is
 * inert, A|B is what shows whether they were compensating for each other.
 *
 *   kAbAchievedCheckpoint  (X8, eq. (7)) The checkpoint after a firing is
 *       advanced to the width the corrective probe ACHIEVED instead of the
 *       width it GUARANTEED. Published behaviour credits the guarantee at the
 *       moment of firing -- L_before <- max(1, (1 - min(beta,.5)) * L) -- which
 *       is the equation Section 3.5 names as the cause of the C = 1 degeneracy,
 *       because the next cycle then measures its progress against an
 *       already-halved baseline. This variant defers the update until the
 *       corrective probe has resolved and stores what actually happened.
 *       NOTE what this does not do: it does not skip the update, so the
 *       correction's own halving is still credited to the correction and not to
 *       the window that follows it. At beta = 0.5 the two widths coincide
 *       except when bisection goes LEFT on an even interval, where the achieved
 *       width is one index SMALLER than the guarantee -- i.e. the ablation can
 *       only make the next reduction read smaller, never larger. Whether that
 *       is enough to move a probe count is the measurement, not the argument.
 *
 *   kAbSecantUpdate  (X9) The previous-probe pair (i', v') IS updated to the
 *       triggering probe before the corrective probe is taken, so the next
 *       secant spans the correction and the probe that triggered it. Published
 *       behaviour preserves the older pair, skipping the triggering probe --
 *       inherited from v1 and kept deliberately, which Section 3.5 states as
 *       history rather than as a measured choice. This variant is what the
 *       algorithm would do if the rule were written fresh.
 *
 * Neither variant can change an answer: both touch only the predictor's inputs
 * and the guard's own baseline, and every index still goes through the same
 * clamp into [lo, hi]. Both are measured in src/tests/checkpoint-ablation.cpp,
 * which reproduces guard-ablation's published rows at kAbNone as its control.
 */
enum SpcAblation {
    kAbNone = 0,
    kAbAchievedCheckpoint = 1,
    kAbSecantUpdate = 2
};

template <int PF = kPfNone, int AB = kAbNone, typename Arr, typename K>
inline int spc(const Arr& arr, const K& target,
               const SpcParams& P, Stats* s) {
    *s = Stats{};
    using Ops = KeyOps<K>;

    // STATED PRECONDITION, not a defect: indices are 32-bit signed here, so
    // this implementation is valid for n < 2^31. The algorithm and the bound
    // of Theorem 1 are stated for all n; widening the index type would change
    // no step of the search, and no experiment in the paper exceeds n = 2e8.
    // Left as-is on purpose -- every measured number is this program. See
    // the stated limits at the end of §3.7.
    const int n = static_cast<int>(arr.size());
    if (n == 0) return -1;
    if (n == 1) {
        const int c = detail::probe(arr, 0, target, s);
        if (c == 0) { s->found = true; s->result_idx = 0; return 0; }
        return -1;
    }

    // --- entry bounds: 2 reads, 2 comparisons, and we KEEP both values ---
    ++s->cmps; ++s->reads;
    const int64_t v0 = Ops::num(arr[0]);
    const int c0 = Ops::cmp(target, arr[0]);
    if (c0 < 0) return -1;
    if (c0 == 0) { s->found = true; s->result_idx = 0; return 0; }

    ++s->cmps; ++s->reads;
    const int64_t vn = Ops::num(arr[n - 1]);
    if (Ops::cmp(target, arr[n - 1]) > 0) return -1;

    const int64_t tv = Ops::num(target);

    // Tightest KNOWN bracket on the target, with values already in hand.
    int i_lo = 0, i_hi = n - 1;
    int64_t v_lo = v0, v_hi = vn;

    // --- A-anchor Lagrange prediction over EQUALLY SPACED anchors. arr[0] and
    // --- arr[n-1] are reused from the bounds test, so only the A-2 interior
    // --- anchors cost a read. 0 comparisons either way.
    //
    // A was hard-coded to 4 until 2026-11-05, chosen -- in the author's own
    // words -- as "not too little and not too much", with no sweep behind it.
    // It is the one constant that was never varied. Note the polynomial degree
    // is A-1, so A = 4 fits a CUBIC through four widely spread points, and our
    // own guard-ablation notes already record that this "over-extrapolates on
    // smoothly curving data". A = 2 is plain linear interpolation across the
    // bracket. Default 4 reproduces the previous behaviour exactly.
    // --- OPTIONAL BINARY PREFIX. See SpcParams::binary_prefix. Descend while
    // --- descending is free, then hand a tight bracket to the predictor.
    int lo_pre = 0, hi_pre = n - 1;
    if (P.binary_prefix > 0) {
        for (int lvl = 0; lvl < P.binary_prefix && lo_pre < hi_pre; ++lvl) {
            const int mid = lo_pre + (hi_pre - lo_pre) / 2;
            const int64_t mv = Ops::num(arr[mid]);
            const int c = detail::probe(arr, mid, target, s);
            if (c == 0) {
                const int f = detail::first_occurrence(arr, target, mid, s);
                s->found = true; s->result_idx = f; return f;
            }
            // Keep the probed bounds: the predictor below interpolates
            // between them, which is why the prefix runs first.
            if (c < 0) { lo_pre = mid + 1; i_lo = mid; v_lo = mv; }
            else       { hi_pre = mid - 1; i_hi = mid; v_hi = mv; }
        }
        if (lo_pre > hi_pre) return -1;
    }

    int i;
    {
        double pred = 0.0;

        // --- A PRE-FITTED MODEL, IF ONE WAS SUPPLIED. See SpcParams. It is
        // --- handed in already fitted, so it reads nothing and the anchor
        // --- machinery below is skipped entirely.
        if (P.first_probe_model != nullptr) {
            pred = P.first_probe_model(tv, P.first_probe_ctx);
        } else {
        const int A = std::clamp(P.anchors, 2, 8);
        std::array<int64_t, 8> xs{};
        std::array<int, 8> ys{};
        int sz = 0;
        const auto push = [&](int64_t v, int idx) {
            if (sz == 0 || v != xs[sz - 1]) { xs[sz] = v; ys[sz] = idx; ++sz; }
        };
        push(v0, 0);
        // With a binary prefix the interior anchors are dead weight -- the
        // prediction below comes from the probed bracket instead -- and each
        // one is a cold cache line at this n. Do not pay for them.
        if (P.binary_prefix == 0) {
            for (int t = 1; t <= A - 2; ++t) {
                const int idx = static_cast<int>(
                    (static_cast<long long>(n) * t) / (A - 1));
                if (idx > 0 && idx < n - 1) { ++s->reads; push(Ops::num(arr[idx]), idx); }
            }
        }
        push(vn, n - 1);

        if (sz == 1) {
            pred = static_cast<double>(ys[0]);
        } else {
            for (int a = 0; a < sz; ++a) {
                double term = ys[a];
                for (int b = 0; b < sz; ++b) {
                    if (a == b) continue;
                    term *= static_cast<double>(tv - xs[b]) /
                            static_cast<double>(xs[a] - xs[b]);
                }
                pred += term;
            }
        }
        }
        i = std::isfinite(pred)
                ? static_cast<int>(std::clamp(std::round(pred), 0.0,
                                              static_cast<double>(n - 1)))
                : n / 2;

        // With a binary prefix the whole-array Lagrange fit is the wrong
        // instrument: the bracket is already tight and its two endpoints have
        // been PROBED, so a straight two-point interpolation between them is
        // both cheaper (no extra anchor reads) and far more accurate. This is
        // the step the measurement predicts should pay off.
        if (P.binary_prefix > 0) {
            if (v_hi != v_lo && i_hi > i_lo) {
                double frac = static_cast<double>(tv - v_lo) /
                              static_cast<double>(v_hi - v_lo);
                frac = std::clamp(frac, 0.0, 1.0);
                i = i_lo + static_cast<int>(
                        std::floor(frac * static_cast<double>(i_hi - i_lo)));
            } else {
                i = lo_pre + (hi_pre - lo_pre) / 2;
            }
            i = std::clamp(i, lo_pre, hi_pre);
        }
    }

    int lo = lo_pre, hi = hi_pre, cycle_count = 0;
    int L_before = hi - lo + 1;
    int prev_i = -1;
    int64_t prev_v = 0;

    // Predict the next index. ZERO reads and ZERO comparisons: every value it
    // needs was already fetched by a previous probe.
    // STATED PRECONDITION, not a defect: the two llabs() calls below take the
    // magnitude of a key difference as a SIGNED 64-bit value, so keys must be
    // below 2^63 (above it the subtraction wraps and llabs is signed-overflow
    // UB for unsigned 64-bit keys). The slope only needs |dv|, so an unsigned
    // difference would serve; it is not changed because that would change the
    // evaluated program. fb's padding tail is the only key this project has
    // seen anywhere near 2^64, and §5.2 discloses it. Item C31.
    const auto predict = [&](int cur, int64_t cv) -> int {
        bool have_local = false;
        double m_local = 0.0;
        if (prev_i != -1 && cur != prev_i && cv != prev_v) {
            m_local = static_cast<double>(std::abs(cur - prev_i)) /
                      static_cast<double>(std::llabs(cv - prev_v));
            have_local = true;
        }
        double m_global = 0.0;
        if (!have_local || P.alpha != 0.0) {
            m_global = (v_hi == v_lo)
                           ? P.m_max
                           : static_cast<double>(i_hi - i_lo) /
                                 static_cast<double>(v_hi - v_lo);
        }
        if (!have_local) m_local = m_global;

        double m = P.alpha * m_global + (1.0 - P.alpha) * m_local;
        m = std::clamp(m, P.m_min, P.m_max);
        double d = m * static_cast<double>(std::llabs(tv - cv));
        d = std::clamp(d, 0.0, static_cast<double>(hi - lo));
        const int step = std::max(1, static_cast<int>(std::round(d)));
        return (tv > cv) ? std::clamp(cur + step, lo, hi)
                         : std::clamp(cur - step, lo, hi);
    };

    // X10 variant (c) only: the magnitude of the previous prediction's step,
    // which is the sole slope estimate available BEFORE arr[i] is read.
    [[maybe_unused]] int last_step = 0;

    // X8 only: a firing has deferred its checkpoint update to the width the
    // corrective probe achieves, which is not known until that probe resolves.
    [[maybe_unused]] bool ck_pending = false;

    while (lo <= hi) {
        // --- X10 variant (c): speculative hints issued while this probe's own
        // --- cache line is still in flight. Both directions, because which one
        // --- the search takes is decided by the value being waited for.
        if constexpr (PF == kPfBracket) {
            if (last_step > 0) {
                Prefetcher<Arr>::at(arr, std::min(i + last_step, hi));
                Prefetcher<Arr>::at(arr, std::max(i - last_step, lo));
            }
            Prefetcher<Arr>::at(arr, lo + (hi - lo) / 2);
        }
        // ONE array access serves both the comparison and the slope value.
        ++s->cmps; ++s->reads; ++s->probes;
        const int64_t cv = Ops::num(arr[i]);
        const int c = Ops::cmp(arr[i], target);

#ifdef SPC_TRACE
        TraceStep ts{};
        ts.probe = static_cast<int>(s->probes);
        ts.idx = i;
        ts.l_before = L_before;
#endif

        if (c == 0) {
            const int f = detail::first_occurrence(arr, target, i, s);
#ifdef SPC_TRACE
            if (g_trace) {
                ts.lo = i; ts.hi = i; ts.width = 1; ts.hit = 1;
                g_trace->push_back(ts);
            }
#endif
            s->found = true; s->result_idx = f; return f;
        }
        if (c < 0) { lo = i + 1; i_lo = i; v_lo = cv; }   // free lower bound
        else       { hi = i - 1; i_hi = i; v_hi = cv; }   // free upper bound
#ifdef SPC_TRACE
        ts.lo = lo; ts.hi = hi; ts.width = (lo <= hi) ? (hi - lo + 1) : 0;
#endif
        if (lo > hi) {
#ifdef SPC_TRACE
            if (g_trace) { ts.hit = 1; g_trace->push_back(ts); }
#endif
            break;
        }

        // X8: the probe just resolved is the corrective one, so its ACHIEVED
        // width is now known and becomes the checkpoint. Placed here, before
        // the counter advances, so that at C = 1 the checkpoint this writes is
        // the baseline the very next test reads -- which is the comparison the
        // item exists to make.
        if constexpr ((AB & kAbAchievedCheckpoint) != 0) {
            if (ck_pending) { L_before = hi - lo + 1; ck_pending = false; }
        }

        ++cycle_count;
#ifdef SPC_TRACE
        ts.cycle_count = cycle_count;
#endif
        if (cycle_count >= P.cycle_length) {
            const int L_after = hi - lo + 1;
            const double reduction = 1.0 - (static_cast<double>(L_after) /
                                            static_cast<double>(L_before));
#ifdef SPC_TRACE
            ts.checkpoint = 1; ts.reduction = reduction;
#endif
            if (reduction < P.rho) {
                ++s->guard_fires;
                const int L = hi - lo + 1;
                int p;
                if (P.guard_slack >= 0.5) {
                    p = lo + (hi - lo) / 2;
                } else {
                    // The band keeps the corrective probe at least beta*L from
                    // both ends, which is what guarantees a (1-beta) reduction.
                    //
                    // FIXED 2026-11-11: the band INVERTS for small intervals.
                    // lo+band <= hi-band requires L >= 1/(1-2*beta), and below
                    // that the old code called std::clamp with hi < lo, which
                    // is UNDEFINED BEHAVIOUR, and in any case carried no
                    // reduction guarantee. Bisecting instead is both defined
                    // and strictly better: it restores the (1 - min(beta,0.5))
                    // guarantee unconditionally, so the proof needs no
                    // small-interval exception.
                    //
                    // Unreachable in every configuration this project reports
                    // -- guard_slack = 0.5 always takes the branch above -- so
                    // all published output is byte-identical across this fix.
                    const int band = static_cast<int>(P.guard_slack *
                                                      static_cast<double>(L));
                    const int blo = lo + band, bhi = hi - band;
                    p = (blo <= bhi) ? std::clamp(predict(i, cv), blo, bhi)
                                     : lo + (hi - lo) / 2;
                    p = std::clamp(p, lo, hi);
                }
                // X9: adopt the triggering probe as the secant's previous pair
                // BEFORE i is overwritten with the corrective index. At kAbNone
                // this is skipped and the older pair survives, so the next
                // secant spans the correction and the probe before the trigger.
                if constexpr ((AB & kAbSecantUpdate) != 0) {
                    prev_i = i; prev_v = cv;
                }
                i = p;
#ifdef SPC_TRACE
                if (g_trace) {
                    ts.fired = 1; ts.next_idx = i; g_trace->push_back(ts);
                }
#endif
                if constexpr ((AB & kAbAchievedCheckpoint) != 0) {
                    // X8: defer to the width this correction actually achieves.
                    ck_pending = true;
                } else {
                    const double shrink = 1.0 - std::min(P.guard_slack, 0.5);
                    L_before = std::max(1, static_cast<int>(
                                               shrink * static_cast<double>(L)));
                }
                cycle_count = 0;
                continue;        // prev_* unchanged at kAbNone, as in v1/v2/v3
            }
            L_before = L_after;
            cycle_count = 0;
        }

        const int next = predict(i, cv);
        // --- X10 variants (a) and (b). See SpcPrefetch for why (a) is
        // --- expected to be inert and measured regardless.
        if constexpr (PF == kPfPredicted || PF == kPfPredictedMid) {
            Prefetcher<Arr>::at(arr, next);
        }
        if constexpr (PF == kPfPredictedMid) {
            Prefetcher<Arr>::at(arr, lo + (hi - lo) / 2);
        }
#ifdef SPC_TRACE
        if (g_trace) { ts.next_idx = next; g_trace->push_back(ts); }
#endif
        prev_i = i; prev_v = cv;
        if constexpr (PF == kPfBracket) {
            last_step = (next > i) ? (next - i) : (i - next);
        }
        i = next;
    }
    return -1;
}

}  // namespace keyed

#endif  // KEYED_SEARCH_H
