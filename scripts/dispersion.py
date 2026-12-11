#!/usr/bin/env python3
"""Median + IQR over N pinned runs. Revision items X5 and X12.

WHY THIS EXISTS, AND WHY IT IS NOT family-median.py
---------------------------------------------------
`family-median.py` summarises THREE runs and prints a (max - min) spread. The
trouble is that three runs and a range are not a dispersion: a
range over three samples is an order statistic of the two extremes, so one
perturbed run moves it by its whole width, and that is exactly the failure
`family-median.py`'s own header documents (binary search 10.9% on `books`).

This script takes TEN runs and reports the interquartile range, which needs a
quarter of the sample to move before it does. Both are printed, because the
3-run spread is what `family-comparison-median.txt` published and the paper has
to be able to say whether the instability reproduced.

X12 folds into this (option (c) in the tracker): Figure 7's left panel is the
zero-cost wall-clock row of the keyed-crossover harness, which was a SINGLE
pinned run. `--harness crossover` reads ten of those and gives that panel the
same dispersion treatment as Table 7, from one harness.

QUARTILE DEFINITION. `statistics.quantiles(..., method="inclusive")`, i.e. the
order statistic at (n-1)*p with linear interpolation -- Hyndman & Fan type 7,
the definition numpy.percentile and R's `quantile(type=7)` use by default. It is
named here, and printed in the output header, because "IQR" without a method is
not reproducible to the last digit on ten samples.

WHAT IS AND IS NOT COMPARABLE. Every run summarised here must come from the
SAME pinned host state. The in-run tell is the calibration figure
(`ns/burn-iter`, 3.09 within 0.6% when pinned, 0.9-1.1 and drifting when not),
and for the crossover harness this script extracts it per run and REFUSES to
summarise a set whose calibration spread exceeds --cal-tol. The family harness
does not print a calibration figure, so pinning there has to be asserted by the
operator; `make family-comparison-ten` prints the sysfs readback into the file
header for that reason.

Usage:
    python3 scripts/dispersion.py --harness family    run1.txt ... run10.txt
    python3 scripts/dispersion.py --harness crossover run1.txt ... run10.txt
"""
import argparse
import re
import statistics as st
import sys

DATASETS = ["books", "wiki_ts", "fb"]


# ---------------------------------------------------------------------------
#  Parsers. Each returns {(group, algorithm): ns} for one run file.
# ---------------------------------------------------------------------------

