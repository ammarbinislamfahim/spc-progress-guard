#!/usr/bin/env python3
"""Revision item X24, half (2). Median and observed range of the crossover
BRACKET across repeated full-grid runs of keyed-crossover.

scripts/dispersion.py --harness crossover reads the ZERO-COST row of this same
harness and gives Figure 7's left panel its dispersion. It cannot do this job:
the bracket is not a row, it is the pair of adjacent grid costs that straddle
`a.ns < d.ns` (keyed-crossover.cpp:424-426), printed as the harness's own
verdict lines. This script reads those lines from N runs and reports what moves.

Three guards, each because a wrong file would produce a plausible answer:

  1. The grid must be THRESHOLD. A CONVERGENCE-grid file (argv[6]=1) reaches
     400 burn iters on a coarser ladder, so its bracket is wider for a reason
     that has nothing to do with host state. Mixing one in would widen the
     reported range and look like dispersion.
  2. A ZERO-COST-ONLY file (argv[6]=2) is refused by name. It prints no bracket
     at all, and the harness says so deliberately -- the same protection
     generate_figures.py's wall_clock() relies on.
  3. Every run must carry the SAME set of block labels. A missing dataset in one
     run would otherwise silently reduce n for that block only.

Reporting follows X6's lesson: with n = 3..5 the OBSERVED RANGE is known exactly
while any interval estimate rests on a normality assumption the sample cannot
test. Median and observed range are printed; no CI is computed.

The branchless zero-cost column is printed per run as a FREE CONTROL. That
algorithm is data-independent -- same addresses, same ceil(log2 n) iterations
whatever the keys -- so its drift across runs measures the host, not the
method. This is the reusable lesson from the 2026-12-08 X16 sweep, where a
17%-slow host passed pin-check and the huge-page probe at both ends because the
probe allocates only at the quiet points either side of a sweep.

Usage:
    python3 scripts/crossover-brackets.py run1.txt run2.txt ... runN.txt
"""

import re
import statistics
import sys

# Column order of section [3], asserted against the harness's own header rather
# than assumed; see parse_crossover in dispersion.py for why.
HEADER_RE = re.compile(r"SPC ns\s+S&S ns\s+bin_lb ns\s+bin_bl ns")
ZERO_ROW_RE = re.compile(r"^\s*0\s+0\.0\s*\|\s*(\d+)\s+(\d+)\s+(\d+)\s+(\d+)", re.M)
CAL_RE = re.compile(r"([\d.]+) ns/burn-iter")

# The three verdicts, in the order the harness prints them. Each is (name,
# bracket regex, "never crossed" regex or None). The branchless pair is the X4
# headline and the one tab:crossover publishes.
VERDICTS = [
    ("binary (branchless)",
     re.compile(r"SPC overtakes BRANCHLESS BINARY in wall clock\s*\n\s*"
                r"between\s+([\d.]+)\s+and\s+([\d.]+)\s+ns"),
     re.compile(r"SPC never beat branchless binary")),
    ("binary (lower_bound)",
     re.compile(r"SPC overtakes BINARY \(lower_bound\) between\s+"
                r"([\d.]+)\s+and\s+([\d.]+)\s+ns"),
     re.compile(r"SPC never beat binary \(lower_bound\)")),
    ("Santoro-Sidney 1985",
     re.compile(r"SPC overtakes SANTORO-SIDNEY between\s+"
                r"([\d.]+)\s+and\s+([\d.]+)\s+ns"),
     None),
]

CAL_TARGET = 3.09
CAL_TOL = 0.6  # percent spread across all blocks of all runs; dispersion.py's gate


def blocks(path):
    """-> [(label, text)] for each `Minimum-comparison rewrite:` section."""
    out, label, body = [], None, []
    for line in open(path):
        m = re.search(r"Minimum-comparison rewrite:\s*(.+?)\s*$", line)
        if m:
            if label is not None:
                out.append((label, "".join(body)))
            label, body = m.group(1), []
            continue
        if label is not None:
            body.append(line)
    if label is not None:
        out.append((label, "".join(body)))
    if not out:
        raise SystemExit(f"{path}: no keyed-crossover blocks found")
    return out


def parse(path):
    """-> {label: {'brackets': {alg: (lo, hi) or None}, 'binbl0': ns}}"""
    res = {}
    for label, text in blocks(path):
        if "ZERO COST ONLY" in text:
            raise SystemExit(
                f"{path}: block '{label}' is a ZERO-COST-ONLY run (argv[6]=2). "
                "It measures no bracket by design. Brackets come from the "
                "full THRESHOLD-grid run; see keyed-crossover.cpp:430.")
        grid = re.search(r"grid = (\S+)", text)
        if not grid or grid.group(1) != "THRESHOLD":
            raise SystemExit(
                f"{path}: block '{label}' is grid "
                f"{grid.group(1) if grid else '?'}, not THRESHOLD. A "
                "CONVERGENCE grid brackets on a coarser ladder and would be "
                "read as dispersion.")
        if not HEADER_RE.search(text):
            raise SystemExit(
                f"{path}: block '{label}' has no four-column wall-clock "
                "header; a three-column file would be mis-assigned.")
        row = ZERO_ROW_RE.search(text)
        if not row:
            raise SystemExit(f"{path}: block '{label}' has no zero-cost row")
        if "VOID" in row.group(0):
            raise SystemExit(f"{path}: block '{label}' zero-cost row is VOID "
                             "(an algorithm returned a wrong answer)")

        brackets = {}
        for alg, hit, never in VERDICTS:
            m = hit.search(text)
            if m:
                brackets[alg] = (float(m.group(1)), float(m.group(2)))
            elif never is not None and never.search(text):
                brackets[alg] = None
            else:
                raise SystemExit(
                    f"{path}: block '{label}' prints no verdict for {alg}. "
                    "The run is incomplete; it is not a crossing that failed.")
        res[label] = {"brackets": brackets, "binbl0": float(row.group(4))}
    return res


