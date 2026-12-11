#!/usr/bin/env python3
"""Compare two wall-clock sweeps across toolchains -- revision item X18(a).

The deterministic half of X18 (scripts/compare-toolchain.py) proves that probes,
reads, cap hits and wrong answers are identical under a second compiler. It says
nothing about SPEED. This is the speed half's check.

WHAT IT MAY AND MAY NOT COMPARE. The two sweeps are different BOOTS of the same
host, and absolute nanoseconds do not survive a boot here: 2026-12-03's control
run was 13-16% slow on every algorithm with every pinning check green, because
only 76% of the array could be backed by huge pages. Ratios survived that.
So the compared quantity is each algorithm's median against `binary, branchless`
MEASURED IN ITS OWN SWEEP, and no nanosecond from one sweep is ever compared
with a nanosecond from the other. Absolute medians are printed for diagnosis
only, under a banner saying so.

IT READS THE RUN FILES, NOT THE DISPERSION TABLE. A first version of this
script parsed the printed table of family-comparison-dispersion.txt and
silently dropped seven `fb` rows, where six-digit nanosecond columns glue
together with no separating space (`162941163188.8  163380`). That is X12's
lesson exactly, and dispersion.py's own parser already carries it: medians and
IQRs are recomputed here from the harness output through `parse_family`, with
the same `quartiles` function, so this script and the published table cannot
disagree about a number.

THE PASS CONDITION has four parts, and all four must hold:

  (1) every algorithm appears in every run of both sets -- no silent drops;
  (2) identical row sets between the two toolchains, both directions;
  (3) every ordering the REFERENCE sweep resolves is preserved. A pair counts as
      resolved when the two medians differ by more than the sum of their IQRs;
      unresolved pairs are counted and excluded, because the reference makes no
      claim about their order either;
  (4) every algorithm's ratio-against-base agrees within --tol percent.

(3) is the part that bears on the paper. A compiler that moved every ratio 8% in
the same direction would leave every published comparison standing; one that
reordered two algorithms would not, however small the move.

    python3 scripts/compare-wallclock-ratios.py \
        --ref  results/family-comparison-x5-run{1..10}.txt \
        --cand results/family-comparison-clang-x18-run{1..10}.txt
"""
import argparse
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from dispersion import parse_family, quartiles        # noqa: E402

# dispersion.py's preference order, verbatim: a ratio is quoted against the
# STRONGER rival, so branch-free binary takes the slot wherever it was measured.
BASE_CANDS = ("binary, branchless", "binary (branchless)",
              "binary search", "binary (lower_bound)")
DATASET_ORDER = ("books", "wiki_ts", "fb")


def summarise(paths, label, problems):
    """Ten run files -> {dataset: {"base": (name, ns), "rows": {alg: {...}}}}."""
    runs = [parse_family(p) for p in paths]
    n = len(runs)
    keys = sorted(set().union(*[set(r) for r in runs]))

    partial = [k for k in keys if sum(1 for r in runs if k in r) != n]
    for ds, alg in partial:
        got = sum(1 for r in runs if (ds, alg) in r)
        problems.append(f"{label}: [{ds}] {alg} present in {got} of {n} runs")

    out = {}
    for ds, alg in keys:
        if (ds, alg) in partial:
            continue
        v = [r[(ds, alg)] for r in runs]
        q1, med, q3 = quartiles(v)
        out.setdefault(ds, {"base": None, "rows": {}})["rows"][alg] = {
            "median": med, "iqr": q3 - q1, "min": min(v), "max": max(v)}

    for ds, blk in out.items():
        for cand in BASE_CANDS:
            if cand in blk["rows"]:
                blk["base"] = (cand, blk["rows"][cand]["median"])
                break
        if blk["base"] is None:
            problems.append(f"{label}: [{ds}] no normalisation baseline found "
                            f"(looked for {', '.join(BASE_CANDS)})")
    return out, n


