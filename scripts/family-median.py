#!/usr/bin/env python3
"""Median-of-N summary for family-comparison runs.

WHY THIS EXISTS
---------------
On 2026-11-05 three *identically pinned* family-comparison runs disagreed by
up to 10.9% -- but only on `books`, and only for the algorithms whose advantage
is cache REUSE (binary search 10.9%, branchless binary 9.0%, Santoro & Sidney
8.6%). Every predictive method agreed to within 4.2%, most within 2.5%:

    Adaptive Search 0.1%   ITP 0.7%   Willard 1.3%   IBS 2.2%   SPC C=3 2.4%

`books` is the FIRST dataset measured in a run, and the discrepant run was the
one `make family-comparison` had compiled immediately beforehand. Binary
search's whole advantage is that it re-probes the same top-of-tree pages on
every query (see the out-of-core result); anything that perturbs those pages
costs it disproportionately, while SPC's data-dependent probes are cold either
way and so are insensitive.

Consequence: a single run is not sufficient for the ns column, and the error
lands hardest on **binary search, which is the normalisation baseline for the
whole group-C frontier**. Report the median of at least three runs, taken
without a compile immediately preceding the first.

Usage:  python3 scripts/family-median.py run1.txt run2.txt run3.txt
"""
import re
import statistics as st
import sys

DATASETS = ["books", "wiki_ts", "fb"]


def parse(path):
    """-> {(dataset, algorithm): ns}.

    The emit format in family-comparison.cpp is fixed-width --
    "  %-30s %17s %9.2f %9.2f %9.0f %8s %7s %6lld" -- so the algorithm name is
    sliced by column, not split on whitespace. Splitting breaks because the
    worst-case column legitimately contains spaces ("2*28 = 56", "29 (optimal)",
    "none / Theta(n)").
    """
    out, ds = {}, None
    for line in open(path):
        m = re.search(r"PREDICTIVE FAMILY -- (\S+)", line)
        if m:
            ds = m.group(1)
            continue
        if not (ds and line.startswith("  ")):
            continue
        s = line.rstrip()
        alg = s[2:32].strip()
        if not alg or alg.startswith(("algorithm", "---", "FASTEST")):
            continue
        t = s[32:].split()
        # bound(ragged) ... probes reads ns vs_best capped wrong
        if len(t) < 6:
            continue
        try:
            ns = float(t[-4])
        except ValueError:
            continue
        out[(ds, alg)] = ns
    return out


def main(paths):
    runs = [parse(p) for p in paths]
    keys = sorted(set().union(*[set(r) for r in runs]),
                  key=lambda k: (DATASETS.index(k[0]) if k[0] in DATASETS else 9,
                                 k[1]))

    print(f"\nMEDIAN OF {len(runs)} PINNED RUNS -- ns/query")
    print(f"sources: {', '.join(paths)}\n")
    base = {}
    for ds in DATASETS:
        v = [r.get((ds, "binary search")) for r in runs]
        v = [x for x in v if x is not None]
        if v:
            base[ds] = st.median(v)

    cols = "".join(f"{'run%d' % (i + 1):>8}" for i in range(len(runs)))
    hdr = "algorithm".ljust(32) + cols
    print(hdr + f"{'median':>9}{'spread':>8}{'/binary':>9}")
    print("-" * (len(hdr) + 26))
    cur = None
    for ds, alg in keys:
        v = [r.get((ds, alg)) for r in runs]
        if any(x is None for x in v):
            continue
        if ds != cur:
            print(f"\n[{ds}]")
            cur = ds
        m = st.median(v)
        spread = 100 * (max(v) - min(v)) / m if m else 0
        rel = m / base[ds] if base.get(ds) else float("nan")
        flag = "  <-- unstable" if spread > 5 else ""
        print(alg.ljust(32) + "".join(f"{x:8.0f}" for x in v)
              + f"{m:9.0f}{spread:7.1f}%{rel:9.2f}{flag}")
    print("\nSpread >5% marks an algorithm whose timing depends on cache reuse;")
    print("its median is still usable but a single run of it is not.")


if __name__ == "__main__":
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    main(sys.argv[1:])