def calibration(path):
    return [float(x) for x in CAL_RE.findall(open(path).read())]


def spread_pct(v):
    return 100.0 * (max(v) - min(v)) / statistics.median(v) if v else 0.0


def main():
    paths = sys.argv[1:]
    if len(paths) < 3:
        raise SystemExit("usage: crossover-brackets.py run1.txt ... runN.txt "
                         "(X24 asks for 3-5 runs; fewer gives no median)")

    runs = [parse(p) for p in paths]

    labels = list(runs[0].keys())
    for p, r in zip(paths[1:], runs[1:]):
        if list(r.keys()) != labels:
            raise SystemExit(
                f"{p}: block labels differ from {paths[0]}.\n"
                f"  expected: {labels}\n  found:    {list(r.keys())}\n"
                "Refusing to summarise: a missing dataset would reduce n for "
                "one block only.")

    print(f"X24 half (2): crossover bracket over {len(paths)} full-grid runs")
    print(f"runs: {len(paths)}   blocks per run: {len(labels)}")
    for p in paths:
        print(f"  {p}")

    # Pinning gate, same tolerance and the same refusal as dispersion.py.
    cals = [c for p in paths for c in calibration(p)]
    if not cals:
        raise SystemExit("no ns/burn-iter found; this harness always prints it")
    sp = spread_pct(cals)
    print(f"\ncalibration: {len(cals)} blocks, ns/burn-iter "
          f"min {min(cals):.3f} median {statistics.median(cals):.3f} "
          f"max {max(cals):.3f}, spread {sp:.2f}%")
    if sp > CAL_TOL:
        raise SystemExit(
            f"REFUSING TO SUMMARISE: calibration spread {sp:.2f}% exceeds "
            f"{CAL_TOL}%. A pinned host holds ns/burn-iter at {CAL_TARGET} "
            "within 0.6%; 0.9-1.1 means the host was never pinned. Ratios "
            "survive this, absolute nanoseconds and thresholds do not.")

    # The free control. Data-independent algorithm, so this is the host.
    print("\nFREE CONTROL -- binary (branchless) at zero cost, ns per run.")
    print("That algorithm is data-independent, so movement here is the HOST,")
    print("not the method. Read it before reading any bracket below.")
    print(f"  {'block':<28} {'per run':<34} {'median':>8} {'spread':>8}")
    degraded = []
    for lab in labels:
        v = [r[lab]["binbl0"] for r in runs]
        s = spread_pct(v)
        cells = " ".join(f"{x:.0f}" for x in v)
        print(f"  {lab:<28} {cells:<34} {statistics.median(v):>8.0f} "
              f"{s:>7.1f}%")
        if s > 5.0:
            degraded.append((lab, s))

    print("\nBRACKET -- the cost interval straddling SPC's overtake, ns per")
    print("comparison. Each is a WITHIN-RUN crossing (same invocation, same")
    print("host state), so a uniform host offset scales both columns together.")
    for lab in labels:
        print(f"\n  {lab}")
        for alg, _, _ in VERDICTS:
            vals = [r[lab]["brackets"][alg] for r in runs]
            if any(v is None for v in vals):
                n_never = sum(1 for v in vals if v is None)
                got = [v for v in vals if v is not None]
                print(f"    {alg:<22} NO CROSSING in {n_never}/{len(vals)} "
                      f"runs within the tested range")
                if got:
                    print(f"    {'':<22} the other runs: "
                          + ", ".join(f"{lo:.0f}-{hi:.0f}" for lo, hi in got)
                          + "  -- DO NOT take a median over a mixed set")
                continue
            los = [v[0] for v in vals]
            his = [v[1] for v in vals]
            per = ", ".join(f"{lo:.0f}-{hi:.0f}" for lo, hi in vals)
            agree = len(set(vals)) == 1
            print(f"    {alg:<22} median {statistics.median(los):.0f}"
                  f"-{statistics.median(his):.0f} ns"
                  f"   observed lower {min(los):.0f}-{max(los):.0f},"
                  f" upper {min(his):.0f}-{max(his):.0f}")
            print(f"    {'':<22} per run: {per}"
                  + ("   [IDENTICAL IN EVERY RUN]" if agree else ""))

    print("\nThe median is over the grid points the harness actually visited, so")
    print("a bracket cannot be narrower than one grid step however many runs")
    print("are taken. Quote the bracket, not a single number.")
    if degraded:
        print("\n*** HOST WARNING. The data-independent control moved more than")
        print("5% across runs on: "
              + ", ".join(f"{lab} ({s:.1f}%)" for lab, s in degraded))
        print("pin-check green at both ends does NOT clear this -- the")
        print("huge-page probe allocates only between runs and is blind to the")
        print("middle of a sweep (results/superseded/README.md, 2026-12-08).")
        print("Brackets are within-run and largely survive it; the absolute ns")
        print("columns of the affected blocks do not.")


if __name__ == "__main__":
    main()
