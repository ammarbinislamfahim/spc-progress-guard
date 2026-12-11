# SPC: Interpolation Search with a Tunable Progress Guard

Replication artifact for the manuscript of the same name. It holds the algorithm
as evaluated, every harness that produced a published number, the raw output of
those harnesses, and the figure generators, so that every empirical claim in the
paper can be checked independently.

Authors: MD. Ammar Bin Islam Fahim (ORCID 0009-0001-8546-7595) and Tanjim Mahmud
(ORCID 0000-0002-1892-0310), Rangamati Science and Technology University,
Rangamati, Bangladesh.

The manuscript is `journal-acmart.pdf`, the submission build, written in
`journal.md`, with further tables in `supplement.md`.

## Start here

| you want | go to |
|---|---|
| which number is authoritative | `results/README.md` |
| the algorithm as evaluated | `src/core/keyed-search.h` |
| claim to result file to `make` target | the provenance appendix of the manuscript |
| what to run | `make help` |
| the datasets | `benchmarks/data/` (fetch scripts; keys are not redistributed) |

Two conventions govern the measurements, and the paper states both. One table,
one file: no published ratio crosses harnesses, because a per-probe cost formed
by dividing a time from one harness by a probe count from another measures
nothing. And `results/README.md` is the index, naming for each published figure
and table the single file it comes from, and marking the files that are not
authoritative. Prose inside a result file is still prose, so only the tables that
file marks authoritative carry quotable numbers.

### One algorithm

`src/core/keyed-search.h` is the only implementation here. Every published
probe count, read count and nanosecond figure comes from it, and it charges the
minimum number of expensive key comparisons so the comparison-count claim is
measurable.

The other headers in `src/core/` are the rivals SPC is measured against, not
variants of it: `adaptive-search-baseline.h`, `itp-baseline.h` and
`fair-baselines.h`. Each is implemented as its own authors specify, and
`make all` builds the fidelity checks that hold them to that.

Earlier implementations of SPC existed during development and are not
distributed. They ran a different configuration, blending a global and a local
slope at `alpha = 0.7` with a guard threshold `rho = 0.20`. The evaluated
algorithm runs `alpha = 0.0`, so the prediction is the pure secant, with
`rho = 0.5` (`keyed-search.h:1311` and `:1314`), and Section 4's bound depends
on `rho <= 0.5`. Result files produced by those implementations are not
distributed either; no number in the paper came from them.

## Building

```sh
make all        # the correctness suite and the baseline fidelity checks
make help       # every measurement target, grouped
```

Every published figure was built with g++ (Debian 16.2.0-4) 16.2.0 and GNU ld
2.47.50 on Linux 7.2.15 x86-64, at `-std=c++17 -Wall -Wextra -O3 -march=native`.
`make ARCH=portable <target>` gives a portable `-march=x86-64-v3` build, and any
other `ARCH` value passes straight through. No result file records a compiler
version, so the version above is the one installed on the measurement host rather
than a value recoverable from a published file. The paper's experimental setup
section says the same.

## Datasets

The SOSD key sets (`books`, `wiki_ts`, `fb`) are public and are not redistributed
here. Fetch and verify them:

```sh
benchmarks/data/fetch-real-datasets.sh   # 1M prefixes
benchmarks/data/fetch-sosd-full.sh       # full 200M datasets, 4.6 GB
python3 benchmarks/data/verify-sosd.py <file>   # published checksums
```

`fb` is used at n = 199,999,991, which excludes the padding region at the end of
the distributed file; one padding gap of 2^64/9 otherwise dominates the gap
moments. `results/README.md` carries the whole-file row as a disclosed control.

The string corpus `benchmarks/data/strkeys.txt` is committed rather than fetched.
`make strkeys` can rebuild it, but it reads the measurement machine's
`/usr/share` paths, so a rebuilt copy is a different corpus and the string-keys
result would not reproduce against it.

## Reproducing timings

Probe and read counts are deterministic and reproduce on any host. Wall-clock
figures do not. They need a pinned host, and pinning alone is not enough:

```sh
make pin-check     # all six lines must read as the appendix specifies
```

The sixth line is the huge-page check. A host that is 13 to 16% slow from
huge-page fragmentation can pass every other check, including the ~3.09
ns/burn-iter calibration, and the remedy is a reboot rather than a setting.
Verify that a 1.6 GB allocation raises `AnonHugePages` by its full size before
trusting any nanosecond figure. The full procedure, the effects each step
removes, and what every `pin-check` line should read are in the manuscript's
provenance appendix, under *Reproducing the Pinned Host*.

Ratios survive an unpinned host; absolute nanoseconds and the crossover
thresholds do not.

## Figures

```sh
make figures         # the eight data figures
make flowchart       # Figure 3, the flow diagram
make flowchart-check # its assertions alone, no LaTeX needed
make figures-v1      # the earlier generator; it owns the result-file parsers
```

Eight of the nine figures are matplotlib and come from `make figures`. Figure 3
is the flow diagram of the search, TikZ rather than matplotlib, and
`make flowchart` builds it from `figures/supplement/spc-flowchart.tex`: once at
full size beside the source, with nine numbered notes, and once scaled to the
figure set's 5.45 in as `figures/figure3_flowchart.pdf`, which is what the paper
embeds. `make figures-v1` writes to `figures/v1-scratch/`, not `figures/`,
because its stems are the numbering used before the flow diagram became
Figure 3.

No figure hard-codes a number without a check.
`scripts/verify-figure-data.py` re-parses every result file and asserts that each
constant in the generator matches, and `scripts/check-figure-edges.py` fails on
ink outside the plot area. The flow diagram has no result file to check against,
so what it is held to is the code: `scripts/make-flowchart.py` reads the
constants out of `src/core/keyed-search.h` and renders nothing if the diagram
disagrees with them.

## Known limitations

`ARTIFACT-CHANGELOG.md` records defects found in this implementation after
measurement, including one that never reached a published figure. It ships with
the artifact deliberately rather than being kept back.

## What is not here

The authors' drafting and provenance notes are not part of the artifact. Some
comments and `results/README.md` entries still carry the internal identifier of
the work item that prompted a measurement, written as `item X16` or `item A6`.
Those are labels for the authors' own tracking and nothing here depends on them.
Every number the paper quotes is sourced through `results/README.md` from a file
that is in this repository.

## License and citation

The code, the scripts and the result files in this repository are released
under the MIT License; see `LICENSE`. The key sets are the SOSD authors' and
this repository redistributes none of them, so their own terms apply where you
fetch them.

If you use the artifact, cite the paper; see the manuscript for the full
reference. The archived snapshots are on Zenodo under the concept DOI
[10.5281/zenodo.25108046](https://doi.org/10.5281/zenodo.25108046), which
always resolves to the most recent release. Cite that one unless you need a
specific version, in which case take the version DOI from the Zenodo record.
