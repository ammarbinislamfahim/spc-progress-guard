# Superseded results

> **SUPERSEDED, 2026-11-05.** The figures in this document describe the
> configuration shipped at the time (alpha = 0.7, rho = 0.20, slope clamp at
> 0.01) and were correct for it. A later round of measurement found that the
> slope clamp costs up to 4x in probes while contributing nothing to the
> worst-case bound, and that the bound tightens from 9.32*log2(n) to
> 3.00*log2(n) at rho = 0.50. Current figures: SPC 9.17 probes on books,
> 10.80 on wiki_ts, 20.48 on fb, and 2.05x fewer 4 KiB page fetches than
> binary search. See `results/README.md` for the authoritative set and
> `litreview/THESIS-CORRECTIONS.md` for what changed.
> This file is retained as a historical record of the earlier correction round;
> **do not quote its numbers.**


Most of these files are faithful output of the benchmarks in
`src/tests/superseded/`. They cannot be "repaired" - they correctly record
what defective harnesses measured. They are kept so the old numbers stay
reproducible and the correction stays auditable.

**Two of them are not of that kind.** The two `…UNPINNED…` files came from a
*live* harness (`src/tests/keyed-crossover.cpp`) run in the wrong host state,
and are superseded for that reason alone. See the section below before reading
them, and do not infer from this directory's name that their harness was
defective.

**Nothing in this directory should be quoted in the paper.**

The files written by superseded implementations were removed from the artifact
on 2026-12-12, along with those implementations: the artifact carries one
algorithm, `src/core/keyed-search.h`. What remains below was produced by a
*live* harness in the wrong host state.

| file | produced by | current replacement |
|---|---|---|
| `keyed-crossover-UNPINNED-2026-11-05.txt` | `keyed-crossover.cpp` | `../keyed-crossover.txt` |
| `keyed-crossover-branchless-UNPINNED-2026-11-27.txt` | `keyed-crossover.cpp` (4-algorithm) | `../keyed-crossover-branchless.txt` |
| `keyed-crossover-branchless-FRAGMENTED-HOST-2026-12-03.txt` | `keyed-crossover.cpp` (4-algorithm) | `../keyed-crossover-branchless.txt` — re-run post-reboot 2026-12-03 |
| `pre-reboot-2026-12-03/` (26 files) | every wall-clock harness | the same names in `../` — see below |
| `refused-keyed-crossover-ten-2026-12-03/` (11 files) | `keyed-crossover.cpp` mode 2, ten runs | `../keyed-crossover-dispersion.txt` — see below |
| `fb-199999995-2026-12-02/` (46 files) | every harness that reads `fb` | the same names in `../`, re-run at `fb` = 199,999,991 — see below |

## `fb-199999995-2026-12-02/` — the old `fb` key count

Every file here was produced before `fb`'s key count was corrected from
**199,999,995** to **199,999,991**. They are faithful output at the old count
and are kept so the correction stays auditable. ⛔ Not quotable.

⚠ **`scaling-probes.txt` was added to this folder on 2026-12-09, not on
2026-12-02, and the gap is the whole of revision item X21.** The 2026-12-02 pass
re-ran and archived the other 45 files but missed this one, so the live
`../scaling-probes.txt` went on carrying `fb` at `199999995` with probes
`20.88 / 26.94` — while `../family-comparison.txt`, also AUTHORITATIVE, carried
`199999991` with `20.86 / 26.88`. §6.9 was therefore running its divergence
check against a superseded key count for six days. Both files now agree, and
the live file's own self-check block is what will catch a recurrence.
**The lesson is about the archival pass, not the harness:** when a dataset
constant changes, the re-run list must be derived from *every* file that reads
that dataset, not from the files a sweep happens to touch.

## `pre-reboot-2026-12-03/` — what the wall-clock files said before the reboot

Archived 2026-12-03. This is **every file the post-reboot sweep overwrote**,
copied before it ran: `decoded-blocks.txt`, `family-comparison-dispersion.txt`
and its ten `family-comparison-x5-run*.txt`, `keyed-crossover-dispersion.txt`
and its ten `keyed-crossover-x12-run*.txt`, `keyed-crossover-branchless.txt`,
`gap-dispersion.txt` and `eytzinger-baseline.txt`.

Read it as a record of **two different host states**, not one:

- The `*-dispersion`, `*-run*`, `decoded-blocks` and `keyed-crossover-branchless`
  copies were taken on 2026-12-03 **before** the reboot, i.e. on the host whose
  transparent huge pages backed only 76% of the 1.6 GB array.
- `eytzinger-baseline.txt` is **older than that** — it is run 1 of the
  median-of-three set that `results/README.md` published until 2026-12-03
  (branchless 594, Eytzinger 648, SPC 1946 ns, 170.8 ns/probe on `books`). The
  other two runs of that set were overwritten and are **not** recoverable from
  disk; their per-run values survive only in `results/README.md`'s ⛔
  superseded note, which is why that note is kept inline rather than deleted.
