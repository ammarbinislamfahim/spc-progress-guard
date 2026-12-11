# Which numbers to use — the single source of truth

**Written 2026-11-10, after a number that exists in no results file was found
asserted in six documents.** This directory holds 55 result files produced
across roughly a year, three implementations and two timing regimes. Nothing
said which were live. This file does.

**Rule: every number in the paper must come from a file in the AUTHORITATIVE
table below. If it is not there, it is not quotable.**

---

## 1. The authoritative numbers

Every figure verified against its file on 2026-11-10. **All wall-clock figures
re-verified against re-runs on a freshly booted pinned host on 2026-12-03**;
superseded wall-clock columns are kept inline, marked ⛔, because six documents
once quoted a number that existed in no file and the defence against that is to
keep the retired figure visible beside the live one.

### Probes and reads per query, n = 2×10⁸ — `family-comparison.txt` (`make family-comparison`)

The **probe and read columns are deterministic** — identical across repeated
runs — so a single run is sufficient for them. ⚠ **The file's own header says
`50000 queries, best of 3`, not "a single run"** (added here 2026-12-05, item
A6). For the probe and read columns quoted above that is
immaterial — they are run-invariant — but the file's **timing** columns are
best-of-three and are **not quotable** from here at all (see the ⚠ on the ns
column below). Describe this file as *probe columns, which are run-invariant;
the timing columns are best-of-three and are not quoted*, which is what
`journal.md` §6.1 already says, verbatim. Cells are **`probes / reads`**,
both from the file's own columns (reads added to this table 2026-11-26 under
revision item X1; every value re-read from the file that day).

| method | bound | books | wiki_ts | fb |
|---|---:|---:|---:|---:|
| **SPC (C = 2)** | **57** | **11.59 / 16.59** | **12.66 / 19.61** | **20.86 / 25.86** |
| SPC (C = 3) | 85 | 9.16 / 14.16 | 10.82 / 17.83 | 20.38 / 25.38 |
| IBS 2021 | 57 | 17.58 / 22.58 | 17.44 / 24.19 | 26.88 / 31.88 |
| Adaptive Search 2015 | 56 | 23.38 / 28.38 | 16.68 / 23.43 | 27.68 / 32.68 |
| Santoro & Sidney 1985 | 84 | 21.05 / 26.05 | 18.59 / 25.31 | 29.28 / 34.28 |
| Willard 1985 | 84 | 23.66 / 28.66 | 25.76 / 32.73 | 23.96 / 28.96 |
| IOBS 2024 | 29 | 27.54 / 32.54 | 25.88 / 32.73 | 27.66 / 32.66 |
| ITP 2026 | 29 | 21.71 / 21.71 | 22.36 / 22.36 | 24.88 / 24.88 |
| binary search | 28 | 26.65 / 27.65 | 25.23 / 28.04 | 26.65 / 27.65 |
| TIP 2019 | none | 9.68 / 33.83 | 8.65 / 35.96 | 23.46 / 61.03 |

⚠ **The `fb` column was re-measured on 2026-12-03** at `n = 199,999,991`, the
dataset's **real** keys, after the nine-key synthetic tail was found (revision
item X15). `books` and
`wiki_ts` are untouched at `n = 2×10⁸` and **reproduced to the digit**, which is
the regression check on the change. Every `fb` figure moved by less than 0.2
probes except Santoro & Sidney (28.19 → 29.28) and Willard (23.79 → 23.96).
The previous column, taken at the incidental `n = 199,999,995`, is archived at
`results/superseded/fb-199999995-2026-12-02/` and is **not** quotable.

**Matched-bound headline, probes: 1.52× / 1.32× / 1.29×** — **unchanged by the
`fb` re-measurement.** Recomputed from the table: 17.58/11.59 = 1.517,
16.68/12.66 = 1.318, 26.88/20.86 = 1.289. The stronger rival is IBS on books
and fb, Adaptive Search on wiki_ts. "Matched bound" means **bound = 57**, which
is why the `fb` comparator is IBS and not Willard (23.96 probes there, but an
84-probe bound) or ITP (24.88, bound 29).

**The same comparison in reads: 1.36× / 1.19× / 1.23×** — 22.58/16.59 = 1.361,
23.43/19.61 = 1.195, 31.88/25.86 = 1.233. The stronger rival is the *same*
method under both metrics on all three datasets, so the two rows are
like-for-like. SPC's reads are `probes + 5.00` on books and fb and
`probes + 6.95` on wiki_ts: 2 for the entry test, 2 interior Lagrange anchors
(`a = 4`), 1 to test the left neighbour of a hit, plus walking the duplicate run
on wiki_ts, the one dataset with substantial duplication (its share is printed
only in files listed NOT AUTHORITATIVE below, so it is not quoted here).
**The advantage is smaller in reads than
in probes and has to be reported as such** — the anchors and the entry test are
a fixed cost SPC pays and bisection does not.

### Comparisons per query — `keyed-crossover.txt` (`make keyed-crossover`)

⛔ **The `fb` rows of this table predate the `kFbRealKeys` correction and are
no longer quotable** (2026-12-03). `keyed-crossover.txt` was deliberately *not*
re-run at `n = 199,999,991`: the Makefile freezes it as the provenance of
figures taken 2026-11-05. **The live source for comparisons per query is
`keyed-crossover-branchless.txt`**, the next section — same harness, same query
set, same seed, one additional algorithm. Its `books` and `wiki_ts` rows
reproduce this table to the digit; its `fb` rows are at the corrected key count
and differ (SPC `C = 2` 20.85 there against 20.86 here, Santoro & Sidney 29.27
against 28.19). Quote `fb` comparisons from the branchless file only.

⚠ **A different query set from `family-comparison`, and only three algorithms.**
SPC `C = 2` on books is **11.61** probes here against 11.59 there. Never mix a
row of this table with a row of the one above. The file charges all three
algorithms `2 bounds + 1 cmp/probe + O(log d)`; cells are
**`probes / cmps / reads`**.

| method | books | wiki_ts | fb |
|---|---:|---:|---:|
| SPC (C = 2) | 11.61 / 14.61 / 16.61 | 12.66 / 17.62 / 19.62 | 20.86 / 23.86 / 25.86 |
| SPC (C = 3) | 9.17 / 12.17 / 14.17 | 10.80 / 15.82 / 17.82 | 20.38 / 23.38 / 25.38 |
| Santoro & Sidney 1985 | 21.07 / 24.07 / 26.07 | 18.58 / 23.32 / 25.32 | 28.19 / 31.19 / 33.19 |
| binary, `std::lower_bound` | 26.65 / 27.65 / 27.65 | 25.23 / 28.05 / 28.05 | 26.65 / 27.65 / 27.65 |
| **cmps, binary ÷ SPC, `C = 2`** | **1.89×** | **1.59×** | **1.16×** |
| cmps, binary ÷ SPC, `C = 3` | 2.27× | 1.77× | 1.18× |

Blocks are at lines 2 / 38 / 74 (`C = 2`) and 110 / 146 / 182 (`C = 3`); the
ratio rows reproduce from the cells (27.65/14.61 = 1.893, 28.05/17.62 = 1.592,
27.65/23.86 = 1.159) and match the file's own `SPC saves …` lines.

⚠ **The baseline here is `std::lower_bound`, not branchless binary.** That
matters everywhere else in this file, where the naive baseline is what produced
the discredited 1.3–2.8× speed figure. For *comparison counts* it does not
inflate the ratio — `lower_bound` is already at 27.65 — and the branchless
baseline is now **measured** rather than assumed: see the next section.
**1.89× is the conservative figure; against branchless binary it is 1.98×.**
The caution applies to wall clock, not to comparison counts: at the same
comparison count branchless binary runs at 21.6 ns/probe against
`std::lower_bound`'s 44.4 in the same pinned runs (see the ns-per-probe section
below).

⛔ **An earlier version of this paragraph said branchless binary "is flat at
28.00 probes in `family-comparison.txt`" and derived 28.00/14.61 = 1.92×. Do
not restore that.** The 28.00 in `family-comparison.txt` is not a measurement.
`src/tests/family-comparison.cpp:225` runs its branchless search on raw
`int64_t` and then *asserts* the cost — `*p += clog2n; *rd += clog2n;` — so the
column is a hardcoded `ceil(log2 n)`, and it charges nothing for the two
comparisons that version does perform outside the loop (the trailing
`lower_bound` fixup `a[pos] < x`, and the caller's membership test
`ap[g] != qs[i]`). Instrumented through the same `Stats` as every other
algorithm, branchless binary costs **29.00**, not 28.00. The 28.00 cell is
still correct as a statement about *loop iterations* and is left in place; it
is not a comparison count and must not be used as one.

### Comparisons per query, branchless baseline — `keyed-crossover-branchless.txt` (`make keyed-crossover-branchless`)

Revision item **X4**. Same harness, same query set and same seed as the table
above, with a fourth algorithm added: **branch-free binary search** (Khuong &
Morin), instrumented in `keyed-search.h` so every comparison is charged through
`KeyOps::cmp` and is commensurable with the other three. Cells are
**`probes / cmps`**; `reads` equals `cmps` for both binary variants.

| method | books | wiki_ts | fb |
|---|---:|---:|---:|
| SPC (C = 2) | 11.61 / 14.61 | 12.66 / 17.62 | **20.85 / 23.85** |
| SPC (C = 3) | 9.17 / 12.17 | 10.80 / 15.82 | **20.35 / 23.35** |
| Santoro & Sidney 1985 | 21.07 / 24.07 | 18.58 / 23.32 | **29.27 / 32.27** |
| binary, `std::lower_bound` | 26.65 / 27.65 | 25.23 / 28.05 | 26.65 / 27.65 |
| **binary, branchless** | **29.00 / 29.00** | **29.00 / 29.00** | **29.00 / 29.00** |
| **cmps, branchless ÷ SPC, `C = 2`** | **1.98×** | **1.65×** | **1.22×** |
| cmps, branchless ÷ SPC, `C = 3` | 2.38× | 1.83× | 1.24× |
| cmps, branchless ÷ `lower_bound` | 1.05× | 1.03× | 1.05× |

⚠ **Re-run 2026-12-03** at `fb`'s corrected key count (`n = 199,999,991`,
revision item X15) on a freshly booted pinned host. **The `books` and `wiki_ts`
columns reproduced to the digit**, which is the regression check; the bolded
`fb` cells are what moved. The ratio rows did not move.

Blocks are at lines 14 / 70 / 126 (`C = 2`) and 182 / 238 / 294 (`C = 3`). The
`books` and `wiki_ts` SPC, S&S and `lower_bound` rows **reproduce
`keyed-crossover.txt` exactly**, which is the check that the added algorithm
perturbed nothing; the `fb` rows deliberately do not, because
`keyed-crossover.txt` is frozen at the superseded key count (see the ⛔ above).
All six blocks report 0 wrong answers and the correctness gate passes at
196,268 checks over 49 shapes (up from 147,201 for three algorithms —
4/3 × 147,201 = 196,268).

Two properties of the branchless baseline, both of which make it the *stronger*
rival and are worth stating wherever it is quoted:

- **29.00 is flat across all three datasets and exactly `ceil(log2 n) + 1`.**
  28 loop iterations, which are data-independent because the loop has no early
  exit on equality, plus one comparison to resolve the landing slot to a
  `lower_bound` position. `cmps/probe` is exactly 1.00.
- **It needs no duplicate walk.** The loop tests `arr[base+half-1] < target`
  strictly, so it never steps over an equal run and the landing slot is already
  the first occurrence. The `O(log d)` cost `binary()` pays is simply absent,
  which is why its `reads` equals its `cmps`.

⚠ **Having *more* comparisons and *less* time is the whole point, not an
inconsistency.** Branchless binary charges 1.03–1.05× more comparisons than
`std::lower_bound` and is still faster at zero comparison cost, because it
mispredicts no branches and prefetches both continuations. That is exactly why
it is the baseline the crossover has to be measured against.

⚠ **`9.17 / 10.80 / 20.35` are this harness's `C = 3` probe means, and they are
real.** They are *not* `family-comparison`'s 9.16 / 10.82 / 20.38. Revision item
C12 removed those values from §6.8 because the chain they arrived by ran through
`gap-dispersion.txt`'s prose, not because they are fabricated.
§6.8 quotes `family-comparison`; this table is the only place
the keyed-crossover means are quotable from.

### Wall clock — `eytzinger-baseline-run{1,2,3}.txt`, **median of three**

