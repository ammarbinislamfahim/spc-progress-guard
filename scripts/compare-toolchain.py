#!/usr/bin/env python3
"""Do two toolchains agree on every DETERMINISTIC column? Revision item X18.

X18 asks for clang alongside g++. The wall-clock half of that needs a pinned
host (and X18's second machine), but the half that does NOT need host time is
the stronger claim for a referee: that the evaluated algorithm and all of its
baselines return the same ANSWERS and do the same WORK under a second compiler.
Probes, reads, cap hits and wrong-answer counts are deterministic for a fixed
query set -- `Makefile:816` and `:882` say so in two recipes -- so they are
comparable across toolchains on an unpinned host, and a mismatch in any of them
would mean the two binaries are not running the same algorithm.

WHAT IT DOES NOT COMPARE: the ns column. Two builds timed on different host
states are not comparable at all, and the clang run is unpinned by design.
This script never reads that column, so it cannot launder an unquotable number.

The parse is kept deliberately identical to `dispersion.py:parse_family` (and
so to `family-median.py`): column-sliced rather than whitespace-split, because
the worst-case column legitimately contains spaces ("2*28 = 56", "none /
Theta(n)") and the field count per row therefore varies.

Usage:
    python3 scripts/compare-toolchain.py            # the two default files
    python3 scripts/compare-toolchain.py A.txt B.txt
"""
import re
import sys

DEFAULTS = ("results/family-comparison.txt", "results/family-comparison-clang.txt")

# Offsets after the algorithm name, counted from the END of the row, so that a
# variable-width worst-case column cannot shift them: ... probes reads ns
# vs_best capped wrong.
COLS = {"probes": -6, "reads": -5, "capped": -2, "wrong": -1}


def parse(path):
    """family-comparison*.txt -> {(dataset, algorithm): {col: value}}."""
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
        if len(t) < 6:
            continue
        try:                                    # skips prose and rule lines
            float(t[COLS["probes"]]), float(t[COLS["reads"]])
        except ValueError:
            continue
        out[(ds, alg)] = {k: t[i] for k, i in COLS.items()}
    return out


def main(a_path, b_path):
    a, b = parse(a_path), parse(b_path)
    print(f"A {a_path}: {len(a)} rows")
    print(f"B {b_path}: {len(b)} rows")
    if not a or not b:
        sys.exit("REFUSED: one of the files parsed to zero rows.")

    missing = sorted(set(a) ^ set(b))
    if missing:
        for k in missing:
            print(f"  ROW ONLY IN {'A' if k in a else 'B'}: {k[0]:10s} {k[1]}")
        sys.exit(f"\nREFUSED: the two files do not carry the same {len(a)} rows, "
                 "so they are not the same comparison.")

    bad = [(k, a[k], b[k]) for k in sorted(set(a), key=str) if a[k] != b[k]]
    wrong = sorted(k for k in b if b[k]["wrong"] != "0")

    print(f"shared rows: {len(a)}   compared columns: "
          f"{', '.join(COLS)}   (the ns column is NEVER read)")
    for k, x, y in bad:
        for col in COLS:
            if x[col] != y[col]:
                print(f"  MISMATCH {k[0]:10s} {k[1]:24s} {col:7s} "
                      f"A={x[col]:>8s}  B={y[col]:>8s}")
    print(f"mismatched rows: {len(bad)}")
    print(f"rows with wrong != 0 in B: {len(wrong)}")
    if bad or wrong:
        sys.exit("\nFAIL: the two toolchains do not agree.")
    print("\nPASS: every deterministic column is identical in all "
          f"{len(a)} rows, and B answers every query correctly.")


if __name__ == "__main__":
    args = sys.argv[1:] or list(DEFAULTS)
    if len(args) != 2:
        sys.exit(__doc__)
    main(*args)