- `gap-dispersion.txt` is **byte-identical** to the live file. It is kept only
  so the directory is a complete snapshot.

⛔ **None of it is quotable.** The live replacements are the same names in
`../`, and the headline consequence of the reboot is recorded in
`results/README.md`: the gap against the best optimised binary moved
3.26×/3.94×/5.17× → **3.70×/4.38×/5.64×**, because clean huge-page backing
helps the TLB-bound Eytzinger baseline (−21% on `books`) far more than SPC
(−2.5%).

## `refused-keyed-crossover-ten-2026-12-03/` — a sample the gate rejected

Archived 2026-12-03. A complete ten-run sample of `make keyed-crossover-ten`
that `scripts/dispersion.py` **refused**: nine of the ten runs span
3.087–3.108 ns/burn-iter end to end, and run 9's `fb C=2` block alone read
**3.178** (that run's other blocks sit at 3.090–3.096), which puts the
min–max spread over all 60 blocks at **2.94%** against the script's 2.0%
`--cal-tol`. The gate is a min–max, so one transient block fails the whole
sweep. The immediate re-run passed at 0.68% and is the live
`../keyed-crossover-dispersion.txt`.

The refusal is visible in the directory: `keyed-crossover-dispersion.txt` here
is **14 lines** — host state, sources, quartile method and the calibration line
— and then nothing, because `dispersion.py` prints its provenance header before
the gate and `sys.exit`s at it (`dispersion.py:184`). A summary file with no
algorithm rows *is* the refusal.

It is kept for two reasons. It is the evidence that the gate **fires**, which no
passing run can demonstrate; and it shows what the gate's design costs — a
single two-second transient discards an hour of pinned host time. That is a
deliberate trade and should be re-examined deliberately, not loosened in
passing. ⛔ Nothing here is quotable: the set was never summarised.

## The two UNPINNED files, and how to recognise the fault

⚠ **These two are superseded for a different reason from everything else here:
the harness was correct and the host was not.** Neither was produced by a
defective benchmark. Both were run without the CPU pinning that `Makefile`
lines 52–73 require of every wall-clock target (`no_turbo=1`,
`min_perf_pct=max_perf_pct=45`, `performance` governor). The probe and
comparison columns in them are still right — those are run-invariant and
reproduce exactly in the pinned runs — but **every nanosecond and every
crossover threshold in them is off-methodology and must not be quoted.**

**The diagnostic is the `ns/burn-iter` figure in each `[2]` header**, and it is
worth knowing because nothing else in the output announces the fault:

| run | `ns/burn-iter` across its blocks | state |
|---|---|---|
| pinned (correct) | 3.090, 3.092, 3.099, 3.090, 3.107, 3.091 | **stable at ~3.09** |
| `…UNPINNED-2026-11-05` | 1.849, 2.086, 1.938 | low **and drifting** |
| `…branchless-UNPINNED-2026-11-27` | 0.933, 0.919, 0.914, 1.052, 1.057, 1.103 | low **and drifting** |

Two signatures, either of which condemns a run: the value is **not ~3.09**, and
it **varies between blocks of the same run**. A pinned host holds 3.09 to
within 0.6% across six blocks and three datasets, because the burn loop is a
serial dependent chain whose cost is set by the clock. Drift between blocks
means the clock moved during the run, so the cost axis is not a fixed unit and
thresholds taken against it are not comparable — not to each other, and not to
anything already in the paper.

**Consequence for the cost axis, which is the subtle part.** The crossover grid
is specified in *burn iterations*, so the ns range it covers scales with the
host. At the pinned 3.09 ns/iter the standard 110-iteration grid reaches
**340 ns** per comparison and is comparison-dominated at the top end; on the
2026-11-27 unpinned host the same grid reached only **102 ns** and never got
there, which is why that run cannot support the ratio-convergence argument
either. Re-running on a pinned host is the only fix; rescaling the axis
afterwards is not valid, because the search's own time changed too.

## The FRAGMENTED-HOST file, and why `ns/burn-iter` does not catch it

⚠ **This one is the warning that the calibration tell is necessary but not
sufficient.** `keyed-crossover-branchless-FRAGMENTED-HOST-2026-12-03.txt` was
run on a correctly pinned host. Its `ns/burn-iter` is **3.088, 3.090, 3.091,
3.098, 3.101, 3.102 — a 0.45% spread across six blocks, textbook pinned.** Its
probe, comparison and read columns reproduce the pinned 2026-11-27 run
*exactly* (`books` `C = 2`: 11.61 probes, 14.61 cmps, 1.26 cmps/probe, 16.61
reads, and the 1.89× / 1.98× / 1.65× comparison ratios). By every check the
project had, it passes.

**Every nanosecond in it is nonetheless ~13–16% high**, uniformly across all
four algorithms:

| `books` `C = 2`, zero added cost | 2026-11-27 (pinned, quoted) | 2026-12-03 (pinned, rejected) |
|---|---:|---:|
| SPC ns | 1987 | 2254–2286 |
| Santoro & Sidney ns | 1791 | 2075–2083 |
| binary (`lower_bound`) ns | 1344 | 1554–1561 |
| binary (branchless) ns | 894 | 1040–1042 |

**Cause, measured rather than inferred.** Transparent huge pages were only
**76% available** to a 1.6 GB allocation on 2026-12-03: `AnonHugePages` rose by
1,212 MB for a 1,600 MB array, so roughly 390 MB of it fell back to 4 KB pages.
`/sys/kernel/mm/transparent_hugepage/defrag` is `madvise`, so the kernel will
not compact memory to satisfy an ordinary allocation — it takes a huge page
only if one is already free — and after 8 hours of uptime and several
multi-gigabyte file reads, `/proc/buddyinfo` no longer held enough order-9
blocks. Partial huge-page backing raises TLB pressure on random access over a
1.6 GB array, which is precisely what all four of these algorithms do, hence a
*uniform* penalty.

**Why the calibration tell is blind to it.** `ns/burn-iter` measures a serial
dependent ALU chain with no memory traffic. Core frequency was unchanged, so
the burn loop was unchanged. The uncore was at its 4.0 GHz maximum, pstate was
`1 / 45 / 45`, and `thermal_throttle` was all zeros — every existing check was
green. **The fault lives entirely in the memory path, and the only harness
state that reveals it is the absolute ns of the search itself.**

**How to avoid it.** Reboot before a quotable wall-clock run, then pin, then
check huge-page availability *as well as* `ns/burn-iter`:

```
make pin-check     # its last line is the 1.6 GB huge-page probe
```

Expect ~100%. At 76% the run is not comparable with anything already in the
paper. ⛔ **Do not rescale afterwards** — the penalty falls on the search and
not on the burn loop, so the cost axis and the measured time moved by different
factors, exactly as with the UNPINNED files above.

Two things in this file remain sound and are worth keeping for that reason: its
probe and comparison columns (run-invariant, and they match the quoted run to
the digit), and the `fb` block's `n = 199,999,991`, which is the first run at
the corrected key count.

## 2026-12-08: the same fault caught MID-SWEEP, with both probes green

A third instance, and the one that shows the diagnostic's limit. `make
family-comparison-ten-x16` ran with **`pin-check` green at head and tail and
the huge-page probe reading 100% at both**, and its wall clock is still ~17%
slow. The file is **not** moved here — its *ratios* are sound and
`../README.md` publishes them — but its absolute nanoseconds are not quotable
and the reason belongs with this section.

**How it was caught, which is the reusable part.** `binary, branchless` is
data-independent: same addresses, same 28 iterations whatever the keys. It
read **654 / 671 / 660 ns** against table A's **564 / 563 / 564** on the same
harness, query count and interleave. **A data-independent row is a free
control, and it should be read as one in every sweep.** Two further tells
agreed: its dispersion was 3–5x worse (IQR 16–35 ns against 6.5–10), and
tonight's *earlier* sweep had put `books` at **1833 ns** against table A's
**1834**, dating the degradation to the middle of the session rather than to
the boot.

⚠ **Why both probes passed.** The huge-page probe allocates its own 1.6 GB
*after* the last benchmark process has exited and freed its array. It therefore
measures THP availability at the quiet points either side of a sweep and is
structurally blind to the state during one — and this sweep made thirty
1.5 GB allocations across three datasets. **So for a multi-file sweep, a green
tail probe is necessary and not sufficient**, exactly as `ns/burn-iter` is for
pinning. The remedy is unchanged: reboot, and prefer a control row you can
check against a known-clean value.

## Figures most likely to be quoted by mistake

| figure | appears as | actual value |
|---|---|---|
| plateau binary 55.77, and the "4.2x SPC advantage" | `comparative-results.txt` | binary 13.37, SPC 13.37 - an exact tie; interpolation 11.39 beats both |
| NID "SPC 2.00 comparisons" | `bangladesh-results.txt` | an integer-overflow artifact with 100% wrong answers; correct value 40.68, and binary wins 2.44x |
| every interpolation figure | `comparative-results.txt` | roughly 2x too high; double-counted per iteration |
| books SPC 6.48 vs binary 20.79 | `real-data-results.txt` | correct for the 1M prefix, but that prefix is 0.5% of books; at full 200M it is SPC 15.39 vs binary 27.65 |