⚠ **Re-measured 2026-12-03** on a freshly booted, pinned host with huge-page
backing verified at ~100%, and at `fb`'s corrected key count. **The gap against
the best optimised binary came out *wider*, not narrower**: the baseline gained
far more from the clean host than SPC did (books Eytzinger 648 → 512 ns, −21%,
against SPC's 1945 → 1895, −2.5%).

⚠ **What is measured and what is inferred.** Measured: the two columns, and
that a *separate* harness on the pre-reboot host ran 13–16% slow at 76%
huge-page backing (`superseded/keyed-crossover-branchless-FRAGMENTED-HOST-2026-12-03.txt`).
**Not** measured: the huge-page backing of the earlier `eytzinger-baseline`
run itself — the check did not exist when it was taken. So "fragmentation
explains the 21%" is an inference from the asymmetry plus the mechanism
(Eytzinger makes ~26 dependent random accesses over a 2.40 GB auxiliary
structure and is the most TLB-sensitive thing measured here; SPC's eleven
probes miss either way). Do not write it as a measurement. See §4 and the
`huge-page` row of `journal.md`'s confounds table.

⚠ **Never quote the ns column of `family-comparison.txt`.** That run put books
binary at 1377 ns against a median of 1261 — about 9% in our favour. Use
table A below for family wall clock, or this table for the baseline comparison.
`family-comparison-median.txt` is a provenance record only (see the ⚠ under
table B).

| | books | wiki_ts | fb |
|---|---:|---:|---:|
| branchless binary, unmodified array | 576 | 570 | 568 |
| Eytzinger + prefetch (2.40 GB aux, ~1.6 s build) | **512** | **511** | **506** |
| **best optimised binary** | **512** (Eytz.) | **511** (Eytz.) | **506** (Eytz.) |
| SPC (C = 2) | **1895** | **2237** | **2853** |
| **SPC slower than best binary by** | **3.70×** | **4.38×** | **5.64×** |
| SPC slower than branchless-on-unmodified by | 3.29× | 3.93× | 5.02× |
| probes/query, all three binary variants | 26.66 | 25.28 | 26.72 |
| probes/query, SPC (C = 2) | 11.39 | 12.79 | 20.82 |
| **probes, binary ÷ SPC** | **2.34×** | **1.98×** | **1.28×** |

`books` and `wiki_ts` are at n = 2×10⁸, `fb` at n = 199,999,991.

⚠ **The two probe rows were added to this table on 2026-12-05 (item A6)** because
`journal.md` §6.4 quotes a probe ratio from this harness ("2.3× fewer probes and
still loses by 3.3×") and the ratio was not indexed here. They are **this
harness's own probe columns**, byte-identical across run{1,2,3} — probes are
deterministic — so no median is involved. **Do not pair them with
`family-comparison`'s probe counts** (SPC 11.59 on books against 11.39 here):
different query sets, and §5.7 of the paper is the rule. The three binary
variants (`std::lower_bound`, `keyed::binary`, branchless) share one probe
column by construction, and Eytzinger's printed 26.66 is the same count on the
permuted layout.

⚠ **Eytzinger + prefetch is now the best optimised binary on all three
datasets.** ⛔ The caveat this file carried until 2026-12-03 — "not the same
algorithm on every dataset", branchless on books — is **false** and must not be
restored: on the clean host Eytzinger leads on books too (512 against 576).
What stays true is the reason it is reported apart: Eytzinger permutes the array
and costs 2.40 GB plus a ~1.6 s build, so it is **not** the Θ(1)-space,
unmodified-array regime SPC claims. The final row is the like-for-like
comparison inside that regime. **Never pair the 4.38/5.64 ratios with the
570/568 nanoseconds** — that mismatch is how
`litreview/handoff/paper-notes.md` came to assert that
branchless-on-unmodified was 5.17× faster on fb, which the raw files do not
support. `journal.md` §6.4 says "best binary search", which is correct.

Verified, per-run: branchless 574/576/584 → 576 (books), 566/576/570 → 570
(wiki_ts), 573/566/568 → 568 (fb); Eytzinger 513/509/512 → 512, 507/511/515
→ 511, 506/528/501 → 506; SPC 1894/1895/1906 → 1895, 2237/2233/2243 → 2237,
2879/2853/2843 → 2853. Ratios are median-SPC ÷ median-best.

⛔ **Superseded and not quotable, kept as the record** of the 76%-huge-page
host: branchless 596/592/617, Eytzinger 648/578/574, SPC 1945/2279/2967, best
binary 596 (branchless) / 578 / 574, ratios **3.26× / 3.94× / 5.17×** against
best and 3.26× / 3.85× / 4.81× against branchless. Anything quoting those six
ratios predates 2026-12-03.

### ns per probe — **166.3 against 21.6** (books, median of three)

⚠ **This was wrong in six documents until 2026-11-10 and is the reason this
file exists.** The figure asserted was **167.8**, which appears in *no results
file*. It came from dividing `eytzinger-baseline`'s SPC time by
`family-comparison`'s 11.59 probes — **two different harnesses with different
query sets**. `eytzinger-baseline` measures 11.39 probes and prints its own
ns/probe column: 166.3 / 166.3 / 167.3 → median **166.3**. Branchless binary:
21.5 / 21.6 / 21.9 → median **21.6**. (Eytzinger, the faster baseline, is
19.3 / 19.1 / 19.2 → **19.2**; `std::lower_bound` is 44.4 in the same runs.)

**Never divide a time from one harness by a probe count from another.**

⛔ The superseded 76%-huge-page figure was **170.8 against 22.4**; it is the
same measurement on a fragmented host and is not quotable.

⚠ **This ratio is 7.70×, and it is specific to n = 2×10⁸.** The same Intel
machine, same harness, same dataset at **n = 10⁷** gives **108.8 against 11.0 —
9.89×** (`crossplatform-amd-zen3.txt`). It is *larger* at the smaller n, because
at 2×10⁸ the binary baseline is itself missing DRAM and its per-probe cost rises
faster than SPC's. Note also that the **21.6 is branchless binary, not
`std::lower_bound`**, which is 44.4 in the same runs. Any cross-platform or
cross-n comparison must be made against the figure at the *matching* n.
`crossplatform-amd-zen3.txt` was taken 2026-11-15 and has **not** been re-run
on the clean host; only its within-run *ratios* are quotable anyway, and a
uniform 13–16% slowdown cancels in a ratio (that is why the huge-page confound
moves absolute thresholds and not ratios).

### The three extra distributions — `family-comparison-x16.txt`, 2026-12-05

Revision item **X16** (six datasets in the headline
tables). **Documented here 2026-12-08 (items X16/X23)** — the run was taken on
2026-12-05 and tracked, but it was never entered in this file, so under the
one-source-per-table rule none of it was quotable. **Probes and reads only.
⛔ The run is UNPINNED by design and no nanosecond in it is quotable**; the
pinned wall clock is a separate file (below). `osm_cellids` is evaluated at
**n = 1.6 × 10⁸**, a prefix cap, while `uniform` and `lognormal` are at
2 × 10⁸; the cap is a property of the dataset, so **the cap must be named
wherever the `osm_cellids` row is quoted.** 40 algorithm rows per dataset,
**0 wrong answers in all 120.**

| probes/query, $C = 2$ | osm_cellids | uniform | lognormal |
|---|---:|---:|---:|
| SPC pure (C = 2), bound 57 | **29.75** | **7.58** | **11.35** |
| SPC pure (C = 3), bound 85 — **added by F2, 2026-12-10**, because §6.8 quotes all three against κ | **28.56** | **5.30** | **9.48** |
| binary search, bound 28 | 26.33 | 26.65 | 26.59 |
| IBS 2021, bound 57 | 28.71 | 8.53 | 16.77 |
| Adaptive Search 2015, bound 56 | 29.56 | 11.21 | 22.39 |
| interpolation, unguarded (no bound) | 671.73 (41.8% capped) | 5.00 | 996.58 (99.0% capped) |
| **SPC ÷ binary** | **0.885x** | **3.516x** | **2.343x** |
| **SPC ÷ stronger bounded rival** | **0.965x** | **1.125x** | **1.478x** |

Reads per query, SPC against binary: 34.75 vs 27.33, 12.58 vs 27.65, 16.45 vs
27.66.

⚠⚠ **`osm_cellids` IS A DOUBLE NEGATIVE AND MUST BE REPORTED AS ONE.** SPC is
slower on probes than plain binary search (0.885x) **and** slower than the
matched-bound rival (0.965x) — the only dataset in the paper where it loses to
both comparators at once. **It is not a showcase with a caveat; it is a
counterexample.** The honest framing is that it is the dataset where the key
distribution defeats linear prediction *while the guard still holds*: bound 57,
no caps, no wrong answers.

⚠ **`uniform` PROVES THE RIVAL'S POINT, NOT OURS.** Unguarded interpolation
needs **5.00** probes there against SPC's 7.58, because uniform keys are
interpolation search's textbook best case. The row may be used only to show SPC
is close to the best possible predictor *while carrying a bound* — never to
argue SPC is fast.

`lognormal` is the clean win: **1.478x** over the stronger bounded rival while
unguarded interpolation **caps on 99.0% of queries** — the guard earning its
cost.

⚠⚠ **κ DOES NOT SEPARATE `uniform` FROM `lognormal`, and this is the finding to
carry out of X16.** ⚠⚠ **CORRECTED BY F2, 2026-12-10: this entry said
`gap-dispersion-x16.txt` publishes only `W = 4096`. It publishes BOTH, and the
manuscript quotes the W = 512 column** — the file runs `for w in 4096 512`
(Makefile, `gap-dispersion-x16`) and prints a full set of sections for each. The
window must be named with every figure, which is exactly why the claim that
there was only one was dangerous. Both columns, κ median:

| κ median | W = 4096 | W = 512 |
|---|---:|---:|
| `uniform` | 1.001 (CV 0.999) | **1.01** (CV 0.995) |
| `lognormal` | 0.9998 (CV 1.000) | **1.008** (CV 0.996) |
| `osm_cellids` (prefix, n = 1.6 × 10⁸) | 0.1599 (CV 2.501) | **0.2689** (CV 1.929) |

**§6.8 quotes the W = 512 column** (1.01, 1.008, 0.269), because that is the
window its three real-dataset figures use; the W = 4096 column is what the
finding below was first written against, and the finding holds at both. `uniform`
and `lognormal` are indistinguishable in either window, while SPC needs **7.58**
probes on one and **11.35** on the other and unguarded interpolation caps on
**0%** against **99.0%**. `osm_cellids` does separate, in either window, and it
is the dataset SPC loses on. **So a low κ predicts trouble but a
high κ predicts nothing** — the applicability criterion of §6.8 must not be
read as ordering these two, and §6.8 must say so. ⛔ **Do not quote this file's
own `Interpretation` paragraph** (lines 19, 49): it imports probe counts from a
different harness, which is the original sin the project rules name. Quote the
data rows. ⛔ **Nor its `global` rows** — scope of the 2026-12-05 promotion is
windowed statistics only.

**➕ A SECOND USE OF THE `uniform` SECTION, ADDED 2026-12-10 (item X17): it is
the only baseline-fidelity check in the project that the published analyses
commit a number to.** `lg lg n = 4.79` at `n = 2 × 10⁸`, and the uniform table is
the distribution Perl, Itai & Avni's analysis is stated for. Quotable probes per
query from the `uniform` section: unguarded interpolation **5.00**, TIP
guard = 4 **5.52**, SIP guard = 4 **6.10**, ITP **6.91**, IBS 2021 **8.53**,
Santoro & Sidney **10.53**, Adaptive Search **11.21**, IOBS 2024 **25.94**,
binary search **26.65**, SPC **7.58** at `C = 2` and **5.30** at `C = 3`.
(**IOBS added 2026-12-10** for Table \ref{tab:fidelity}. It is not a
counter-example to the sentence below: IOBS interpolates **once** and bisects
after, so its own claim is the tight `⌈log₂n⌉+1 = 29` bound and *not* `lg lg n`
— 25.94 against binary's 26.65 is the one interpolated probe, and that is what
its paper predicts.) Every predictive port lands at
`lg lg n` within a small constant, which no figure on a real SOSD set can show.

✅ **This resolves X17's ITP suspicion as a property of the keys, not a port
defect**: ITP reads 21.71 probes on `books` (`family-comparison.txt`) against
6.91 on uniform, from the same binary.

⚠ **AND IT FOUND ONE PORT THAT DOES NOT CLEAR THE CHECK — `Willard 1985
(SIMPLE.RETR)` at 26.64 probes on uniform**, against binary search's 26.65 in
the same section, where the analysis stated for the `alpha = 1/2, theta = phi = 1`
instantiation claims `log log N`. Its real-set probe counts are near-bisection in
the same way: **23.66 / 25.76 / 23.96** on books / wiki_ts / fb
(`family-comparison.txt`). The key normalisation his relaxation term needs *is*
applied, so the usual explanation does not fit, and **the cause is not
isolated**. ⛔ Do not write that his rows realise his analysis. §5.4 discloses
this and names the direction of the risk (a defective instantiation would mean
his row **understates** his method). The open half of X17 owns it.

### X16 wall clock — `family-comparison-x16-dispersion.txt`, 2026-12-08

Ten pinned runs, `make family-comparison-ten-x16`, `pin-check` green at head
**and** tail (`1/45/45`, governors `performance`, `cpu0 1300.01` under load,
huge-page probe **100%** both ends). ⛔⛔ **RATIOS ONLY. NO ABSOLUTE NANOSECOND
IN THIS FILE IS QUOTABLE, AND IT MAY NEVER BE PUT IN A TABLE BESIDE TABLE A.**
The reason is in the file itself and is recorded here because it is the
huge-page confound of §5.5 caught *in flight*:

**The evidence.** `binary, branchless` is the base row in both this file and
table A. Its work is independent of the key values — same addresses, same
28 iterations, same query count, same 40-algorithm interleave, same `reps = 3`.
It reads **654 / 671 / 660 ns** here against table A's **564 / 563 / 564**, i.e.
**17% slow**, and its dispersion is 3–5x worse (IQR 16–35 ns against 6.5–10).
A data-independent algorithm cannot be moved 17% by the dataset, so this is
host state, not a measurement of these distributions. **It is also datable:
tonight's *first* sweep put `books` `none` at 1833 ns against table A's SPC row
at 1834** — one nanosecond apart — so the host was clean at the start of the
session and had degraded by this sweep, after thirty 1.5 GB array allocations.
⚠ **The head/tail huge-page probe does NOT rule this out**: it allocates its own
1.6 GB *after* the last benchmark process has exited and freed its array, so it
measures THP availability at the quiet points and is blind to the middle of a
sweep. **Treat a green tail probe as necessary, not sufficient, for a multi-file
sweep** — this is the same lesson as `pin-check` green vs 3.09 ns/burn-iter, one
level further in.

Medians [IQR] in ns/query, each against **its own file's** base:

| | osm_cellids (1.6×10⁸) | uniform | lognormal |
|---|---:|---:|---:|
| SPC pure (C = 2) | 4762 [174.8] | 1219 [40.8] | 2106 [100.5] |
| SPC pure (C = 3) | 5052 [146.0] | **892** [40.2] | 1835 [83.8] |
| binary search | 1408 [93.2] | 1384 [40.8] | 1380 [43.8] |
| binary, branchless (base) | 671 [34.8] | 660 [17.0] | 654 [16.2] |
| IBS 2021 | 3602 [208.5] | 816 [29.8] | 1813 [66.0] |
| Adaptive Search 2015 | 3686 [204.5] | 1122 [19.5] | 2350 [39.5] |
| **SPC (C = 2) ÷ branchless** | **7.10x** | **1.85x** | **3.22x** |
| **SPC (C = 3) ÷ branchless** | **7.53x** | **1.35x** | **2.81x** |

Three results, all ratio-based and therefore surviving the confound:

1. ✳ **`uniform` is the first dataset in the project where SPC beats plain
   `std::lower_bound` binary search in WALL CLOCK**: 892 ns at $C = 3$ against
   1384, a 1.55x win, and 1219 at $C = 2$ also wins. **It still loses to
   branch-free binary (1.35x) and to IBS (816 ns)**, so this is not a speed
   claim — and §6.8's warning applies: uniform is interpolation's textbook best
   case, so the row shows SPC is close to the best possible predictor while
   carrying a bound, nothing more.
2. ⚠⚠ **`osm_cellids` is a double negative in TIME as well as in probes.** At
   7.10x the base it is beaten by both bounded rivals (IBS 3602, Adaptive 3686
   against SPC's 4762) — the probe loss of 0.965x becomes a far larger time
   loss, because SPC pays more reads per probe.
3. ⚠ **On `osm_cellids` alone, $C = 3$ is SLOWER than $C = 2$** (5052 vs 4762),
   reversing the order seen on `uniform` and `lognormal` in this same file and
   interleave. Consistent with its probe counts: $C = 3$ buys almost nothing
   there (29.75 → 28.56), so the extra guard work is not repaid. This is a
   within-file comparison and so is legitimate, unlike the A-vs-B reversal
   below, which confounds interleave with query count.

⚠ Dispersion here is far worse than in table A — IQR% of 1.7–6.6 and range% up
to 19.5 on the base row — which is the same host-state story. **No single run of
these three datasets would be worth anything**, and even the ten-run medians are
only safe as ratios.

### Across-seed CI and the per-query probe tail — `family-comparison-seeds*.txt`, 2026-12-05

Revision item **X6**, five query seeds (20261105–20261109), 50,000 queries each,
`reps = 1`, distribution capture on. **Documented here 2026-12-08 (item X24):**
the files existed and were covered by the `family-comparison*.txt` glob in the
authoritative list below, but nothing said what they *own*, so nothing in them
was quotable under the one-source-per-table rule. They own two things and
nothing else:

**(i) The across-seed CI on the matched-bound probe headline** — ratio
`min(Adaptive Search, IBS) ÷ SPC pure (C = 2)`, Student-*t*, n = 5:
`books` **1.515x** [1.511, 1.518], `wiki_ts` **1.317x** [1.315, 1.318], `fb`
**1.290x** [1.287, 1.292]. Seed choice moves the headline by 0.20–0.51% of the
mean, which is what the CI is for.

**(ii) The per-query probe distribution of SPC pure (C = 2)**, nearest-rank
(the `ceil(q·N)`-th value actually incurred, not an interpolated one), given as
the range across the five seeds:

| | mean | p50 | p99 | max |
|---|---:|---:|---:|---:|
| books | 11.59–11.65 | 10–11 | **30–31** | 43–45 |
| wiki_ts | 12.63–12.67 | 12 | **27** | 40–43 |
| fb | 20.83–20.87 | 20 | **37–38** | 49–53 |

⛔ **NO NANOSECOND FROM THESE FILES IS QUOTABLE.** The seeds run is **unpinned**
and the file's own header says so. It is a probe-count and answer-correctness
result only. ⚠ **These are probe tails, not latency tails** — the per-query
*time* distribution is not measured anywhere in this project, and the IQRs in
tables A, B and P are between-run host variance, not query-to-query spread.
Do not describe either as the other. ✳ **Seed 20261105 is the published query
set, and it reproduces `family-comparison.txt` exactly** — `fb` **20.86 /
26.88** in both — which is the cross-check that the sweep ran the same harness,
build and keys; the other four seeds are genuinely new query sets. **Do not
confuse these counts with the 11.39 / 12.79 / 20.82 in `tab:bestbinary`**:
those are the `eytzinger-baseline` harness's, on its own 200,000-query set, and
differ for the Section 5.6 reason. Two harnesses, two query sets, never divided
into each other.

### Wall clock with dispersion — **median and IQR of ten pinned runs**, 2026-12-03

Revision items X5 and X12, **re-measured 2026-12-03** on the clean host at
`fb`'s corrected key count. Host pinned and verified: each file carries a
`pin-check` readback at head and tail, `cpu0 MHz 1300.00` sampled **under load**,
and the crossover file carries the calibration tell — `ns/burn-iter 3.087–3.108
across 60 blocks, spread 0.68%`, against the ~3.09 pinned signature. Quartiles
are Hyndman–Fan type 7 (`statistics.quantiles(method='inclusive')`), named here
because an IQR over ten samples is not reproducible without it. Bracketed
figures are the IQR in ns.

**A — `family-comparison-dispersion.txt`** (`make family-comparison-ten`),
**40 interleaved algorithms**, 50,000 queries, ns/query:

| | books | wiki_ts | fb |
|---|---:|---:|---:|
| SPC pure (C = 2), headline | **1834** [7.2] | **2163** [7.0] | **2840** [21.8] |
| SPC pure (C = 3) | 2249 [6.0] | 2764 [8.8] | 4216 [2.5] |
| binary, branchless | 564 [7.2] | 563 [10.0] | 564 [6.5] |
| binary search | 1208 [3.0] | 1207 [13.5] | 1210 [10.0] |
| Santoro & Sidney 1985 | 1586 [22.8] | 1866 [8.0] | 2397 [34.8] |
| SPC hybrid, best $(k, C)$ per dataset (12/3, 16/3, 22/2) | 1049 [6.0] | 952 [11.2] | 1504 [17.2] |
| TIP 2019, best guard per dataset (128, 64, 128) | 1193 [4.2] | 1266 [20.5] | 1832 [4.0] |
| IBS 2021 | 1712 [17.8] | 1841 [15.5] | 2420 [5.8] |
| Willard 1985 | 1788 [5.8] | 2070 [8.8] | 2173 [5.5] |
| IOBS 2024 | 2058 [5.5] | 2028 [5.8] | 1588 [11.5] |
| Adaptive Search 2015 | 2197 [7.8] | 1798 [28.5] | 2455 [28.8] |
| ITP 2026 | 3368 [22.0] | 3579 [44.2] | 3752 [28.5] |
| interpolation, unguarded | 31,550 [134.8] | 10,176 [34.8] | 163,380 [438.8] |
| **SPC (C = 2) ÷ branchless** | **3.25×** | **3.84×** | **5.03×** |

**The eight rival rows were added by F2 on 2026-12-10**, because §6.4 and §6.5
quote several of them in prose (Willard's `fb` 2173, Adaptive's 2455, IBS's
2420, IOBS's 1588, TIP's 1193 on `books`, ITP's three) and a prose figure must
be locatable in this file without reading a fourteen-row table in the
manuscript. ⚠ **`interpolation, unguarded` on `fb` is not a search cost**: every
query is a refusal at the 1,000-probe cap, so the cell measures the cost of
1,000 probes over whatever range the array spans and is **not comparable across
the `fb` key-count change**. ⚠ IBS's `books` row prints `<-- unstable range` in
the file (11.7% range against a 1.0% IQR) — quote the IQR, as the table does.

**B — `keyed-crossover-dispersion.txt`** (`make keyed-crossover-ten`), **4
interleaved algorithms**, 200,000 queries, the **zero-cost row only** (`argv[6]
= 2`), ns/query:

| | books | wiki_ts | fb |
|---|---:|---:|---:|
| SPC (C = 2) | **1861** [1.0] | **2168** [3.2] | **2869** [2.8] |
| SPC (C = 3) | 1558 [1.8] | 1926 [5.0] | 2782 [3.8] |
| binary, branchless | 836 [7.0] | 834 [10.5] | 837 [6.8] |
| binary, `std::lower_bound` | 1282 [3.0] | 1280 [3.8] | 1282 [3.5] |
| Santoro & Sidney 1985 | 1650 [5.5] | 1930 [4.0] | 2466 [4.8] |
| **SPC (C = 2) ÷ branchless** | **2.22×** | **2.60×** | **3.43×** |
| **SPC (C = 2) ÷ `lower_bound`** | **1.45×** | **1.69×** | **2.24×** |

At C = 3 the ratio against branch-free binary is **1.86× / 2.29× / 3.33×**,
each against that block's own base (839 / 840 / 836 ns).

⛔ **Superseded, kept as the record** (the 76%-huge-page host, 2026-11-28, and
`fb` at the superseded key count). Table A: SPC 1823 / 2153 / 2817, branchless
558 / 557 / 562, ratios 3.27× / 3.87× / 5.02×. Table B: SPC 1862 / 2178 / 2868,
branchless 850 / 848 / 842, ratios 2.19× / 2.57× / 3.41× and 1.46× / 1.71× /
2.25×. **Every one of those is a fragmented-host figure.** Note the direction:
table B's *baseline* fell 850 → 836 while SPC barely moved (1862 → 1861), which
is why the ratios moved **up** rather than down.

**P — `prefetch-variants-dispersion.txt`** (`make prefetch-variants-ten`).
*Lettered `P`, not `C`, on purpose: `C` is the cycle-length parameter everywhere
in this file, and a table named `C` would make "the C ordering" ambiguous.*
revision item **X10**, measured **2026-12-08** on a freshly booted pinned host
(`pin-check` at head and tail, `cpu0 MHz 1300.00` under load, **huge pages
100%**, calibration `ns/burn-iter 3.089–3.113 across 30 blocks, spread 0.78%`).
**4 interleaved prefetch policies** × `C ∈ {2, 3}`, 50,000 queries, ns/query.
The harness checks every variant against `none` on probes, reads and answers and
voids the row on a mismatch; **no row voided, so all four policies answer
identically** and these are pure time differences.

| | books C=2 | wiki_ts C=2 | fb C=2 | books C=3 | wiki_ts C=3 | fb C=3 |
|---|---:|---:|---:|---:|---:|---:|
| `none` (the published code) | **1833** [31.6] | **2171** [21.7] | **2865** [55.8] | **1553** [28.3] | **1934** [37.8] | **2795** [35.9] |
| `predicted` | 1843 [35.4] | 2184 [39.0] | 2872 [72.0] | 1558 [33.6] | 1932 [46.3] | 2789 [66.3] |
| `pred+mid` | **1756** [55.6] | **2061** [31.3] | **2521** [58.5] | 1542 [50.3] | 1926 [66.0] | **2501** [55.2] |
| `bracket` | 1763 [47.6] | 2103 [49.8] | 2521 [34.8] | 1552 [59.3] | 1969 [75.4] | 2511 [51.8] |

Three results, each stated at the strength the dispersion supports. **Quartile
separation is the test used** — a variant counts as faster only where its `q3`
falls below `none`'s `q1`, because eight of these 24 rows carry an IQR above 2%:

1. **Prefetching the predicted index alone buys nothing.** `predicted` is within
   ±0.6% of `none` in all six blocks and separates from it in none of them. The
   hint lands too late: the next index depends on `arr[i]`, so there is no window.
2. **Adding the interval midpoint is what pays.** `pred+mid` — which at
   `guard_slack = 0.5` *is* the guard's corrective probe — is separated from
   `none` on all three datasets at C = 2 (**4.2% / 5.1% / 12.0%**) and on `fb` at
   C = 3 (**10.5%**). ⚠ **On `books` and `wiki_ts` at C = 3 it is not separated**
   (0.7% and 0.4%, IQRs overlapping) — quote no gain there.
3. ⚠ **`bracket` does not beat `pred+mid` anywhere**, which is the negative that
   matters: it is the only variant with a latency-hiding window, issuing two
   candidates before the probe's own load, and it lands at 2521 / 2511 on `fb`
   against `pred+mid`'s 2521 / 2501 — inside the IQR either way. **The extra
   speculation is not what produces the gain.** On `wiki_ts` C=3 it is the one
   variant that looks *slower* than `none` (1969 vs 1934), though not separated.

So the honest reading is that the win is **one well-chosen hint, not prefetching
in general**, and it is largest exactly where the array is least cache-resident
(`fb`, 12.0%). **This is a measurement of the opt-in `PF` template parameter, not
of the published configuration** — `none` is the default and every other table in
the paper is `none`, verified byte-identical (md5 `c64daf4f3851bdac56f7e34da1220562`).

⚠ **P is a THIRD interleave condition and its ratios are only valid against its
own `none` row.** It interleaves 4 policies, so its cycle-length ordering follows
B (C = 3 faster than C = 2), not A. Its `none` at C = 2 happens to sit within
1 ns of A's SPC row (1833 vs 1834) at the same 50,000 queries; **that coincidence
is not licence to cross-quote** — P's base is a 4-way interleave, A's a 40-way one.

⚠ **A, B and P must never be cross-quoted, and the cycle-length ordering reverses
between A and B.** C = 3 is *slower* than C = 2 in A and *faster* in B, for the same code,
keys and deterministic probe counts. That is the contention effect §6.4 already
documents, now seen at 40 interleaved algorithms against 4. **But these two
files do not isolate it**: they also differ in query count (50,000 vs 200,000)
and query set. Treat the reversal as consistent with the documented mechanism,
not as a measurement of it. No ordering between C values is quotable in time
without naming the interleave condition.

⚠ **The dispersion is still dominated by the BASELINE, but it is now small.**
In B, branch-free binary runs at IQR **0.6–1.3%** across the six blocks (range
1.8–3.1%) against SPC's **0.1–0.3%** (range 0.3–1.0%), and **no block of B is
flagged unstable** — where the 2026-11-28 sweep had branch-free binary flagged
in all six at IQR 1.8–2.7%. The medians of the two sweeps agree to within **2%**
on every row (the largest mover is the `wiki_ts` hybrid at 1.9%, and two of the
rows compared are "best of a sweep", so the cell may be a different parameter),
so **what a freshly booted host changed is the frequency of outlier runs, not
the central figure.** In A the one row still flagged on
`books` is branch-free binary, on *range* (11.3%, from a single run at 620 ns
against a median of 564) and not on IQR (1.3%) — which is what the IQR is
printed for. The shape of the finding stands: the baseline is 4–13× less
reproducible than SPC relative to its own median, so **quote a ratio against it
with its IQR, or quote against `lower_bound`**, which is the stabler
denominator.

⚠ **The single full-grid run and the ten-run medians disagree by more than the
IQR, and the direction matters for the crossover.** On `books` at C = 2
`keyed-crossover-branchless.txt` puts branch-free binary's zero-cost base at
**882 ns against table B's median 836** — 5.5% high, and outside the ten runs'
whole min–max span (832–847) — so its zero-cost ratio is **2.15×** where table B
gives 2.22×. Every method in that run is 1–6% slower than its table-B median
(SPC 1897 vs 1861, S&S 1692 vs 1650, `lower_bound` 1298 vs 1282), the baseline
most.

✅ **RESOLVED 2026-12-10 BY RE-MEASUREMENT (revision item X24, half 2). The
inflation is real; the bracket bias inferred from it is not.** The inference
this passage used to end on was: *if that inflation persists across the cost
sweep it biases the crossover brackets downward, because an inflated baseline is
easier to overtake; one grid step on `books` is about 6 ns, so the effect is of
order one step.* **Five full-grid runs — section C below — show it does not.**
Against their median base of **817 ns** the 882 is **8.0% high**, worse than
against table B, and **every bracket against branch-free binary is unchanged**
on all three datasets at both values of C. A bracket is a **within-run**
crossing, so a perturbation that moves a run moves both compared columns
together and largely cancels, where 882-against-836 is a cross-run absolute and
does not. **Quote the brackets from section C, not from the single run.** The
one bracket that did move is against the weaker baseline: `lower_bound` on
`books` at C = 2 is **62–68** as a median of five, not the single run's 56–62.

**C — `keyed-crossover-x24-run{1..5}.txt`** (`make keyed-crossover-x24`),
summarised by `scripts/crossover-brackets.py` into
`keyed-crossover-x24-brackets.txt`. **AUTHORITATIVE, and it OWNS the crossover
brackets.** Five full-grid THRESHOLD sweeps, **repeat-major** (each repeat
covers all six configurations before the next begins, so a mid-sweep host
degradation leaves complete early repeats rather than spoiling every block's
tail), 6 configurations per repeat — `books`/`wiki_ts`/`fb` × C ∈ {2, 3} —
200,000 queries, seed 20261105, on the host freshly booted 2026-12-10.
`pin-check` green with **huge-page backing 100% at both ends**; calibration
**ns/burn-iter 3.087–3.093, spread 0.19%** across all 30 blocks. **Zero wrong
answers in all 120 algorithm-by-run checks**, and the probe, cmps and reads
columns are **identical in all five runs** and identical to
`keyed-crossover-branchless.txt`.

Brackets, ns per comparison, median of five:

| dataset | C | vs branch-free | vs `lower_bound` | what the five runs did |
|---|---:|---:|---:|---|
| `books` | 2 | **62–68** | **62–68** | branch-free identical ×5; `lower_bound` 62–68 ×3, 56–62 ×2 |
| `wiki_ts` | 2 | **80–86** | **80–86** | same grid points ×5 (upper endpoint prints 86 or 87 — see below) |
| `fb` | 2 | **111–124** | **111–124** | identical ×5 |
| `books` | 3 | **46–56** | 31–46 | branch-free identical ×5; `lower_bound` 31–46 ×4, 46–56 ×1 |
| `wiki_ts` | 3 | **68–74** | 68–74 | identical ×5 |
| `fb` | 3 | **111–124** | 111–124 | identical ×5 |

**All six published branch-free brackets reproduce exactly**, and five of the six
were identical in every run. ⛔ The **`lower_bound` column at C = 3 stays
recorded and NOT indexed**, the same scope the `keyed-crossover-branchless.txt`
entry sets: the paper quotes `lower_bound` brackets at C = 2 only.

Zero-cost row, median [IQR] of the five, ns/query — the quantity table B
measures in the harness's *other* mode:

| | `books` C=2 | `wiki_ts` C=2 | `fb` C=2 |
|---|---:|---:|---:|
| SPC (C = 2) | 1850 [2.0] | 2153 [1.0] | 2848 [0.0] |
| binary, branchless | **817** [5.0] | 818 [3.0] | 818 [3.0] |
| binary, `std::lower_bound` | 1269 [2.0] | 1265 [1.0] | 1268 [0.0] |

⚠ **The two harness modes disagree at the zero-cost point, and the difference
runs OPPOSITE to the hypothesis the sweep was run to test.** The full-grid mode
puts the `books` C = 2 base at **817** where the zero-cost-only mode (`argv[6] =
2`, table B's) gives **836** as a ten-run median, and two single-invocation
controls taken either side of this sweep **on the same boot** read **856
(before)** and **843 (after)**. So the full grid reads **~3–5% LOW** at that
point rather than high, and the 882 here and the 872 in
the X24 sizing probe are high **for their own mode**
— perturbed runs, not a mode offset. The zero-cost ratio follows: 1850 / 817 =
**2.26×**, against table B's 2.22× and the single run's 2.15×, because the base
falls 2.3% between modes while SPC falls only 0.6%. ⛔
`keyed-crossover-x24-zerocost-{before,after}.txt` are **n = 1 each**: they fix
the *direction* of the mode difference and **no ns in them is quotable**.

⛔ **NOT QUOTABLE from this file: the Santoro–Sidney brackets at C = 3 on
`books` and `wiki_ts`.** Both print `between 0 and 0 ns`, which is not a
measured threshold. SPC already leads S&S at zero charged cost there (1544
against 1638, and 1912 against 1916), so the harness's `win`/`lose` variables
never leave their initial values and the verdict line renders degenerately. The
manuscript quotes no S&S crossover and must not start.

⚠ **`wiki_ts` at C = 2 prints its upper endpoint as 86 or 87 ns across the five
runs, and it is the same grid point** — 28 burn iterations, which the grid row
itself reads as `86.5` in all five runs, landing exactly on the rounding tie of
the one-decimal-to-integer conversion the verdict line applies. **Name that
bracket 80–86**, as the manuscript does.

⚠ **The three-run instability did NOT reproduce, and the three-run median was
itself biased.** `family-comparison-median.txt` flagged books `binary search` at
**10.9%** range (1377 / 1261 / 1240 → 1261) and branchless at 9.0%. Over ten
runs those are **1.8%** and **11.3%** by range but **0.2%** and **1.3%** by IQR
(medians **1208** and **564**), each remaining range being one high run. The
1377 outlier pulled the three-run median to 1261, **4% above** the ten-run
1208. Per that file's own rule, "a range that shrinks under more runs was one
run". **Anything sourced from `family-comparison-median.txt` should be
re-checked against table A.** That file is retained as the provenance of
already-published figures and is not deleted.

### Searching a compressed key column — `decoded-blocks.txt` (`make decoded-blocks`)

⛔ **THIS SECTION IS UNDER REVISION AS OF 2026-12-04 AND ITS WIN COUNTS ARE NOT
CURRENTLY SOURCED. Read this block before quoting anything below it.**

Revision item X20 widened `decoded-blocks.cpp` from four algorithms to all
eleven of Table 4 and re-ran it on a pinned host green on all six `pin-check`
lines (readback at head of the file; tail taken by hand immediately after, also
green — the target has no tail call, which is a gap against X20's done-when).
Two things came out of it, and the second invalidates the table below.

1. **The file this section described was destroyed, not superseded.** The target
   pipes through `tee`, which truncates on open, and `results/decoded-blocks.txt`
   was never committed (`git log --all` on it is empty). The 2026-12-03
   clean-host file is gone. The copies under `results/superseded/` are older —
   one at the retired `fb` key count, one from the huge-page-fragmented host —
   so neither is the source of "34 of 36". **Every figure quoted below survives
   only here, in this index.**

2. **The win count is sensitive to measurement ORDER, by enough to change it.**
   Widening the harness moved the binaries from positions 3–4 in the sequence to
   8–9. `reset_cache()` clears the software decode cache but cannot clear the
   page tables for a 228 MB compressed buffer, so a baseline that runs after
   seven others runs warm. Measured on `books` C = 3, cache 64, full block:
   `binary (branchless)` took **13376 ns as the last of four and 12860 ns as the
   ninth of eleven — 3.9% faster for its position alone**, while SPC, first in
   both, moved 0.5% (6455 → 6424). It is the one baseline whose advantage is
   prefetching, which is consistent with it benefiting most.

   A **4-algorithm control run in the same session reproduced the 2026-12-03
   figures to within 0.4%** (SPC 6455 against 6475; best binary 13376 against
   13436; ratio 0.48× against 0.48×). So the table below was correctly measured
   and the host is sound — but the SPC ÷ best-binary count is **30 of 36** in
   the eleven-algorithm sweep against **34 of 36** in the four-algorithm one,
   and the difference is the harness, not the algorithms. **Cells within ~4% of
   1.00× are not resolved by this harness in either form.**

   `decoded-blocks.cpp` now warms the page tables uniformly before every timed
   pass (cold decode cache, warm page table).

✅ **2026-12-05: the fix is VALIDATED and the re-run has LANDED.** Both steps ran
on a host green at head and tail (`huge pages 100%`), 0 wrong answers in **462**
algorithm rows (396 encoded + 66 raw-array control).

*Validation* (`results/x20-validation-{forward,reverse}.txt`, committed at
`3c5d3ef`): `books` FULL 200M C = 3 measured forward and in reverse algorithm
order, 66 cells each. The two algorithms that carried the defect are now the
**most stable of the eleven** — `binary (lower_bound)` 0.53% and
`binary (branchless)` 0.57% max |forward − reverse|, at this harness's own ~0.5%
run-to-run floor, against **3.9% for position alone** before the fix. No
positional trend (signed means by forward position within ±0.56%). The residual
is **common-mode per configuration, not per position** — largest −1.36%, on the
first configuration measured, with all eleven shifting together — so it cancels
in a ratio: the published ratios agree to **≤0.007 absolute** and the verdict
lines are identical in both directions. **So the unresolved band narrows from
~4% of unity to ~1.4%**, and it does not go to zero: a 228 MB buffer does not fit
the TLB and no warm-up makes this exact.

*The re-run* (`results/decoded-blocks.txt`, 4h09m45s, all three datasets at
C ∈ {2,3}): SPC wins **30 of 36** against the best binary search, **26 of 36**
against the best *bounded* rival, **13 of 36** against the whole family. The 23
family losses are **TIP 2019 ×16** (bound: none), **ITP 2026 ×5** (bound 29) and
**`binary (branchless)` ×2** (bound 28).

⛔ **"34 of 36" IS RETIRED, NOT RESTORED — and the table below still states it.**
The eleven-algorithm sweep gives 30 of 36 *with* the fix, so the 34 ÷ 30 gap is
**not** the ordering artifact; it is the harness shape. Equalising to a *warm*
page table hands every rival its best page-table state, and `binary (branchless)`
is the one baseline whose advantage is prefetching, so it gains most — the fix
moves the result **against** SPC, the same direction the 2026-12-03 huge-page
recalibration did. **The table below is the superseded four-algorithm framing.**

✅ **2026-12-05: THE BAND ANALYSIS IS DONE. The counts below are now sourced and
quotable in the wins / losses / unresolved form, and only in that form.**

All 36 cells were reclassified against the validated band, |ratio − 1| ≤ 0.014.
Two points of method, because they are what make the result trustworthy:

- **The ratios were recomputed from the integer `ns` columns, not read off the
  file's own ratio column.** That column prints 2 decimals, so a cell shown as
  `1.00x` lies anywhere in [0.995, 1.005] — coarser than the band itself, and
  unusable for this test.
- **The recomputation was checked against the harness.** All **108** recomputed
  ratios (36 configurations × 3 pools) reproduce the harness's own printed
  `=>` verdict lines to 2 d.p., **0 mismatches**. The pools match the harness's
  rule too: capped rows are excluded from every minimum, which removes
  **TIP 2019 from all twelve `wiki_ts` configurations** (1 capped query each) —
  a method that refused a query has not earned a win on time.

⚠ **The headline of the band analysis: it reclassifies LOSSES, not wins.** Every
win count survives the band unchanged — 30, 26 and 13 are the same numbers before
and after. What the band removes is the right to call four of the apparent losses
losses:

| SPC vs | wins | losses | unresolved | (of 36) |
|---|---:|---:|---:|---:|
| best binary search | **30** | 4 | 2 | 36 |
| best **bounded** rival | **26** | 7 | 3 | 36 |
| the whole family | **13** | 21 | 2 | 36 |

So the three counts may be published as "SPC is faster in 30 of 36, slower in 4,
and 2 are unresolved" — **never as "30 of 36" alone**, which is the formulation
that hides near-unity cells and is the exact defect the pre-fix run was flagged
for.

**The seven unresolved classifications, all of them** (five distinct cells; three
pools can each flag the same cell):

| pool | dataset | C | cache | mode | ratio | nearest rival |
|---|---|---:|---:|---|---:|---|
| binary / bounded / family | `wiki_ts` | 2 | 1,024 | full block | 1.0072 | `binary (branchless)` |
| binary / bounded | `fb` | 2 | 1,024 | full block | 1.0088 | `binary (branchless)` |
| bounded / family | `wiki_ts` | 3 | 64 | up to offset | 1.0120 | ITP 2026 |

X20's own conclusions do not turn on any of them: TIP's 1.38× and ITP's 1.33× are
more than twenty times the band. The full account is in the authors' working
notes, which are not part of this artifact.

Revision item T3, **re-sourced 2026-12-05** to the eleven-algorithm page-warmed
sweep (`results/decoded-blocks.txt`, committed at `a8b7880`). n = 2×10⁸ on
`books` and `wiki_ts`, 199,999,991 on `fb`, 100,000 queries. A sorted key
column stored as a columnar engine stores one (blocks of 128 keys,
frame-of-reference base + LEB128 varint deltas), so reaching key *i* **decodes**
block *i*/128. The decode cost is measured, not charged by `burn()`, and is
identical for every algorithm because it depends on which keys are touched.

⛔ **The 2026-12-03 four-algorithm figures that used to fill this table —
`2.42/2.93/3.75` and `2.05/2.59/3.62` raw controls, "34 of 36", the `0.48×` and
`0.62×` bests, the two 1.07×/1.08× losses and the `fb` 0.99× cell — are ALL
RETIRED.** They were correctly measured; they are simply a different harness
shape, and their source file no longer exists (point 1 above). Nothing in that
set may be quoted again. This table is now the same measurement as the X20
section below it, which is the point — there is one encoded-column source, not
two.

Counts are **wins / losses / unresolved** out of 6 configurations, against the
band of ±1.4%:

| dataset | C | raw-array control | vs best binary | vs best bounded rival | vs whole family |
|---|---:|---:|---:|---:|---:|
| books | 2 | 2.24× (SPC loses) | **6 / 0 / 0** | **6 / 0 / 0** | 2 / 4 / 0 |
| wiki_ts | 2 | 2.72× (SPC loses) | 4 / 1 / 1 | 2 / 3 / 1 | 2 / 3 / 1 |
| fb | 2 | 3.57× (SPC loses) | 3 / 2 / 1 | 3 / 2 / 1 | 1 / 5 / 0 |
| books | 3 | 1.94× (SPC loses) | **6 / 0 / 0** | **6 / 0 / 0** | 2 / 4 / 0 |
| wiki_ts | 3 | 2.41× (SPC loses) | **6 / 0 / 0** | 4 / 1 / 1 | 4 / 1 / 1 |
| fb | 3 | 3.43× (SPC loses) | 5 / 1 / 0 | 5 / 1 / 0 | 2 / 4 / 0 |
| **total** | | **loses all six** | **30 / 4 / 2** | **26 / 7 / 3** | **13 / 21 / 2** |

Best observed against the best binary search: `books` C = 3, 64-block cache,
full-block decode — **0.50×** (SPC 6424 ns against 12860 ns). At the headline
C = 2 the best is the same configuration on `books` at **0.65×** (8341 against
12900). Split by C, against the best binary search: **13 / 3 / 2 of 18 at C = 2**
and **17 / 1 / 0 of 18 at C = 3** — so the old claim of *all eighteen* at C = 3
is retired along with the rest; one `fb` cell loses there.

**Both of the two clear C = 2 losses, and the one at C = 3, are up-to-offset
decodes at the largest decode cache** — jointly the two choices that make a
comparison cheapest: `wiki_ts` C = 2 at 1.15×, `fb` C = 2 at 1.12×, `fb` C = 3 at
1.02×. The remaining C = 2 loss is `fb` at a **1-block** cache, up-to-offset,
**1.04×** — note this is the same cell the retired table called a 0.99× win, so
it has changed sign; at 1.04× it is now outside the band and is a real loss,
and the "do not read this cell" caveat that used to cover it no longer applies.

⚠ **The configuration is part of the claim.** The harness prints this itself:
"CONDITIONAL. Quote the configuration with every ratio; the cache size is part
of the claim, not a footnote." SPC loses exactly where a comparison is cheapest
— largest decode cache plus the resuming byte-aligned reader — which is the
crossover of §6.5 reappearing in a real workload rather than a contradiction of
it. **SPC loses the raw-array control on every dataset**, as it does everywhere
else in the paper; that row is printed first for exactly that reason.

⚠ One axis is deliberately **pessimistic to SPC**: SPC and Santoro & Sidney are
charged two block decodes for the `arr[0]`/`arr[n-1]` entry-bounds test, which in
a real columnar store is free footer metadata. The algorithm was not modified to
exploit it.

#### X20: the same column against the whole Table 4 family (re-run 2026-12-05)

All eleven Table 4 methods on the same column, queries and decode cache: SPC,
IBS, Adaptive Search, Santoro & Sidney, Willard, IOBS, ITP, both binaries, and
TIP and SIP at **guard = 4** (the configuration Table 4 indexes). `n = 2×10⁸`
on `books`/`wiki_ts`, 199,999,991 on `fb`, 100,000 queries, pinned host green at
head and tail, page tables warmed uniformly before every timed pass.
**0 wrong answers in all 462 algorithm rows** (396 encoded + 66 raw-array
control). *The "456" quoted in the X20 tracker row before 2026-12-05 was an
undercount of the same zero-error result; 462 is the figure.*

The per-dataset counts are in the re-sourced T3 table above — this section says
**who** wins and by how much. Two pools are reported rather than one, because a
single "family best" line would read as SPC losing almost everywhere while in
fact it leads every *bounded* rival on `books`, and the cost of the worst-case
bound is the paper's whole thesis.

**The answer to X20 is the "name the rival" branch, not the "widen the claim"
branch.** SPC is *not* the fastest method in the encoded column:

- **TIP 2019** (no bound) is the dominant rival — **16 of the 21 family
  losses**. At cache ≥ 64 it beats SPC on `books` by **1.33–1.38× at C = 2** and
  by **1.03–1.09× at C = 3**, and on `fb` by **1.21–1.24× at C = 2** and
  **1.06–1.13× at C = 3**. ⚠ It wins nothing on `wiki_ts`: it caps one
  query in all twelve `wiki_ts` configurations and is excluded from the minima
  there by the harness's own rule.
- **ITP 2026** (bound 29) accounts for **4 losses and 1 unresolved**, all on
  `wiki_ts` up-to-offset, by up to **1.32×**. This is the one that matters most
  to the paper's argument, because ITP *has* a worst-case bound.
- **`binary (branchless)`** accounts for **1 loss and 1 unresolved** — `fb`
  C = 2 at a 1-block up-to-offset cache (1.04×), and `wiki_ts` C = 2 at the
  largest cache (1.007×, unresolved). The cheapest-comparison corner, which is
  §6.5's crossover reappearing, not a contradiction of it.

What SPC *can* claim here, and the limit of it:

- ✅ It leads **every rival that has a worst-case bound on `books` at both C
  values — 12 of 12, with no unresolved cell**, and with margin: the weakest of
  the twelve is 0.915× and the strongest 0.500×, so **the closest of the twelve
  still clears the band by six times its width**. This is the solid claim.
- ✅ On `fb` at C = 3 the best bounded rival in the 64-block configurations is
  **Willard 1985**, and SPC leads it at **0.83×** (full block, 15199 against
  18266) and **0.86×** (up to offset, 10032 against 11715).
- ⛔ It may **not** be widened to the family, on any dataset, at either C.

⚠ **Unresolved margins are now the exact list in the status block at the top of
this section** (±1.4%, five distinct cells), not the former "0.96–1.06×" sweep
that the ~4% order effect required. The conclusions above do not rest on any of
them.

⚠ **SIP at guard = 4 is excluded from both minima on every dataset** — it caps
(`fair::PROBE_CAP`), 1481 of 100,000 queries on `books` C = 3 and 100% on `fb`,
which is a refusal rather than a wrong answer and is counted in its own column.
A method that declined queries has not earned a win on time. Its probe counts
are still measured: 136.27 probes / 222.22 reads on `books` C = 3, against
Table 4's 135.00 / 221.19 — reproducing the published row.

⚠ `decodes/q` is the honest measure of memory traffic here, not `reads`. SIP's
222 reads cost only **1.92 decodes/q** at cache = 1024 — the lowest of all
eleven, below SPC's 2.51 — because a capped SIP scans *within* one block.

### Key-gap dispersion — `gap-dispersion.txt` (`make gap-dispersion`)

**Promoted from NOT AUTHORITATIVE on 2026-12-05 (item A6), after the check the
open decision asked for.** The decision had been open since 2026-11-25: this
file is the *only* source for the CV and `kappa` values that `journal.md` §6.8
and Figure 8's caption rest on, and it sat on the non-authoritative list.

**The check, and it is decisive.** That list exists because several files were
produced by an earlier implementation. `gap-dispersion.cpp`
includes **only** `../utils/sosd-loader.h` and the standard library — no
algorithm header at all — and it runs **no search** (zero references
to `keyed::` or `spc(` anywhere in the file). It computes
key-gap statistics over the array and nothing else. **The v1 taint cannot apply
to a file that never calls the algorithm, so the classification was wrong**, not
the file. Promotion rather than re-sourcing was therefore the right of the three
options that were weighed.

**Authoritative for the windowed key-gap statistics, and for nothing else.**
Three limits, all load-bearing:

1. **Name the window length with every figure.** W = 512 and W = 4096 differ
   **1.9× in `kappa` on `fb`**. The manuscript quotes W = 512.
2. ⛔ **The `fb` global row is excluded from this promotion and is never
   quotable** — see the known defect in §3: the recipe passes no key count, so
   the global moments are dominated by one padding gap of 2⁶⁴/9.
3. ⛔ **The file's `Interpretation` prose is not quotable**, and that is the rule
   this whole index exists for: that paragraph imports SPC probe counts
   (9.17 / 10.80 / 20.38) from another harness, and §6.8 was once found quoting
   them *through* it. A harness is authoritative for **what it measures** — here,
   key gaps. Probes come from `family-comparison`.

| windowed medians | books | wiki_ts | fb |
|---|---:|---:|---:|
| **CV, W = 512** | **1.080** | **1.315** | **3.130** |
| **`kappa`, W = 512** | **0.8571** | **0.578** | **0.102** |
| CV, W = 4096 | 1.146 | 1.328 | 4.359 |
| `kappa`, W = 4096 | 0.762 | 0.5672 | 0.05264 |

The 2026-12-03 re-run on the clean host came back **byte-identical** to the
published file, which is what a statistic of the keys alone should do.

### Guard ablation against the unguarded methods — `adversarial-unguarded.txt` (`make adversarial-unguarded`)

**Entered 2026-12-10 (item X3). The run landed 2026-12-05 and the file sat
unindexed for five days while `journal.md` §6.2 already quoted three of its
rows** (`tab:guard-c`'s binary / Adaptive Search / SPC $C=1$ figures and the
0.92×–1.49× self-check). That is the gap this index exists to close, so the
entry is written to cover everything the manuscript takes from the file.

`make adversarial-unguarded` is the `--unguarded` mode of the **same
`guard-ablation` binary**: it adds interpolation-with-sequential-correction,
SIP and TIP at `guard = 4/32/128` beside the guarded methods on the same shapes
and the same queries, and runs the plateau at the evaluated size as well as the
small size the record uses. It writes its **own** file;
`guard-ablation.txt` keeps the `C` sweep and the guard-mechanism row, and this
file owns nothing that file owns. The six analytic sections are
identical in protocol between the two files (both resolve to
`min(nq, 1000)`), so they are comparable row for row.

**Authoritative for probe, comparison and read counts, and for nothing else.**
The target prints **no nanosecond** and needs no pinned host: probe counts are
deterministic for a fixed query set, and `Makefile:816` says so in the recipe.
**0 wrong answers in every row of all 13 sections.**

⚠ **Per-section protocol — name it with every figure quoted from this file.**
The banner's "30% of queries are for absent keys" is **false of the six
analytic sections**, which is the "prose inside a result file is still prose"
rule in its cheapest form:

| section group | n | queries | absent keys | query seed |
|---|---:|---:|---:|---:|
| six analytic shapes | 30 … 10,000 | **1,000** | **none** | 42 |
| three synthetic gap-CV | 10⁷ | 20,000 | 30% | 777 |
| plateau, full scale | 2×10⁸ | 20,000 | 30% | 42 |
| `books`, `wiki_ts`, `fb` | 2×10⁸ (`fb` 199,999,991) | 20,000 | 30% | 999 |

(`guard-ablation.cpp:474, 478, 496, 510`. The `fb` section is a **second
invocation** — `--unguarded --no-synth --max=$(FB_KEYS)` — so the banner is
re-printed mid-file at line 466 and `fb` has no synthetic sections of its own.)

⛔ **A capped mean is a LOWER BOUND on the true cost and is quotable only with
its cap-hit count**, which the file prints per row (`GAVE UP on k/N queries`).
Marked ‡ below.

⛔ **The `SELF-CHECK` and `VERDICT` lines carry arithmetic *and* advice.** The
ratios are computed from the file's own columns and are quotable; the clause
"the paper must not say so" is instruction to the author, not a measurement.

**Mean probes, the three real datasets** (20,000 queries, 30% absent, seed 999):

| method | books | wiki_ts | fb |
|---|---:|---:|---:|
| binary (`lower_bound`) | 26.85 | 25.46 | 26.95 |
| interpolation, unguarded | 229.39‡ (67/20,000) | 67.73 | 1000.00‡ (20,000/20,000) |
| Adaptive Search 2015 | 24.28 | 16.99 | 28.06 |
| Santoro & Sidney 1985 | 21.19 | 18.82 | 29.53 |
| SIP 2019, `guard = 4` | 136.05‡ (273) | 107.93‡ (1,319) | 1000.00‡ (20,000) |
| **TIP 2019, `guard = 4`** | **9.83** | **8.86‡ (1)** | **23.58** |
| Interp-Sequential | 1000.00‡ (20,000) | 1000.00‡ (20,000) | 1000.00‡ (20,000) |
| SPC $C=1$ | 24.58 | 25.29 | 25.90 |
| **SPC $C=2$** | **11.68** | **12.82** | **21.03** |
| **SPC $C=3$** | **9.26** | **10.99** | **20.52** |

**What TIP's mean costs it** — the tail and the reads, same rows, same file:

| | books | wiki_ts | fb |
|---|---:|---:|---:|
| TIP `guard = 4`: worst query | 61 | **1,000 (capped)** | **729** |
| TIP `guard = 4`: reads/query | 33.77 | 35.95 | 60.84 |
| SPC $C=2$: worst query / reads | 43 / 16.48 | 41 / 19.48 | 49 / 25.76 |
| SPC $C=3$: worst query / reads | 66 / 14.07 | 51 / 17.71 | 77 / 25.25 |

⚠ **SPC's maxima here are this harness's query set, not `worst-case-verify`'s.**
This file gives 77 probes at $C=3$ on `fb`; `worst-case-verify.txt` gives **76**
on its own 50,000 present-key queries, and that is the figure `tab:utilisation`
owns. Neither is mixed into the other, exactly as with the 11.68 / 11.59 split
of §2 below.

**Mean probes across the shapes** (protocol per the table above):

| key shape | binary | interp., unguarded | TIP `g=4` | SPC $C=2$ | SPC $C=3$ |
|---|---:|---:|---:|---:|---:|
| linear, n = 10⁴ | 12.32 | 1.07 | 1.51 | 1.00 | 1.00 |
| **cubic, n = 10⁴** | 9.32 | **58.35** | 21.16‡ (10/1,000) | 9.16 | 8.84 |
| quadratic, n = 5,000 | 11.27 | 14.88 | 4.61 | 6.47 | 4.69 |
| exponential, n = 30 | 4.14 | 13.12 | 7.05 | 5.63 | 6.21 |
| plateau, n = 10⁴ | 5.77 | 0.99 | 8.56‡ (7/1,000) | 0.99 | 0.99 |
| uniform random, n = 10⁴ | 12.32 | 3.08 | 3.33 | 3.17 | 3.03 |
| gap CV = 0.5, n = 10⁷ | 22.62 | 4.01 | 4.51 | 4.92 | 4.01 |
| gap CV = 1.0, n = 10⁷ | 22.62 | 4.84 | 5.51 | 7.03 | 5.15 |
| gap CV = 3.0, n = 10⁷ | 22.46 | 8.85 | 9.71 | 10.97 | 8.58 |
| plateau, n = 2×10⁸ | 22.26 | 16.13 | 12.35 | **7.59** | 16.13 |

**Guard firings per query, the rows quoted outside the two tables above:**
`exponential (n=30)` SPC $C=2$ **1.86**; full-scale plateau SPC $C=2$ **2.63**
and $C=3$ **4.69**; and TIP at `guard = 128` on `fb` is **119.38‡ (12/20,000)**,
which is the row that prices TIP's largest guard.

**Two worst/mean ratios are formed inside this file and nowhere else:** TIP
`g=4` on `fb` is 729 / 23.58 = **31×**, SPC $C=2$ on `fb` is 49 / 21.03 =
**2.3×**. Both numerator and denominator are columns of the same row of the same
section, which is the only arithmetic this index permits.

Interp-Sequential, the row that prices SIP's correction without a guard, caps on
**858/1,000** cubic queries (929.88‡), on 15,593/20,000 at gap CV = 3.0
(884.50‡) and on all 20,000 of every real dataset. SIP at `guard = 4` caps on
70/1,000 cubic queries (207.30‡).

⚠ **The full-scale plateau's means do not contradict `scaling-verify`'s 12 and
76 probes**: those are the **worst observed** query at $C=2$ and $C=3$ (§6.3's
utilisation argument), while 7.59 and 16.13 above are **means over 20,000
queries, 30% of them absent**. The two quantities are not comparable and the
manuscript quotes each with its harness named.

### A second compiler, deterministic columns only — `family-comparison-clang.txt`

**Entered 2026-12-10 (item X18, clang half).** Built with **clang 21.1.8** under
the *identical* flags (`-std=c++17 -Wall -Wextra -O3 -march=native`, no
`CXXFLAGS` change, binary at `build/bin-clang++` via the Makefile's
`BIN_SUFFIX`), **no warnings**, and run on the same three argv lines as the
`family-comparison` target.

**Authoritative for exactly one claim: that the two toolchains agree on every
deterministic column.** All **120 rows** (40 algorithm rows × 3 datasets) carry
**identical probes, reads, cap hits and wrong-answer counts** to
`family-comparison.txt`, with **0 wrong answers in all 120**. Re-check with
`python3 scripts/compare-toolchain.py`, which parses both files and exits
non-zero on any mismatch; it never reads the ns column.

⛔ **NO NANOSECOND IN THIS FILE IS QUOTABLE, AND IT CANNOT BE MADE QUOTABLE BY
RE-RUNNING IT HERE.** The run is **unpinned by design**: it is read for columns
that are deterministic for a fixed query set, so host state cannot reach them.
A clang **wall clock** is a different measurement and still open under X18 — it
needs a freshly booted pinned host (§4 below) and, separately, X18's second
machine. Do not compare a time in this file with a time in any other.

✳ **What this does and does not establish.** It establishes that the evaluated
algorithm and all twelve baselines compute the same answers and do the same
*work* under a second independent compiler, which is the half of compiler
portability that does not depend on host state. It establishes **nothing** about
whether the *speed* results survive a change of compiler.

### The same question for the wall clock — the `*-x18-*` sweeps (item X18(a))

**Entered 2026-12-11.** Two ten-run sweeps of the `family-comparison` harness on
**one boot**, same flags, same source, differing only in compiler:
`family-comparison-gcc-x18-run{1..10}.txt` (g++ 16.2.0) and
`family-comparison-clang-x18-run{1..10}.txt` (clang 21.1.8), each summarised by
`dispersion.py` into `family-comparison-{gcc,clang}-x18-dispersion.txt`.
Regenerate with `make family-comparison-x18-ten` and
`make CXX=clang++ family-comparison-x18-ten`; compare with
`make family-comparison-x18-compare`.

**Authoritative for two quantities and nothing else: (i) the ratio of an
algorithm's median under clang to its median under g++ on the same boot, and
(ii) a ratio between two algorithms measured INSIDE one of these sweeps** — the
same `/base` quantity table A publishes, which is why the files can carry it
while no absolute nanosecond in them is quotable. The check is
`scripts/compare-wallclock-ratios.py`, which recomputes medians and IQRs from
the run files through `dispersion.py`'s own parser — not from the printed table
— and exits non-zero on a dropped row, a row-set difference, an order flip among
the pairs the reference resolves, or a drift past `--tol`. Its output is
`family-comparison-x18-ratio-check.txt`.

| quantity | books | wiki_ts | fb |
|---|---:|---:|---:|
| **SPC pure (C = 2), the headline** | **1.04** | **1.05** | **1.05** |
| SPC hybrid, all sixteen rows | 0.98–1.03 | 1.02–1.06 | 0.98–1.05 |
| SPC pure (C = 3) | 1.44 | 1.39 | 1.54 |
| **binary, branchless** (the normalisation base) | **1.99** | **1.98** | **1.96** |
| binary search | 0.89 | 0.90 | 0.88 |
| Interpolation-Sequential | 2.49 | 1.89 | 3.78 |
| Willard 1985 (SIMPLE.RETR) | 1.75 | 1.67 | 1.39 |
| IOBS 2024 | 1.53 | 1.54 | 1.11 |
| ITP 2026 | 1.27 | 1.20 | 1.28 |
| Adaptive Search 2015 / IBS 2021 / Santoro & Sidney / TIP / SIP / unguarded | 1.00–1.10 | 1.00–1.09 | 0.99–1.07 |

⛔ **NO ABSOLUTE NANOSECOND IN EITHER x18 FILE IS QUOTABLE, AND NEITHER IS A
SUBSTITUTE FOR TABLE A.** Both sweeps ran on a host whose huge-page backing had
fallen to 46–47% (each file carries the `pin-check` readback at head and tail;
the clang sweep *opened* at 100%, so the degradation happened under it). The
host-only cost is recorded separately in `family-comparison-x18-hostdrift.txt`
— published g++ against this boot's g++, same compiler, so every figure in it
is host state: the base row at **+24 / +25 / +22%** and most rows between +11%
and +31%. The `x18` tag exists so these files cannot be mistaken for table A.

✳ **What the 1.96–1.99× on the base row means for the paper, since a referee
will ask.** Under clang, branch-free binary search loses to *ordinary* binary
search (1395 ns against 1330 on `books`), so the identity of "the fastest binary
search" is compiler-dependent. Quantity (ii) above, SPC pure (C = 2) against the
**fastest binary search in the same sweep**, books / wiki_ts / fb:

| sweep | ratio |
|---|---|
| g++, this boot (`family-comparison-gcc-x18-*`) | **3.13 / 3.69 / 4.61** |
| clang, this boot (`family-comparison-clang-x18-*`) | **1.72 / 2.03 / 2.60** |

so the g++-measured gap — the one the paper reports — is the **less favourable
to SPC of the two**. ✳ The g++ row also reproduces table A's own ratio-to-base
(3.25 / 3.84 / 5.03) **within 3.7 / 3.9 / 8.3%** across a boot and a 100% → 47%
change in huge-page backing, which is the evidence that a within-sweep ratio
survives what an absolute nanosecond does not. ⛔ **None of these six numbers may
be quoted in place of the published 3.70 / 4.38 / 5.64×**, which is a different
comparison: the Eytzinger baseline, a different harness, a fully backed host.

⚠ **The deterministic columns were re-verified on the pinned clang binary**, not
inherited from 2026-12-10: `python3 scripts/compare-toolchain.py
results/family-comparison.txt results/family-comparison-clang-x18-run1.txt`
returns 120/120 rows identical with 0 wrong answers. So the factors above are
codegen.

⚠⚠ **A control for this item found table A's `SPC pure (C = 3)` row stale.** On
one host state, three g++ builds of `books` give C = 3 at **2579 ns** (tree at
`dec8950`, 11-11), **1865** (HEAD, 12-10) and **1802** (working tree), while
every other row agrees within 1–3% — a source change between those dates made
C = 3 ~28% faster, and table A predates it. **That does not license editing
table A from these files**, which are not quotable; re-measuring it is X16's
standing decision. ✅ **Closed 2026-12-11 by disclosure instead (item X26):**
§7's *Remaining Limitations* states that the `C = 3` wall clock predates the
change and is a lower bound on the released artifact, quoting the two-build
comparison; table A is unedited, and `C = 2` is unaffected. The full record and
the X8/X9 timing-neutrality result are in the authors' working notes.

### The two historical steps, ablated — `checkpoint-ablation.txt` (`make checkpoint-ablation`)

**Entered 2026-12-10 (items X8 and X9).** Four instantiations of the *same*
`keyed::spc()` per configuration, selected by the new `keyed::SpcAblation`
template parameter: the published algorithm, each historical step replaced by
its alternative, and both at once. `C ∈ {1,2,3}` as the items specify, plus
`C = 4` as a **null control** (the guard fires 0.19–0.62 times per query there,
so a large difference at `C = 4` would mean a variant changes paths that never
fire). **0 wrong answers in all 48 rows.**

**The control column reproduces `guard-ablation.txt` on all twelve cells**
(24.58 / 11.68 / 9.26 / 8.76 probes on `books` and 22.60 / 1.82 / 0.52 / 0.19
fires, and likewise on `wiki_ts` and `fb`), which is why the queries are
generated verbatim as that harness generates them — 20,000, 30% absent, seed
999. Without that agreement these columns would not be comparable with
Table 6.2 and nothing here would be quotable beside it.

⛔ **NO NANOSECOND EXISTS IN THIS FILE.** Every column is a probe, read,
comparison or firing count, all deterministic in (array, query, parameters), so
**one run is the whole measurement** and the run is **unpinned by design**.
Do not divide any figure here by a time from anywhere.

**X8 — eq. (7), the guaranteed-vs-achieved checkpoint: inert, and inert in the
direction the algebra predicts.** Probe counts are *identical to four decimals*
at `C = 1` on all three datasets and move by at most **+0.0007 probes
(+0.00%)** anywhere else — and **every** X8 delta is ≥ 0, i.e. never an
improvement. Firing rises slightly (`books` `C = 1`: 22.6030 → 22.6773 per
query). This is expected rather than lucky: at `β = 0.5` the achieved width
equals the guarantee except when bisection goes *left* on an even interval,
where it is one index **smaller**, so the next reduction can only read smaller
and fire more. **The `C = 1` degeneracy therefore survives the ablation:**
the discard rate stays at **92.0% / 94.1% / 93.0%** (control) against
**92.3% / 94.2% / 93.4%** (X8). The degeneracy is not an artefact of crediting
the guarantee, so the four claims resting on it — Contribution 3, §4.5, §6.2
and Figure 2 — stand unrevised.

**X9 — updating the secant pair after a firing: NOT inert, and NOT uniformly
better.** Quotable deltas in probes per query against the control:

| | `C = 1` | `C = 2` | `C = 3` | `C = 4` (null control) |
|---|---:|---:|---:|---:|
| books | **identical** | 11.6768 → 11.1905, **−4.16%** | 9.2629 → 9.0564, **−2.23%** | −0.23% |
| wiki_ts | **identical** | 12.8177 → 12.1851, **−4.93%** | 10.9859 → 10.0314, **−8.69%** | −1.04% |
| fb | **identical** | 21.0314 → 21.5868, **+2.64% WORSE** | 20.5227 → 19.7718, **−3.66%** | −0.41% |

So the preserved pair is a real choice with a cost, and the alternative is
**better on `books` and `wiki_ts` but worse on `fb` at the headline `C = 2`** —
which is why the published behaviour is not dominated and the algorithm is not
changed. The firing rate moves with `C`, not with the win: at `C = 2` the
fresher secant fires **more** on all three (`books` 1.82 → 2.36, `wiki_ts`
2.20 → 2.98, `fb` 5.84 → 6.96) and at `C = 3` it fires **fewer** on all three
(0.52 → 0.46, 1.03 → 0.73, 3.30 → 3.09). ⚠ The reading that a fresher slope
takes longer steps, which a two-probe window scores as unproductive more often
while a three-probe window has room to absorb them, is an **inference from that
sign change and is not measured here** — this file counts firings and does not
attribute them.

**X9 is exactly inert at `C = 1`, and that follows from the degeneracy rather
than from chance** (probe *and* firing counts agree to four decimals on all
three datasets). At `C = 1` the probe following a firing is always a checkpoint
whose baseline the correction has already halved, so it fires again and
`predict()` is never consulted — and the probe after a *passing* checkpoint
carries the same pair in both variants. The one probe where the changed pair
could be read is the one the degeneracy guarantees will not read it.

**X8+X9 together is X9** (every cell within 0.0007 probes of the X9 column), so
the two do not interact and neither was compensating for the other.

### Why the Willard 1985 port bisects — `willard-fidelity.txt` (`make willard-fidelity`)

**Entered 2026-12-10 (item X17, second half).** The baseline-fidelity check
above cleared every predictive port against its own paper's number except
`Willard 1985 (SIMPLE.RETR)`, and §5.4 disclosed that **the cause was not
isolated**. It is isolated here. The harness **replicates the loop of
`keyed::willard`** with the coefficient `theta` of (2.8) exposed, and its first
duty is to reproduce the port query for query at `theta = 1`:
**0 per-query disagreements of 50,000 on all four datasets.** `keyed::willard`
itself is unmodified.

⛔ **NO NANOSECOND EXISTS IN THIS FILE**, like `checkpoint-ablation.txt`: every
column is a probe, read, share or ratio, deterministic in (array, query set), so
one unpinned run is the whole measurement. **0 wrong answers in all 36 rows**
(nine `theta` values × four datasets), so the rules answer correctly at every
`theta` and miscoding is excluded as the cause.

**It also reproduces the published Willard rows from an independent binary**,
which is the provenance check that makes the rest of the entry comparable with
Table 4: **26.64** on uniform and **23.66 / 25.76 / 23.96** on
books / wiki_ts / fb, against `family-comparison.txt` and
`family-comparison-x16.txt` to the digit, from the same query generation (50,000
present keys, seed 20261105). Max probes **32 / 39 / 54 / 53** on
uniform / books / wiki_ts / fb, all inside his `3⌈log₂n⌉ = 84`.

**The cause, on the one distribution his analysis is stated for.** On uniform
keys the interpolation estimate $C^{INT}$ is **accurate to 0.0185 of the live
interval**, and the relaxation term sends the probe **0.2351** away from the
answer — **12.7× further out than the estimate it corrects**. 46.31% of rule I
probes and 48.82% of rule II probes **clamp**, landing exactly on `R−1` or
`L+1`, and the two offset rules leave **0.6787 and 0.6571** of the interval
where rule III's plain bisection leaves **0.4837**. So **both offset probes are
worse than a bisection**, only every third probe makes real progress, and the
method reads as near-bisection. `Delta_i ≥ N_i` — the relaxation term at least
the whole live interval — on **13.67%** of iterations.

**The `theta` sweep is the confirmation, and it is a diagnostic dial, not a
proposed row.** `phi = 1` and `alpha = 1/2` throughout; only (2.8)'s first term
is scaled, and the normalisation scale is the same dial (mapping keys to `[0,S]`
sends `Delta → √S·theta·N_i√l_i`), so one sweep covers every normalisation we
could have chosen. On uniform, probes fall monotonically **26.6409 → 11.4318**
as `theta → 0`, a **2.33× reduction** with zero wrong answers.

⚠ **No `theta` recovers `lg lg n` (4.79): the floor is 11.43**, because rule III
bisects unconditionally every third iteration and the `phi√N_i` term survives
`theta = 0`. So the published row **understates his method's achievable probe
count on uniform by 2.33×, and his instantiation is not `lg lg n` on this
harness at any `theta`.** Both halves of that must be stated together.

⚠⚠ **ON REAL DATA THE CAUSE IS A DIFFERENT ONE, and this is the finding to
carry.** There $C^{INT}$ is **not** accurate — mean error **0.1234 / 0.0982 /
0.1588** of the live interval on books / wiki_ts / fb — which §5.4 quotes as the
range **0.098 to 0.159** — against the probe's
0.1912 / 0.2213 / 0.1718 — so no offset rule could save it, and the sweep is
**non-monotone**: the best `theta` is **0.5** on books (23.6562 → 19.5870,
1.21×), **0.1** on wiki_ts (25.7623 → 20.1642, 1.28×) and **0.5** on fb
(23.9620 → 23.2161, **1.03×**, i.e. nothing). The overshoot is **partly earning
its keep** on real keys, which is what a relaxation term is for. The honest
summary is therefore **distribution-dependent**: the degeneration is the
relaxation coefficient on uniform keys and the predictor itself on the three
real sets.

**What this does and does not license.** §5.4 may now state the cause and the
measured sensitivity. ⛔ It does **not** license a tuned Willard row: `theta`
is fixed at 1 by SIMPLE.RETRIEVE, that is the configuration he analyses, and
every `theta ≠ 1` row here is a variant of a published baseline. **The
published tables keep his instantiation** — swapping in a swept row would also
re-open every wall-clock table, which needs a pinned host. The measured
1.03–2.33× sensitivity is the disclosure, and it bounds the direction of the
risk §5.4 already names.

### Other authoritative figures

| claim | value | file | regenerate |
|---|---|---|---|
| bound never breached | 168,000 checks, 0 wrong, 0 breaches | `completeness-correctness.txt` | `make completeness-correctness` |
| worst observed query | **76 probes vs 85 bound (fb, C=3, 89%)**; at C=2, 50 vs 57 (88%); at C=4, 42 vs 113 (37%) | `worst-case-verify.txt` | `make worst-case-verify` |
| **`fb`'s nine-key synthetic tail** (diagnostic, not a paper figure) | real keys only (n=199,999,991): SPC **20.75** probes at C=2, **20.20** at C=3. Whole file (n=2×10⁸, 9 padding keys): **24.36** and **25.51**. Binary **26.66** either way. The four padding keys kept by the old n=199,999,995 cost only **+0.02 / +0.17** | `fb-padding-probe.txt` | `make fb-padding-probe` |
| adversarial plateau, **full scale** (n = 50 … 2×10⁸) | C=2: **12 probes constant for n ≥ 500**, utilisation falls 0.73× (n=100) → **0.21×** (n=2×10⁸). C=3: probes grow 10 → **76**, utilisation → **0.89×**. No breach, all answers correct | `scaling-verify.txt` | `make scaling-verify` |
| adversarial plateau, truncated sweep (n ≤ 300,000) | ≤0.73× at C=2, ≤0.84× at C=3 — **superseded by the row above**; the 0.84× was an artefact of stopping at n=300,000 | `scaling-verify.txt` | `make scaling-verify` |
| guard mechanism | C=1: 24.58 probes, 22.60 fires; C=2: 11.68, 1.82 | `guard-ablation.txt` | `make guard-ablation` |
| C sweep, far tail | mean floor 8.78/9.39/**15.27** unchanged from C=24 to C=128; bound 3,585 at C=128 | `guard-ablation.txt` | `make guard-ablation` |
| **eq. (7) ablation (X8)** | **inert**: probes identical at C=1 on all three, ≤ **+0.0007** elsewhere and never negative; degeneracy survives at **92.3 / 94.2 / 93.4%** discard against the control's 92.0 / 94.1 / 93.0 | `checkpoint-ablation.txt` | `make checkpoint-ablation` |
| **secant-pair ablation (X9)** | **not inert, not dominant**: probes **−4.16% / −4.93% / +2.64%** at C=2 and **−2.23% / −8.69% / −3.66%** at C=3 (books / wiki_ts / fb); **exactly identical at C=1** | `checkpoint-ablation.txt` | `make checkpoint-ablation` |
| **the optimal binary prefix against gap CV** (F2, 2026-12-10) | `best k` is **0 at every CV from 0.25 to 2.00**, 4 at CV 3–4 and 22 at CV 6–10, on Γ-gap synthetics (`CV = 1/√shape`), against the real-data reference in the same file — books CV 1.08 → k 12, wiki_ts 1.32 → 16, fb 3.13 → 22. §7.5 rests its "`k` is not a function of gap CV" claim on exactly that disagreement. ⚠ The file was inside the AUTHORITATIVE glob list in §3 with **nothing saying what it owns** — the `family-comparison-clang` trap — so this row is what makes it citable. ⚠⚠ **Its columns are NANOSECONDS at `n = 2 × 10⁷`, taken 2026-11-05 — before the huge-page calibration of 2026-12-03 — so only the WITHIN-RUN `best k` argmin is quotable**, which is all §7.5 uses; never its absolute times, and never a `k` from it as the real-data optimum (the file's own note: `n` here shifts `k` by `log2(2e8/n) = 3.3`). ⚠ **It also had NO `make` TARGET until F2 added one on 2026-12-10**, against §5.1's claim that every quantitative claim is regenerated by a named target; `src/tests/adaptive-k.cpp` was always present | `adaptive-k.txt` | `make adaptive-k` (**added 2026-12-10**) |
| **the probe minimum in `C`, and how shallow it is** (F2, 2026-12-10) | the best mean is at `C = 5` on books (**8.74**, against the `C ≥ 8` floor of 8.78 — four hundredths of a probe) and at `C = 6` on fb (**15.20** against 15.27). §6.2 quotes both to make the point that the floor is flat, not that a tuned `C` wins | `guard-ablation.txt` | `make guard-ablation` |
| **the controlled dispersion sweep, endpoints** (F2, 2026-12-10) | gap CV swept **0.10 to 10.00** (κ 98.94 down to 0.010) at `n = 10⁷`: SPC **2.44 → 14.79** probes, binary flat at **22.31** throughout. §6.8 and Figure 8 quote the endpoints and the flat control | `cv-sweep.txt` | `make cv-sweep` |
| **the crossover bracket, unrounded** (F2, 2026-12-10) | §6.5 quotes the grid endpoints as measured — **61.8 ns** (still ahead) and **68.0 ns** (behind) on books at `C = 2` — where the published bracket rounds them to **62–68**. Both forms are the same two grid points | `keyed-crossover-x24-run{1..5}.txt` | `make keyed-crossover-x24` |
| **the outlying run, by method** (F2, 2026-12-10) | the three-run spread is **10.9%** binary search, **9.0%** branchless binary, **8.6%** Santoro & Sidney, against **0.1–4.2%** for every predictive method — the split §5.5 rests its cache-reuse reading on. The 10.9 and 9.0 were indexed; 8.6 and the predictive band were not. ⚠ **Quotable only as the history of that three-run experiment, which is how §5.5 quotes it** — this file owns no current figure (see the caution above and the project rules), and §5.5 revises all four numbers with the ten-run data in the next paragraph | `family-comparison-median.txt` (the record of the three-run experiment, not a current source) | `make family-comparison-median` |
| **the Eytzinger build phase** (F2, 2026-12-10) | **1626–1676 ms** across the three runs, and 2.40 GB auxiliary = 1.60 GB permuted copy + 0.80 GB index. §5.6 quotes the range; this file's `~1.6 s` rounding is what was indexed before | `eytzinger-baseline-run{1,2,3}.txt` | `make eytzinger-baseline` |
| **Adaptive Search is an analogue of `C = 1`, not an instance** (F2, 2026-12-10) | the file's own `SELF-CHECK` line, **twelve shapes**: ratios **0.56x to 1.60x** (0.56, 0.74, 0.90, 0.92, 1.00, 1.01, 1.15, 1.30, 1.38, 1.49, 1.55, 1.60). §2.2 quotes the range | `guard-ablation.txt` | `make guard-ablation` |
| **small analytic data, where Adaptive Search wins** (F2, 2026-12-10) | cubic keys at `n = 10,000`: Adaptive **7.49** probes against the best SPC configuration's **8.44** (`C = 4`), binary 9.32. §2.2 quotes both | `guard-ablation.txt` | `make guard-ablation` |
| **guard firings at `C = 1`, all three datasets** (F2, 2026-12-10) | **22.60 / 23.81 / 24.10** per query (books / wiki_ts / fb) against 24.58 / 25.29 / 25.90 probes. The index previously listed `books` only, and §3.4 quotes all three | `guard-ablation.txt` | `make guard-ablation` |
| **the worst observed query across the `C` sweep** (F2, 2026-12-10) | the `max` column, which no table prints: `wiki_ts` **37** at `C = 8` → **76** at `C = 12` → **96** at `C = 24` and flat after, a factor of **2.6**; `books` settles at **45**; `fb` peaks at **77** at `C = 3` and settles at **64** from `C = 12`. §6.2 and Contribution 4 quote these. ⚠ The pre-X15 padded file read **68 then 62** on `fb` and the manuscript carried that until 2026-12-10 | `guard-ablation.txt` | `make guard-ablation` |
| **the hybrid is worse in probes than pure SPC** (F2, 2026-12-10) | `books` at `C = 3`: hybrid `k = 12` **17.57** probes against pure **9.16**. §6.6's Pareto sentence quotes it | `family-comparison.txt` | `make family-comparison` |
| **4 KiB block accesses** (F2, 2026-12-10) | SPC `C = 3` **9.01** pages against binary's **18.49** — the **2.05x** of the row above, with both terms now named. §7.2 and Figure 9 quote them | `block-accesses.txt` | `make block-accesses` |
| **the string-key dataset itself** (F2, 2026-12-10) | **472,094** real filesystem paths, mean length **66.2** chars, mean shared prefix of adjacent keys **54.1** chars (= 82%), numeric view 8 bytes at offset 11. §7.3 quotes all of them | `string-keys.txt` | `make string-keys` |
| **where the keys sit in their range** (F2, 2026-12-10) | normalised `u = (k - k0)/(k_max - k0)`, sampled quantiles: `books` p50 **0.0585**, `wiki_ts` p50 **0.819**, `fb` p99 **6.8e-05**. §5.2 quotes all three. ⚠⚠ **`fb`'s was `9.34e-09` in the manuscript until 2026-12-10, which is the SUPERSEDED padded file's value** (`results/superseded/fb-199999995-2026-12-02/model-family-sweep.txt:204`) — the live file reads 6.8e-05, and the argument is unaffected. ⚠ `max u` is below 1 on every dataset because the harness samples with a stride and can miss the top key; quote p50 and p99, not `max` | `model-family-sweep.txt` | `make model-family-sweep` |
| **a supplied law loses on its own best case** (F2, 2026-12-10) | simulated sensor stream, **1% clock drift**: supplied law **5.79** probes against the default's **2.03**, at local gap CV **0.000**. §7.6 quotes it | `model-robustness-sweep.txt` | `make model-robustness-sweep` |
| **Willard 1985 port fidelity (X17)** | rules verified: **0/50,000 per-query disagreements** with `keyed::willard` at `theta = 1`, **0 wrong answers in 36 rows**. Uniform: estimate error **0.0185** of the interval, probe error **0.2351**, clamp **46.3 / 48.8%**, offset rules leave **0.679 / 0.657** vs bisection's **0.484**. Sweep best **11.4318 vs 26.6409 (2.33×)** on uniform; **1.21× / 1.28× / 1.03×** on books / wiki_ts / fb, non-monotone there | `willard-fidelity.txt` | `make willard-fidelity` |
| guard mechanism, single query | books C=1: 27 probes/26 fires, C=2: 10/1, **C=3: 12/1**, C≥4: 10/0; wiki_ts C=1: 26/25, C=2: 8/1, C≥3: 8/0; **fb C=1: 27/25, C≥2: 7/0** ⚠ see note below | `guard-trace.txt` | `make guard-trace` |
| guard mechanism, trajectory classes | **4 on books, 3 on wiki_ts, 2 on fb** out of thirteen swept C. All C≥4 identical on all three; collapse starts earlier on wiki_ts (C=3) and fb (C=2) | `guard-trace.txt` | `make guard-trace` |
| guard mechanism, selection subpopulation | **1,923 / 1,989 / 1,998** of 2,000 queries (those whose guard fires at least once at C=1); selected query index 701 / 773 / 786 | `guard-trace.txt` | `make guard-trace` |
| crossover vs **branch-free** binary (`C=2`) | **62–68 ns books, 80–86 wiki_ts, 111–124 fb** (median of 5) | `keyed-crossover-x24-run{1..5}.txt` | `make keyed-crossover-x24` |
| crossover vs `std::lower_bound` (`C=2`) | **62–68** ns books, 80–86 wiki_ts, 111–124 fb (median of 5; the single run read 56–62 on books) | `keyed-crossover-x24-run{1..5}.txt` | `make keyed-crossover-x24` |
| crossover vs branch-free binary (`C=3`) | 46–56 ns books, 68–74 wiki_ts, 111–124 fb (median of 5) | `keyed-crossover-x24-run{1..5}.txt` | `make keyed-crossover-x24` |
| timing ratio → 1/comparison ratio | agrees to ≤0.01 on 3 datasets × `C`∈{2,3}. **The six pairs, added by F2 2026-12-10 because §6.5 quotes them**: measured against the file's own `comparison-dominated limits: SPC/binbl` line — `C = 2` **0.51 vs 0.50**, **0.61 vs 0.61**, **0.83 vs 0.82**; `C = 3` **0.42 vs 0.42**, **0.55 vs 0.55**, **0.81 vs 0.81** (books / wiki_ts / fb) | `keyed-crossover-branchless.txt` | `make keyed-crossover-branchless` |
| first-probe error | 1,678,683 positions median (books) | `prediction-error-profile.txt` | `make prediction-error-profile` |
| off-DRAM negative | binary 11.94→7.01 faults, SPC 7.00→6.31 | `out-of-core-querysweep.txt` | `make out-of-core` |
| block accesses | 2.05× fewer 4 KiB pages (books) | `block-accesses.txt` | `make block-accesses` |
| probe scaling | ratio 1.12×–1.59× over n = 10⁶…2×10⁸, never < 1.00× — **re-run 2026-12-09** at `fb` = 199,999,991 (item X21); envelope **unchanged**, `fb` 2×10⁸ row now `20.86 / 26.88` and agrees with `family-comparison.txt` | `scaling-probes.txt` | `make scaling-probes` |
| cross-platform (ns/probe, SPC ÷ best binary, books n = 10⁷) | 9.89× Intel vs 9.39× AMD Zen 3 | `crossplatform-amd-zen3.txt` | see header; AMD half not reproducible locally |
| anchor count | 4 optimal on 2 of 3, non-monotone | `anchor-sweep.txt` | `make anchor-sweep` |
| α blending | helps cubic 1.21×, hurts books 1.27× | `alpha-sweep.txt` | `make alpha-sweep` |
| supplied-model ceiling | 5.20× synthetic, 1.02–1.08× real | `model-family-sweep.txt` | `make model-family-sweep` |
| **first-probe error span across the eight fitted models** (books, `|err|` p50) | **17.3×** — log **17,662,314** ÷ cubic **1,019,865** | `model-family-sweep.txt` | `make model-family-sweep` |
| **probe span across the same eight models** (books, C = 2) | **1.15×** — linear **13.02** ÷ cubic **11.32** | `model-family-sweep.txt` | `make model-family-sweep` |
| best fitted model vs shipped basis (books, C = 2) | 11.32 against 11.83 probes = **1.045×** | `model-family-sweep.txt` | `make model-family-sweep` |
| model mismatch | 2% exponent error erases the gain | `model-robustness-sweep.txt` | `make model-robustness-sweep` |

⚠ **Note on the three `model-family-sweep` rows** (added 2026-12-05, item A6 —
this was A6's second open author decision, and the choice was to **index** rather
than re-source §7.6). The figures were already quoted in the manuscript and
already measured; only this index was incomplete, listing the supplied-model
ceiling row alone. All three come from the **`books_FULL_200M`** block
(`:148-171`), from the file's own `|err| p50` and `C=2 probes` columns, so each
ratio is recomputable from two printed cells. Two scope limits: the span is
across the **eight fitted models** and deliberately **excludes the `exact rank`
row** (0 error, 1.30 probes), which is an oracle handed the answer rather than a
model — it is quoted separately in §7.6 as the floor, with the file's own caveat
that an absent query makes it not a strict one; and every model here is **fitted
offline over the whole array and untimed**, so these are ceilings, not
algorithms, exactly as the file's header says.

⚠ **Note on the crossover brackets** (all three rows, 2026-12-03). They are
**grid brackets**, not point estimates: the last swept cost at which SPC was
behind and the first at which it led. On `books` one grid step is about 6 ns, so
a bracket that moves by one step has moved by the resolution of the
measurement. Re-running on the clean host moved the C = 2 bracket one step down
on `books` (69–75 → **62–68**) and on `wiki_ts` (87–93 → **80–86**), left `fb`
unchanged, and moved C = 3 down on both (books 56–62 → **46–56**, wiki_ts
74–80 → **68–74**). **Lower is stronger**: SPC becomes competitive at a cheaper
comparison. ⛔ The pre-2026-12-03 brackets (69–75 / 87–93 / 111–124 at C = 2)
are superseded. **Against `std::lower_bound` the bracket is lower only on
`books`**; on `wiki_ts` and `fb` it falls in the same grid cell as the
branch-free one, because the grid is coarser than the difference between the two
baselines there. Do not read that coincidence as the two baselines being equally
hard to overtake — at zero cost they differ by 1.45–2.24× (table B). And see
the ⚠ above on the full-grid run's inflated baseline, which biases every bracket
here slightly low.

⚠ **Attribution: a `62` in a crossover file is not necessarily the binary
crossover** (added 2026-12-05, item A6). The superseded
`keyed-crossover.txt` carries the line
`=> SPC beats SANTORO-SIDNEY from about 62 ns per comparison` (`:34`) beside
`=> SPC beats BINARY ... from about 93 ns` (`:33`) — so its 62 is the
**Santoro & Sidney** threshold, and the risk flagged was that the paper's
62 ns looked like it had been read off that line. It had not, and the two are
now distinguishable by construction: the live `keyed-crossover-branchless.txt`
prints one verdict line per rival, each naming it
(`:51` branch-free binary, `:53` `std::lower_bound`, `:54` Santoro & Sidney),
and the brackets indexed above are the branch-free ones. **Quote a bracket only
with the rival, the dataset and the `C` named**, which is what `journal.md`
§6.5 and its `C`-dependence table now do. Note also that the file *does* print
a `C = 3` bracket against `std::lower_bound` (books 31–46 ns, `:221`) which is
deliberately **not** indexed above and therefore not quotable: the paper quotes
`std::lower_bound` at `C = 2` only.

⚠ **Note on `guard-trace`'s `fb` row.** The harness does not trace a fixed
query: it selects, among queries whose guard fires at least once at `C = 1`,
the one whose `C = 1` probe count is the **median**. Changing `fb`'s key count
to 199,999,991 changed that population, so a different query was selected
(index 786, key 33,947,501,232) and it happens to be easy once `C ≥ 2` — 7
probes and 0 fires at every `C` from 2 to 128. **Read that as a different
query, not as the guard ceasing to work**: `guard-ablation.txt`, which averages
20,000 queries rather than tracing one, still reports 5.84 fires per query at
`C = 2` and 3.30 at `C = 3` on `fb`. `books` and `wiki_ts` selected the same
queries as before and are unchanged. If the figure needs an `fb` trace that
illustrates the mechanism, the selection rule — not the key count — is what to
revisit.

---

## 2. Two harnesses measure probes, and they disagree slightly

`guard-ablation.txt` and `family-comparison.txt` use **different query sets**,
so SPC C=2 on books is **11.68** in one and **11.59** in the other. Both are
correct. **Quote one source per table** and name it.

`guard-trace.txt` is a **third** query set — 2,000 queries, all present, seed
20261124 — and reports single queries, not means. Its probe counts are
therefore not comparable with either of the above and must never be averaged,
divided or plotted alongside them. It is the source of one figure and nothing
else.

---

## 3. Which files are live

**AUTHORITATIVE — produced by `keyed-search.h`, the evaluated implementation:**
`gap-dispersion.txt` and `gap-dispersion-x16.txt` (**listed here 2026-12-10 by
F2**; the first was promoted on 2026-12-05 under A6 and the second entered under
X16, but §3 recorded only the *removal* of the first from the list below, so a
reader checking §3 alone found neither. Both are **scoped**: windowed key-gap
statistics only — never the `global` rows, never their `Interpretation` prose,
and name the window with every figure. They run no search, which is why the
`keyed-search.h` qualifier above does not apply to them and why the v1 taint
could not),
`family-comparison*.txt`, `scaling-probes.txt`, `eytzinger-baseline*.txt`, `guard-ablation.txt`,
`worst-case-verify.txt`, `completeness-correctness.txt`, `keyed-crossover*.txt`,
`decoded-blocks.txt`,
`block-accesses.txt`, `block-skew.txt`, `block-robustness.txt`, `guard-trace.txt`,
`anchor-sweep.txt`, `alpha-sweep.txt`, `cv-sweep.txt`, `out-of-core*.txt`,
`prediction-error-profile.txt`, `string-keys.txt`, `hybrid-prefix.txt`,
`adaptive-k.txt`, `model-family-sweep.txt`, `model-robustness-sweep.txt`,
`scaling-verify.txt`, `crossplatform-amd-zen3.txt`,
`prefetch-variants*.txt` (**added 2026-12-08, item X10**),
`adversarial-unguarded.txt` (**added 2026-12-10, item X3** — probe, comparison
and read counts only; it prints no nanosecond, and its per-section query
protocol differs within the file, so see its entry in §1),
`checkpoint-ablation.txt` (**added 2026-12-10, items X8/X9** — the two
`SpcAblation` variants against the published algorithm; counts only, no
nanosecond, and its control column must reproduce `guard-ablation.txt`),
`willard-fidelity.txt` (**added 2026-12-10, item X17** — why the Willard 1985
port bisects; counts only, no nanosecond. It owns the *diagnosis* and the
`theta` sensitivity. ⛔ **No `theta ≠ 1` row is a Willard 1985 figure** — they
are variants of a published baseline, and the paper's Willard rows stay at his
`theta = phi = 1` instantiation).

⚠ **`family-comparison-clang.txt` is inside the `family-comparison*.txt` glob
above, and the glob is not its scope** (the trap X24 half 1 hit: a file covered
only by a glob, with nothing saying what it OWNS, is not citable at all under
the one-source-per-table rule). **Added 2026-12-10, item X18.** It owns **one
claim** — that clang 21.1.8 reproduces every deterministic column of
`family-comparison.txt` exactly, 120/120 rows — and **no nanosecond in it is
quotable** at all, because the run is unpinned by design. See its entry in §1.

⚠ **The same applies to the `family-comparison-{gcc,clang}-x18-*` files, added
2026-12-11 for item X18(a).** They are inside the same glob and the glob is not
their scope either. They own **one quantity** — the ratio of an algorithm's
median under clang to its median under g++ **on one boot** — and **no absolute
nanosecond in them is quotable**, both sweeps having run at 46–47% huge-page
backing. `family-comparison-x18-hostdrift.txt` is a host-state diagnostic and
owns nothing; the per-run files are the provenance record, as in every other
ten-run sweep. See their entry in §1.

⚠ `prefetch-variants*.txt` is authoritative for **the opt-in `PF` template
parameter only**, and its wall clock comes from
`prefetch-variants-dispersion.txt` (median of ten with IQR) — the per-run
`prefetch-variants-run{1..10}.txt` files are the provenance record and own
nothing, exactly as the other ten-run sweeps work. Its `none` row is the
published configuration and is **not** a substitute for table A's or B's SPC
row: see the interleave-condition warning under table P.

⚠ `crossplatform-amd-zen3.txt` is the **one file with a half we did not
produce**. Its AMD columns were run 2026-11-14 by a third party on their own
Zen 3 laptop, on Windows, **unpinned**; their unedited return is kept beside
it as `crossplatform-amd-raw-return.txt`. **Only ratios within a single AMD run are quotable — never its
absolute nanoseconds** (see §4). Its Intel half was taken 2026-11-15, pinned,
at the AMD configuration exactly so the two are comparable. The probe columns
agree across both machines to the last digit, which is what establishes that
the same build and data were used.

**NOT AUTHORITATIVE — superseded eras.** Do not quote from these without
checking against the table above: `adaptive-verify-results.txt`,
`itp-verify-results.txt`, `block-accesses-C-sweep.txt`, `superseded/`.
⛔ **`gap-dispersion.txt` was on this list until 2026-12-05 and has been
PROMOTED** (item A6) — scoped to its windowed key-gap statistics. The entry
and the check that moved it are in §1 under *Key-gap dispersion*. Nothing
else moved.

They are kept for the audit trail.

**This list was longer until 2026-12-12.** It also named the files written by
the earlier implementations, `spc-algorithm.h` and its `-v2`, `-tunable`,
`-int64` and `-fast` variants. Those implementations and their result files are
no longer distributed: the artifact carries one algorithm,
`src/core/keyed-search.h`. Nothing in the paper was ever read from the removed
files, which is why they were on this list. Their bound was about 3× looser and
their probe counts up to 4× worse.

⚠ **Known defect in `gap-dispersion.txt`, found 2026-12-03, not fixed.** Its
recipe passes no key count, so it reads the **whole** `fb` file at n = 2×10⁸,
including the nine synthetic padding keys that revision item X15 removed
everywhere else. The file's `fb` **global** row is therefore meaningless —
`mu = 9.223e+10`, `sigma = 4.348e+14`, `CV = 4713.757` on a key column whose
real median gap is 24 — because one gap of 2^64/9 dominates both moments. **The
windowed statistics are safe**: the padding touches 1–2 windows out of 48,828,
so the published medians (W = 512: CV 1.080 / 1.315 / **3.130**, kappa 0.8571 /
0.578 / **0.102**; W = 4096: CV 1.146 / 1.328 / 4.359, kappa 0.762 / 0.5672 /
0.05264) are unaffected, and the 2026-12-03 re-run is **byte-identical** to the
published file. `journal.md` quotes only the W = 512 windowed medians, so no
published figure is affected. ⚠ **Since 2026-12-05 the file IS authoritative
for its windowed statistics, so this defect now matters more, not less: the `fb`
global row is explicitly OUTSIDE that promotion and stays non-quotable**, and
the inconsistency with the post-X15 corpus is on the record. **Name the window
length with every dispersion figure** — W = 512 and W = 4096 differ 1.9× in
`kappa` on `fb`.

---

## 4. Before any new timing run

Re-pin the CPU — the commands are in the Makefile header, and the settings were
restored to stock at the end of the 2026-11-06 session. Unpinned timings are
not comparable with anything in this file: identical code measured 279 ns fresh
and 415 ns after sustained load. Use the **ten-run** harnesses
(`make family-comparison-ten`, `make keyed-crossover-ten`) and quote the median
with its IQR; a single run varies by up to 10.9% on cache-reuse-sensitive rows,
and a median of three blunts an outlier without removing it (it was itself 4%
biased on `books` binary search). `make family-comparison-median` is retained
only as the provenance of already-published figures.

⚠ **Pinning is necessary and not sufficient: check huge-page backing too**
(2026-12-03). `make pin-check` reading `1 / 45 / 45 / performance` with `cpu0`
at ~1300 MHz **under load**, and the harness calibration tell reading
~3.09 ns/burn-iter, were all green on a host whose searches nevertheless ran
13–16% slow, because transparent huge pages backed only **76%** of the 1.6 GB
array. The burn chain performs no memory traffic, so it cannot see this. **Boot
the host fresh before a timing run and verify that a 1.6 GB allocation raises
`AnonHugePages` by its full size.** The effect is close to uniform across
methods, so *ratios* survive it and *absolute* nanoseconds and thresholds do
not — **except where the methods differ in TLB pressure**, and the Eytzinger
baseline is exactly that case: it came out 21% faster on the clean host against
SPC's 2.5%, moving the headline gap 3.26×/3.94×/5.17× → 3.70×/4.38×/5.64×.
(See the ⚠ in the wall-clock section for which half of that is measured and
which is inferred.)
The full write-up is in the authors' working notes.

**The one documented exception** is the AMD half of
`crossplatform-amd-zen3.txt`, which is third-party and could not be pinned. Its
dispersion shows it: branchless binary spans 13.5–16.7 ns/probe, a 24% spread,
against the pinned Intel run's 11%. That is precisely why nothing but its
within-run ratios may be quoted.