def parse_family(path):
    """family-comparison.txt -> {(dataset, algorithm): ns}.

    Column-sliced, not whitespace-split, for the reason family-median.py gives:
    the worst-case column legitimately contains spaces ("2*28 = 56",
    "none / Theta(n)"), so the field count per row varies. Kept deliberately
    identical to family-median.py's parse so that the ten-run median and the
    published three-run median are the same statistic of the same number.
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
        if len(t) < 6:
            continue
        try:
            ns = float(t[-4])
        except ValueError:
            continue
        out[(ds, alg)] = ns
    return out


CROSSOVER_ALGS = ["SPC", "Santoro-Sidney", "binary (lower_bound)",
                  "binary (branchless)"]


def parse_crossover(path):
    """keyed-crossover*.txt -> {(block_label, algorithm): ns} at ZERO cost.

    The zero-cost row of section [3] is the one Figure 7's left panel plots, and
    its four columns are, in order, SPC / S&S / binary lower_bound / binary
    branchless. The column order is asserted against the harness's own header
    row rather than assumed, because generate_figures.py's docstring records the
    live hazard: keyed-crossover.txt has three algorithm columns where
    keyed-crossover-branchless.txt has four, and a positional parse pointed at
    the wrong file mis-assigns binary's time to Santoro & Sidney.
    """
    out = {}
    label, body = None, []
    blocks = []
    for line in open(path):
        m = re.search(r"Minimum-comparison rewrite:\s*(.+?)\s*$", line)
        if m:
            if label is not None:
                blocks.append((label, "".join(body)))
            label, body = m.group(1), []
            continue
        if label is not None:
            body.append(line)
    if label is not None:
        blocks.append((label, "".join(body)))

    for label, text in blocks:
        # Guard the column order. The header is printed once per block.
        hdr = re.search(r"SPC ns\s+S&S ns\s+bin_lb ns\s+bin_bl ns", text)
        if not hdr:
            raise SystemExit(
                f"{path}: block '{label}' has no four-column wall-clock header. "
                "This parser is for the branchless build of keyed-crossover "
                "only; a three-column file would be mis-assigned.")
        row = re.search(r"^\s*0\s+0\.0\s*\|\s*(\d+)\s+(\d+)\s+(\d+)\s+(\d+)",
                        text, re.M)
        if not row:
            raise SystemExit(f"{path}: block '{label}' has no zero-cost row")
        if "VOID" in row.group(0):
            raise SystemExit(f"{path}: block '{label}' zero-cost row is VOID "
                             "(an algorithm returned a wrong answer)")
        for alg, g in zip(CROSSOVER_ALGS, row.groups()):
            out[(label, alg)] = float(g)
    return out


def parse_prefetch(path):
    """prefetch-variants*.txt -> {("<dataset> C=<C>", variant): ns}.

    REVISION ITEM X10. Read from the harness's own `PFROW` lines rather than
    from its printed table, which is the lesson of X12: a positional parse of a
    human table assigned one algorithm's time to another when a second file
    turned out to have a different column count. PFROW is fixed-field by
    construction -- dataset, variant, C, ns, probes, reads, wrong, same.

    The group is `<dataset> C=<C>` and not just the dataset, so that the
    summary's per-group baseline resolves to the `none` variant AT THE SAME
    cycle length. A prefetch variant compared against the other C's baseline
    would be a comparison of two different algorithms.

    A row whose last field is not `same` is DROPPED, with a warning: it means
    the variant's probe, read or answer counts differed from `none`, which a
    prefetch cannot cause, so its time measures something other than the
    hints.
    """
    out, dropped = {}, []
    for line in open(path):
        if not line.startswith("PFROW "):
            continue
        f = line.split()
        if len(f) != 9:
            continue
        ds, variant, c, ns, same = f[1], f[2], f[3], f[4], f[8]
        if same != "same":
            dropped.append(f"{ds} C={c} {variant}")
            continue
        out[(f"{ds} C={c}", variant)] = float(ns)
    if dropped:
        print(f"WARNING: {path}: dropped {len(dropped)} row(s) whose counters "
              f"differ from `none`: {', '.join(dropped)}")
    return out


def calibration(path):
    """ns/burn-iter per block, the pinning tell. -> [float] (crossover only)."""
    return [float(m) for m in
            re.findall(r"([\d.]+) ns/burn-iter", open(path).read())]


# ---------------------------------------------------------------------------
#  Summary
# ---------------------------------------------------------------------------

def quartiles(v):
    """-> (q1, median, q3), method='inclusive' (Hyndman-Fan type 7)."""
    if len(v) < 2:
        m = v[0]
        return m, m, m
    q1, q2, q3 = st.quantiles(sorted(v), n=4, method="inclusive")
    return q1, q2, q3


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--harness", choices=["family", "crossover", "prefetch"],
                    required=True)
    ap.add_argument("--cal-tol", type=float, default=2.0,
                    help="max permitted %% spread in ns/burn-iter across all "
                         "blocks of all runs (crossover and prefetch only); "
                         "0 disables")
    ap.add_argument("runs", nargs="+")
    a = ap.parse_args()

    parse = {"family": parse_family, "crossover": parse_crossover,
             "prefetch": parse_prefetch}[a.harness]
    runs = [parse(p) for p in a.runs]
    n = len(runs)
    if n < 4:
        print(f"WARNING: {n} runs. An IQR below four samples interpolates "
              f"between the extremes and is not more robust than the range.\n")

    print(f"\nMEDIAN AND IQR OF {n} PINNED RUNS -- ns/query")
    print(f"harness: {a.harness}")
    print(f"sources: {', '.join(a.runs)}")
    print("quartiles: statistics.quantiles(method='inclusive') "
          "= Hyndman-Fan type 7 = numpy.percentile default")

    # Pinning gate. Only the crossover harness prints a calibration figure.
    if a.harness in ("crossover", "prefetch"):
        cals = [c for p in a.runs for c in calibration(p)]
        if cals:
            spread = 100 * (max(cals) - min(cals)) / st.median(cals)
            print(f"calibration: {len(cals)} blocks, ns/burn-iter "
                  f"{min(cals):.3f}-{max(cals):.3f}, spread {spread:.2f}%")
            if a.cal_tol and spread > a.cal_tol:
                sys.exit(f"\nREFUSED: calibration spread {spread:.2f}% exceeds "
                         f"{a.cal_tol}%. The host moved between runs, so these "
                         f"runs are not one sample. A pinned host holds "
                         f"ns/burn-iter at 3.09 within 0.6%; 0.9-1.1 means "
                         f"unpinned (Makefile:52-73).")
        else:
            print("calibration: NOT FOUND in these files -- cannot verify pinning")

    keys = sorted(set().union(*[set(r) for r in runs]),
                  key=lambda k: (DATASETS.index(k[0].split()[0])
                                 if k[0].split()[0] in DATASETS else 9, k[0], k[1]))

    # Normalisation baseline, per group, and it is NAMED in the group header
    # rather than implied by a column title. Preference order is X4's rule: a
    # ratio is quoted against the STRONGER rival, so branch-free binary wins the
    # slot wherever the harness measured it. `family-comparison` spells it
    # "binary, branchless" and `keyed-crossover` "binary (branchless)"; both are
    # listed because this one column is the only place the two harnesses' naming
    # has to be reconciled.
    # For the prefetch harness the stronger rival is not a binary search at
    # all: the question is whether a hint beats the SAME algorithm without it,
    # so the baseline is the `none` variant of that group's cycle length.
    cands = (("none",) if a.harness == "prefetch" else
             ("binary, branchless", "binary (branchless)",
              "binary search", "binary (lower_bound)"))
    base = {}
    for grp in {k[0] for k in keys}:
        for cand in cands:
            v = [r[(grp, cand)] for r in runs if (grp, cand) in r]
            if len(v) == n:
                base[grp] = (cand, quartiles(v)[1])
                break

    hdr = ("algorithm".ljust(32) + f"{'min':>8}{'q1':>8}{'median':>8}"
           f"{'q3':>8}{'max':>8}{'IQR':>8}{'IQR%':>7}{'range%':>8}{'/base':>7}")
    print("\n" + hdr)
    print("-" * len(hdr))
    cur = None
    for grp, alg in keys:
        v = [r.get((grp, alg)) for r in runs]
        if any(x is None for x in v):
            continue          # an algorithm absent from one run is not summarised
        if grp != cur:
            b = base.get(grp)
            tag = f"   base = {b[0]} at {b[1]:.0f} ns" if b else "   base = NONE"
            print(f"\n[{grp}]{tag}")
            cur = grp
        q1, med, q3 = quartiles(v)
        iqr = q3 - q1
        iqr_pct = 100 * iqr / med if med else 0.0
        rng_pct = 100 * (max(v) - min(v)) / med if med else 0.0
        rel = med / base[grp][1] if grp in base else float("nan")
        flags = ""
        if rng_pct > 5:
            flags += "  <-- unstable range"
        if iqr_pct > 2:
            flags += "  <-- unstable IQR"
        print(alg.ljust(32) + f"{min(v):8.0f}{q1:8.1f}{med:8.0f}{q3:8.1f}"
              f"{max(v):8.0f}{iqr:8.1f}{iqr_pct:6.1f}%{rng_pct:7.1f}%"
              f"{rel:7.2f}{flags}")

    print("\nREADING THIS TABLE")
    print("  median  the figure to quote. Replaces the median of three.")
    print("  IQR     q3 - q1 in ns. The dispersion to quote beside it.")
    print("  range%  (max-min)/median, the statistic family-median.py printed,")
    print("          kept so the 3-run instability flags can be checked against")
    print("          ten runs. A range that shrinks under more runs was one run.")
    print("  IQR%    IQR/median. >2% marks a timing a single run cannot pin down.")
    print("\nEvery row is the MINIMUM of the harness's internal reps, so this")
    print("dispersion is BETWEEN-RUN only: it measures host state drift and page")
    print("cache placement, not per-query variance. Query-level percentiles are")
    print("revision item X6 and are not this file.")


if __name__ == "__main__":
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    main()
