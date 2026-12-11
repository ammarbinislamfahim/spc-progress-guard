---
title: "SPC: Interpolation Search with a Tunable Progress Guard"
author: "MD. Ammar Bin Islam Fahim"
institution: "Rangamati Science and Technology University"
city: "Rangamati"
country: "Bangladesh"
email: "ammarbinislamfahim@gmail.com"
orcid: "0009-0001-8546-7595"
author2: "Tanjim Mahmud"
institution2: "Rangamati Science and Technology University"
city2: "Rangamati"
country2: "Bangladesh"
email2: "tanjim.cse@rmstu.ac.bd"
orcid2: "0000-0002-1892-0310"
venue: "ACM Transactions on Algorithms — Empirical Track (submission)"
started: 2026-11-10
---

<!-- Authoring conventions, sourcing rules and figure mapping: see AUTHORING.md -->

# Abstract {.unnumbered}

Every practical interpolation search carries a guard bounding its worst-case
cost; in every prior guard we survey, that test runs at a fixed interval. We
treat the interval as a parameter. Slope-Predicted Cycling (SPC) tests whether
the interval has shrunk by a required factor over a window of C probe cycles,
and forces a predictor-independent reduction when it has not. We prove a
worst-case bound linear in C for any predictor.

SPC trades time for comparisons, and we measure where that pays. Against
branch-free binary search, the stronger binary baseline, SPC issues 1.98 times
fewer comparisons and overtakes it once a comparison costs 62 to 68 ns on
books at C = 2, rising to 111 to 124 ns on the least regular dataset, roughly
what a cache miss costs. Every such threshold is a property of one dataset,
one C and one baseline, and we report it that way. At high comparison cost the timing ratio
converges to the reciprocal of the comparison ratio on all six configurations,
checking the accounting. Where a comparison is nearly free, on in-DRAM 64-bit
integers, binary search stays 3.70 to 5.64 times faster.

Against ten published alternatives on three 200-million-key datasets in one
harness, SPC at C = 2 holds a 57-probe bound, matching Interpolated Binary
Search's, and needs 1.29 to 1.52 times fewer probes than the strongest bounded
rival. Two of three further distributions are unfavourable and we report both.
Sweeping C from 1 to 128 locates where the dial stops paying: the mean floors
by C = 24 while the bound grows to 3,585 probes. Every number is regenerated
by an artifact target.


# CCS Concepts {.unnumbered}

<!-- Generated 2026-11-25 by ACM's official tool (https://dl.acm.org/ccs) and
     verified against ACM's taxonomy dump. This list is the HUMAN-READABLE
     copy; the authoritative CCSXML + \ccsdesc block that reaches the
     submission lives in scripts/build_acmart.py. Keep the two in step. -->

- **Theory of computation → Design and analysis of algorithms → Data
  structures design and analysis → Sorting and searching** (high relevance)
- **Information systems → Data management systems → Data structures → Data
  access methods → Point lookups** (medium relevance)
- **General and reference → Cross-computing tools and techniques →
  Performance** (low relevance)

# Keywords {.unnumbered}

Interpolation search, binary search, progress guard, probe complexity,
worst-case analysis, sorted array, cache behaviour, memory hierarchy,
learned index

<!-- ACM keywords are author-chosen and need not be alphabetical (unlike IEEE
     index terms). Kept close to the Abstract's vocabulary. -->

---

# Introduction {#sec:intro}

Searching a sorted array is settled in the worst case and unsettled in the
average case. Binary search needs $\lceil \log_2 n \rceil$ comparisons and
nothing can do better in general, but it ignores the *values* of the keys.
Interpolation search uses them, achieving $\lg\lg n$ accesses on uniformly
distributed data [@10.1145/359545.359557] and degrading to $\Theta(n)$ when
the data is not uniform. Real key distributions are not uniform, so every
practical variant carries a **guard**: a corrective action that bounds the
damage when the predictor misleads.

The guard is where the design decisions live, and it is characterised by when
it tests for progress and what it does when the test fails. Prior methods
either never test for progress at all, or test at every single iteration.
Santoro & Sidney [@Santoro_1985] and Interpolated Binary Search
[@MOHAMMED20211072] bisect unconditionally, and Willard
[@doi:10.1137/0214071] does so every third iteration; Adaptive Search
[@BONASERA2015128] and the progress test of Van Sandt et al.
[@10.1145/3299869.3300075] test at every iteration. The interval between
tests is, in every case we survey, a constant baked into the method.

That interval is the object this paper parameterises. SPC tests whether the
live interval has shrunk by a factor $\rho$ over a window of $C$ probe cycles,
and forces a reduction that does not depend on the predictor when it has not.
The motivation is that a one-iteration test is too impatient to be
informative: interpolation search square-roots its error, so a predictor that
is about to collapse the interval looks, for a step or two, exactly like one
that has failed. Our measurements bear this out. At $C = 1$ the guard fires on
nearly every probe and recovers at most 8% over binary search, and as little
as 1%; at $C = 2$ it fires 1.8 times per query and the probe count more than
halves.

## Position Relative to Prior Work {#sec:position}

We parameterise the window over which a guarded interpolation search tests
progress and prove a worst-case bound linear in the window length $C$,
measuring the bound-versus-probes trade-off on three 200-million-key datasets
with three further distributions in companion tables.

Windows of relaxed progress testing are not new outside this problem. The
watchdog technique fixes a positive integer $t$ and reverts after $t$
unproductive iterations [@Chamberlain1982], and nonmonotone line search tests
against the maximum of the last $M$ iterates [@doi:10.1137/0723046]. Both
establish convergence, and neither bounds the iteration count as a function of
the window length. Within guarded interpolation search every prior method we
survey fixes the window at one, two or three iterations, and no method in
either literature attaches a counted worst case to it. We therefore claim the
counted bound as our contribution, not the window itself.

## Contributions {#sec:contributions}

1. **A worst-case bound linear in the window length.** For any predictor, SPC
   needs at most $C \lceil \log_2 n / \log_2(1/s) \rceil\allowbreak + 1$
   probes, where $s$ is the per-window guaranteed shrink factor
   (Section \ref{sec:analysis}). The bound is a property of the guard alone and
   holds however bad the prediction is. The $+1$ is load-bearing: without it
   the bound is violated on 7--12% of queries at $C = 1$.
2. **A measured bound-versus-probes trade-off.** At $C = 2$ the bound is 57
   probes at $n = 2 \times 10^{8}$, coinciding exactly with that of
   Interpolated Binary Search, and SPC needs 1.29x to 1.52x fewer probes than
   the strongest bounded rival on each of three real datasets. We present the
   result as a Pareto frontier in (bound, probes) rather than as dominance,
   because two methods hold tighter bounds at higher probe counts.
3. **A measured crossover against the strongest binary baseline, which is
   where the trade pays.** Charging a synthetic cost per comparison
   and re-timing the same binaries locates the point at which the comparison
   count governs the time: at $C = 2$, SPC overtakes branch-free binary search
   between 62 and 68 ns per comparison on `books`, 80 and 86 on `wiki_ts`, and
   111 and 124 on `fb`. Branch-free binary is the stronger rival under both
   terms of the trade, being faster at zero comparison cost and issuing
   *more* comparisons, so SPC's comparison advantage against it is the wider
   one, 1.98x on `books`. In the comparison-dominated regime the timing ratio
   converges to the reciprocal of the comparison ratio, agreeing with the
   prediction to within 0.01 on all three datasets at both $C = 2$ and
   $C = 3$, which is an independent check that the comparison accounting of
   Section \ref{sec:counted} is sound rather than a restatement of it. Each
   threshold is a property of a dataset, a $C$ and a baseline, reported as a
   bracket on a cost grid and on a named host rather than as a constant.
4. **The mechanism, isolated, and the dial's range established.** Sweeping $C$
   over a 128-fold range with everything else fixed shows where the gain comes
   from and where it stops: the mean probe count falls to a floor by $C$ of
   about 5 and is unchanged from $C = 24$ to $C = 128$, while the bound grows
   linearly to 3,585 probes. We also report what the mean conceals: on
   `wiki_ts` the worst observed query grows by a factor of 2.6 between $C = 8$
   and $C = 24$ while the mean does not move at all. Setting $C = 1$ is
   self-defeating too, which establishes that the family approaches the
   comparison-based optimum from above without containing binary search.
5. **An applicability criterion with a controlled experiment.** Local gap
   dispersion governs SPC's probe count causally rather than correlationally,
   and we scope the criterion explicitly to probe counts, showing two things
   it does *not* predict.
6. **Negative results that generalise beyond this algorithm.**
   Fewer probes do not yield less time *at a fixed per-probe cost*: SPC pays
   166.3 ns per probe against branchless binary search's 21.6, and no global
   analytic predictor we could fit comes within 3x of the break-even probe
   count. That premise is exactly what Contribution 3 varies, so the two
   results are complementary. Fewer distinct block accesses do not yield fewer
   page faults either, because binary search has locality of **reuse** where a
   predictive method has only locality of **access**. Both findings apply to
   any data-dependent search method.
7. **A common-harness comparison of the guarded family.** Ten published
   alternatives are implemented behind one probe counter and one timing path,
   so no method is measured through its own instrumentation. Willard's 1985
   algorithm is evaluated empirically here; the original paper reports no
   experiments, and we are not aware of a published empirical evaluation of
   it. ITP 2026 is placed against the guarded family at $n = 2 \times 10^{8}$,
   a comparison we are likewise not aware of in print. Two published results
   do not survive the move to this setting, and we report both: Interpolation
   Once Binary Search is slower than plain binary search on all three real
   datasets, and slope blending helps on smooth synthetic keys while hurting
   on every real one.

## Organisation {#sec:organisation}

Section \ref{sec:related} places the work against guarded interpolation
search, against progress windows in nonlinear optimisation, and against
index-based methods. Section \ref{sec:algorithm} specifies the algorithm as
evaluated, Section \ref{sec:analysis} proves the bound, and
Section \ref{sec:method} gives the experimental methodology.
Section \ref{sec:results} reports the results and
Section \ref{sec:limitations} the limitations and negative results.

# Related Work {#sec:related}

## Interpolation Search and Unconditional Guards {#sec:prior-uncond}

Interpolation search originates with Peterson [@10.1147/rd.12.0130], who
introduced it for random-access storage where *fetches*, not comparisons, are
what cost. Its average behaviour on uniformly distributed keys was settled by
Perl, Itai & Avni [@10.1145/359545.359557] at $\lg\lg n$ accesses, with the
complexity analysed further by Perl & Reingold
[@0f4e516d302a44a3ad9827415fe2301d] and Gonnet & Rogers
[@gonnet1980algorithmic]; Yao & Yao [@10.1109/SFCS.1976.32] established
matching bounds for searching an ordered random table. The weakness is equally
well established: on non-uniform keys the method degrades to $\Theta(n)$.

That gap has also been closed from the data side rather than by guarding, and
that line is the closest antecedent to the applicability criterion of
Section \ref{sec:applicability}. Demaine, Jones & Pătrașcu [@Demaine_2004]
replace the randomness assumption with a deterministic measure of how well
behaved the keys are: with $\Delta$ the ratio of the largest to the smallest
distance between adjacent elements, they support predecessor and successor
queries, insertions and deletions in $O(\lg \Delta)$ time per operation,
generalising interpolation search to nonrandom input. Two differences fix the
relationship to the work here. Their cost is bounded as a function of the
*data*, where the bound proved below is a function of the *window length*
and holds for every array and every query; and their result is a structure
that must be built and maintained, where SPC leaves the array unmodified.
$\Delta$ is also a worst-case ratio over the whole array, so one outsized gap
makes it vacuous, which is why the criterion of
Section \ref{sec:applicability} is a dispersion statistic over fixed-length
windows rather than a global extremum.

Guarding against that degradation begins with *unconditional* correction.
Santoro & Sidney [@Santoro_1985] pay a bisection on every iteration, yielding
a guaranteed bound at the cost of halving the predictor's opportunity. Willard
[@doi:10.1137/0214071] bisects unconditionally on every *third* iteration and
spends the other two placing probes a relaxation term $\Delta_i$ (unrelated to
the $\Delta$ above) above and below the interpolation estimate, in the manner
of modified regula falsi, giving a $3 \lceil \log_2 n \rceil$ worst case. The
variant evaluated here is his SIMPLE.RETRIEVE, the $\alpha = 1/2$,
$\theta = \phi = 1$ instantiation that his own analysis is stated for. His
$\Delta_i$ adds an index offset to a term in the square root of the *key
span*, so it is dimensionally meaningful only while the keys lie on a bounded
interval, which is his standing assumption; fed raw 64-bit keys it exceeds the
file size on every iteration, both clamps bind, and the method degenerates
into probing the two endpoints and bisecting. That degeneration is a
consequence of discarding his normalisation rather than a property of the
method as published, so we map keys to $[0,1]$ against the array's span once
per dataset, outside every timed region. Interpolated Binary Search
[@MOHAMMED20211072] is likewise unconditional, bisecting the segment left by
each interpolation probe, which gives it $2 \lceil \log_2 n \rceil + 1$;
Interpolation Once Binary Search [@math12091394] takes a single interpolated
probe and then reverts to pure bisection, bounding at
$\lceil \log_2 n \rceil + 1$. Most recently, ITP [@OLIVEIRA2026103719] attains
the optimal $\lceil \log_2 n \rceil$ worst case while retaining $\lg\lg n$
average cost. That is a stronger worst-case guarantee than the one proved
here, and this paper does not attempt to improve on it.

Willard's rule III is a window, and it was published in 1985. No claim of
priority over windowed correction is available, and none is made.

## Conditional, Progress-Triggered Guards {#sec:prior-triggered}

Making the correction *conditional* on measured progress is due to Brent
[@10.1093/comjnl/14.4.422] in the root-finding setting, where an interpolation
step is accepted only if its size has at least halved relative to the step
*two iterations earlier* (a progress test over a window fixed at two), and,
for array search, to Bonasera et al. [@BONASERA2015128], whose Adaptive Search
inserts a halving probe whenever an interpolation probe fails to halve the
interval, also attaining $2 \lceil \log_2 n \rceil$.

Van Sandt et al. [@10.1145/3299869.3300075] test progress every iteration in
SIP and TIP but correct by falling back to a *sequential scan*, which bounds
nothing; their own evaluation reports regressions beyond 6000x against binary
search on adversarial data. Our measurements reproduce their published
behaviour rather than contradicting it, and are reported in
Table \ref{tab:opcounts}: SIP costs 135 probes per query on `books` and
reaches the 1,000-probe cap on every query on `fb`, while TIP, which its
authors introduce for exactly this reason, holds the probe count below SPC's
and pays in reads instead.

A family of regula-falsi stagnation safeguards from the same period belongs
here, because each detects lack of progress over a window *hard-fixed at
two*: the Pegasus method [@10.1007/BF01932959], King's improvement to it
[@10.1007/BF01933405], and the high-order variant of Anderson & Björck
[@Anderson_1973] all rescale or switch rules when an endpoint is retained
twice in succession. They support the narrow reading of this paper's claim.

Both ingredients of SPC's guard are therefore present in the prior art
separately: a fixed window in Willard and Brent, a progress condition in Brent
and Bonasera et al. Adaptive Search in particular occupies the $C = 1$ regime
of the family studied here. It is an *analogue* of SPC at $C = 1$ and not an
instance of it: measured across twelve key shapes the two differ by 0.56x to
1.60x in probe count. On small analytic data Adaptive Search is simply better,
needing 7.49 probes on cubic keys at $n = 10^{4}$ against the best SPC
configuration's 8.44.