def ordered_datasets(names):
    return sorted(names, key=lambda d: (DATASET_ORDER.index(d.split()[0])
                                        if d.split()[0] in DATASET_ORDER else 9, d))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--ref", nargs="+", required=True,
                    help="run files of the published sweep (g++)")
    ap.add_argument("--cand", nargs="+", required=True,
                    help="run files of the second toolchain's sweep (clang)")
    ap.add_argument("--ref-name", default="g++")
    ap.add_argument("--cand-name", default="clang")
    ap.add_argument("--tol", type=float, default=10.0,
                    help="max permitted drift in an algorithm's ratio-to-base, percent")
    a = ap.parse_args()

    problems = []
    A, na = summarise(a.ref, a.ref_name, problems)
    B, nb = summarise(a.cand, a.cand_name, problems)

    print("TOOLCHAIN WALL-CLOCK RATIO CHECK -- revision item X18(a)")
    print(f"reference  (A): {a.ref_name}, {na} runs")
    for p in a.ref:
        print(f"                {p}")
    print(f"candidate  (B): {a.cand_name}, {nb} runs")
    for p in a.cand:
        print(f"                {p}")
    print(f"tolerance:      {a.tol:.1f}% on the ratio to base")
    print("medians and IQRs recomputed from the run files with dispersion.py's "
          "own parse_family/quartiles")
    print()
    print("*** THE TWO SWEEPS ARE DIFFERENT BOOTS. No nanosecond in A is")
    print("*** compared with a nanosecond in B. The compared quantity is each")
    print("*** algorithm against binary branchless WITHIN ITS OWN SWEEP.")
    print()

    if set(A) != set(B):
        problems.append(f"dataset sets differ: A-only {sorted(set(A)-set(B))}, "
                        f"B-only {sorted(set(B)-set(A))}")

    worst = (0.0, None)
    for ds in ordered_datasets(set(A) & set(B)):
        rows_a, rows_b = A[ds]["rows"], B[ds]["rows"]
        if set(rows_a) != set(rows_b):
            problems.append(
                f"[{ds}] algorithm sets differ: A-only {sorted(set(rows_a)-set(rows_b))}, "
                f"B-only {sorted(set(rows_b)-set(rows_a))}")
        shared = sorted(set(rows_a) & set(rows_b))
        bna, bnb = A[ds]["base"], B[ds]["base"]
        if bna[0] != bnb[0]:
            problems.append(f"[{ds}] different baselines: A {bna[0]}, B {bnb[0]}")

        print(f"[{ds}]   base = {bna[0]}: A {bna[1]:.0f} ns, B {bnb[1]:.0f} ns "
              f"(diagnostic only, NOT a comparison)")
        print(f"{'algorithm':<32}{'A ratio':>9}{'B ratio':>9}{'drift':>9}"
              f"{'A IQR%':>8}{'B IQR%':>8}")
        print("-" * 75)
        for alg in shared:
            ra = rows_a[alg]["median"] / bna[1]
            rb = rows_b[alg]["median"] / bnb[1]
            drift = 100.0 * (rb - ra) / ra if ra else 0.0
            flag = ""
            if abs(drift) > a.tol:
                flag = "  <-- OVER TOLERANCE"
                problems.append(f"[{ds}] {alg}: ratio {ra:.2f} -> {rb:.2f} "
                                f"({drift:+.1f}%, tol {a.tol:.1f}%)")
            if abs(drift) > abs(worst[0]):
                worst = (drift, f"[{ds}] {alg}")
            ia = 100.0 * rows_a[alg]["iqr"] / rows_a[alg]["median"]
            ib = 100.0 * rows_b[alg]["iqr"] / rows_b[alg]["median"]
            print(f"{alg:<32}{ra:>9.2f}{rb:>9.2f}{drift:>8.1f}%"
                  f"{ia:>7.1f}%{ib:>7.1f}%{flag}")

        unresolved, resolved = [], []
        for i, x in enumerate(shared):
            for y in shared[i + 1:]:
                gap = abs(rows_a[x]["median"] - rows_a[y]["median"])
                if gap > rows_a[x]["iqr"] + rows_a[y]["iqr"]:
                    resolved.append((x, y))
                else:
                    unresolved.append((x, y))
        flips = [(x, y) for x, y in resolved
                 if (rows_a[x]["median"] < rows_a[y]["median"])
                 != (rows_b[x]["median"] < rows_b[y]["median"])]
        print()
        print(f"  orderings A resolves: {len(resolved)} of "
              f"{len(resolved)+len(unresolved)} pairs "
              f"({len(unresolved)} too close to call in A, excluded)")
        if flips:
            print(f"  ORDER FLIPS: {len(flips)}")
            for x, y in flips:
                print(f"    {x} vs {y}: A {rows_a[x]['median']:.0f}/"
                      f"{rows_a[y]['median']:.0f} -> B {rows_b[x]['median']:.0f}/"
                      f"{rows_b[y]['median']:.0f}")
                problems.append(f"[{ds}] order flip: {x} vs {y}")
        else:
            print("  order flips: 0 -- every comparison A resolves, "
                  "B resolves the same way")
        print()

    if worst[1]:
        print(f"largest ratio drift: {worst[0]:+.1f}%  at {worst[1]}")
    print()
    if problems:
        print(f"FAIL: {len(problems)} problem(s)")
        for p in problems:
            print(f"  - {p}")
        return 1
    print("PASS: no algorithm dropped from any run; identical row sets; every "
          "ordering the reference resolves is preserved; every ratio to base "
          "within tolerance")
    return 0


if __name__ == "__main__":
    sys.exit(main())
