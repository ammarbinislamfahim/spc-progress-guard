# Supplementary material

Companion to *SPC: Interpolation Search with a Tunable Progress Guard*. Every
table here is referred to from the paper and was moved out of it for length;
nothing in this file is a new measurement. The sourcing rules of the paper
apply unchanged: one table is drawn from one harness, named with the table, and
no ratio is formed across harnesses.

Each section gives the result file and the `make` target that regenerates it,
so this file is indexed the same way as the paper's Appendix A.

---

## S1. Query protocol by harness

`results/*` — the harness sources and their `make` recipes.

The seed column is the literal that seeds the query draw in each harness's own
source, given so that a reader can reproduce a query set exactly rather than
only in distribution. Harnesses sharing a binary necessarily share a seed,
which is why the three `family-comparison` rows and the three `keyed-crossover`
rows agree, and it is also why the probe columns of those files reproduce
across runs and across the 2026-12-03 reboot.

| harness | queries | absent keys | query seed | owns |
|---|---:|---|---:|---|
| `family-comparison` | 50,000 | none | 20261105 | Table 3, Figure 4 |
| `family-comparison-dispersion` | 50,000 | none | 20261105 | Tables 5 and 8 (median + IQR of ten pinned runs) |
| `family-comparison-median` | 50,000 | none | 20261105 | nothing — superseded by the ten-run file above; retained as the provenance record |
| `family-comparison-x16` | 50,000 | none | 20261105 | S4 (`osm_cellids` at *n* = 1.6 × 10⁸) |
| `family-comparison-x16-dispersion` | 50,000 | none | 20261105 | S9 (ratios only, median of ten pinned runs) |
| `gap-dispersion-x16` | — (no search is run) | — | none | the paper's κ for the three further distributions |
| `guard-ablation` | 20,000 | **30%** | 999 | Table 4, Figure 5 |
| `guard-ablation --unguarded` | 20,000 real and gap-CV; **1,000 analytic** | **30%**, and none on the six analytic shapes | 999 real, 777 gap-CV, 42 analytic and full-scale plateau | S5 |
| `checkpoint-ablation` | 20,000 | **30%** | 999 (guard-ablation's queries verbatim, so its control column reproduces Table 4) | S6 |
| `willard-fidelity` | 50,000 | none | 20261105 (`family-comparison`'s queries verbatim) | the Willard diagnosis and θ sweep |
| `worst-case-verify` | 50,000 real, 20,000 synthetic | none | 7 | S7, Figure 6 |
| `guard-trace` | 2,000 | none | 20261124 | Figure 2 |
| `keyed-crossover` | 200,000 | none | 20261105 | superseded for Table 7; retained as the provenance record |
| `keyed-crossover-branchless` | 200,000 | none | 20261105 | S10, Figure 7's right panel |
| `keyed-crossover-x24` | 200,000 | none | 20261105 | Table 7 (median of **five** full-grid runs per configuration) |
| `keyed-crossover-dispersion` | 200,000 | none | 20261105 | Figure 7's left panel (median + IQR of ten pinned runs, zero-cost row only) |
| `decoded-blocks` | 100,000 | none | 20261128 | S11, S12 |
| `eytzinger-baseline-run{1,2,3}` | 200,000 | none | 20261105 | Table 6, the paper's ns per probe |
| `cv-sweep` | 20,000, at *n* = 10⁷ | none | 424242 | Table 9, Figure 8 |
| `model-family-sweep` | 5,000 | **30%** | 20261110 | the optional-predictor results |
| `gap-dispersion` | — (no search is run) | — | none | the paper's CV and κ |

Four of these harnesses also generate data, and those generators carry their
own seeds: `cv-sweep`'s gamma-gap arrays and `guard-ablation`'s synthetic
arrays are both built with 20261105; `guard-ablation` draws queries on its
synthetic shapes with 777 rather than 999 and both builds and queries its six
analytic shapes with 42; and `model-family-sweep` uses 42 on the analytic
shapes while its real datasets use the seed tabulated above. The remaining
harnesses — those owning a verification result rather than a query protocol —
are seeded as literals in their own source: `completeness-correctness`,
`out-of-core`, `prediction-error-profile`, `scaling-verify`, `string-keys` and
`block-accesses`. No harness seeds from a clock, a process id or the
environment, and the one harness that will accept a seed as a command-line
argument (`block-accesses`) is passed none by its `make` recipe.

---

## S2. Port fidelity

`results/family-comparison-x16.txt` — `make family-comparison-x16`.

Each baseline against a number its own paper states. The right-hand column is
probes per query on the `uniform` set (*n* = 2 × 10⁸, lg lg *n* = 4.79), the one
distribution for which these analyses commit to a figure; deterministic for a
fixed query set. A worst-case row is a bound and not an average, so for those
rows the column tests only that it is not exceeded, and none is.

| method | the cost its own paper states | probes, uniform |
|---|---|---:|
| interpolation, unguarded | lg lg *N* average, uniform keys (= 4.79) | 5.00 |
| TIP 2019 | no bound; fastest of their two on smooth keys | 5.52 |
| SIP 2019 | no bound; its authors report regressions beyond 6000× | 6.10 |
| ITP 2026 | ≤ ⌈log₂ *n*⌉ worst case, O(lg lg *n*) average | 6.91 |
| IBS 2021 | 2⌈log₂ *n*⌉ + 1 = 57 worst case | 8.53 |
| Santoro & Sidney 1985 | 3⌈log₂ *n*⌉ = 84 worst case | 10.53 |
| Adaptive Search 2015 | 2⌈log₂ *n*⌉ = 56 worst case | 11.21 |
| IOBS 2024 | ⌈log₂ *n*⌉ + 1 = 29 worst case; one interpolated probe | 25.94 |
| binary search | ⌈log₂ *n*⌉ = 28 worst case | 26.65 |
| Willard 1985 | log log *N* expected on regular densities; **reports no experiment** | **26.64** |
| **SPC (C = 2 / C = 3)** — *this paper* | **57 / 85 worst case (Theorem 1)** | **7.58 / 5.30** |

Two rows need reading with care, and neither is a point in the paper's favour.
IOBS 2024 is not a lg lg *n* method and never claims to be: it interpolates
once and bisects thereafter, so what it claims is the tightest worst case of
any predictive method here, and its 25.94 against binary search's 26.65 is
precisely the single interpolated probe its argument predicts. And the
strongest row belongs to a rival — unguarded interpolation at 5.00 probes —
because uniform keys are interpolation search's textbook best case. That row
shows what the guard costs where it is not needed.

The check also settles a doubt about ITP, the method with the largest gap
between its published average cost and its measured one: 21.71 probes on
`books` against an lg lg *n* claim is a 4.5× discrepancy, and such a gap is
either a property of the keys or a defect in our port. It is the keys — the
same binary reads 6.91 on uniform.

**The Willard diagnosis** (`results/willard-fidelity.txt`, `make
willard-fidelity`). SIMPLE.RETRIEVE reads 26.64 probes on uniform keys,
indistinguishable from binary search's 26.65, and its probe counts on the three
real sets (23.66 / 25.76 / 23.96) are near-bisection in the same way. The key
normalisation his relaxation term requires *is* applied, so the explanation
degeneration is usually given does not fit. A separate harness replicates the
search loop with the coefficient θ of his relaxation term
Δᵢ = θ Nᵢ √lᵢ + φ √Nᵢ exposed, and reproduces the port query for query at his
θ = φ = 1 instantiation: zero disagreements in 50,000 queries on each of four
datasets, and zero wrong answers across all thirty-six rows of the sweep, which
is what excludes a miscoding of his three cut rules.

On uniform keys the cause is the relaxation term and not the predictor. The
interpolation estimate lands within **0.0185** of the live interval of the
answer; the probe actually taken, that estimate offset by ±Δᵢ, lands **0.2351**
away — twelve times further out than the estimate it corrects. 46% of the first
rule's probes and 49% of the second's clamp onto the interval endpoints, and
the two offset rules leave 0.679 and 0.657 of the interval behind them where
the third rule's unconditional bisection leaves 0.484: both predictive probes
do less than a halving would, so only every third probe makes progress and the
method reads as bisection. Scaling θ down recovers **11.43** probes from 26.64,
a **2.33×** reduction, with every query still answered correctly. His published
row therefore understates what his rules achieve on uniform keys by 2.33×, and
no θ reaches lg lg *n* = 4.79 — the floor is 11.43, because the third rule
bisects unconditionally and the φ√Nᵢ term survives θ → 0.

On the three real sets it is the other cause. There the interpolation estimate
is itself 0.098 to 0.159 of the interval away from the answer, so no choice of
offset could rescue it, and the sweep is non-monotone: the best θ improves
`books` by 1.21×, `wiki_ts` by 1.28× and `fb` by 1.03×, which is nothing. On
keys that are not regular the overshoot is partly earning its keep, which is
what a relaxation term is for.

---

## S3. Timing confounds identified and removed

The host procedure is in the paper's Appendix A; the huge-page row is
`pin-check`'s sixth line, and the quarantined run is kept at
`results/superseded/keyed-crossover-branchless-FRAGMENTED-HOST-2026-12-03.txt`.

| confound | measured effect | remedy |
|---|---|---|
| boost and thermal drift | identical code at 279 ns fresh, 415 ns after sustained load | `intel_pstate`: `no_turbo = 1`, `min = max_perf_pct = 45`, governor `performance` |
| hybrid core topology | P-cores and E-cores differ 1300 vs 900 MHz — a 1.44× spread on thread placement alone | `taskset -c 0`, encoded in the build system |
| algorithm-major loop order | table position correlated with accumulated heat, and SPC was registered last, so the bias ran *against* SPC | rep-major iteration with a discarded warm-up pass |
| dangling lambda captures | sweep closures captured loop locals by reference beyond their lifetime; every SPC row reported an identical 25.03 probes | explicit by-value capture |
| **huge-page fragmentation** | a 1.6 GB array backed by huge pages at only 76% instead of ~100% inflates every method's time 13–16% *uniformly*, leaving ratios intact but moving absolute thresholds | reboot before a timing run; verify that a 1.6 GB allocation raises `AnonHugePages` by its full size |

---

## S4. Probes and reads on the three further distributions

`results/family-comparison-x16.txt` — `make family-comparison-x16`.

The companion to the paper's Table 3, same harness, protocol and sweep. Cells
are `probes / reads`, 50,000 queries, zero wrong answers in all 120 rows.
`osm_cellids` is evaluated on the first 1.6 × 10⁸ keys, a prefix and not a
sample, and the `uniform` draw is capped at 2⁶³ because the loader is signed.

| method | bound | osm_cellids | uniform | lognormal |
|---|---:|---:|---:|---:|
| **SPC (C = 2)** | **57** | **29.75 / 34.75** | **7.58 / 12.58** | **11.35 / 16.45** |
| IBS 2021 | 57 | 28.71 / 33.71 | 8.53 / 13.53 | 16.77 / 21.85 |
| Adaptive Search 2015 | 56 | 29.56 / 34.56 | 11.21 / 16.21 | 22.39 / 27.49 |
| binary search | 28 | 26.33 / 27.33 | 26.65 / 27.65 | 26.59 / 27.66 |
| interpolation, unguarded | none | 671.73 / 676.32 | 5.00 / 10.00 | 996.58 / 1000.59 |
| *ratio to the stronger rival, probes* | | **0.965×** | **1.125×** | **1.478×** |

`osm_cellids` is the single dataset in this work where SPC is beaten on probes
by plain binary search (0.885×) *and* by the matched-bound rival (0.965×) at
the same time. It is not a win with a caveat. What it shows is a distribution
whose local structure defeats linear prediction while the guard still does its
job: the bound of 57 holds, nothing caps, and no answer is wrong.

---

## S5. Does the window earn its worse bound?

`results/adversarial-unguarded.txt` — `make adversarial-unguarded`.

Mean probes per query from `guard-ablation`'s `--unguarded` mode, which adds
the predictive methods carrying no worst-case bound beside SPC on identical
arrays and query sets. The protocol differs by group, as S1 records: the six
analytic shapes draw 1,000 queries with no absent keys, while the gap-CV,
plateau and real-dataset rows draw 20,000 with 30% absent. A bracketed figure
is the number of queries abandoned at the 1,000-probe cap, which makes the mean
beside it a **lower bound** and not an estimate. Zero wrong answers in all
thirteen sections. The real-dataset rows are this harness's query set, which is
why SPC at C = 2 reads 11.68 probes on `books` where the paper's Table 3 reads
11.59.

| key shape | binary | interp., unguarded | TIP 2019, guard = 4 | SPC C = 2 | SPC C = 3 |
|---|---:|---:|---:|---:|---:|
| linear, *n* = 10⁴ | 12.32 | 1.07 | 1.51 | 1.00 | 1.00 |
| cubic, *n* = 10⁴ | 9.32 | **58.35** | 21.16 (10) | 9.16 | 8.84 |
| quadratic, *n* = 5,000 | 11.27 | 14.88 | 4.61 | 6.47 | 4.69 |
| exponential, *n* = 30 | 4.14 | 13.12 | 7.05 | 5.63 | 6.21 |
| plateau, *n* = 10⁴ | 5.77 | 0.99 | 8.56 (7) | 0.99 | 0.99 |
| uniform random, *n* = 10⁴ | 12.32 | 3.08 | 3.33 | 3.17 | 3.03 |
| gap CV = 0.5, *n* = 10⁷ | 22.62 | 4.01 | 4.51 | 4.92 | 4.01 |
| gap CV = 1.0, *n* = 10⁷ | 22.62 | 4.84 | 5.51 | 7.03 | 5.15 |
| gap CV = 3.0, *n* = 10⁷ | 22.46 | 8.85 | 9.71 | 10.97 | 8.58 |
| plateau, *n* = 2 × 10⁸ | 22.26 | 16.13 | 12.35 | **7.59** | 16.13 |
| `books` | 26.85 | **229.39** (67) | 9.83 | 11.68 | 9.26 |
| `wiki_ts` | 25.46 | 67.73 | 8.86 (1) | 12.82 | 10.99 |
| `fb` | 26.95 | **1000.00** (20,000) | 23.58 | 21.03 | 20.52 |

Interpolation with a sequential correction, which is SIP's mechanism without a
guard, abandons every one of the 20,000 queries on all three real datasets and
15,593 of them at a gap CV of 3.0; SIP itself at guard = 4 abandons 273 on
`books` and 1,319 on `wiki_ts`. TIP at guard = 128 abandons twelve `fb`
queries.

One row is non-monotone in C, and the file rather than the argument is where it
comes from. On the full-scale plateau the mean at C = 3 is 16.13 probes against
7.59 at C = 2, with the guard firing 4.69 times per query against 2.63: at
C = 2 the guard bisects on every second probe and escapes the duplicate run in
a constant number of steps, and one cycle of extra patience is exactly the
wrong thing to spend on keys that carry no information. Those are means over
20,000 queries and are a different quantity from the 12 and 76 probes the paper
quotes for the worst observed query in `scaling-verify`'s own sweep.

---

## S6. The two ablations

`results/checkpoint-ablation.txt` — `make checkpoint-ablation`.

Probes per query under the two ablations, against the published algorithm.
`books` / `wiki_ts` / `fb`, 20,000 queries, the same query set as the paper's
Table 4. A negative percentage is *fewer* probes than the published algorithm.
The C = 4 row is a null control, not a result: the guard fires 0.19–0.62 times
per query there, so a large difference in that row would indicate a variant
changing paths that never fire rather than a finding. No answer changed in any
of the 48 rows.

| | published | eq. (7) on achieved width | secant follows the trigger |
|---|---|---|---|
| C = 1 | 24.58 / 25.29 / 25.90 | identical | identical |
| C = 2 | 11.68 / 12.82 / 21.03 | +0.00% / −0.00% / +0.00% | **−4.16% / −4.93% / +2.64%** |
| C = 3 | 9.26 / 10.99 / 20.52 | +0.00% / identical / +0.00% | −2.23% / −8.69% / −3.66% |
| C = 4 | 8.76 / 9.71 / 15.66 | identical / identical / +0.00% | −0.23% / −1.04% / −0.41% |

Equation (7) is inert in the direction the algebra predicts. At β = 0.5 the
achieved width equals the guarantee except when the bisection goes left on an
interval of even width, where it is one index smaller, so the next reduction
can only read *smaller* and fire more often; the firing rate duly rises, from
22.60 to 22.68 per query on `books` at C = 1. The C = 1 degeneracy survives the
ablation: the predictor's output is still discarded on 92.3% / 94.2% / 93.4% of
probes against the published 92.0% / 94.1% / 93.0%.

The secant ablation is *exactly* inert at C = 1, in firings as well as probes,
and that follows from the degeneracy itself: the probe after a firing is a
checkpoint whose baseline the correction has already halved, so it fires again
and the predictor is never consulted, while the probe after a *passing*
checkpoint carries the same pair either way. The one probe that could read the
changed pair is the one the degeneracy guarantees will not. Running both
ablations together reproduces the secant column to within 0.0007 probes
everywhere, so they do not interact.

---

## S7. Bound utilisation

`results/worst-case-verify.txt` — `make worst-case-verify`.

Worst observed probes as a fraction of the bound.

| | bound | books | wiki_ts | fb |
|---|---:|---:|---:|---:|
| C = 2 | 57 | 44 (77%) | 41 (72%) | **50 (88%)** |
| C = 3 | 85 | 66 (78%) | 70 (82%) | **76 (89%)** |
| C = 4 | 113 | 39 (35%) | 57 (50%) | 42 (37%) |

Across every configuration and dataset there were zero breaches and zero wrong
answers. The adversarial sweep (`scaling-verify`) never breaches the bound at
any *n* from 50 to 2 × 10⁸; at C = 2 the cost is 12 probes at every *n* ≥ 500
and utilisation falls from 0.73× at *n* = 100 to 0.21× at *n* = 2 × 10⁸, while
at C = 3 the probe count grows from 10 at *n* = 50 to 76 at *n* = 2 × 10⁸ and
utilisation reaches 0.89×. The 0.84× figure quoted in earlier drafts was the
maximum over a sweep truncated at *n* = 300,000; extending it four orders of
magnitude leaves every overlapping row unchanged and raises only the C = 3
maximum.

---

## S8. The three opt-in prefetch policies

`results/prefetch-variants-dispersion.txt` — `make prefetch-variants-ten`.

Against the evaluated default, C = 2, medians of ten pinned runs in nanoseconds
per query, 50,000 queries. Each policy is checked against the default on
probes, reads and answers and a row that disagreed would be voided; none was,
so these are differences in time alone. The interquartile range spans 22 to
75 ns across these rows, so a policy is reported as faster only where its upper
quartile falls below the default's lower quartile.

| prefetch policy, C = 2 | books | wiki_ts | fb |
|---|---:|---:|---:|
| none — the configuration evaluated throughout | 1833 | 2171 | 2865 |
| predicted index | 1843 | 2184 | 2872 |
| predicted index **+ interval midpoint** | **1756** | **2061** | **2521** |
| two bracketing candidates + midpoint | 1763 | 2103 | 2521 |
| **best policy ÷ none** | **0.96×** | **0.95×** | **0.88×** |

Prefetching the predicted index alone sits within 0.6 per cent of the default
and separates from it in none of the six dataset-by-C blocks measured, because
the hint cannot be issued early — the address depends on the value the probe
itself is waiting for. The policy that pays adds the midpoint of the live
interval, which at the evaluated guard slack of 0.5 is exactly the guard's
corrective probe: 4.2, 5.1 and 12.0 per cent at C = 2, and 10.5 per cent on
`fb` at C = 3, though on `books` and `wiki_ts` at C = 3 the gain does not clear
the quartile test and none is claimed there. Issuing both bracketing candidates
before the probe's own load is the only policy with a window in which to hide
latency, and it lands within the interquartile range of the single-midpoint
policy on every dataset. These nanoseconds come from a four-policy interleave
and may not be paired with any other table's.

---

## S9. Wall clock on the three further distributions

`results/family-comparison-x16-dispersion.txt` — `make family-comparison-ten-x16`.

**Ratios only.** The absolute nanoseconds of this sweep are withheld rather
than tabulated: its data-independent branch-free binary row ran 17 per cent
above the value the same row takes in the paper's Table 5, with pinning and
huge-page readbacks green at both ends of the sweep. A data-independent row
cannot be moved by the data, so the shift is host state, and it cancels in a
ratio while contaminating every absolute. No figure here may be compared with
another table's nanoseconds.

| ratio, median of ten pinned runs | osm_cellids | uniform | lognormal |
|---|---:|---:|---:|
| SPC (C = 2) ÷ branch-free binary | **7.10×** | **1.85×** | **3.22×** |
| SPC (C = 3) ÷ branch-free binary | 7.53× | **1.35×** | 2.81× |
| SPC (C = 2) ÷ `std::lower_bound` | 3.38× | **0.88×** | 1.53× |
| SPC (C = 3) ÷ `std::lower_bound` | 3.59× | **0.64×** | 1.33× |
| SPC (C = 2) ÷ strongest bounded rival | 1.32× | 1.49× | 1.16× |

On `osm_cellids`, C = 3 is *slower* than C = 2 (7.53× against 7.10×),
reversing the order seen on both other datasets in this same sweep and
interleave. That is consistent with its probe counts, where C = 3 buys almost
nothing (29.75 to 28.56), so the extra guard work goes unrepaid. Because the
comparison is within one file, protocol and interleave, it is a genuine
ordering.

---

## S10. Wall clock against charged per-comparison cost

`results/keyed-crossover-branchless.txt` — `make keyed-crossover-branchless`.

`books`, C = 2, one harness and one run. `std::lower_bound` is carried
alongside so the choice of baseline is visible rather than asserted.

| cost per comparison | SPC ns | branch-free binary ns | SPC / branch-free | `lower_bound` ns | SPC / `lower_bound` |
|---:|---:|---:|---:|---:|---:|
| 0.0 ns | 1897 | 882 | 2.15× | 1298 | 1.46× |
| 46.4 ns | 1998 | 1494 | 1.34× | 1715 | 1.16× |
| 55.6 ns | 2077 | 1739 | 1.19× | 1920 | 1.08× |
| 61.8 ns | 2051 | 1918 | 1.07× | 2071 | **0.99×** |
| 68.0 ns | 2068 | 2097 | **0.99×** | 2213 | 0.93× |
| 74.2 ns | 2096 | 2274 | 0.92× | 2388 | 0.88× |
| 111.3 ns | 2257 | 3348 | 0.67× | 3323 | 0.68× |
| 170.0 ns | 2801 | 5067 | 0.55× | 4988 | 0.56× |
| 340.0 ns | 5110 | 10015 | **0.51×** | 9733 | 0.53× |

Branch-free binary is still ahead at 61.8 ns and behind at 68.0 ns, and
`std::lower_bound` is still ahead at 55.6 ns and behind at 61.8 ns.

That zero-cost row is also measured ten times over, and the comparison is worth
stating because the two figures differ by more than their dispersion. The
paper's Figure 7 reports the same row as a median of ten pinned runs: 1861 ns
against 836, a ratio of **2.22×** where this single run gives 2.15×. The
difference is concentrated in the baseline — branch-free binary is 882 ns here
against a ten-run median of 836, 5.5 per cent high and above the highest of
those ten runs, where SPC is 1.9 per cent high. Every method in this run is 1
to 6 per cent slower than its ten-run median, the branch-free baseline most,
which is what a sweep over the whole cost grid in one sitting would be expected
to do.

An earlier version disclosed a consequence of that inflated baseline which has
since been measured, and the measurement withdraws it. The disclosure was that
an inflated baseline is easier to overtake, so every threshold would be biased
low by about one grid step. The full threshold grid was re-run five times on a
freshly booted pinned host, each repeat sweeping all six configurations before
the next began, with a calibration spread of 0.19 per cent across all thirty
blocks and huge-page backing at 100 per cent at both ends. **The inflation is
confirmed; the bias is not.** Those runs put the branch-free zero-cost base at
a median of 817 ns, making the 882 ns above 8.0 per cent high — a larger
discrepancy, not a smaller one — yet every bracket came back on the same grid
points. The reason is structural: a bracket is a *within-run* crossing, so a
perturbation that moves a run moves SPC and the baseline together and largely
cancels, where the 882-against-836 comparison that raised the concern is a
cross-run absolute. One bracket did move, and against the weaker baseline:
`std::lower_bound` on `books` at C = 2 is 62 to 68 ns as a median of five where
the single run read 56 to 62, with two of the five runs landing on the lower
step.

(One endpoint renders inconsistently without moving. `wiki_ts` at C = 2 prints
its upper bound as 86 or 87 ns across the five runs; both are the same grid
point, 28 burn iterations, whose cost falls on 86.5 ns — exactly the tie case
for the rounding the harness applies to the printed threshold, while the grid
row itself reads 86.5 in every run.)

---

## S11. The encoded column in nanoseconds

`results/decoded-blocks.txt` — `make decoded-blocks`.

SPC ÷ best binary on a compressed key column (*n* = 2 × 10⁸, C = 2). Below
1.00× SPC is faster. **Bold** marks a configuration SPC loses; † marks one left
unresolved, its ratio lying within the harness's 1.4% band of unity. The
raw-array control is the same comparison with no block encoding, and is not one
of the eighteen swept configurations.

| decode cache | decode mode | books | wiki_ts | fb |
|---|---|---:|---:|---:|
| 1 block | full block | 0.78× | 0.92× | 0.97× |
| 1 block | up to offset | 0.83× | 0.95× | **1.04×** |
| 64 blocks | full block | 0.65× | 0.83× | 0.82× |
| 64 blocks | up to offset | 0.75× | 0.93× | 0.94× |
| 1,024 blocks | full block | 0.79× | 1.01×† | 1.01×† |
| 1,024 blocks | up to offset | 0.91× | **1.15×** | **1.12×** |
| *raw-array control* | — | *2.24×* | *2.72×* | *3.57×* |

**The band is measured rather than assumed.** A ratio is reported as a win or a
loss only when it differs from unity by more than 1.4%; inside that band the
cell is left unresolved. The compressed column is a 228 MB buffer that does not
fit in any TLB, so a decode cache cleared between passes does not clear the
page tables with it, and a method timed late in a sequence runs on a warmer
page table than one timed early. The harness therefore warms the page tables
uniformly before every timed pass, and the residual was quantified by running
the whole sweep in forward and then reversed algorithm order: per-method times
still move by at most 1.4%, but the movement is common-mode within a
configuration — all eleven methods shift together — so it largely cancels in a
ratio, and the published ratios agree to within 0.007 between the two orders.

**The configuration is part of the claim.** Two of the three losses are `up to
offset` decodes at the largest decode cache — the cheaper mode and the biggest
cache, jointly the two choices that make a comparison cheapest — and both
unresolved cells sit at that same largest cache. That cache is the realistic
end of the sweep, not an extreme of it. The third loss does not fit the pattern
and is reported rather than explained away: `fb` at a 1-block cache with
up-to-offset decode is 1.04×, a loss at the *opposite* end of the cache sweep.
A 128-key block of eight-byte keys decodes to 1,024 bytes, so every block a
binary search can touch in the first ten levels of its descent — 2¹⁰ − 1 =
1,023 blocks, about 1 MiB of decoded keys — is a working set a server CPU holds
in its cache hierarchy with no software cache at all.

---

## S12. The encoded column against three comparison pools

`results/decoded-blocks.txt` — `make decoded-blocks`.

36 configurations: three datasets × C ∈ {2, 3} × six decode configurations.
Eleven methods, with no wrong answers in any of the 462 algorithm rows.

| SPC compared against | faster | slower | unresolved |
|---|---:|---:|---:|
| the best binary search (S11) | **30** | 4 | 2 |
| the best rival carrying a worst-case bound | **26** | 7 | 3 |
| the fastest method in the family | **13** | 21 | 2 |

Two rivals account for almost all of the family losses. **TIP 2019** takes 16
of the 21 — on `books` by 1.33–1.38× at C = 2 and on `fb` by 1.21–1.24×, in
both cases at a decode cache of 64 blocks or more. It carries no worst-case
bound, and it wins nothing on `wiki_ts`, where it exhausts its iteration cap on
a query in all twelve configurations and is excluded by the rule that a method
which refuses a query has not earned a win on time. **ITP 2026** takes 4 losses
and 1 unresolved cell, all on `wiki_ts` in up-to-offset mode, by up to 1.32×;
this is the one that bears on the argument directly, because ITP does carry a
worst-case bound — 29 probes against SPC's 57 at C = 2 — so it is not bought
with the guarantee.

What holds with margin: SPC leads every rival carrying a worst-case bound on
`books`, at both values of C — 12 of 12 configurations, with no unresolved cell
among them — the closest at 0.915× and the widest at 0.500×, so even the
closest clears the 1.4% band by six times its width. On `fb` at C = 3 the
strongest bounded rival in the 64-block configurations is **Willard 1985**, and
SPC leads it at 0.83× and 0.86×. `fb` is the weakest column here, 3 of 6 at
C = 2 with one further cell unresolved, which is the same ordering of datasets
the rest of the paper reports.

---

## S13. String keys

`results/string-keys.txt` — `make string-keys`.

472,094 real filesystem paths, comparisons performed as `memcmp` on separately
allocated strings.

| method | probes | comparisons | ns |
|---|---:|---:|---:|
| binary `lower_bound` | 17.89 | 18.89 | 1177 |
| Santoro & Sidney 1985 | 22.21 | 25.21 | 2284 |
| SPC (C = 3) | 43.54 | 46.54 | 3820 |