![The design space of guards for interpolation search, classified by when progress is tested and what the corrective action is. Prior methods occupy the fixed-interval column; SPC parameterises it. Every cell builds nothing and leaves the array unmodified. Index-based methods (interpolation search trees [@10.1145/174130.174139], RMI [@10.1145/3183713.3196909], the PGM-index [@10.14778/3389133.3389135], ALEX [@10.1145/3318464.3389711]) require a build phase and restructure the data; they answer a different question and are compared separately in Section \ref{sec:scope-indexes}. The empty cells are combinations no published method occupies: a guard that never fires cannot correct anything, and no method scans sequentially on a fixed schedule.](figures/figure1_design_space.png){#fig:design-space}

Related but distinct lines include dynamic interpolation search trees
[@10.1145/174130.174139], which support updates at the cost of an explicit
structure; interpolation applied to B-tree descent under skew
[@10.1145/1140402.1140409]; and the cell-probe lower bounds for predecessor
search [@10.1145/1132516.1132551] that delimit what any such method can
achieve.

## Progress Windows Outside Array Search {#sec:prior-windows}

The structural move this paper parameterises is not new outside this problem.
The watchdog technique of
Chamberlain, Powell, Lemaréchal & Pedersen [@Chamberlain1982] takes a positive
integer $t$ at initialisation and reverts to the best point found after $t$
unproductive iterations, explicitly to let line searches accept steps the
standard criterion would reject; the authors further note that when the
relaxed criterion coincides with the standard one the original algorithm is
recovered, which is the same degeneracy SPC exhibits at $C = 1$. The
nonmonotone line search of Grippo, Lampariello & Lucidi
[@doi:10.1137/0723046] requires improvement over the maximum of the last $M$
iterates for a nonnegative integer $M$, recovering Armijo's rule at $M = 0$
much as SPC recovers a per-iteration guard at $C = 1$, and Zhang & Hager
[@doi:10.1137/S1052623403428208] replace that maximum with a weighted average.

These are the closest antecedents found anywhere in this work, closer than
Brent, whose window is fixed at two, or Willard, whose window is fixed at
three. They differ from SPC mechanically: both test a *merit or objective
function* against its recent history where SPC tests *interval reduction*, and
watchdog's correction reverts to an earlier point, discarding work, where
SPC's bisects and makes forward progress. Those differences are real but they
are not the point, and this paper does not defend itself on the grounds that
the prior work is optimisation rather than search, since ITP already ports
root-finding methods into array search. What the prior art does not contain
is a counted bound. Watchdog proves global and Q-superlinear convergence;
Grippo et al. prove global convergence for any $M$; Zhang & Hager contain no
complexity bound at all. Neither literature bounds the iteration count as a
function of the window length.

## Index-Based and Learned Approaches {#sec:prior-indexes}

A separate line accepts auxiliary structure or a modified layout in exchange
for speed, and it is faster than the work presented here. Learned indexes
replace the interpolation step with a fitted model of the key distribution:
RMI [@10.1145/3183713.3196909], the PGM-index [@10.14778/3389133.3389135] and
RadixSpline [@10.1145/3401071.3401659], with ALEX [@10.1145/3318464.3389711]
carrying the line to updatable workloads, the family benchmarked
systematically by Marcus et al. [@10.14778/3421424.3421425] and analysed
theoretically by Ferragina, Lillo & Vinciguerra [@FERRAGINA2021107], whose
segment-coverage result supplies the theory behind the gap-dispersion
criterion used here. Orthogonally, cache-efficient array layouts (Eytzinger
and its relatives [@10.1145/3053370], constructed in place by Berney et al.
[@Berney_2022]) accelerate ordinary binary search with no model at all. That
trade predates the learned indexes: Rao & Ross [@Rao_1999] place a directory
whose nodes match the machine's cache line on top of the sorted array and
report reducing the cost of binary search by more than a factor of two, with a
cache simulation attributing the gap largely to cache misses rather than to
comparisons, and FAST [@10.1145/1807167.1807206] lays a search tree out for
cache-line size, page size and SIMD width at once.

Three things must be said plainly about this comparison, because the obvious
framings are all unavailable. These methods are faster than SPC: RMI and
RadixSpline outperform our best configuration by 2.2x to 3.0x, and an
Eytzinger layout with prefetching is the fastest method measured anywhere in
this work. They are not unbounded: PGM and RadixSpline both carry
worst-case guarantees, so no argument may rest on their lacking one. And
space is not the distinguishing axis: Berney et al. permute in place,
RadixSpline's index is under 1% of the data and RMI's about 3%, and the
in-place permutation pays for itself after 0.37% of $N$ queries, so an
argument from auxiliary space would be refuted by the very work it cites. What
distinguishes SPC from this group is narrower: it has no build phase and
leaves the array unmodified.

## Summary of the Position {#sec:prior-summary}

Within guarded interpolation search, every prior method we survey fixes the
progress window at one, two or three iterations. Outside it, windows of
relaxed progress testing are long established and their length is already
exposed as a tunable integer. What no method in either literature does is
attach a counted worst case to that length. This paper parameterises the
window, proves a bound linear in it, and measures the resulting trade-off; the
bound is the contribution, and the window is not claimed as one.


# The SPC Algorithm {#sec:algorithm}

This section describes the algorithm exactly as evaluated. The reference
implementation is `keyed::spc` in `src/core/keyed-search.h`.

## Notation and Problem {#sec:notation}

Let $A[0..n-1]$ be a sorted array of $n$ keys and let $q$ be a query key. A key
maps to an integer through $\operatorname{num}(\cdot)$, so that arithmetic on keys
is well defined; for the 64-bit unsigned integer datasets evaluated here
$\operatorname{num}$ is the identity. The search returns the index of the
*first* occurrence of $q$, matching `lower_bound` semantics, or reports
absence. SPC maintains two pieces of state: the **live interval** $[lo, hi]$,
outside which $q$ provably does not lie, and the **probed bracket**
$(i_{\mathrm{lo}}, v_{\mathrm{lo}})$ and $(i_{\mathrm{hi}}, v_{\mathrm{hi}})$,
the tightest indices already probed that are known to lie below and above $q$,
together with the key values read at them.

The distinction is the main structural difference from textbook presentations
of guarded interpolation search. The interval endpoints are *unprobed*
positions: after the assignment $lo \leftarrow i + 1$ the key $A[lo]$ has never
been fetched. The bracket endpoints are positions whose keys are already in
registers. SPC interpolates over the bracket, never over the interval, so
prediction costs no array accesses at all; the bracket is slightly wider than
the interval, but it is free.

## Design Principle {#sec:design}

SPC separates the predictor from the guarantee. The predictor is an ordinary
interpolation rule and is permitted to be arbitrarily bad. A separate guard
observes only how fast the live interval is shrinking, and when shrinkage
falls below a threshold it forces a reduction that does not depend on the
predictor at all, so the bound of Section \ref{sec:analysis} is a property of
the guard alone. The parameter this paper is about is how long the guard waits
before intervening: SPC checks progress once every $C$ probe cycles rather
than after every probe, because a single-iteration check cannot distinguish a
predictor converging slowly from one failing outright. Interpolation search
square-roots its error, so it reads as poor progress for a step or two and
then collapses the interval.

## Initialization {#sec:init}

The entry test reads $A[0]$ and $A[n-1]$, costing two array accesses and two
comparisons, and keeps both key values. It settles the two cases in which $q$
lies outside the array, and seeds the probed bracket to
$(0, v_0),\, (n-1, v_{n-1})$. A dedicated single-probe path handles $n = 1$.

The first prediction is a Lagrange fit through $a$ equally spaced anchors, of
degree $a - 1$. Because $A[0]$ and $A[n-1]$ are reused from the entry test,
only the $a - 2$ interior anchors cost an array access. Writing $x_j$ for the
anchor key values and $y_j$ for their indices, the predicted index is

\begin{equation}
i_1 = \operatorname{round}\!\left( \sum_j y_j \prod_{k \ne j}
      \frac{\operatorname{num}(q) - x_k}{x_j - x_k} \right)
\label{eq:lagrange}
\end{equation}

clamped to $[0, n-1]$, falling back to $n/2$ if the expression is not finite.
Anchors with duplicate key values are collapsed before the fit, so the
polynomial is never evaluated on a zero denominator, and it is used for the
first probe only. The default $a = 4$ fits a cubic; the response is
non-monotone in $a$ over $\{2,3,4,5,6,8\}$, and plain linear interpolation
($a = 2$) is the worst or near-worst choice on all three real datasets, so the
predictor does make use of curvature.

## Refinement: the Secant Step {#sec:secant}

After the first probe, every subsequent prediction uses the secant slope
between the two most recently probed positions. Writing $(i, v)$ for the
current probe and $(i', v')$ for the previous one,

\begin{equation}
m_{\mathrm{local}} = \frac{\lvert i - i' \rvert}{\lvert v - v' \rvert}
\label{eq:mlocal}
\end{equation}

in index units per key unit. A global slope over the probed bracket,

\begin{equation}
m_{\mathrm{global}} = \frac{i_{\mathrm{hi}} - i_{\mathrm{lo}}}
                           {v_{\mathrm{hi}} - v_{\mathrm{lo}}}
\label{eq:mglobal}
\end{equation}

is computed only when no local slope is available (on the first refinement
step, or when two consecutive probes return equal key values), or when the
blend weight $\alpha$ is non-zero. The two are combined as

\begin{equation}
m = \alpha\, m_{\mathrm{global}} + (1 - \alpha)\, m_{\mathrm{local}}
\label{eq:mblend}
\end{equation}

and clamped to $[m_{\mathrm{min}}, m_{\mathrm{max}}]$. The next index is
displaced from the current probe by

\begin{equation}
d = \max\bigl(1,\; \operatorname{round}(\, m \cdot \lvert \operatorname{num}(q) - v \rvert \,)\bigr)
\label{eq:displace}
\end{equation}

capped at the interval width, taken in the direction of $q$, and clamped into
$[lo, hi]$. The floor of one guarantees forward motion, so the predictor
cannot stall on a repeated index. Both \eqref{eq:mlocal} and
\eqref{eq:mglobal} read nothing: every value they need was fetched by an
earlier probe and retained. In the evaluated configuration $\alpha = 0$, so
refinement is a pure local secant method.

## The Progress Guard {#sec:guard}

A counter `cycle_count` advances on every probe that does not terminate the
search. When it reaches $C$, the guard compares the interval width now against
its width at the last checkpoint:

\begin{equation}
\mathit{reduction} = 1 - \frac{L_{\mathrm{after}}}{L_{\mathrm{before}}}
\label{eq:reduction}
\end{equation}

If $\mathit{reduction} \ge \rho$ the window is productive: the checkpoint is
reset to the current width, the counter is zeroed, and refinement continues
untouched. If $\mathit{reduction} < \rho$ the guard fires and takes a
corrective probe that does not come from the predictor: when $\beta \ge 0.5$
it bisects, and when $\beta < 0.5$ it uses a *banded* prediction, clamping the
predicted index into $[lo + \mathit{band},\, hi - \mathit{band}]$ with
$\mathit{band} = \lfloor \beta L \rfloor$, which keeps some predictive
information while still forcing a guaranteed fractional reduction. The
checkpoint is then advanced to the width the correction guarantees,

\begin{equation}
L_{\mathrm{before}} \leftarrow \max\bigl(1,\; (1 - \min(\beta, 0.5))\, L\bigr)
\label{eq:checkpoint}
\end{equation}

and the counter is zeroed. Because the evaluated configuration sets
$\beta = 0.5$, the guard always bisects there and the banded branch is
exercised only by the parameter sweeps.

One implementation detail is observable, and a reimplementation that missed it
would differ. When the guard fires, the previous probe pair $(i', v')$ used by
\eqref{eq:mlocal} is *not* updated, so the secant pair after a correction
spans the corrective probe and the probe taken *before* the one that triggered
the guard. The behaviour is inherited from the earliest version of the
algorithm and is kept because the alternative has been measured and is not
better everywhere (Section \ref{sec:guard-buys}).

![Interval width after each probe, on one query per dataset, at three window lengths. Traced out of `keyed::spc()` itself, the same function that produced every probe count in this paper, compiled with `-DSPC_TRACE`. Every run in a panel shares a predictor and a first probe and differs only in when the guard is permitted to look, so everything after probe 1 is attributable to the window alone. Each bar is one probe and its height is $\log_2$ of the interval still live after that probe: a *filled* bar is a probe at which the guard fired, a hollow one a probe where the prediction was trusted. The dotted line is $\lceil n / 2^{k} \rceil$, pure bisection. At $C = 1$ the bars sit on that reference and nearly every one is filled: the guard is intervening on 92% to 94% of probes and the predictor's output is computed and discarded, which is the degeneracy Section \ref{sec:guard-buys} measures in aggregate. At $C = 2$ the bars fall away from the reference immediately and the interval collapses in a third of the probes. No query is hand-picked: from a fixed seeded sample of 2,000 queries, restrict to those whose guard fires at least once at $C = 1$ (the subpopulation $C$ can affect at all), and take the query whose $C = 1$ probe count is the median of that subpopulation. Once $C$ exceeds the probes a query needs the guard never reaches its first checkpoint, so all thirteen swept values collapse to four distinct trajectories on `books`, three on `wiki_ts` and two on `fb`; Table \ref{tab:guard-c} carries the sweep itself.](figures/figure2_guard_mechanism.png){#fig:guard-mechanism}

Figure \ref{fig:guard-mechanism} is the one place in this paper where the
mechanism is visible instead of inferred from an aggregate, and it exposes a
degeneracy: at $C = 1$ the guard fires on almost every probe and the
predictor's output is discarded on 92% to 94% of them. The method does not
become bisection. It remains a predictive search whose surviving predictions
still help, finishing `books` in 24.58 probes against binary search's 26.85.
The reason it degenerates is \eqref{eq:checkpoint}: a corrective probe advances
the checkpoint to the width that correction guarantees, so the very next cycle
measures its progress against an already-halved baseline, reports
$\mathit{reduction} = 0$, and fires again. This is the concrete content of the
observation in Section \ref{sec:instantiation} that the family's bound at
$C = 1$ is $\lceil \log_2 n \rceil + 1$, one probe worse than binary search:
the guarantee is a halving the guard has to force, and forcing it costs one
probe more than bisecting outright. The measurement adds that the surviving
predictions are not wasted: the probes the guard leaves alone, about one in
twelve on `books`, are enough to finish ahead of bisection on average while
the guarantee stays the worse one.

A single query's probe count is also not monotone in $C$, and the trace says
why. The traced `books` query takes 10 probes at $C = 2$, 12 at $C = 3$ and 10
at $C = 4$; the $C = 3$ and $C = 4$ runs are probe-for-probe identical over
their first nine probes and differ only in whether `cycle_count` reaches $C$
there. At $C = 3$ it does, the window's reduction reads $1 - 20/26 = 23\%$
against $\rho = 0.5$, and the corrective bisection discards a prediction that
at $C = 4$ lands on the answer with the next probe. What costs probes is
therefore not the firing but where in the endgame the window boundary falls,
because \eqref{eq:reduction} is a *fractional* test: on an interval of 26 keys
a predictor making real absolute progress reads as unproductive. This is a
property of one query and not of the average, which falls monotonically across
the same three values.


## Cost Accounting {#sec:cost}

SPC uses $\Theta(1)$ auxiliary space: the interval, the bracket, the slope
scalars and the cycle counter. Nothing is built, and the array is never
modified or reordered.

Per query the array accesses are

- 2 for the entry test, with both values retained;
- $a - 2$ for the interior Lagrange anchors;
- 1 per probe, serving both the comparison and the slope value;
- 1 to test whether a duplicate precedes the hit, on every successful search,
  and $O(\log d)$ more only when one does.

so total accesses are $\mathit{probes} + a + 1$ on a successful search, plus the
duplicate run where there is one: at $a = 4$ that is the $\mathit{probes} + 5.00$
measured on `books` and `fb` in Table \ref{tab:opcounts}, and $\mathit{probes} + 6.95$ on `wiki_ts`,
which is the one evaluated dataset with substantial duplication. Keeping the
probed bracket
rather than re-reading interval endpoints is what makes this true: an
implementation that recomputes \eqref{eq:mglobal} from $A[lo]$ and $A[hi]$ each iteration
pays two further cold accesses per iteration and, at the scale evaluated
here, materially more than our reported access counts.

Reported probe counts are **decisive probes**: comparisons of $A[i]$ against
$q$ that steer the search. The two entry-test comparisons are counted as
accesses and comparisons but not as probes. Section \ref{sec:method} states how this
convention is applied uniformly across the algorithms compared.

## Parameters and the Evaluated Configuration {#sec:params}

Table \ref{tab:params} summarises the parameters. The configuration evaluated throughout
Sections \ref{sec:results} and \ref{sec:limitations} is the default of `SpcParams` with $C$ overridden, i.e.
$\alpha = 0$, $\rho = \beta = 0.5$, $a = 4$, slope clamp inactive, both optional
features off, and $C = 2$ for the headline result with $C = 3$ reported
alongside.

: SPC parameters and evaluated values. The last column is the corresponding field of `keyed::SpcParams` in `src/core/keyed-search.h`, since three of the symbols are named differently in the implementation.\label{tab:params}

| symbol | role | evaluated | field |
|---|---|---|---|
| $C$ | progress is tested once every $C$ probe cycles | 2 (and 3) | `cycle_length` |
| $\rho$ | interval reduction required over a window | 0.50 | `rho` |
| $\beta$ | slack of the corrective probe; $\ge 0.5$ bisects | 0.50 | `guard_slack` |
| $\alpha$ | weight on the global slope in \eqref{eq:mblend} | 0 | `alpha` |
| $a$ | Lagrange anchors for the first probe; degree $a - 1$ | 4 | `anchors` |
| $[m_{\mathrm{min}}, m_{\mathrm{max}}]$ | slope clamp | $[0, 10^{18}]$, inactive | `m_min`, `m_max` |
| $k$ | optional plain binary levels before interpolating | 0 (off) | `binary_prefix` |
| -- | optional pre-fitted first-probe model | off | `first_probe_model` |

Two parameters are optional extensions reported separately and disabled in
every headline measurement. A binary prefix of $k$ levels descends before
interpolating; it is evaluated in Section \ref{sec:results} as a secondary result, not as
part of the claim. A caller-supplied model may replace the Lagrange fit for
the first probe only; Section \ref{sec:limitations} reports it, including the direction trap
that the model to supply is the *inverse* of the key-generating law, since
interpolation predicts index from key.

With $\rho = \beta = 0.5$ the per-window guaranteed reduction factor is
$\max(1 - \rho,\, 1 - \beta) = 0.5$, so the bound of Section \ref{sec:analysis} instantiates to
$C \lceil \log_2 n \rceil + 1$: at $n = 2 \times 10^{8}$ that is 57 probes at $C = 2$
and 85 at $C = 3$. At $C = 1$ it is $\lceil \log_2 n \rceil + 1$, one probe *worse*
than binary search, so the family approaches the comparison-based optimum
from above and does not contain it.

**Two stated limits of the implementation, not of the algorithm.** The
evaluated code represents indices in a 32-bit signed integer, so it is valid
for $n < 2^{31}$; and it takes the magnitude of a key difference through a
signed 64-bit absolute value, so it is valid for keys below $2^{63}$. Neither
limit is a property of the method (the analysis of Section \ref{sec:analysis} is stated for all
$n$, and widening either type would change no step of the algorithm), and
neither is approached by any experiment reported here, which runs at
$n = 2 \times 10^{8}$ on unsigned 64-bit keys whose only values near $2^{64}$ are
`fb`'s padding tail, disclosed in Section \ref{sec:datasets}. The two lines carry the same
statement in the source. They are left as they are deliberately: changing
either would change the evaluated program, and every number in this paper is
measured on the program as listed.

\algorithmopen{The SPC search, as evaluated. The arguments are the sorted
array $A$, the query key $q$, the window length $C$, the reduction required
over a window $\rho$, the corrective probe's slack $\beta$, the weight on the
global slope $\alpha$ and the anchor count $a$; Section~\ref{sec:params}
gives the evaluated value of each. \texttt{Predict(i, v)} evaluates
\eqref{eq:mlocal}--\eqref{eq:displace} and performs no array accesses.}

```
SPC(A[0..n-1], q, C, rho, beta, alpha, a)
 1  if n = 0: return absent
 2  if n = 1: probe A[0]; return accordingly
 3  read v0 <- num(A[0]);     if q < A[0]: return absent;  if q = A[0]: return 0
 4  read vn <- num(A[n-1]);   if q > A[n-1]: return absent
 5  (i_lo, v_lo) <- (0, v0);  (i_hi, v_hi) <- (n-1, vn)        // probed bracket
 6  (lo, hi) <- (0, n-1)
 7  i <- Lagrange prediction (1) through a anchors, reusing A[0], A[n-1]
 8  L_before <- hi - lo + 1;  cycle_count <- 0;  (i', v') <- undefined
 9  while lo <= hi:
10      read v <- num(A[i]);  c <- compare(A[i], q)                // one access
11      if c = 0: return first_occurrence(A, q, i)
12      if c < 0: lo <- i + 1; (i_lo, v_lo) <- (i, v)         // free lower bound
13      else:     hi <- i - 1; (i_hi, v_hi) <- (i, v)         // free upper bound
14      if lo > hi: return absent
15      cycle_count <- cycle_count + 1
16      if cycle_count >= C:
17          L_after <- hi - lo + 1
18          if 1 - L_after / L_before < rho:                       // guard fires
19              if beta >= 0.5: i <- lo + (hi - lo)/2
20              else:           i <- clamp(Predict(i, v), lo + beta*L, hi - beta*L)
21              L_before <- max(1, (1 - min(beta, 0.5)) * (hi - lo + 1))
22              cycle_count <- 0
23              continue                             // (i', v') left unchanged
24          L_before <- L_after;  cycle_count <- 0
25      i_next <- Predict(i, v)                                 // (2)-(5), no reads
26      (i', v') <- (i, v);  i <- i_next
27  return absent
```

\algorithmclose

## The Search as a Flow Diagram {#sec:flowchart}

Algorithm 1 is the normative statement of the search, and Figure
\ref{fig:flowchart} gives the same procedure as control flow. A listing hides
two things the diagram shows: that one probe serves the comparison, the
bracket and the slope, and that a firing returns to the loop test without
predicting. The diagram is drawn from `src/core/keyed-search.h`, and
`make flowchart` fails the build if a constant it prints, or any of the four
code shapes it depicts, has moved, so it cannot drift away from the
implementation the paper evaluates.

![The search of Algorithm 1 as a flow diagram. Heavy outline marks the loop's
only array access, and the heavy dashed edge is the guard's return to the loop
test. The artifact has the same drawing at full size, with nine numbered
notes, as `figures/supplement/spc-flowchart.pdf`.](figures/figure3_flowchart.png){#fig:flowchart}

The configuration drawn is the evaluated one of Section \ref{sec:params}:
$C = 2$, the headline, or $3$; $\rho = 0.5$; $\beta = 0.5$; $\alpha = 0$, so
the prediction is the pure secant and there is no blend to draw; and $A = 4$
Lagrange anchors, used for the first probe only. The slope clamp
$[0, 10^{18}]$ is inert and is not drawn as a step. Paths the published
configuration disables are not drawn, because drawing them would depict six
algorithms at once: the binary prefix, a caller-supplied first-probe model,
the prefetch variants, the checkpoint and secant ablations, the slope blend,
and the band-limited corrective probe, which is unreachable at $\beta = 0.5$.

The cost accounting of Section \ref{sec:cost} is visible in the shapes. Entry
spends 2 reads and 2 comparisons and keeps both endpoint values, which is why
the bracket boxes need no read of their own; the first prediction spends 2
further reads on its interior anchors; and the loop's single array access is
the heavily outlined probe box, so reads come to probes plus four. The predict
region reads nothing at all, because every value it uses was fetched by a
probe already paid for.

When a window fails the progress test, \eqref{eq:checkpoint} advances the
checkpoint to the width the corrective probe *guarantees* rather than the
width it achieves, and $(i', v')$ is left unchanged, so the next secant spans
the correction and the probe before the trigger. Control returns to the loop
test with the prediction step skipped, which is the dashed edge. Section
\ref{sec:guard-buys} measures what that costs at $C = 1$, where the guard
fires on 92 to 94% of probes and the trajectory is bisection.

# Worst-Case Analysis {#sec:analysis}

The bound proved here is a property of the guard alone. It makes no assumption
about the predictor: the Lagrange seed and the secant step may be arbitrarily
inaccurate, adversarially chosen, or replaced wholesale, and the bound is
unchanged. This is the sense in which SPC separates prediction from guarantee,
and it is what makes an optional caller-supplied predictor safe to offer at
all. Throughout, $L = hi - lo + 1$ denotes the width of the live interval, and
a *window* is a maximal run of $C$ probes between two consecutive guard
checkpoints. Define the per-window shrink factor

\begin{equation}
s = \max\bigl(\, 1 - \rho,\; 1 - \min(\beta, 1/2) \,\bigr)
\label{eq:shrink}
\end{equation}

## The Guarantee of a Single Window {#sec:single-window}

\lemmaopen
Let $W_t$ be the value of the checkpoint width $L_{\mathrm{before}}$ at the
start of window $t$. Then $W_{t+1} \le s W_t$.
\lemmaclose

\proofopen
Let $L$ be the interval width when the checkpoint at the end of
window $t$ is evaluated. The interval never grows, so $L \le W_t$. Two cases
arise.

*Case 1: the window is productive,* $1 - L / W_t \ge \rho$. Then the checkpoint
advances to $W_{t+1} = L \le (1 - \rho) W_t \le s W_t$.

*Case 2: the guard fires,* $1 - L / W_t < \rho$. The guard places the next
probe at an index $p$ that does not come from the predictor, and advances the
checkpoint to $W_{t+1} = (1 - \min(\beta, 1/2))\, L$ by \eqref{eq:checkpoint}. It suffices to show
that after $A[p]$ is probed the surviving interval has width at most
$(1 - \min(\beta, 1/2))\, L$, since then $W_{t+1}$ is a valid bound on it and
$W_{t+1} \le (1 - \min(\beta, 1/2))\, W_t \le s W_t$.

\quad{} *Sub-case $\beta \ge 1/2$:* $p = lo + \lfloor (hi - lo)/2 \rfloor$. The
surviving interval is either $[lo, p-1]$, of width $\lfloor (L-1)/2 \rfloor$, or
$[p+1, hi]$, of width $\lceil (L-1)/2 \rceil$. Both are at most $L/2$, and
$1 - \min(\beta, 1/2) = 1/2$.

\quad{} *Sub-case $\beta < 1/2$:* $p$ is clamped into
$[lo + \mathit{band},\, hi - \mathit{band}]$ with $\mathit{band} = \lfloor \beta L \rfloor$. Hence
$p - lo \le L - 1 - \mathit{band}$ and $hi - p \le L - 1 - \mathit{band}$, so the surviving width
is at most $L - 1 - \mathit{band} \le (1 - \beta) L$, using $\mathit{band} \ge \beta L - 1$.
\proofclose

The band in the second sub-case is non-empty only when
$lo + \mathit{band} \le hi - \mathit{band}$. For narrower intervals the
implementation bisects instead, which satisfies the same inequality since
$1/2 \le 1 - \beta$ whenever $\beta < 1/2$, so Lemma 1 holds for every
parameter setting with no small-interval exception. The $\max(1, \cdot)$ clamp
in \eqref{eq:checkpoint} does not weaken it: what is stored is the integer
$\max(1, \lfloor (1 - \min(\beta,1/2))\, L \rfloor)$, and truncation is a floor,
so for every $L \ge 2$ the stored checkpoint is at most the idealised one. The
clamp binds only at $L = 1$, and Theorem 1 iterates the lemma only until the
first checkpoint with $W \le 1$, so it cannot postpone the stopping condition.

## The Bound {#sec:bound}

\theoremopen
For every sorted array of $n \ge 1$ keys, every query $q$, every
predictor, and every $C \ge 1$, $\rho \in (0,1]$ and $\beta \in (0,1]$, SPC as
specified in Section \ref{sec:guard} with the optional binary prefix disabled ($k = 0$; the
hybrid's bound is stated in Section \ref{sec:prefix}), in particular with the corrective
probe bisecting
whenever the band $[lo + \mathit{band},\, hi - \mathit{band}]$ is empty, that is whenever
$L < 1/(1 - 2\beta)$, terminates after at most

\begin{equation}
C \left\lceil \frac{\log_2 n}{\log_2 (1/s)} \right\rceil + 1
\label{eq:bound}
\end{equation}

probes, with $s$ as in \eqref{eq:shrink}.
\theoremclose

\proofopen
Put $T = \lceil \log_2 n / \log_2(1/s) \rceil$. Three properties of the loop are
used below, because the integer arithmetic of \eqref{eq:checkpoint} is what
decides the last probe.

\quad{} **(P1) Every probe eliminates its own index.** A probe index is clamped
into $[lo, hi]$, by the clamp of \eqref{eq:displace} for a predictor probe and by
the band or the bisection of Algorithm 1, lines 19--20, for a corrective one.
Lines 12--13 then move $lo$ above it or $hi$ below it. So every probe
reduces $L$ by at least one, and *a probe taken when $L = 1$ ends the search*:
either it reports equality at line 11, or line 14 finds $lo > hi$ and returns
absent.

\quad{} **(P2) From the first probe of a window onward, the live width is at most
that window's checkpoint.** On the productive path, line 24 stores
$W_{t+1} = L$, the live width itself. On the firing path, line 21 stores the integer
$W_{t+1} = \max(1, \lfloor (1 - \min(\beta,1/2))\, L \rfloor)$ and the corrective probe
is the first probe of window $t+1$; the sub-cases of Lemma 1 bound the width
surviving that probe by $\lceil (L-1)/2 \rceil = \lfloor L/2 \rfloor$ when $\beta \ge 1/2$ and
by $L - 1 - \lfloor \beta L \rfloor$ otherwise, and each is at most the stored integer.
So on that path the width is at most $W_{t+1}$ *once the corrective probe has
resolved*, and not necessarily before it.

\quad{} **(P3) $W_t$ is a positive integer and $s \ge 1/2$.** The first holds by the
clamp in \eqref{eq:checkpoint} and because line 24 stores a width; the second because
$1 - \min(\beta, 1/2) \ge 1/2$ for every $\beta$.

Iterating Lemma 1 from $W_1 = n$ gives $W_{t+1} \le s^{t} n$. From
$T \ge \log_2 n / \log_2(1/s)$ we obtain $(1/s)^{T} \ge n$, and hence both
$W_{T+1} \le s^{T} n \le 1$ and $W_{T} \le s^{T-1} n \le 1/s \le 2$. By (P3),
$W_T \in \{1, 2\}$. The value 2 requires $s = 1/2$ (which forces
$\rho \ge 1/2$ and $\beta \ge 1/2$, so that the corrective probe bisects)
together with $n \ge 2^{T}$, which under $T = \lceil \log_2 n \rceil$ leaves
only $n = 2^{T}$. Windows $1$ through $T$ contain at most $CT$ probes, so it
suffices to show that the search ends by probe $CT + 1$.

*Case 1: $W_T = 1$.* By (P2) the live width is at most one from the first probe
of window $T$ onward. If window $T-1$ was productive, that probe, number
$C(T-1) + 1$, is itself taken at $L \le 1$ and ends the search by (P1). If
window $T-1$ fired, that probe is the corrective one and leaves $L \le W_T = 1$,
so the next probe ends the search by (P1); it is number $C(T-1) + 2$, which is
at most $CT + 1$ for every $C \ge 1$.

*Case 2: $s = 1/2$, $n = 2^{T}$, $W_T = 2$.* Let $L_t$ denote the live width at
the checkpoint closing window $t$, so $L_T \le W_T = 2$ by (P2). If $L_T \le 1$,
the probe following that checkpoint ends the search by (P1). Two
possibilities remain.

\quad{} If $C \ge 2$, window $T$ holds at least one probe after its first, so
(P1) applied to those probes gives $L_T \le W_T - (C-1) \le 1$. Only the
$C - 1$ probes *after* a window's first one may be charged against that
window's checkpoint, because of (P2), which is why this step yields nothing at
$C = 1$.

\quad{} If $C = 1$, every window holds exactly one probe and the remaining
possibility is $L_T = W_T = 2$. It cannot occur. Suppose $L_t = W_t$ for some
window $t$. By (P1) the live width at the start of window $t$ is at least
$W_t + 1$, which by (P2) excludes a productive window $t-1$, so window $t-1$
fired and $W_t = \max(1, \lfloor L_{t-1}/2 \rfloor)$.
Since $W_T = 2 = n/2^{T-1}$ while $W_{t+1} \le W_t / 2$, every step of the chain is
an exact halving: $W_t = 2^{T-t+1}$ for $t \le T$, each of them even. Then
$\lfloor L_{t-1}/2 \rfloor = W_{t-1}/2$ forces $L_{t-1} \ge W_{t-1}$, while (P2) gives
$L_{t-1} \le W_{t-1}$; hence $L_{t-1} = W_{t-1}$, the same situation one
window earlier. Descending to the first window yields $L_1 = W_1$. But window 1
begins at the live width $n = W_1$ exactly, with no earlier window to
have fired, so (P1) gives $L_1 \le n - 1 < W_1$, a contradiction.

In every case the search ends by probe $CT + 1$.
\proofclose

When the guard fires, the corrective probe is the *first probe of window
$t+1$*, not a probe appended to window $t$, and the checkpoint
\eqref{eq:checkpoint} stores at that moment is a width the correction
guarantees rather than one already attained. That distinction is load-bearing
twice, and property (P2) discharges both. A window's checkpoint may bound the
widths that window's own probes achieve only from its *second* probe onward,
so the strengthening available is $L_t \le W_t - (C-1)$ and not $W_t - C$; at
$C = 1$ it vanishes, which is why that case is argued structurally. And if the
last window ends in a firing, the probe that realises $W_{T+1} \le 1$ lies in
window $T+1$, for which \eqref{eq:bound} has room for exactly one probe. Case 2
is where that room is shown to suffice, and the configuration it isolates is
not a corner in which the bound fails: it is the configuration in which the
accounting has no slack, and the final probe is the one the $+1$ pays for.

\corollaryopen{comparisons}
Under the hypotheses of Theorem 1, SPC performs
at most $C \lceil \log_2 n / \log_2(1/s) \rceil + 1 + 2 + O(\log d)$ three-way key
comparisons, where $d$ is the multiplicity of $q$ in $A$.
\corollaryclose

\proofopen
The probe loop performs exactly one comparison per probe, and probes
are bounded by \eqref{eq:bound}. The entry test performs at most two
comparisons. First-occurrence resolution runs only when $A[i] = q$ and a
duplicate precedes index $i$, and is a doubling search followed by a bisection
over the duplicate run: $O(\log d)$ comparisons. Nothing else compares: the
Lagrange anchors and the secant arithmetic reuse values that earlier probes
already fetched.
\proofclose

\remarkopen{what makes a \emph{conditional} guard harder to bound}
The shape of
\eqref{eq:bound} invites a one-line derivation (halve at least once every $C$ probes,
therefore $C \lceil \log_2 n \rceil$), and that derivation does not apply here. It is
the correct argument for Willard's rule III [@doi:10.1137/0214071], whose
correction is *unconditional*: a bisection taken on every third iteration
halves the interval on every third iteration, and $3 \lceil \log_2 n \rceil$ follows
without further analysis. The same is true of Santoro & Sidney
[@Santoro_1985] and Interpolated Binary Search [@MOHAMMED20211072].

SPC's guard is *conditional*. It fires only when a window has failed its
progress test, so in the common case (which Table \ref{tab:guard-c} shows is
the overwhelming case) a window delivers *no* halving at all, and the naive
argument has nothing to charge the logarithm against. What supplies the bound
instead is that progress is charged against a *stored guaranteed width*
rather than an achieved one. The two cases of Lemma 1 both yield
$W_{t+1} \le s W_t$ for different reasons: when the guard stays silent the
progress test has itself certified $L \le (1 - \rho) W_t$, so the test is the
certificate; when it fires, the checkpoint advances to the width the
corrective probe guarantees. A conditional guard is therefore bounded not
because every window halves, but because every window either makes measured
progress or is forced to. That substitution is what this section contributes
over the unconditional case, and it is also why
$s = \max(1 - \rho,\, 1 - \beta)$ carries two parameters where Willard's
carries none.
\remarkclose


## The \texorpdfstring{$+1$}{+1} Is Load-Bearing {#sec:plus-one}

The final term is not a rounding courtesy. The recurrence counts the windows
needed to drive the interval *below one element*; the element that survives
has not yet been compared against $q$, and SPC still probes it. Omitting the
term makes the bound false at its tightest setting: at $C = 1$ the shorter
form claims $\lceil \log_2 n \rceil$ probes, and `guard-ablation` measures 29 probes
against that stated 28 on 7--12% of queries across all three datasets. No
configuration reported in this paper ever breached either form, so no
measurement changes, but a bound demonstrably violated on one eighth of
queries is a different kind of error from a bound stated one probe loose.

## The Analysis Cannot Yield Better Than \texorpdfstring{$1/2$}{1/2} per Window {#sec:half-limit}

What follows is a statement about the *analysis*, not about the algorithm. It
says that no setting of the parameters makes \eqref{eq:bound} smaller than
$C \lceil \log_2 n \rceil + 1$; it does not say that any input forces SPC to
spend that many probes. Because the corrective probe is a bisection whenever
$\beta \ge 1/2$, the term $1 - \min(\beta, 1/2)$ in \eqref{eq:shrink} never
falls below $1/2$, so $s \ge 1/2$ and $\log_2(1/s) \le 1$ for every parameter
setting. Raising $\rho$ above $1/2$ therefore buys nothing in the worst case:
a demanding progress requirement tightens *productive* windows, but the worst
case is governed by windows that fail the requirement, and those are limited
by what the corrective probe can guarantee, which is one halving. Lowering
either parameter below $1/2$ can only loosen the bound: $\beta < 1/2$ weakens
the correction, and $\rho < 1/2$ leaves $1 - \rho$ above $1/2$, so productive
windows become the binding case. The tightest bound the family admits is
attained exactly when $\beta \ge 1/2$ and $\rho \ge 1/2$, which the evaluated
configuration satisfies with equality on both.

Whether the bound is attained is open. We have no matching lower bound, so
Theorem 1 is an upper bound and not a characterisation. What we can report is
how close measured behaviour comes to it, and the answer depends on $C$. At
$C = 3$ the bound is nearly attained: the worst single query over 150,000 real
queries, on `fb`, reaches 76 probes against a bound of 85, and the adversarial
plateau of Section \ref{sec:utilisation} reaches 89% of its bound at
$n = 2 \times 10^{8}$ with its probe count still growing in $n$. At $C = 2$ the
same construction is asymptotically free (a constant 12 probes for every
$n \ge 500$, falling to 21% of the bound), so for the configuration this paper
leads with, no known input comes near the bound as $n$ grows.

## Instantiation {#sec:instantiation}

At $\rho = \beta = 1/2$ we have $s = 1/2$, so \eqref{eq:bound} becomes
$C \lceil \log_2 n \rceil + 1$.

: Worst-case probes at $n = 2 \times 10^{8}$, where $\lceil \log_2 n \rceil = 28$, at $\rho = \beta = 1/2$.\label{tab:bound-c}

| $C$ | bound \eqref{eq:bound} | note |
|---:|---:|---|
| 1 | 29 | one probe *worse* than binary search |
| **2** | **57** | the evaluated headline; matches IBS 2021 exactly |
| 3 | 85 | reported alongside |
| 4 | 113 | |

The $C = 1$ row carries a structural point. The family approaches the
comparison-based optimum from above and does not contain binary search: at the
setting where the guard intervenes most aggressively it still costs one probe
more than bisection, because the guard is layered on top of a predictive step
rather than replacing it. Any claim that a per-iteration-guarded interpolation
search *is* SPC at $C = 1$ is therefore an analogy about mechanism, not an
identity. The bound is linear in $C$, which is the trade-off this paper
measures: $C$ buys fewer expected probes at a proportionally looser worst
case.

# Experimental Methodology {#sec:method}

## Artifact and Reproducibility {#sec:artifact}

Every quantitative claim here is regenerated by a named `make` target in the
accompanying artifact, and no number is quoted from prose. The artifact carries
the evaluated implementation, all competing implementations, the dataset fetch
and integrity-check scripts, the supplementary tables this section refers to,
and `results/README.md`, an index naming for each published figure the one file
it comes from and marking those files that are *not* authoritative.
Appendix \ref{app:provenance} maps every table and figure to the file and
target that produce it. One rule governs all of it: no ratio crosses harnesses,
because a per-probe cost formed by dividing a time from one harness by a probe
count from another measures nothing. The SOSD key sets are public and are not
redistributed; the fetch scripts verify them against published checksums.

<!-- BEFORE SUBMISSION: insert the public repository URL and an archival DOI
     (Zenodo or figshare) in the sentence above. The TALG Empirical Track
     requires "a link to a repository where the empirical claims and
     experimental results can be verified independently", and that
     verification is part of the reviewing process. There is currently no git
     remote configured on this working tree, so no URL could be filled in
     automatically. This is the one submission blocker left in the paper. -->

## Datasets and Queries {#sec:datasets}

The headline tables use three real-key SOSD datasets [@kipf2019sosd],
[@10.14778/3421424.3421425]: `books`, `wiki_ts` and `fb`, chosen for their
spread of gap regularity. Three further distributions run at the same protocol
in companion harnesses that write their own files, and their tables are in the
supplement: `osm_cellids`, evaluated over its first $1.6 \times 10^{8}$ keys as
a prefix rather than a sample, and the synthetic `uniform` and `lognormal` on
which the rivals of Section \ref{sec:prior-triggered} were originally analysed.
`osm_cellids` is the hardest case for a predictive method and the result on it
is negative, which is why it is reported.

`fb` needs one disclosure, and it is a property of the benchmark rather than of
our methods. The file declares $2 \times 10^{8}$ keys, but its last nine
entries form a linear ramp of constant gap
$2.0495 \times 10^{18} \approx 2^{64}/9$ terminating at $2^{64} - 1$, in a file
whose median gap is 24. We therefore evaluate `fb` over its
$n = 199{,}999{,}991$ real keys, which leaves $\lceil \log_2 n \rceil$ at 28 and
removes no key any query targets. The ramp is not neutral: a predictor takes
its global slope from the entry bounds, so including it costs SPC 24.36 mean
probes at $C = 2$ against 20.75 on the real keys, and 25.51 against 20.20 at
$C = 3$, while binary search is unmoved at 26.66 either way
(`fb-padding-probe`). That tax falls on every method that uses a key's value
and on none that does not.

How keys occupy their range is what makes the three a spread. Normalising to
$u = (\mathit{key} - \mathit{min})/(\mathit{max} - \mathit{min})$, the median
key sits at $u = 0.0585$ on `books` and $u = 0.819$ on `wiki_ts`, while on `fb`
99% of keys lie below $u = 6.8 \times 10^{-5}$ (`model-family-sweep`). That is
the structural reason `fb` defeats linear interpolation.

Query protocol is not uniform across harnesses; counts, absent-key fractions
and seeds are tabulated per harness in the supplement. Every harness draws
uniformly at random from the array, counts run from 2,000 to 200,000, and the
two guard harnesses mix in 30% absent keys because guard behaviour is what they
measure. No harness seeds from a clock, a process id or the environment, so no
run depends on when it was started. Querying only present keys is the harder
setting for a bounded method, but only for one kind of absent query: one
outside the array's range is resolved by the entry test at two reads, while one
inside it costs essentially what locating its neighbour costs under
first-occurrence semantics. We claim no saving for the in-range case. The
expected answer is computed with `std::lower_bound` on every query, so
duplicate handling cannot silently differ between algorithms.

The method count used in the Abstract is fixed here, since no single table
shows all of it. The `family-comparison` harness runs twelve methods besides
SPC. Ten are the published alternatives the claim is measured against: binary
search as `std::lower_bound`; unguarded interpolation search
[@10.1147/rd.12.0130]; Santoro & Sidney 1985 [@Santoro_1985]; Willard 1985
[@doi:10.1137/0214071]; Adaptive Search 2015 [@BONASERA2015128]; SIP 2019 and
TIP 2019 [@10.1145/3299869.3300075], each swept over six guard sizes; IBS 2021
[@MOHAMMED20211072]; IOBS 2024 [@math12091394]; and ITP 2026
[@OLIVEIRA2026103719]. The other two are not further methods: branch-free
binary search is the first of the ten in a second implementation, reported
separately because it is the stronger baseline on time and the weaker on
comparisons, and Interpolation-Sequential is folklore rather than a published
method.

## What Is Counted {#sec:counted}

Probes are decisive probes: comparisons of an array element against the query
that steer the search. Reads are all array subscripts, including the cheap
numeric reads an interpolating method needs for its slope. Both are counted,
because the two diverge sharply for this family (Section \ref{sec:cost}).
Counting accesses rather than comparisons is also the metric in which the
difficulty of this problem is settled: the optimal time–space trade-offs for
predecessor search are cell-probe results [@10.1145/1132516.1132551], charging
the number of memory cells read with computation on them free. A probe in the
sense above is one such access, so the tabulated quantity is what the lower
bounds speak about and what Theorem 1 bounds, and it is the metric
interpolation search was introduced for [@10.1147/rd.12.0130]. Probe accounting
runs through one shared instrumented helper for SPC, binary search, Santoro &
Sidney, Willard, Adaptive Search, IBS and IOBS, so no method is measured
through its own counter.

ITP is the exception and its probe column is not commensurable: its own
first-occurrence resolver charges the duplicate-resolution walk to probes where
the shared helper charges it to comparisons and reads, so wherever duplicate
runs are long its probe mean is inflated by work the others do not report.
Neither its probes nor its reads are quoted anywhere here, and it is absent
from the matched-bound comparison the central claim rests on. One asymmetry is
deliberate and runs against us: binary search is not charged an entry-bounds
test, because interpolating methods read $A[0]$ and $A[n-1]$ where a real
`lower_bound` never touches them, and charging it two cache misses it would
never pay would have flattered every method here.

## Correctness and Bound Verification {#sec:correctness}

Correctness is not assumed from the probe counts. A separate suite checks every
algorithm against `std::lower_bound` over seven adversarial key shapes
(uniform, heavy-duplicate, quadratic, exponential, all-equal, tiny, and
*cliff*, a single colossal gap at the top of the range) for 168,000 checks with zero
wrong answers and zero bound breaches, and the minimum-comparison rewrite
behind Section \ref{sec:crossover} carries a further 196,268 checks over 49
shapes with zero failures. The bound of Theorem 1 is evaluated per query and
asserted at run time in every harness that runs SPC, so one violating query
anywhere would fail that run. Unguarded interpolation search is capped at 1,000
probes following [@OLIVEIRA2026103719]; a capped query is a refusal to finish
rather than a wrong answer, so every mean reported for it is a lower bound on
its true cost and is quoted with its cap-hit count.

Correct answers are not a faithful port, and the real datasets cannot test the
difference, because no published analysis predicts a probe count for `books`.
The `uniform` set does predict one, $\lg\lg n = 4.79$ at $n = 2 \times 10^{8}$
[@10.1145/359545.359557], so every baseline is set against a number its own
paper states and measured there; the table is in the supplement. Nine of the
ten land where their paper says. Willard's SIMPLE.RETRIEVE does not: it reads
26.64 probes on uniform keys against binary search's 26.65, where the analysis
claims $\log\log N$. A separate harness reproduces our port query for query at
his $\theta = \varphi = 1$ instantiation, which excludes a miscoding of his
three cut rules, and locates the cause in the relaxation term rather than the
predictor: the interpolation estimate lands within 0.0185 of the live interval
of the answer while the probe actually taken lands 0.2351 away. Scaling
$\theta$ down recovers 11.43 probes from 26.64, a $2.33\times$ reduction with
every query still answered correctly, and no $\theta$ reaches $\lg\lg n$. Every
table here keeps his published instantiation, because any other value is a
variant of a method rather than that method; the disclosure is therefore
quantified rather than open.

## Timing Methodology {#sec:timing}

Five confounds were measured rather than assumed and are tabulated with their
remedies in the supplement: boost and thermal drift, hybrid core topology,
algorithm-major loop order, dangling lambda captures in the sweep closures, and
huge-page fragmentation. The probe counts are unaffected by all five. The host
is a 15 W Intel i5-1235U, held at 1300 MHz through ten seconds of sustained
load under `intel_pstate` with `no_turbo = 1` and the `performance` governor,
pinned with `taskset -c 0`. Unpinned, identical code measured 279 ns fresh and
415 ns after sustained load. Every timing figure here was produced pinned; the
one exception is the cross-platform AMD check of Section \ref{sec:wallclock},
which ran on a third party's machine, and from it we quote only ratios computed
inside a single run.

Huge-page fragmentation is the confound a reproduction is most likely to miss,
because no CPU-side check detects it. Each harness prints the cost of one
iteration of the serial dependent chain that simulates an expensive comparison,
and a correctly pinned host holds it at 3.09 ns to within 0.6%; that figure
detects clock faults and is blind to memory-system ones, because the chain
performs no memory traffic. On a host whose frequencies, `intel_pstate`
settings and thermal counters were all nominal, and whose calibration read
3.088–3.102 ns, searches over the 1.6 GB array ran 13–16% slower than on the
host reported here, because only 76% of the array could be backed by huge
pages. The effect is uniform across methods, so every ratio survives it and no
absolute threshold does. Reproducing the nanosecond figures of
Section \ref{sec:crossover} needs a freshly booted machine and a check we state
rather than assume: a 1.6 GB allocation should raise `AnonHugePages` by its
full size.

A single run is insufficient for wall clock. Three identically pinned runs of
one binary disagreed by up to 10.9%, concentrated entirely in methods whose
advantage is cache reuse, against 0.1–4.2% for every predictive method. Over
ten runs that range is 1.8% with an interquartile range of 0.2%, so the 10.9%
was one outlier and not instability, but three runs also biased the median,
giving 1261 ns against a ten-run median of 1208, because one outlier of three
moves the middle. All wall-clock figures here are medians of pinned runs with
no compilation immediately preceding the first; `family-comparison` and the
zero-cost row of `keyed-crossover` are medians of ten with interquartile ranges
printed beside them, and `eytzinger-baseline` remains a median of three, so its
last digit should be read as provisional.

## Which Harness Owns Which Number {#sec:harness-ownership}

Two harnesses measure probe counts over different query sets and so disagree
slightly: SPC at $C = 2$ on `books` is 11.68 probes in one and 11.59 in the
other, and both are correct. Each table here is drawn from a single harness,
named in its caption, and no figure combines harnesses. Probe columns are
deterministic across runs of the same binary, so only wall-clock columns need
the repeated-run protocol above.

Eytzinger-layout search is measured separately rather than inside the
predictive-family comparison: at this $n$ it costs 2.40 GB of auxiliary space
and a build phase of 1626–1676 ms, placing it outside the constant-space,
no-build class the comparison is scoped to. It is among the fastest methods
measured anywhere in this work and Section \ref{sec:limitations} says so
plainly; the axes that separate it from SPC are the absence of a build phase
and an unmodified array, not space, since a cache-efficient layout can be built
in place [@Berney_2022].

All binaries use `g++ -std=c++17 -Wall -Wextra -O3 -march=native`, with g++
(Debian 16.2.0-4) 16.2.0 on Linux 7.2.15 (x86-64). No result file records a
compiler version, so this is the toolchain installed on the measurement host
rather than a value recoverable from a published file, and the artifact also
carries a portable `-march=x86-64-v3` configuration. SIP's global slope and
Willard's key normalisation are computed once per dataset outside every timed
region, as their authors intend. Rebuilding everything under clang 21.1.8 at
identical flags leaves all 120 rows of the operation-count comparison unchanged
and puts SPC at $C = 2$ within 5% of its g++ time on all three datasets. Two
routines do move: SPC at $C = 3$ is 1.39 to 1.54 times slower under clang, and
the branch-free binary search this paper normalises against is roughly twice as
slow under clang, where it loses to an ordinary binary search, so which binary
search is fastest is itself a property of the compiler. Against the fastest
binary search in the same sweep, SPC at $C = 2$ is 3.13 to 4.61 times slower
under g++ and 1.72 to 2.60 times slower under clang, so the figures reported
here are the less favourable of the two. Only ratios formed inside one sweep
are quoted for this check, because those sweeps ran on a host whose huge-page
backing had degraded.

# Results {#sec:results}

## Probes at a Matched Worst Case {#sec:probes}

The comparison the claim rests on holds the worst-case bound fixed and measures
probes. At $C = 2$ SPC's bound is $2 \lceil \log_2 n \rceil + 1 = 57$, which
coincides exactly with that of Interpolated Binary Search [@MOHAMMED20211072]
and sits one probe above Adaptive Search's $2 \lceil \log_2 n \rceil = 56$
[@BONASERA2015128]. Table \ref{tab:opcounts} is `family-comparison`'s probe and
read columns, which are run-invariant.

: Operation counts per query at a matched bound, $n = 2 \times 10^{8}$ (`fb`: $n = 199{,}999{,}991$, Section \ref{sec:datasets}). Cells are `probes / reads`, both columns of the same file, 50,000 present-key queries, zero wrong answers. The lower block carries no worst-case bound, and a bracketed percentage is the share of queries abandoned at the 1,000-probe cap, which makes that mean a *lower bound* on the true cost rather than an estimate of it.\label{tab:opcounts}

| method | bound | books | wiki_ts | fb |
|---|---:|---:|---:|---:|
| **SPC (C = 2)** | **57** | **11.59 / 16.59** | **12.66 / 19.61** | **20.86 / 25.86** |
| IBS 2021 | 57 | 17.58 / 22.58 | 17.44 / 24.19 | 26.88 / 31.88 |
| Adaptive Search 2015 | 56 | 23.38 / 28.38 | 16.68 / 23.43 | 27.68 / 32.68 |
| *ratio to the stronger rival, probes* | | **1.52x** | **1.32x** | **1.29x** |
| *ratio to the stronger rival, reads* | | **1.36x** | **1.19x** | **1.23x** |
| interpolation, unguarded | none | 230.09 / 235.09 (0.3%) | 67.57 / 75.71 (0.0%) | 1000.00 / 1004.00 (100.0%) |
| SIP 2019, $\mathit{guard} = 4$ | none | 135.00 / 221.19 (1.3%) | 106.32 / 141.23 (6.5%) | 1000.00 / 2000.49 (100.0%) |
| TIP 2019, $\mathit{guard} = 4$ | none | 9.68 / 33.83 (none) | 8.65 / 35.96 (0.0%) | 23.46 / 61.03 (none) |

SPC needs fewer probes than every bounded competitor at a matched worst case,
on every dataset, by 1.29x to 1.52x. The stronger rival is not the same on all
three (IBS on `books` and `fb`, Adaptive Search on `wiki_ts`), and the ratio
is taken against whichever is stronger, so the margin is the conservative one.
Repeating the harness across five query seeds moves that ratio by 0.20 to 0.51
per cent of its mean, giving 95 per cent intervals of $[1.511, 1.518]$,
$[1.315, 1.318]$ and $[1.287, 1.292]$ (Student's *t*, five seeds), so the
advantage is not an artefact of one query draw. Within a run SPC's probe count
per query has a median of 10–11 on `books`, 12 on `wiki_ts` and 20 on `fb`, a
99th percentile of 30–31, 27 and 37–38, and a maximum over 50,000 queries of
43–45, 40–43 and 49–53, each taken at nearest rank so every figure is a count
some query actually incurred. Those maxima stay under the bound of 57. They are
probe-count tails and not latency tails: the per-query time distribution is not
measured here, and the interquartile ranges attached to the wall-clock tables
are between-run host variance, not query-to-query spread.

Reads are reported as well as probes, because SPC pays four array accesses
before its first probe (two for the entry test, two for the interior Lagrange
anchors of \eqref{eq:lagrange}), plus one to test the left neighbour of a hit.
Those are a fixed cost bisection does not pay, and they shrink the margin to
1.36x, 1.19x and 1.23x against the same rival. The ordering is unchanged, but a
caller whose cost is dominated by cache misses rather than comparisons should
read that column. Comparisons tell the same story against the stronger of the
two binary searches: in `keyed-crossover-branchless`, a different query set
from the table's, SPC at $C = 2$ performs 14.61 comparisons per query on
`books` against branch-free binary search's 29.00, `std::lower_bound`'s 27.65
and Santoro & Sidney's 24.07 (1.98x, 1.89x and 1.65x fewer), and 1.65x on
`wiki_ts` and 1.22x on `fb` against branch-free binary. That baseline costs
more comparisons than `std::lower_bound` while running faster because it has no
early exit on equality, so its loop always runs $\lceil \log_2 n \rceil$
iterations at exactly one comparison per probe; in exchange it mispredicts no
branch and needs no duplicate walk. Choosing it does two opposing things and we
report both: it raises the cost at which SPC overtakes it in time
(Section \ref{sec:crossover}) and it widens SPC's comparison advantage from
1.89x to 1.98x. The margin is modest in all three metrics. This is a
constant-factor improvement, not a change of complexity class.

The unbounded methods are in the same table because
Section \ref{sec:prior-triggered} argues from how they behave on real data.
SIP needs 135 probes per query on `books` at $\mathit{guard} = 4$ and reaches
the cap on every `fb` query, as unguarded interpolation does. The same paper's
TIP fixes the probe count (9.68 on `books`, fewer than SPC's 11.59) and pays
for it in reads, 33.83 against 16.59, which is the sequential scan appearing in
the metric that counts accesses rather than comparisons. Neither carries a
worst-case bound, so neither is a candidate for the matched-bound comparison.

![Probes per search on the three real datasets at the matched bound of $C = 2$, from `family-comparison`, the same harness, query set and configuration as Table \ref{tab:opcounts}, so every marker reproduces its table cell. The horizontal axis is the worst-case bound each method proves, so a marker's position carries both what it costs and what it guarantees; SPC is the black circle. TIP 2019 at $\mathit{guard} = 4$ sits in a separate `none` column rather than on the scale, because it carries no bound at all and placing it among the bounded rivals would assert the equivalence Section \ref{sec:prior-triggered} denies. A hollow marker with an upward arrow is a mean that includes queries abandoned at the 1,000-probe cap and is therefore a *lower bound* on the true cost rather than an estimate of it, the arrow being the direction the true value lies in; TIP's `wiki_ts` value carries one because the result file prints a rounded `0.0%` there rather than a zero. SPC against binary search is 2.30x, 1.99x and 1.28x. The tightest rival at the matched bound is not plotted here: on `books` and `fb` it is IBS 2021, at 1.52x and 1.29x, and that headline ratio is read from Table \ref{tab:opcounts}. Unguarded interpolation is off this scale at 230, 68 and 1,000 probes. The dotted rule is $\lg\lg n = 4.79$, the average cost of interpolation search on a uniformly distributed table [@10.1109/SFCS.1976.32], drawn for scale only: it is an average under a model and not a floor on probes.](figures/figure4_sosd_probes.png){#fig:sosd-probes}

Three further distributions are evaluated in the supplement, two of them
unfavourable, because a method whose cost depends on the data should be shown
where it fails. `osm_cellids` is the one dataset in this paper where SPC is
beaten on probes by plain binary search (0.885x) and by the matched-bound rival
(0.965x) at the same time, and it is reported as the counterexample it is: a
distribution whose local structure defeats linear prediction while the guard
still does its job, since the bound of 57 holds, nothing caps and no answer is
wrong. A reader choosing a search for geospatial cell identifiers should read
that row and choose binary search. On `uniform`, unguarded interpolation needs
5.00 probes against SPC's 7.58, because uniformly spaced keys are its textbook
best case; that row licenses one claim only, that SPC stays within 1.52x of the
best possible predictor while carrying a bound interpolation lacks. On
`lognormal` SPC needs 11.35 probes against the stronger bounded rival's 16.77,
a 1.478x margin, while unguarded interpolation exceeds its probe budget on
99.0% of queries and averages 996.58. That contrast on identical data is the
guard converting a method that collapses on skewed keys into one that does
not.

## The Guard Mechanism: What \texorpdfstring{$C$}{C} Actually Buys {#sec:guard-buys}

Isolating the window requires varying $C$ with everything else fixed. This
harness uses a different query set from `family-comparison`, so its $C = 2$
figure on `books` is 11.68 rather than 11.59; both are correct and neither is
mixed into the other's table.

: Probes and guard activations per query across $C$, from `guard-ablation`: $n = 2 \times 10^{8}$, 20,000 queries, 30% of them for absent keys. The sweep was carried to $C = 128$ to establish where the dial stops paying; $C = 24$, $32$ and $64$ are omitted as rows because each is identical to $C = 128$ to two decimal places on all three datasets. No configuration returned a wrong answer or breached its bound.\label{tab:guard-c}

| | bound | books | wiki_ts | fb | guard fires/query (books / wiki_ts / fb) |
|---|---:|---:|---:|---:|---|
| binary search | 28 | 26.85 | 25.46 | 26.95 | — |
| Adaptive Search 2015 | 56 | 24.28 | 16.99 | 28.06 | 10.87 / 7.09 / 12.53 |
| SPC $C = 1$ | 29 | 24.58 | 25.29 | 25.90 | 22.60 / 23.81 / 24.10 |
| SPC $C = 2$ | 57 | 11.68 | 12.82 | 21.03 | 1.82 / 2.20 / 5.84 |
| SPC $C = 3$ | 85 | 9.26 | 10.99 | 20.52 | 0.52 / 1.03 / 3.30 |
| SPC $C = 4$ | 113 | 8.76 | 9.71 | **15.66** | 0.19 / 0.22 / 0.62 |
| SPC $C = 5$ | 141 | **8.74** | 9.47 | 15.31 | 0.09 / 0.07 / 0.28 |
| SPC $C = 6$ | 169 | 8.79 | 9.43 | **15.20** | 0.01 / 0.03 / 0.15 |
| SPC $C = 8$ | 225 | 8.78 | **9.39** | 15.22 | 0.00 / 0.00 / 0.05 |
| SPC $C = 12$ | 337 | 8.78 | **9.39** | 15.25 | 0.00 / 0.00 / 0.01 |
| SPC $C = 128$ | 3,585 | 8.78 | 9.39 | 15.27 | 0.00 / 0.00 / 0.00 |

The shape of this table is the paper's central empirical claim. At $C = 1$ the
guard is self-defeating: it fires 22.6 to 24.1 times per query, on 92% to 94%
of all probes, and yields 24.58 probes on `books` against binary search's
26.85, a gain of 8%, and 1% on `wiki_ts`. Checking after every probe does not
reduce the method to bisection, but it does make the predictor nearly inert,
which is the expensive outcome: the predicted index is computed and then
discarded on 92% to 94% of probes. This is the quantitative content of the
claim in Section \ref{sec:instantiation} that the family does not contain
binary search. Going from $C = 1$ to $C = 2$ more than halves the probe count
on `books` and `wiki_ts` (24.58 to 11.68; 25.29 to 12.82) while activations
collapse by an order of magnitude, by the mechanism anticipated in
Section \ref{sec:design}: because interpolation square-roots its error, a
predictor that looks unproductive over one iteration is frequently about to
collapse the interval, and a one-iteration check cannot tell that apart from
genuine failure.

The curve then falls to a floor and stays there. The mean converges to
8.78 / 9.39 / 15.27 probes and is unchanged across $C = 24$ to $128$, a 5-fold
further increase. The best value on each dataset is reached early, at $C = 5$,
$8$ and $6$, and the differences there are negligible: on `books` the best is
8.74 against a floor of 8.78, and on `fb` the floor is actually worse than the
best. Because the bound grows linearly in $C$ while the mean is flat, the trade
becomes unambiguously bad past the knee: $C = 128$ buys a 3,585-probe guarantee
to achieve the same 8.78 probes that $C = 4$ achieves at a bound of 113. That
is why $C = 2$ is the headline rather than the $C$ that minimises probes, and
why the recommended range is $C$ in [2,4], extending to 6 on data as irregular
as `fb`.

The mean conceals what large $C$ costs, and the worst case shows it. A query
terminating in fewer than $C$ probes never reaches a checkpoint, so the guard
is never consulted and raising $C$ cannot change that query; what keeps moving
is the tail. The worst observed query on `wiki_ts` rises from 37 probes at
$C = 8$ to 76 at $C = 12$ and 96 at $C = 24$ while its mean does not move at
all, so reporting only the mean would hide a worst case that grew by a factor
of 2.6. It does stop growing, because on these three datasets the secant
predictor does not actually fail. The guard is insurance against inputs real
SOSD keys do not contain, which is why Section \ref{sec:utilisation} exercises
it on adversarial shapes instead. Past $C = 6$ it becomes vestigial, firing
0.00 times per query on `books` and `wiki_ts` at $C = 8$: correct behaviour for
a safety net, but beyond that point the parameter purchases only a worse
guarantee.

Adaptive Search is mechanically the closest published antecedent, a
progress-triggered guard whose corrective action is a halving, checked every
iteration. It is still not SPC at $C = 1$: there, SPC's probe count divided
by Adaptive Search's ranges from 0.92x on `fb` to 1.49x on `wiki_ts`, better on
one dataset and worse on another, which no identity could produce; across the
full twelve shapes the harness tests the ratio spans 0.56x to 1.60x.

Two steps are stated in Section \ref{sec:guard} as inherited rather than
chosen, and both have been ablated against the published algorithm in
`checkpoint-ablation`, with the full table in the supplement and no answer
changed in any of its 48 rows. Advancing the checkpoint to the width the
corrective probe achieved rather than the width it guaranteed is inert, and
inert in the direction the algebra predicts: probe counts are identical to four
decimals at $C = 1$ and move by at most $+0.0007$ probes anywhere else, never
an improvement. The $C = 1$ degeneracy therefore survives the ablation, with
the predictor's output still discarded on 92.3% / 94.2% / 93.4% of probes,
which matters because Contribution 3, Section \ref{sec:instantiation} and
Figure \ref{fig:guard-mechanism} all rest on that degeneracy being a property
of the conditional test rather than of how generously the correction is
credited. Updating the secant pair, by contrast, is a real choice: it is worth
4.16% and 4.93% of probes on `books` and `wiki_ts` at $C = 2$ but costs 2.64%
on `fb`, so neither behaviour dominates and the published one is kept, the
hardest dataset at the headline configuration being the cell that decides it.

![Guard ablation, $n = 2 \times 10^{8}$, 20,000 queries. Top row: widening the window reduces probes. Bottom row: it does so because the guard stops firing spuriously. $C = 1$ is the per-iteration check used by Adaptive Search [@BONASERA2015128], and the dash-dot rules in the top row give Adaptive Search's own measured probe count on each dataset. A per-iteration check cannot distinguish a predictor converging slowly from one that has failed outright, because interpolation square-roots its error; the window is the price of that patience. Both rows are logarithmic in $C$, with every measured $C$ plotted and only the labels thinned to powers of two. The firing-rate axis itself is linear, not logarithmic, because the rate reaches exactly zero from $C = 8$ on `books` and `wiki_ts` and a logarithmic axis would drop those points silently.](figures/figure5_guard_ablation.png){#fig:guard-ablation}


## Bound Utilisation {#sec:utilisation}

A worst-case bound is only informative if it is approached.
`worst-case-verify` evaluates the bound per query and asserts it at run time,
and the worst probe count it observes reaches 77%, 72% and 88% of the 57-probe
bound at $C = 2$ and 78%, 82% and 89% of the 85-probe bound at $C = 3$, with
zero breaches and zero wrong answers. At $C = 4$ utilisation falls sharply, to
35–50%, because the guard almost never fires there, so the worst query is
governed by the predictor failing on its own rather than by the guard's budget
being spent: bound utilisation is not monotone in $C$. An adversarial
construction (a 90% plateau of equal keys with an ascending tail, the shape
that defeats interpolation) never breaches the bound at any $n$ from 50 to
$2 \times 10^{8}$, but the two configurations behave differently under it. At
$C = 2$ the cost is 12 probes at every $n \ge 500$, because the guard bisects
on every second probe, so utilisation *falls* as $n$ grows, to 0.21x at
$2 \times 10^{8}$. At $C = 3$ the probe count does grow with $n$ and
utilisation reaches 0.89x. The construction is therefore evidence of
near-tightness only at $C = 3$; at the headline $C = 2$ it is asymptotically
free.

![Worst observed probes against the proved bound, from `worst-case-verify` at $n = 2 \times 10^{8}$, 50,000 queries per dataset. Each row is one dataset at one window length: the dark bar is the worst single query observed, the pale bar behind it runs the full length of the bound that configuration carries, and the pale remainder is guarantee that went unspent. At $C = 3$ the worst query on `fb` reaches 76 probes against a bound of 85, which is 89% and the figure the text quotes, because it is the worst of the three; reporting `books`'s 78% alone would understate how close the method comes to its own bound. Utilisation is not monotone in $C$, and the $C = 4$ panel is why: the guard fires 0.19 to 0.62 times per query there, so the worst query is governed by the predictor failing on its own rather than by the guard's budget being spent, and the unspent bar is long. No configuration breaches its bound and no answer is wrong. SPC does not improve the worst case: Adaptive Search [@BONASERA2015128] attains $2 \lceil \log_2 n \rceil$ and binary search $\lceil \log_2 n \rceil$, the dotted rule at 28. The window is paid for here and recovered in the mean.](figures/figure6_worst_case.png){#fig:worst-case}

Because the bound is worse than both binary search's and Adaptive Search's,
the ablation that settles whether the window is worth carrying is against the
methods that carry no bound at all. Running them on identical arrays and query
sets (`guard-ablation --unguarded`, full table in the supplement, zero wrong
answers in all thirteen sections) separates two regimes. Where interpolation
already works the guard is a tax and a small one: 1.07 probes against SPC's
1.00 on linear keys, 3.08 against 3.17 on uniform random keys, 4.01 against
4.92 at a gap CV of 0.5, and at $C = 3$ the cost is nil. Where interpolation
fails the guard is the difference between a method and no method: on cubic keys
the unguarded predictor needs 58.35 probes against SPC's 9.16, and on `fb` it
abandons all 20,000 queries at the cap. The only shape where SPC is beaten by
binary search is a 30-key exponential array, where $n$ is too small for any
predictor to amortise a guard it fires 1.86 times per query.

TIP 2019 is the honest complication, and it is why this claim is made about the
worst case rather than the mean. TIP carries no bound, yet beats binary search
on mean probes on all three real datasets and beats SPC at $C = 2$ on two of
them. What it does not have is a bounded tail: its worst query on `fb` costs 729 probes
against its own 23.58 mean, a factor of 31, where SPC's worst query on the same
query set costs 49 against 21.03, a factor of 2.3; one `wiki_ts` query is
abandoned at the cap outright; and it pays in reads throughout, 33.77 / 35.95 /
60.84 against SPC's 16.48 / 19.48 / 25.76. The window therefore does not earn
its bound by buying a better mean, which can be bought without a guard, but by
bounding the query TIP cannot bound.

## Wall Clock, and Why the Claim Is Made in Probes {#sec:wallclock}

Fewer probes do not translate into less time. Every figure in
Table \ref{tab:wallclock} is a median of ten pinned runs from
`family-comparison-dispersion`, with the interquartile range in brackets, taken
on a freshly booted host. The forty algorithms are measured interleaved in one
harness, which is a contention condition and matters for the $C$ ordering.

: Wall clock, ns per query, median [IQR] of ten pinned runs. The final row is a ratio of two rows of this same table, so it is in-class (same harness, query set and interleave condition), and it is *not* the headline deficit of Table \ref{tab:bestbinary}, which is measured against a faster baseline in a different harness. Unguarded interpolation on `fb` is cap-limited on every query, so its figure measures how long refusal takes rather than how long a search takes; it is tabulated so that the method's absence from the useful range is visible rather than implied.\label{tab:wallclock}

| method | books | wiki_ts | fb |
|---|---:|---:|---:|
| binary, branchless | **564** [7.2] | **563** [10.0] | **564** [6.5] |
| SPC hybrid, *this paper* ($k$=12 $C$=3 / $k$=16 $C$=3 / $k$=22 $C$=2) | 1049 [6.0] | 952 [11.2] | **1504** [17.2] |
| TIP 2019 (best guard: 128 / 64 / 128) | 1193 [4.2] | 1266 [20.5] | 1832 [4.0] |
| binary search | 1208 [3.0] | 1207 [13.5] | 1210 [10.0] |
| Santoro & Sidney 1985 | 1586 [22.8] | 1866 [8.0] | 2397 [34.8] |
| IBS 2021 | 1712 [17.8] | 1841 [15.5] | 2420 [5.8] |
| Willard 1985 | 1788 [5.8] | 2070 [8.8] | **2173** [5.5] |
| SPC pure ($C = 2$) | 1834 [7.2] | 2163 [7.0] | 2840 [21.8] |
| IOBS 2024 | 2058 [5.5] | 2028 [5.8] | 1588 [11.5] |
| Adaptive Search 2015 | 2197 [7.8] | 1798 [28.5] | 2455 [28.8] |
| SPC pure ($C = 3$) | 2249 [6.0] | 2764 [8.8] | 4216 [2.5] |
| ITP 2026 | 3368 [22.0] | 3579 [44.2] | 3752 [28.5] |
| interpolation (unguarded) | 31550 [134.8] | 10176 [34.8] | 163380 [438.8] |
| **SPC pure ($C = 2$) ÷ branchless, both rows of this table** | **3.25x** | **3.84x** | **5.03x** |

Branchless binary search on the unmodified array beats every predictive method
on all three datasets, and it requires no layout change and no auxiliary space,
so it cannot be excluded on structural grounds. The implementation is the
branch-free form of Khuong & Morin [@10.1145/3053370]: a fixed iteration count
whose conditional move leaves nothing to mispredict and whose probe addresses
are known before any key has been read. Their survey is what sets the two
baselines this paper has to answer, and it sets them in this order: on a
sorted array that implementation is the one to beat, and what they find
reliably faster at large $n$ is not another search rule but a change of layout.
The branch-free search appears in Table \ref{tab:wallclock} because it meets
SPC on SPC's own terms; the Eytzinger baseline is measured apart from the
family for the opposite reason (Section \ref{sec:harness-ownership}) and is the
fastest method anywhere in this work.

: Wall clock against the optimised binary baselines, ns per query, median of three pinned runs of `eytzinger-baseline`. This is a different harness and query set from Table \ref{tab:wallclock} and the two must not be cross-quoted; in particular the 3.70x–5.64x deficits belong with the nanoseconds printed here and with no others. Eytzinger + prefetch is the fastest method measured anywhere in this work but costs 2.40 GB of auxiliary space and a 1.6 s build, so it is outside the class SPC is scoped to, which is why the deficit is reported against both it and the branch-free search on the unmodified array. The same harness prints its own ns-per-probe column on `books`, from which this section's 7.7x is computed: 166.3 ns per probe for SPC, 21.6 for the branch-free search, 19.2 for Eytzinger and 44.4 for `std::lower_bound`.\label{tab:bestbinary}

| method | books | wiki_ts | fb |
|---|---:|---:|---:|
| Eytzinger + prefetch (2.40 GB aux, 1.6 s build), **best binary** | **512** | **511** | **506** |
| branchless binary, unmodified array | 576 | 570 | 568 |
| SPC ($C = 2$) | 1895 | 2237 | 2853 |
| **SPC ÷ best binary** | **3.70x** | **4.38x** | **5.64x** |
| SPC ÷ branchless on the unmodified array | 3.29x | 3.93x | 5.02x |
| probes per query, every binary variant | 26.66 | 25.28 | 26.72 |
| probes per query, SPC ($C = 2$) | 11.39 | 12.79 | 20.82 |
| **probes, binary ÷ SPC** | **2.34x** | **1.98x** | **1.28x** |

Against the best binary search SPC at $C = 2$ is 3.70x / 4.38x / 5.64x slower;
against the branch-free search on the unmodified array (the like-for-like
comparison, that being the constant-space, no-build class SPC claims), it is
3.29x / 3.93x / 5.02x. The like-for-like ratio is available twice over and both
are reported rather than one chosen: 3.25x / 3.84x / 5.03x within
Table \ref{tab:wallclock} and 3.29x / 3.93x / 5.02x in
Table \ref{tab:bestbinary}. They agree to within 2.3 per cent, and the
agreement is worth more than either figure alone, because it makes the deficit
a property of the method rather than of one harness.

That deficit is larger than an earlier measurement of it, and the direction is
worth stating because the naive expectation is the opposite. The same
comparison run before the huge-page check existed gave 3.26x / 3.94x / 5.17x.
Re-running it on a freshly booted host left SPC almost unchanged (1945 to
1895 ns on `books`) and the Eytzinger baseline 21% faster (648 to 512), so the
ratio widened rather than narrowed. We did not measure the earlier run's
huge-page backing (the check did not exist then, which is the point of listing
it as a confound), so the attribution is an inference from the asymmetry:
Eytzinger makes roughly 26 dependent random accesses over a 2.40 GB auxiliary
structure and is the most TLB-sensitive method measured here, while SPC's
eleven probes miss either way. What the episode establishes without inference
is that a memory-system confound does not add noise symmetrically: it flatters
whichever method has the worse memory behaviour, which here was ours.

The cause is per-probe cost, measured directly: SPC averages 166.3 ns per probe
against branch-free binary search's 21.6 on `books`, 7.7x worse. It issues
2.34x fewer probes and still loses by 3.29x. Binary search probes the same
top-of-tree positions on every query, so they are cached and prefetchable,
where SPC's next probe address is computed from the key just read. Prediction
and prefetchability are in tension, and that is the most important practical
finding in this paper.

That tension is measured rather than asserted. Three prefetch policies were
built as an opt-in template parameter on the evaluated algorithm, with the
default unchanged and its compiled object byte-identical across the change; the
harness voids any policy disagreeing with the default on probes, reads or
answers, and none was voided, so the differences are in time alone. Prefetching
the predicted index alone buys nothing, sitting within 0.6 per cent of the
default, because the hint cannot be issued early: the address depends on the
value the probe is waiting for. What does pay is adding the midpoint of the
live interval, which at the evaluated guard slack is exactly the guard's
corrective probe: 4.2, 5.1 and 12.0 per cent at $C = 2$. The speculative
variant that issues both bracketing candidates, the only policy with a window
in which to hide latency, does not beat it anywhere. So a bounded part of the
per-probe cost is recoverable by one well-chosen address rather than by
speculation across candidates, and at 12 per cent on `fb` it does not
materially change a deficit of 5.64x.

This tension is not an artefact of our host's microarchitecture. The same
binary and dataset were run on an AMD Zen 3 part by a third party; the
deterministic probe counts reproduce exactly, and the per-probe ratio of SPC to
the best optimised binary is 9.39x there against 9.89x on our Intel host, a 5%
agreement. Both are at $n = 10^{7}$, the largest the portable package could
carry, and the matched $n$ is deliberate: the ratio is not constant in $n$, and
at $2 \times 10^{8}$ it falls to the 7.7x above, because the binary baseline is
itself missing DRAM by then and its per-probe cost rises faster than SPC's. The
AMD run was unpinned and shows it, its baseline spanning a 24% range across
three repetitions, so only ratios computed within a single AMD run are
reported.

Three cautions belong with Table \ref{tab:wallclock}. First, SPC *pure* at
$C = 2$ is beaten in wall clock by IBS, Santoro & Sidney and Willard on
`books`, all of which it beats comfortably on probes, so the probe claim of
Section \ref{sec:probes} must never be restated in nanoseconds; Willard beats
three rivals on `fb`, and IOBS is the fastest published predictive method there
precisely because it is almost binary search, fast where it has given up on
predicting. Second, fast rows can mean refusal rather than speed, since
unguarded interpolation records low times only where it abandons queries at the
probe cap. Third, $C = 2$ against $C = 3$ reverses in wall clock depending on
how much of the cache the search has to itself: on `books`, $C = 3$ is slower
than $C = 2$ when all 40 algorithms are measured interleaved (2249 against
1834 ns) and faster when only four are (1558 against 1861 ns), on identical
code, keys and deterministic probe counts. The likely mechanism is that
$C = 3$ issues fewer but colder probes, which pay off only with the cache
largely to itself; we do not claim to have isolated contention as the cause,
because the two measurements also differ in query count and query set. No
ordering between $C$ values should be asserted in time without naming the
measurement condition.

![Wall clock at $n = 2 \times 10^{8}$. **Left:** time per search, one row per dataset, with SPC the black circle. With a free comparison both binary searches are faster on in-DRAM integer keys, and branch-free binary is the faster of the two: SPC is slower than it by 2.22x on `books`, 2.60x on `wiki_ts` and 3.43x on `fb`, despite issuing substantially fewer probes. No wall-clock win is claimed on in-memory 8-byte integers. All four rows are $C = 2$. Each marker is the median of ten pinned runs, and the ratios quoted are ratios of unrounded medians. The interquartile range of those ten is not drawn, because on this axis it is narrower than the marker: 1.0, 3.2 and 2.8 ns for SPC on `books`, `wiki_ts` and `fb`, against 7.0, 10.5 and 6.8 ns for branch-free binary (Hyndman-Fan type 7, and a dispersion rather than a confidence interval). Drawing a 1 ns spread on a 3,000 ns scale would assert a precision the ink cannot carry; the run-to-run spread is reported in Table \ref{tab:wallclock} instead. **Right:** the per-comparison cost at which SPC overtakes branch-free binary search, measured by charging a synthetic cost per comparison. Each is drawn as the interval it is (the last swept cost at which SPC was behind and the first at which it led) rather than as a value with an error, because both ends are measured and neither is an uncertainty about the other. The axis is zoomed to the region the brackets occupy. The two panels come from the same harness at the same $C$ but from different runs: ten passes over the full threshold grid would cost hours of host time to put dispersion on a single row, so the brackets are drawn from one full-grid run whose branch-free zero-cost time is 882 ns against the ten-run median of 836. No bracket moves for that, because each bracket is a within-run crossing, and five full-grid runs on a freshly booted pinned host have since placed every crossing between the same pair of swept costs.](figures/figure7_wall_clock.png){#fig:wall-clock}

The three further distributions are swept the same way and reported in the
supplement as ratios only, because a control fails there: `binary, branchless`
performs the same 28 iterations over the same addresses whatever the keys
contain, so its time is a constant of the host, and in that sweep it ran 17 per
cent above the value the same row takes in Table \ref{tab:wallclock} with
pinning and huge-page readbacks green at both ends. A data-independent row
cannot be moved by the data, so the shift is host state, and it cancels in a
ratio while contaminating every absolute. Two of those ratios change what the
paper can say, in opposite directions. On `uniform`, SPC is faster than
`std::lower_bound` in wall clock (the only place that happens in this work),
taking 0.64 of its time at $C = 3$; the qualification from the probe table
applies unchanged, since `uniform` is interpolation's best case and SPC remains
1.35x slower than branch-free binary on the same keys. What that row
establishes is narrower than a speed claim and still worth having: the
per-probe penalty is not a fixed property of the method but a function of how
many probes the distribution demands. On `osm_cellids` the deficit is the worst
in the paper, 7.10x against branch-free binary, with SPC beaten by both bounded
rivals in time as well as in probes.

## Where the Trade Pays: the Measured Crossover {#sec:crossover}

The previous section is the honest answer to "is it faster" on in-DRAM 64-bit
integers, and the answer is no. It is not the whole answer, because the premise
of that measurement is that a comparison is free. SPC's claim is made in
comparisons, so the question that settles its applicability is how expensive
one comparison must be before the comparison count governs the time. We measure
that directly, by charging a synthetic cost per comparison and re-timing the
same binaries on the same data.

The rival here is branch-free binary search rather than `std::lower_bound`,
because a threshold measured against the weaker of two baselines is the one
number on which the paper's scope rests. Branch-free binary is the faster of
the two at zero comparison cost and therefore the harder to overtake, and by
Section \ref{sec:probes}'s accounting it also issues more comparisons, so it is
the stronger rival under both terms of the trade.

: The crossover's dependence on dataset, $C$ and baseline, from `keyed-crossover-x24`: the median of five full-grid runs per configuration on a freshly booted pinned host. Each bracket is in nanoseconds per comparison and is a bracket rather than a point estimate: the last swept cost at which SPC was behind and the first at which it led. One grid step is about 6 ns on `books`, so two brackets differing by one step differ by the resolution of the sweep. Every bracket against branch-free binary search is the same in all five runs; the one against `std::lower_bound` on `books` is the only cell where the runs disagree, two of the five placing it a step lower at 56 to 62 ns. The comparison columns are deterministic and identical in all five runs, with zero wrong answers in all 120 algorithm-by-run checks.\label{tab:crossover-c}

| dataset | SPC cmps, $C = 2$ | vs branch-free, $C = 2$ | SPC cmps, $C = 3$ | vs branch-free, $C = 3$ | vs `lower_bound`, $C = 2$ |
|---|---:|---:|---:|---:|---:|
| `books` | 14.61 | 62 to 68 | 12.17 | 46 to 56 | 62 to 68 |
| `wiki_ts` | 17.62 | 80 to 86 | 15.82 | 68 to 74 | 80 to 86 |
| `fb` | 23.85 | 111 to 124 | 23.35 | 111 to 124 | 111 to 124 |

No threshold reported here is a property of the method; each is a property of a
(dataset, $C$, baseline) triple, and the $C$-dependence is not a second-order
detail. Raising $C$ from 2 to 3 makes SPC issue fewer comparisons, leaving it
less deficit to close, and every bracket that moves at all moves down; on
`books` that is a larger shift than changing the baseline produces. On `fb` the bracket
does not move, and the comparison counts explain why: `fb` sheds 2 per cent of
its comparisons between the two configurations against 17 per cent on `books`.
We therefore quote $C = 2$ brackets throughout and name the configuration
wherever a threshold appears.

The ratio converges, and it converges to the right number on all six measured
configurations. As the charged cost grows, SPC $\div$ branch-free falls to
0.51x on `books` at $C = 2$ while SPC issues 1.98x fewer expensive comparisons;
the limit of the timing ratio is the reciprocal of the comparison ratio,
$1 / 1.98 = 0.50$, which is what a comparison-dominated regime must produce if
the accounting of Section \ref{sec:counted} is correct. It is not one
coincidence: at the top of the cost sweep the measured ratio agrees with the
predicted limit to within 0.01 on every dataset at both $C = 2$ and $C = 3$.
The crossover sweep is therefore also an independent check on the metric.

This is the scope statement for the whole paper, and it is why the probe claim
is worth making at all. SPC is not a faster search for 8-byte integers resident
in DRAM, and no amount of probe reduction overcomes a 7.7x per-probe cost. It
is a method for searches where a comparison is expensive (because the operand
must be fetched from storage, decompressed, or compared over a long key), and
the threshold at which that becomes true is now measured against the strongest
baseline rather than argued from intuition. Stated with its scope: against
branch-free binary search at $C = 2$, the threshold is 62 to 68 ns per
comparison on `books`, 80 to 86 ns on `wiki_ts` and 111 to 124 ns on `fb`, so
the applicability claim this paper makes is the `fb` figure, the dearest of the
three. For scale, an uncached DRAM access on this host is of the order of 70 to
100 ns, so the crossover sits at roughly the cost of a single cache miss per
comparison, and any comparison that reaches storage or decodes a compressed
block exceeds it by orders of magnitude.

Two caveats belong with the numbers. The thresholds are properties of an
algorithm pair on a given host and not constants: the cost axis is calibrated
per run, and an identical sweep with the clock unpinned put the `books`
threshold at 31 to 34 ns rather than 62 to 68. And the synthetic cost is
charged per comparison only; a workload whose expensive operation also polluted
the cache would move both methods rather than one.

## The Frontier Is Pareto, Not Dominance {#sec:pareto}

Two methods achieve a tighter worst case than SPC at $C = 2$: IOBS 2024
[@math12091394] and ITP 2026 [@OLIVEIRA2026103719] both bound at 29 probes
against SPC's 57. That 29 counts the final probe of the surviving candidate, as
Section \ref{sec:counted} requires of every method tabulated here; ITP's own
statement of its guarantee is the minmax-optimal
$\lceil \log_2 n \rceil = 28$ comparisons, and the extra probe is this paper's
accounting convention rather than a weakness of theirs. Neither dominates and
neither is dominated, SPC taking roughly half the probes at twice the bound.
The supported statement is therefore that SPC at $C = 2$ is Pareto-optimal in
(bound, probes), because nothing measured here beats it on both coordinates,
and not that it dominates the family. The same discipline applies to ITP, which attains
the optimal comparison count yet is the slowest bounded method measured: an
optimal comparison count is not speed.

Why a deployment might still choose SPC over ITP, which is the better method on
both axes it was designed for, is not a speed argument and is deliberately not
drawn from the timings: every baseline here is our implementation of a
published method. Two structural differences survive that caveat. $C$ is a
dial, so SPC is a family whose bound is known at every setting, and a
deployment that can afford a looser worst case spends it on probes while one
that cannot moves down the dial; ITP offers one point on that trade, an
excellent point if the worst case is the binding constraint and no help if the
probe count is. And Theorem 1 quantifies over every predictor, so the
first-probe estimator is a replaceable part and a deployment holding a model of
its own keys can substitute it and keep the bound, where a deployment that
replaces ITP's probe rule is no longer running ITP. Neither point makes SPC
faster or better bounded.

One measured negative result about a recent method belongs here. IOBS is worse
than plain binary search on all three real datasets (27.54 / 25.88 / 27.66
probes against 26.65 / 25.23 / 26.65). It was evaluated by its author on
synthetic uniform, normal and exponential keys; on real keys its single
interpolated probe actively hurts. It consumes a probe and lands badly, so the
subsequent bisection starts from a worse split than the midpoint would have
given.

## The Binary Prefix: a Secondary Result {#sec:prefix}

The construction is adjacent to published ideas and is not claimed as new.
Staging a single search across a cheap rule and an interpolating one is
Graefe's subject [@10.1145/1140402.1140409], whose survey includes switching
between interpolation and bisection within one search, in the opposite order to
the hybrid here; Van Sandt et al.'s SIP [@10.1145/3299869.3300075] stages its
estimate too. What is reported here is the measurement and the bound it admits,
not the idea.

The per-probe finding suggests an inversion. Binary search's first levels are
nearly free, touching the same $2^{k}$ positions on every query, while
interpolation's first probes are the least accurate it will ever make and each
is a full cold miss: the family spends its most expensive probes where its
predictor is weakest. Running $k$ plain binary levels first and interpolating
only between the two probed bracket endpoints, close enough by then that local
gaps are regular, reverses that. The bound improves because $k$ binary levels
cost exactly $k$ probes and leave $n/2^{k}$ for the guard, giving
$k + C \lceil (\log_2 n - k)/\log_2(1/s) \rceil + 1$, smaller than the pure
form for every $k > 0$.

: Binary prefix, best $(k, C)$ per dataset, against pure SPC at the same $C$, from `family-comparison-dispersion`, medians of ten pinned runs, so the hybrid and pure figures come from one harness, one query set and the same ten runs. This is a Pareto improvement in (bound, wall clock) and not in the (bound, probes) coordinates of Section \ref{sec:pareto}, where the hybrid is strictly worse: 17.57 probes against pure SPC's 9.16 on `books` at $C = 3$.\label{tab:hybrid}

| dataset | best $(k, C)$ | ns | bound | pure SPC at same $C$ | speedup |
|---|---|---:|---:|---|---:|
| books | (12, 3) | 1049 | 61 | 2249 ns, bound 85 | 2.14x |
| wiki_ts | (16, 3) | 952 | 53 | 2764 ns, bound 85 | 2.90x |
| fb | (22, 2) | 1504 | 35 | 2840 ns, bound 57 | 1.89x |

The hybrid is better on both coordinates in all three cases, against binary
search's bound of 28, and it beats textbook `lower_bound` on `books` and
`wiki_ts` while losing on `fb`. It is nonetheless a secondary result and no
part of the claim, for two reasons: a prefix parameter added to an existing method is an
increment rather than a contribution, and $k$ is hand-tuned and data-dependent
at 12 / 16 / 22, with Section \ref{sec:prefix-tuning} reporting the attempt to
derive it from gap dispersion, which failed.

## An Applicability Criterion {#sec:applicability}

A method whose cost depends on the data needs a statement of when it applies.
For SPC that statement is the local dispersion of the key gaps (the
coefficient of variation $\sigma/\mu$ measured over a 512-key window), and it
is established causally rather than by correlation across three datasets. The
experiment draws gaps independently from $\Gamma(k, \mu/k)$, for which
$\mathrm{CV} = 1/\sqrt{k}$ exactly, so dispersion can be dialled while
everything else is held fixed, with binary search as the control.

: Probes against controlled gap dispersion, $n = 10^{7}$, $C = 3$, from `cv-sweep`.\label{tab:dispersion}

| gap CV | $\kappa = 1/\mathrm{CV}^{2}$ | SPC probes | binary probes |
|---:|---:|---:|---:|
| 0.10 | 98.94 | 2.44 | 22.31 |
| 0.50 | 3.96 | 3.79 | 22.31 |
| 1.00 | 0.99 | 4.93 | 22.31 |
| 2.00 | 0.25 | 6.81 | 22.31 |
| 4.00 | 0.063 | 9.74 | 22.31 |
| 10.00 | 0.010 | 14.79 | 22.31 |

SPC's probe count rises monotonically across two orders of magnitude of
dispersion, from 2.44 to 14.79, while binary search stays flat at 22.31, so
dispersion is the controlling variable rather than an incidental correlate. The
three SOSD datasets order exactly as the criterion predicts: `books` at a
median local gap CV of 1.08 ($\kappa$ 0.857) needs 9.16 probes at $C = 3$,
`wiki_ts` at CV 1.32 ($\kappa$ 0.578) needs 10.82, and `fb` at CV 3.13
($\kappa$ 0.102) needs 20.38. The controlled sweep is what stops that ordering
being a coincidence.
The dispersion figures are medians over 512-key windows from `gap-dispersion`,
whose 4096-key window differs materially on `fb` (CV 4.36, $\kappa$ 0.053), so
the window length is part of the quantity and is stated wherever it is quoted.
The quantity $\kappa = \mu^{2}/\sigma^{2}$ is the same one that governs segment
coverage in the analysis of learned data structures by Ferragina, Lillo &
Vinciguerra [@FERRAGINA2021107], so the criterion is grounded in existing
theory rather than fitted here.

Extended to the three further distributions the criterion is a necessary signal
and not a sufficient one, and the ordering claim does not survive. At the same
512-key window, `uniform` ($\kappa$ 1.01) and `lognormal` ($\kappa$ 1.008) are
indistinguishable in dispersion yet need 5.30 and 9.48 probes, a factor of 1.79
at the same $\kappa$; and at the hard end the ordering inverts, with
`osm_cellids` at $\kappa$ 0.269 needing 28.56 probes while `fb`, at the far
lower $\kappa$ of 0.102, needs 20.38. What survives is the direction the
controlled experiment establishes causally: a low $\kappa$ reliably predicts an
expensive search, while a high $\kappa$ predicts little and $\kappa$ does not
rank datasets against each other. The criterion is scoped to probe counts and
must not be extended: Section \ref{sec:prefix-tuning} shows it does not
predict the optimal binary-prefix length, and Section \ref{sec:predictor} shows
it does not predict whether a supplied distribution model will help, because
clock-drifted keys have a local gap CV of 0.000 and still defeat an
exactly-specified law.

![Gap dispersion controls SPC's cost. Probes rise monotonically with the coefficient of variation of the key gaps while binary search, the control, stays flat. Gaps are drawn i.i.d. from $\Gamma(k, \mu/k)$, so $\mathrm{CV} = 1/\sqrt{k}$ exactly; the mean gap, $n = 10^{7}$, the query count and the seed are held fixed, and the CV is the only variable. Binary search never inspects a key value, so its flat line at 22.31 probes verifies the harness rather than measuring the data. The labelled vertical rules mark the median local gap CV of the three real datasets over 512-key windows, which is why their probe counts order as they do. Zero wrong answers in every row.](figures/figure8_cv_sweep.png){#fig:cv-sweep}

## The Advantage Does Not Depend on \texorpdfstring{$n$}{n} {#sec:scaling}

A result that held only at $n = 2 \times 10^{8}$ would be of limited interest,
so the matched-bound comparison is repeated across two orders of magnitude
through the same harness. The $n = 2 \times 10^{8}$ row reproduces
Table \ref{tab:opcounts}'s probe ratios exactly, which is the check that the
sweep and the headline table have not diverged.

: Ratio to the stronger bounded rival against $n$, probes only. Each $n$ is the first $n$ keys of the sorted dataset, a prefix rather than a uniform sample: a prefix preserves local gap structure and compresses the global value range, a uniform sample would do the reverse, and neither is neutral. The prefix was chosen for consistency with the benchmark's own smaller distributions, which are built the same way.\label{tab:scaling}

| $n$ | `books` | `wiki_ts` | `fb` |
|---:|---:|---:|---:|
| $10^{6}$ | 1.34x | 1.16x | 1.12x |
| $5 \times 10^{6}$ | 1.13x | 1.23x | 1.21x |
| $10^{7}$ | 1.20x | 1.59x | 1.22x |
| $5 \times 10^{7}$ | 1.28x | 1.51x | 1.25x |
| $10^{8}$ | 1.37x | 1.35x | 1.18x |
| $2 \times 10^{8}$ | **1.52x** | **1.32x** | **1.29x** |

Across all eighteen points the ratio ranges 1.12x to 1.59x and never falls
below 1.00x: at every size measured, on every dataset, SPC issues fewer probes
than whichever of Interpolated Binary Search and Adaptive Search is stronger
there, and the headline figures sit inside that band rather than at a
favourable point. The ratio is not monotone in $n$, peaking at $10^{7}$ on
`wiki_ts` and dipping at $5 \times 10^{6}$ on `books`, so the advantage does
not grow with scale and is not claimed to. What the sweep establishes is that
it does not disappear.


# Limitations and Negative Results {#sec:limitations}

Several of the results below are negative, and two of them refuted claims this
work previously made. They are reported because each constrains when a guarded
predictive search is worth using, and because the strongest of them generalise
beyond SPC to any data-dependent search method.

## The Speed Goal Is Unreachable by Reducing Probes {#sec:speed-goal}

Section \ref{sec:wallclock} establishes the deficit; this is its consequence.
At 166.3 ns per probe against branch-free binary search's 21.6, SPC would have
to finish a query in $576 / 166.3 = 3.5$ probes to break even on `books`, or in
3.1 against the Eytzinger layout. That count is below what any predictor fitted
here achieves, but it is not below a floor: $\lg\lg n$
[@10.1109/SFCS.1976.32] is the *average* cost of interpolation search on a
uniformly distributed random table, not an information-theoretic limit on
probes for an arbitrary predictor on arbitrary data. For a comparison-based
method that limit is $\lceil \log_2 n \rceil$, and for a predictive method with
side information there is none. Handing SPC the exact rank finishes `books` in
1.30 probes, comfortably under 3.5, so a predictor can get there.

What the measurements support is narrower. No global analytic predictor we
could fit comes within 3x of the break-even count (the best fitted family,
least-squares over the whole array, offline and untimed, still needs 11.32
probes against the shipped basis's 11.83), and the residual against exact rank
shows why: real keys need many *local* models, which is a learned index, which
is a build phase. Reaching break-even requires reducing the cost of a probe
rather than the number of probes, and that cost is set by the probe's address
depending on data just read. The variant that issues several candidate
addresses at once, so that there is something to prefetch, was built and
measured and does not outperform prefetching the single address the guard
already computes (Section \ref{sec:wallclock}). What would settle the general
question is a predictive method whose probe addresses are available *before*
the probed values are read at all; prefetching cannot be rescued while the
address remains a function of the value, and that is a property of the access
pattern rather than of our implementation. The premise throughout is a fixed
per-probe cost, and Section \ref{sec:crossover} varies exactly that premise, so
the two results are complementary rather than contradictory: on in-DRAM 64-bit
integers the gap cannot be closed from inside the algorithm, and it is closed
by moving to data where a comparison is not nearly free.

## The Block-Access Advantage Does Not Convert Off-DRAM {#sec:offdram}

SPC touches fewer distinct blocks per query than binary search: 9.0 against
18.5 four-KiB pages on `books`, a factor of 2.05. The natural expectation is
that this should dominate whenever the array is not resident in DRAM.
Measurement refutes it, and the negative result is the more useful one.

: Major faults per query against query count (`books`, mmap, page cache evicted before each run, readahead disabled, $C = 2$).\label{tab:faults}

| queries | binary | SPC | SPC time advantage |
|---:|---:|---:|---:|
| 100 | 11.94 | 7.00 | 1.32x |
| 300 | 10.26 | 6.50 | 1.28x |
| 1,000 | 8.66 | 6.39 | 1.24x |
| 3,000 | 7.01 | 6.31 | **0.98x (loses)** |

Binary search's fault rate decays with query count while SPC's is almost flat,
and by 3,000 queries the advantage is gone. The reason is visible in one
detail: binary search's fault rate is near-identical across all three datasets,
which can only happen if its access pattern ignores the data. It probes the
same top-of-tree pages on every query, so they fault once and are free
thereafter, while SPC's probes are data-dependent and scattered, so its working
set keeps growing. Distinct blocks *per query* is not blocks *fetched* per
query once a cache exists: binary search has locality of reuse, SPC has
locality of access, and under caching reuse wins. The block measurement was
never wrong: it does not mean what was claimed of it. The finding applies to
every data-dependent search method, and it is why this paper makes no off-DRAM
claim.

![Distinct block accesses per search, $n = 2 \times 10^{8}$, $C = 3$ (the harness takes no $C$ argument from its `make` recipe and so runs at the implementation default). Each method is one row and the four markers along it are the four block sizes, graded from hollow at 64 B to solid at 16 KiB; they are joined because block size is a quantity that doubles rather than four unordered categories, so the slope of each row is how fast that method's working set collapses as blocks grow. At a 4 KiB page SPC touches 9.01 blocks against binary search's 18.49 on books, a factor of 2.05, with 1.62x on wiki_ts and 1.63x on fb. A repeat touch inside an already-fetched block is free, so distinct blocks rather than comparisons is what a fetch-bound search pays; the metric follows Graefe [@10.1145/1140402.1140409] and is traced by pointer identity on real operands. This is a count of blocks, not a latency claim. Section \ref{sec:offdram} shows why it does not convert into fewer page faults once a cache exists.](figures/figure9_block_accesses.png){#fig:block-accesses}

## String Keys Are a Loss, Not a Win {#sec:strings}

Expensive comparisons ought to favour a method that makes fewer of them, so
string keys looked like the natural case for SPC. They are not.

: String keys, 472,094 real filesystem paths, comparisons performed as `memcmp` on separately allocated strings.\label{tab:strings}

| method | probes | comparisons | ns |
|---|---:|---:|---:|
| binary `lower_bound` | 17.89 | 18.89 | 1177 |
| Santoro & Sidney 1985 | 22.21 | 25.21 | 2284 |
| SPC ($C = 3$) | 43.54 | 46.54 | 3820 |

SPC needs 2.46x more comparisons and is 3.25x slower. The cause is structural
rather than an implementation defect.
Interpolation needs a numeric view of the key, here eight bytes at a fixed
offset, but these keys share a mean prefix of 54.1 characters out of a mean
length of 66.2, so 82% of each key is held in common with its neighbour and a
fixed-width numeric window captures almost no discriminating information.
Expensive comparisons require long shared prefixes; accurate prediction
requires early divergence. The two requirements are in opposition, which is why
the experiment cannot be rescued by choosing a better offset. The claim is
therefore scoped to untransformed string keys: mapping keys through an
order-preserving arithmetic code recovers the $\lg\lg n$ behaviour
[@Perl_1992], and that route is not taken here.

## An Expensive Comparison Need Not Be an Unpredictable One {#sec:expensive-compare}

The preceding result is easy to over-read. String keys are the obvious
expensive-comparison workload and SPC loses on them, which invites the
conclusion that the regime Section \ref{sec:crossover} identifies is an
artefact of charging a synthetic cost. That conclusion would be wrong, and the
diagnosis above says why: strings defeat SPC through the prefix structure of
the keys, not through the expense of the comparison, and those two properties
are separable. A block-encoded integer column separates them. Its keys sit in
blocks (here 128 keys, an eight-byte frame-of-reference base, LEB128 varint
deltas and a block-offset array), so reaching key $i$ costs the decode of block
$i/128$, which makes the comparison expensive while the key, once decoded, is
still a 64-bit integer and the predictor's numeric view survives intact.

Over eighteen swept configurations of decode cache and decode mode, SPC is
faster than the best binary search in 13, slower in 3 and unresolved in 2
against a measured 1.4% band; at $C = 3$ the split is 17 faster and 1 slower.
Across all 36 configurations and eleven methods, with no wrong answers in any
of the 462 algorithm rows, SPC leads the best binary search 30 / 4 / 2, leads
the best rival carrying a worst-case bound 26 / 7 / 3, and trails the fastest
method in the family 13 / 21 / 2. The raw-array control is carried deliberately
and loses by the familiar margin, 2.24x / 2.72x / 3.57x, so nothing about the
layout has rescued a slower algorithm: the cost model changed. The full tables
are in the supplement, and no ratio from them may be quoted without its cache
size and decode mode, because two of the three losses sit at the largest decode
cache in the cheaper decode mode, jointly the two choices that make a
comparison cheapest, which is exactly where Section \ref{sec:crossover} predicts
binary search wins.

SPC is not the fastest method in a compressed key column and this section does
not claim it is. TIP 2019 [@10.1145/3299869.3300075] takes 16 of the 21 family
losses, and it carries no worst-case bound, which is the trade this paper
exists to describe; ITP 2026 [@OLIVEIRA2026103719] takes 4 more and does carry
one, so those are not bought with the guarantee. What holds with margin is
narrower: SPC leads every rival carrying a worst-case bound on `books` at both
values of $C$, 12 of 12 configurations with no unresolved cell, the closest at
0.915x. Three honesties bound the section. The sweep charges SPC two block
decodes for an entry-bounds test that a real columnar store serves free from
footer metadata, so the figures are pessimistic to SPC. `fb` is the weakest
column, which is the same ordering of datasets the rest of the paper reports.
And the codec is a choice: this sweep decodes scalar variable-byte deltas,
where a production encoding more often bit-packs inside a miniblock and unpacks
with SIMD, which in Lemire & Boytsov's measurements [@Lemire_2015] is two to
three times the throughput and therefore two to three times less cost per
comparison, the configuration most likely to carry these ratios back across
1.00x. What this section establishes is that the crossover is reachable in a
real cost model, not that it holds for every encoding of a key column.

## The Binary Prefix Parameter Is Not Self-Tuning {#sec:prefix-tuning}

Section \ref{sec:prefix} reports the prefix as a secondary result partly
because $k$ is hand-tuned at 12 / 16 / 22. The obvious principled rule (derive
$k$ from gap dispersion, tying it to the applicability criterion this paper
already states) was tested and does not exist. On controlled
Gamma-distributed synthetic data the optimal prefix is $k = 0$ for every
coefficient of variation from 0.25 to 2.0, yet real `books` has a median local
gap CV of 1.08, squarely inside that band, and there the prefix pays 2.14x at
matched $C$. So $k$ is not a function of gap CV. Two consequences matter beyond
the prefix. The gap-CV criterion must be stated for probe counts only. And
probe count cannot locate the prefix optimum even in principle, because binary
probes are still probes, so a $k$-level prefix adds exactly $k$ of them and the
prefix trades more probes for cheaper ones: the mechanism exists only in the
time domain, which is also why $k$ is partly a property of the hardware rather
than of the data.

## An Optional Predictor: Safe, and Mostly Not Worth It {#sec:predictor}

Because Theorem 1 is independent of prediction quality, SPC can expose the
first-probe predictor as a replaceable component without endangering the
guarantee. We report what that buys as an upper bound rather than a proposed
algorithm: models are fitted offline over the whole array and handed in free,
so whatever this configuration cannot achieve, no query-time predictor of the
same family can either. One direction warning belongs with it: interpolation
predicts index from key, so the model to supply is the *inverse* of the
key-generating law; for $A[i] = i^{2}$ it is a square root, not a quadratic.

The guard is what makes the dial safe. On `books` the median first-probe error
spans 17.3x across the eight models tested while the resulting probe count
spans only 1.15x, nowhere near the bound of 57, so a badly chosen model costs
roughly 15% of the average case and cannot break the guarantee. An optional
predictor would be unsafe to offer in an unguarded interpolation search; here
it is safe by construction. It is also, on real data, not worth using, and the
floor is the diagnosis: supplying an exact analytic law cuts probes by up to
5.20x on synthetic data, but the best fitted global model gains only 1.02x to
1.08x on the real datasets, and handing SPC the exact rank finishes `books` in
1.30 probes where the best fitted family still needs 11.32. The residual is not
a wrongly chosen family: no two-to-five-parameter curve describes these
distributions. Adaptivity also beats correctness-in-principle, and the band is
a knife-edge: a 2% error in a supplied exponent erases the entire benefit and a
5% error is worse than supplying nothing. On simulated sensor streams, where a
generating law is most confidently known, the supplied law loses to the default
in every perturbed condition tested: a 1% clock drift costs 5.79 probes
against the default's 2.03, at a local gap CV of 0.000, which is why the
criterion of Section \ref{sec:applicability} cannot be extended to model
fitness. The default's anchors are actual keys, so it re-fits to the data as
realised where a fixed analytic law cannot track its own error. Supply an
equation only where it is exact and the keys really are generated by it.

## Slope Blending Is Not Inert {#sec:blending}

The evaluated configuration sets $\alpha = 0$, discarding the global slope
entirely. It would be convenient to report that blending makes no difference,
and it is not true: blending helps on smooth synthetic data (cubic, 1.21x) and
hurts on real data (`books`, 1.27x). $\alpha = 0$ wins overall, but because the
global slope is set by unrepresentative extreme keys, not because the blend is
without effect.

## Scope Against Index-Based Methods {#sec:scope-indexes}

Learned indexes and cache-efficient layouts are faster than SPC, and this paper
does not dispute it; Eytzinger-layout search with prefetching is the fastest
method measured anywhere in this work. The comparison is therefore scoped on
two axes, and space is deliberately not one of them: Berney et al. construct an
implicit cache-efficient layout in place [@Berney_2022] and RadixSpline's index
is under 1% of the data [@10.1145/3401071.3401659], so an argument resting on
auxiliary space would be refuted by the literature it cites. The two axes that
survive are the absence of a build phase and an unmodified array. SPC answers
its first query at the same cost as its millionth and leaves the input
untouched, where the index-based methods pay a construction cost first (on the
order of two seconds for an Eytzinger layout at this $n$, and tens of seconds
to train the learned models [@10.14778/3421424.3421425]), and either reorder
the array or allocate a structure beside it. Where a sorted array is queried
few times, is shared immutably, or cannot be reorganised, that difference is
the whole decision. Where it is queried many times and may be restructured, a
learned index is the better choice, and this paper says so.

## Remaining Limitations {#sec:remaining}

Three further limitations are stated without supporting experiments, to avoid
implying coverage that does not exist. Three real datasets is a narrow base:
the anchor count, $\rho$, $C$ and the prefix $k$ all turn out to be
distribution-dependent, and three points cannot support a fit. The evaluation
is single-threaded and all absolute times come from one machine, a 15 W hybrid
mobile part; the cache-contention effect of Section \ref{sec:wallclock} is
itself evidence that the wall-clock ordering within the family is
platform-sensitive, where the probe results are not. The AMD Zen 3 check
corroborates the per-probe ratio and not the absolute cost, being at
$n = 10^{7}$ on one dataset and unpinned, so full platform independence is not
established, and Section \ref{sec:harness-ownership} reports what a second
compiler does to each routine, including to the branch-free baseline, which it
affects more than it affects SPC. And only present keys are queried in the
headline tables; absent keys are cheaper for a bounded method, so this is the
conservative choice, but the distribution of absent-key costs is not
characterised.

One further disclosure belongs here, and unlike the three above it is backed by
measurement rather than stated for want of it. The wall-clock figures for
$C = 3$ were taken before an implementation change made in December 2026, and
they are a lower bound on what the released artifact now does: building the
tree as it stood before that change and the tree as released, and timing both
on one machine in one session, puts $C = 3$ at 2579 ns against 1865 ns on
`books`, while the branch-free baseline is unchanged between the two builds at
693 and 712 ns. The probe counts, which carry the paper's central claim, are
identical across both builds. We report the earlier, slower timings rather than
restate them, because re-measuring one row of a wall-clock table means
re-measuring every row of it in the same session, and the figures for $C = 2$,
the configuration the contribution rests on, are unaffected.


# Conclusion {#sec:conclusion}

The interval between progress tests is a design parameter that guarded
interpolation search has always had and never exposed. We have parameterised
it, proved a worst-case bound linear in it that holds for any predictor
whatever, and measured the trade-off the parameter controls. At a worst case of
57 probes on 200-million-key datasets, matching Interpolated Binary Search
exactly, SPC needs 1.29x to 1.52x fewer probes than the strongest bounded rival
on each dataset, and a sweep of $C$ over a 128-fold range locates both the
mechanism and the point past which the dial purchases only a worse guarantee.

Whether that is worth anything depends on what a comparison costs, and we have
measured where the answer turns rather than argued about it. Against
branch-free binary search, SPC overtakes it in wall clock at $C = 2$ between 62
and 68 ns per comparison on `books`, 80 and 86 on `wiki_ts` and 111 and 124 on
`fb`: roughly the cost of one cache miss, and orders of magnitude below a
comparison that reaches storage or decodes a compressed block. Past that point
the timing ratio converges on the reciprocal of the comparison ratio, matching
the prediction to within 0.01 on all three datasets at both $C = 2$ and
$C = 3$, which is an independent check that the comparison accounting is sound.

Two boundaries deserve to be stated beside the result rather than discovered
later. The window itself is not new: relaxed-progress windows with a tunable
length are long established in nonlinear optimisation, and what is new here is
attaching a counted worst case to the length. And below the crossover the probe
reduction does not become a speed-up at all: SPC pays 166.3 ns per probe
against 21.6, no global analytic predictor we could fit comes within 3x of the
3.5-probe break-even, and fewer distinct block accesses do not convert either,
because binary search enjoys locality of reuse where a predictive method has
only locality of access. Speculating across several candidate addresses, the
escape route this work previously left untested, was built and measured and
provides none.

The binary-prefix variant of Section \ref{sec:prefix} is faster and has a
tighter bound than pure SPC, precisely because it spends cheap cached probes
before expensive predicted ones; deriving its hand-tuned parameter
principledly is the most promising open problem this work leaves, and relating
$C$ to measurable properties of the key distribution is the natural second. The
contribution is the bound, and the guard is what earns it: because the
guarantee is independent of prediction quality, the predictor can be replaced,
even badly, without endangering the worst case.


# References {.unnumbered}

<!-- GENERATED by scripts/build_references.py -- do not hand-edit.
     Numbered by order of first appearance, in ACM Reference Format.
     Regenerate after any citation change:
     python3 scripts/build_references.py -->

[1] Yehoshua Perl, Alon Itai, and Haim Avni. 1978. Interpolation search—a log logN search. Commun. ACM 21, 7 (July 1978), 550–553. https://doi.org/10.1145/359545.359557  
[2] Nicola Santoro and Jeffrey B. Sidney. 1985. Interpolation-binary search. Information Processing Letters 20, 4 (May 1985), 179–181. https://doi.org/10.1016/0020-0190(85)90046-8  
[3] Adnan Saher Mohammed, Şahin Emrah Amrahov, and Fatih V. Çelebi. 2021. Interpolated binary search: An efficient hybrid search algorithm on ordered datasets. Engineering Science and Technology, an International Journal 24, 5 (2021), 1072–1079. https://doi.org/10.1016/j.jestch.2021.02.009  
[4] Dan E. Willard. 1985. Searching Unindexed and Nonuniformly Generated Files in log log N Time. SIAM Journal on Computing 14, 4 (1985), 1013–1029. https://doi.org/10.1137/0214071  
[5] Biagio Bonasera, Emilio Ferrara, Giacomo Fiumara, Francesco Pagano, and Alessandro Provetti. 2015. Adaptive search over sorted sets. Journal of Discrete Algorithms 30 (2015), 128–133. https://doi.org/10.1016/j.jda.2014.12.007  
[6] Peter Van Sandt, Yannis Chronis, and Jignesh M. Patel. 2019. Efficiently Searching In-Memory Sorted Arrays: Revenge of the Interpolation Search?. In Proceedings of the 2019 International Conference on Management of Data. Association for Computing Machinery, 36–53. https://doi.org/10.1145/3299869.3300075  
[7] R. M. Chamberlain, M. J. D. Powell, C. Lemarechal, and H. C. Pedersen. 1982. The watchdog technique for forcing convergence in algorithms for constrained optimization. In Algorithms for Constrained Minimization of Smooth Nonlinear Functions. Springer Berlin Heidelberg, 1–17. https://doi.org/10.1007/BFb0120945  
[8] L. Grippo, F. Lampariello, and S. Lucidi. 1986. A Nonmonotone Line Search Technique for Newton's Method. SIAM Journal on Numerical Analysis 23, 4 (1986), 707–716. https://doi.org/10.1137/0723046  
[9] W. W. Peterson. 1957. Addressing for random-access storage. IBM J. Res. Dev. 1, 2 (April 1957), 130–146. https://doi.org/10.1147/rd.12.0130  
[10] Yehoshua Perl and Edward M. Reingold. 1977. Understanding the complexity of interpolation search. Information Processing Letters 6, 6 (December 1977), 219–222. https://doi.org/10.1016/0020-0190(77)90072-2  
[11] Gaston H Gonnet, Lawrence D Rogers, and J Alan George. 1980. An algorithmic and complexity analysis of interpolation search. Acta Informatica 13, 1 (1980), 39–52. https://doi.org/10.1007/BF00288534  
[12] Andrew C. Yao and F. Frances Yao. 1976. The complexity of searching an ordered random table. In Proceedings of the 17th Annual Symposium on Foundations of Computer Science. IEEE Computer Society, 173–177. https://doi.org/10.1109/SFCS.1976.32  
[13] Erik D. Demaine, Thouis Jones, and Mihai Pătrașcu. 2004. Interpolation search for non-independent data. In Proceedings of the 15th Annual ACM-SIAM Symposium on Discrete Algorithms (SODA 2004). 522–523.  
[14] Jun-Lin Lin. 2024. Interpolation Once Binary Search over a Sorted List. Mathematics 12, 9, Article 1394 (2024). https://doi.org/10.3390/math12091394  
[15] Ivo F.D. Oliveira and Ricardo H.C. Takahashi. 2026. Minmax optimal list searching with log2⁡log2⁡n average cost. Journal of Computer and System Sciences 156 (2026), 103719. https://doi.org/10.1016/j.jcss.2025.103719  
[16] R. P. Brent. 1971. An algorithm with guaranteed convergence for finding a zero of a function. The Computer Journal 14, 4 (1971), 422–425. https://doi.org/10.1093/comjnl/14.4.422  
[17] M. Dowell and P. Jarratt. 1972. The “Pegasus” method for computing the root of an equation. BIT 12, 4 (December 1972), 503–508. https://doi.org/10.1007/BF01932959  
[18] Richard F. King. 1973. An improved pegasus method for root finding. BIT 13, 4 (December 1973), 423–427. https://doi.org/10.1007/BF01933405  
[19] Ned Anderson and Åke Björck. 1973. A new high order method of regula falsi type for computing a root of an equation. BIT 13, 3 (September 1973), 253–264. https://doi.org/10.1007/bf01951936  
[20] Kurt Mehlhorn and Athanasios Tsakalidis. 1993. Dynamic interpolation search. J. ACM 40, 3 (July 1993), 621–634. https://doi.org/10.1145/174130.174139  
[21] Tim Kraska, Alex Beutel, Ed H. Chi, Jeffrey Dean, and Neoklis Polyzotis. 2018. The Case for Learned Index Structures. In Proceedings of the 2018 International Conference on Management of Data. Association for Computing Machinery, 489–504. https://doi.org/10.1145/3183713.3196909  
[22] Paolo Ferragina and Giorgio Vinciguerra. 2020. The PGM-index: a fully-dynamic compressed learned index with provable worst-case bounds. Proc. VLDB Endow. 13, 8 (April 2020), 1162–1175. https://doi.org/10.14778/3389133.3389135  
[23] Jialin Ding, Umar Farooq Minhas, Jia Yu, Chi Wang, Jaeyoung Do, Yinan Li, Hantian Zhang, Badrish Chandramouli, Johannes Gehrke, Donald Kossmann, David Lomet, and Tim Kraska. 2020. ALEX: An Updatable Adaptive Learned Index. In Proceedings of the 2020 ACM SIGMOD International Conference on Management of Data. Association for Computing Machinery, 969–984. https://doi.org/10.1145/3318464.3389711  
[24] Goetz Graefe. 2006. B-tree indexes, interpolation search, and skew. In Proceedings of the 2nd International Workshop on Data Management on New Hardware. Association for Computing Machinery, 5–es. https://doi.org/10.1145/1140402.1140409  
[25] Mihai Pătrașcu and Mikkel Thorup. 2006. Time-space trade-offs for predecessor search. In Proceedings of the Thirty-Eighth Annual ACM Symposium on Theory of Computing. Association for Computing Machinery, 232–240. https://doi.org/10.1145/1132516.1132551  
[26] Hongchao Zhang and William W. Hager. 2004. A Nonmonotone Line Search Technique and Its Application to Unconstrained Optimization. SIAM Journal on Optimization 14, 4 (2004), 1043–1056. https://doi.org/10.1137/S1052623403428208  
[27] Andreas Kipf, Ryan Marcus, Alexander van Renen, Mihail Stoian, Alfons Kemper, Tim Kraska, and Thomas Neumann. 2020. RadixSpline: a single-pass learned index. In Proceedings of the Third International Workshop on Exploiting Artificial Intelligence Techniques for Data Management. Association for Computing Machinery, Article 5, 5 pages. https://doi.org/10.1145/3401071.3401659  
[28] Ryan Marcus, Andreas Kipf, Alexander van Renen, Mihail Stoian, Sanchit Misra, Alfons Kemper, Thomas Neumann, and Tim Kraska. 2020. Benchmarking learned indexes. Proc. VLDB Endow. 14, 1 (September 2020), 1–13. https://doi.org/10.14778/3421424.3421425  
[29] Paolo Ferragina, Fabrizio Lillo, and Giorgio Vinciguerra. 2021. On the performance of learned data structures. Theoretical Computer Science 871 (2021), 107–120. https://doi.org/10.1016/j.tcs.2021.04.015  
[30] Paul-Virak Khuong and Pat Morin. 2017. Array Layouts for Comparison-Based Searching. ACM J. Exp. Algorithmics 22, Article 1.3 (May 2017), 39 pages. https://doi.org/10.1145/3053370  
[31] Kyle Berney, Henri Casanova, Ben Karsin, and Nodari Sitchinava. 2022. Beyond Binary Search: Parallel In-Place Construction of Implicit Search Tree Layouts. IEEE Transactions on Computers 71, 5 (May 2022), 1104–1116. https://doi.org/10.1109/tc.2021.3075392  
[32] Jun Rao and Kenneth A. Ross. 1999. Cache Conscious Indexing for Decision-Support in Main Memory. In Proceedings of the 25th International Conference on Very Large Data Bases (VLDB '99). Morgan Kaufmann Publishers Inc., 78–89.  
[33] Changkyu Kim, Jatin Chhugani, Nadathur Satish, Eric Sedlar, Anthony D. Nguyen, Tim Kaldewey, Victor W. Lee, Scott A. Brandt, and Pradeep Dubey. 2010. FAST: fast architecture sensitive tree search on modern CPUs and GPUs. In Proceedings of the 2010 ACM SIGMOD International Conference on Management of Data. Association for Computing Machinery, 339–350. https://doi.org/10.1145/1807167.1807206  
[34] Andreas Kipf, Ryan Marcus, Alexander van Renen, Mihail Stoian, Alfons Kemper, Tim Kraska, and Thomas Neumann. 2019. SOSD: A Benchmark for Learned Indexes. In NeurIPS Workshop on Machine Learning for Systems. https://doi.org/10.48550/ARXIV.1911.13014  
[35] Y. Perl and L. Gabriel. 1992. Arithmetic interpolation search for alphabet tables. IEEE Transactions on Computers 41, 4 (April 1992), 493–499. https://doi.org/10.1109/12.135562  
[36] Daniel Lemire and Leonid Boytsov. 2015. Decoding billions of integers per second through vectorization. Software: Practice and Experience 45, 1 (2015), 1–29. https://doi.org/10.1002/spe.2203  


\appendix

# Artifact: Provenance of Every Table and Figure {#app:provenance}

Every number in this paper is produced by one `make` target in the artifact of
Section \ref{sec:artifact}, writing one file under `results/`. This appendix is
the index from a claim to that command, so that verifying a figure does not
require reading the artifact's own build system first; the supplementary tables
are indexed the same way in the supplement itself. Three conventions hold
throughout. One table is drawn from one file, and a ratio is never formed from
two harnesses. Probe, read, comparison and fault columns are deterministic,
which is why single runs source them and why they reproduced exactly across the
host reboot of Section \ref{sec:timing}. Only wall-clock columns need the
repeated-run protocol, and each table carrying one says how many runs it is a
median of.

: Provenance of every table and figure: the claim it carries, the result file it is read from, and the command that regenerates that file. Targets are run from the artifact root. `make figures` regenerates all eight figures from the result files already present, so a figure needs both its data target and `figures`. The rows carrying no result file report a specification rather than a measurement, and each names what fixes it instead.\label{tab:provenance}

| table / figure | result file | `make` target |
|---|---|---|
| Table \ref{tab:params} | — (`SpcParams` defaults in `src/core/keyed-search.h`) | — |
| Table \ref{tab:bound-c} | — (analytic, from \eqref{eq:bound}); checked by `completeness-correctness.txt` | `completeness-correctness` |
| Table \ref{tab:opcounts} | `family-comparison.txt` | `family-comparison` |
| Table \ref{tab:guard-c} | `guard-ablation.txt` | `guard-ablation` |
| Table \ref{tab:wallclock} | `family-comparison-dispersion.txt` | `family-comparison-ten` |
| Table \ref{tab:bestbinary} | `eytzinger-baseline-run{1,2,3}.txt` | `eytzinger-baseline` |
| Table \ref{tab:crossover-c} | `keyed-crossover-x24-run{1..5}.txt`, summarised in `keyed-crossover-x24-brackets.txt` | `keyed-crossover-x24` |
| Table \ref{tab:hybrid} | `family-comparison-dispersion.txt` | `family-comparison-ten` |
| Table \ref{tab:dispersion} | `cv-sweep.txt` | `cv-sweep` |
| Table \ref{tab:scaling} | `scaling-probes.txt` | `scaling-probes` |
| Table \ref{tab:faults} | `out-of-core-querysweep.txt` | `out-of-core` |
| Figure \ref{fig:design-space} | — (drawn, no data) | `figures` |
| Figure \ref{fig:guard-mechanism} | `guard-trace.txt` | `guard-trace`, `figures` |
| Figure \ref{fig:flowchart} | — (drawn from `src/core/keyed-search.h`, and checked against it) | `flowchart` |
| Figure \ref{fig:sosd-probes} | `family-comparison.txt` | `family-comparison`, `figures` |
| Figure \ref{fig:guard-ablation} | `guard-ablation.txt` | `guard-ablation`, `figures` |
| Figure \ref{fig:worst-case} | `worst-case-verify.txt` | `worst-case-verify`, `figures` |
| Figure \ref{fig:wall-clock} | `keyed-crossover-dispersion.txt` (left) + `keyed-crossover-branchless.txt` (right) | `keyed-crossover-ten`, `keyed-crossover-branchless`, `figures` |
| Figure \ref{fig:cv-sweep} | `cv-sweep.txt` + `gap-dispersion.txt` (the reference rules) | `cv-sweep`, `gap-dispersion`, `figures` |
| Figure \ref{fig:block-accesses} | `block-accesses.txt` | `block-accesses`, `figures` |

## Reproducing the Pinned Host

Two properties of the host will move a timing figure by more than any result in
this paper claims. Before any timing run, as root:

```
echo 1  > /sys/devices/system/cpu/intel_pstate/no_turbo
echo 45 > /sys/devices/system/cpu/intel_pstate/min_perf_pct
echo 45 > /sys/devices/system/cpu/intel_pstate/max_perf_pct
for g in /sys/devices/system/cpu/cpu*/cpufreq/scaling_governor; do
  echo performance > "$g"
done
```

That fixes boost and thermal drift. The second property is the hybrid topology:
`cpu0`–`cpu3` are P-cores and `cpu4`–`cpu11` E-cores, a 1.44x spread on
thread placement alone, so every wall-clock target runs through `taskset -c 0`,
encoded in the build system rather than left to the operator; `BENCH_PIN=`
disables it on a uniform part. `make pin-check` verifies all of it and prints
six lines: `no_turbo` (want 1), `min_perf_pct` and `max_perf_pct` (45), the
governor (`performance`), `cpu0` sampled under load (want ~1300 MHz), and
huge-page backing of a 1.6 GB probe allocation.

The sixth line is the one that is easy to skip and the one that invalidated a
whole sweep. Pinning is necessary and not sufficient. A run that read
`1 / 45 / 45 / performance`, `cpu0` at 1300 MHz under load, and a burn
calibration of 3.088–3.102 ns per iteration across six blocks (every check
this work had) was still 13–16% slow on all four algorithms, because
transparent huge pages backed only 76% of its 1.6 GB array, and the burn chain
performs no memory traffic so no calibration tell can see it. Transparent
huge-page defrag is `madvise` on this host, so the kernel will not compact for
an ordinary allocation and the remedy is a reboot rather than a setting: boot
fresh and confirm that a 1.6 GB allocation raises `AnonHugePages` by its full
size before quoting a nanosecond. Ratios survive the effect; absolute times and
the crossover thresholds do not.
