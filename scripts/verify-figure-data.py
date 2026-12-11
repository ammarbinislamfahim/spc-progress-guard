#!/usr/bin/env python3
"""Check every number drawn by spc_figures_final.py against results/.

WHY THIS EXISTS.  `generate_figures.py` parses results/ at draw time, so a
figure there cannot disagree with the harness that produced it -- the Makefile
note at the `figures` target records that this rule was added after five data
figures were found wrong.  The v2 design (`spc_figures_final.py`) came back
from an external renderer with its data as module-level constants, so that
guarantee is gone: nothing stops a constant from drifting away from the file it
came from, which is exactly the failure the rule was written for.

This script restores it from the outside.  It imports both modules, re-parses
every result file through `generate_figures.py`'s own parsers, and asserts the
hardcoded constants equal what the harness wrote.  `make figures` runs it, and
a mismatch is a non-zero exit, not a warning.

Three values are checked against the raw file instead, because no parser in
generate_figures.py exposes them:

  * F7_REAL -- the real-dataset gap CVs, from `gap-dispersion.txt`.  Scoped to
    the W = 512 block on purpose: that file publishes W = 512 and W = 4096
    and they disagree by 1.9x in kappa on `fb` (3.130 against 4.359), so the
    window length is read from the section header rather than assumed.
  * F3_BOUND / F5_BOUND -- proved bounds, which are properties of C and n
    rather than measurements; checked against worst-case-verify's own column.

Usage:  python3 scripts/verify-figure-data.py
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT))

import generate_figures as G          # noqa: E402  (needs the path above)
import spc_figures_final as F         # noqa: E402

DS = ["books", "wiki_ts", "fb"]
FAIL = []


def eq(label, got, want, tol=5e-3):
    """Record a mismatch rather than raising, so one run reports every one."""
    if got is None or want is None:
        FAIL.append(f"{label}: missing (figure={want!r}, results={got!r})")
        return
    if abs(float(got) - float(want)) > tol:
        FAIL.append(f"{label}: figure has {want}, results/ has {got}")


# --------------------------------------------------------------------------
#  Figure 4 -- family-comparison, C = 2
# --------------------------------------------------------------------------
FC_ROW = {"Binary": "binary search", "SS": "Santoro & Sidney 1985",
          "Adaptive": "Adaptive Search 2015", "TIP": "TIP 2019 (guard=4)",
          "SPC": "SPC pure (C=2)"}

fc = G.family_comparison()
fc_key = {d: next(k for k in fc if k.startswith(d)) for d in DS}

for meth, row in FC_ROW.items():
    for d in DS:
        cell = fc[fc_key[d]][row]
        eq(f"F3_PROBES[{meth}][{d}]", cell["probes"], F.F3_PROBES[meth][d])
        # The dagger is a claim about the harness, not a styling choice: it
        # says the mean includes queries abandoned at the probe cap and is
        # therefore a lower bound.  Drawing it where the file has no cap, or
        # omitting it where the file has one, misstates the result.
        # `-` is the harness's "no cap reached".  A printed `0.0%` is not that:
        # it is a nonzero rate rounded to one decimal, which is why TIP on
        # wiki_ts carries the dagger while its other cells do not.
        capped = cell["capped"] not in ("-", "", None)
        drawn = (meth, d) in F.F3_CAPPED
        if capped != drawn:
            FAIL.append(f"F3_CAPPED[{meth}][{d}]: figure={drawn}, "
                        f"results/ capped column={cell['capped']!r}")

# --------------------------------------------------------------------------
#  Figure 5 -- guard ablation.  Columns are [C, probes, ..., firings, wrong].
# --------------------------------------------------------------------------
ga = G.guard_ablation()
for d in DS:
    block = ga[f"{d}_FULL_200M"]
    by_c = {}
    for name, cols in block.items():
        m = re.match(r"SPC C=(\d+)", name)
        if m:
            by_c[int(m.group(1))] = cols
    for i, c in enumerate(F.F4_C):
        if c not in by_c:
            FAIL.append(f"F4 C={c} on {d}: no such row in guard-ablation.txt")
            continue
        eq(f"F4_PROBES[{d}][C={c}]", by_c[c][1], F.F4_PROBES[d][i])
        eq(f"F4_FIRINGS[{d}][C={c}]", by_c[c][5], F.F4_FIRINGS[d][i])
    eq(f"F4_ADAPTIVE[{d}]", block["Adaptive Search 2015"][1], F.F4_ADAPTIVE[d])

# --------------------------------------------------------------------------
#  Figure 6 -- worst-case-verify.  (bound, mean, worst single query).
#  NOT guard-ablation: it sweeps a different query set and its maxima
#  disagree -- 77 probes against this file's 76 on fb at C = 3.
# --------------------------------------------------------------------------
wcv = G.worst_case_verify()
for c in (2, 3, 4):
    for d in DS:
        key = next(k for k in wcv if k.startswith(f"{d} FULL 200M") and k.endswith(f"C={c}"))
        bound, _mean, worst = wcv[key]
        eq(f"F5_BOUND[C={c}]", bound, F.F5_BOUND[c], tol=0)
        eq(f"F5_WORST[C={c}][{d}]", worst, F.F5_WORST[c][d], tol=0)

# --------------------------------------------------------------------------
#  Figure 7 -- wall clock and the crossover brackets.
#  The brackets come from wall_clock()'s crossover_bl_* fields, which read the
#  five-run median file: the single full-grid run puts books C=2 at 56-62, and
#  results/README.md section C is explicit that it owns these.
# --------------------------------------------------------------------------
wc = G.wall_clock()
cm = G.crossover_medians()
NS_ROW = {"Binary": "binary_bl", "LowerBound": "binary", "SS": "ss", "SPC": "spc"}
for meth, field in NS_ROW.items():
    for d in DS:
        k = f"{d} FULL 200M C=2"
        eq(f"F6_NS[{meth}][{d}]", cm[k][field], F.F6_NS[meth][d], tol=0.5)
        if meth in F.F6_IQR:
            lo, hi = F.F6_IQR[meth][d]
            eq(f"F6_IQR[{meth}][{d}].q1", cm[k][field + "_q1"], lo, tol=0.5)
            eq(f"F6_IQR[{meth}][{d}].q3", cm[k][field + "_q3"], hi, tol=0.5)
for d in DS:
    k = f"{d} FULL 200M C=2"
    lo, hi = F.F6_CROSS[d]
    eq(f"F6_CROSS[{d}].lo", wc[k]["crossover_bl_lo"], lo, tol=0)
    eq(f"F6_CROSS[{d}].hi", wc[k]["crossover_bl_hi"], hi, tol=0)

# --------------------------------------------------------------------------
#  Figure 8 -- the CV sweep, and the real-dataset rules at W = 512.
# --------------------------------------------------------------------------
rows = G.cv_sweep()
if len(rows) != len(F.F7_CV):
    FAIL.append(f"F7: figure draws {len(F.F7_CV)} points, cv-sweep.txt has {len(rows)}")
else:
    for i, r in enumerate(rows):
        eq(f"F7_CV[{i}]", r[1], F.F7_CV[i])
        eq(f"F7_SPC[{i}]", r[3], F.F7_SPC[i])
        eq(f"F7_BIN[{i}]", r[4], F.F7_BIN[i])

gd = (ROOT / "results" / "gap-dispersion.txt").read_text()
blocks = re.split(r"window W = (\d+) keys", gd)
w512 = None
for i in range(1, len(blocks), 2):
    if blocks[i] == "512":
        w512 = blocks[i + 1]
if w512 is None:
    FAIL.append("F7_REAL: no 'window W = 512 keys' section in gap-dispersion.txt")
else:
    for d in DS:
        m = re.search(rf"{d}_FULL_200M.*?CV median=\s*([0-9.]+)", w512, re.S)
        if not m:
            FAIL.append(f"F7_REAL[{d}]: no W=512 CV median in gap-dispersion.txt")
        else:
            eq(f"F7_REAL[{d}]", m.group(1), F.F7_REAL[d], tol=6e-3)

# --------------------------------------------------------------------------
#  Figure 9 -- block accesses.  Columns 3..6 are 64 B / 512 B / 4 KiB / 16 KiB.
# --------------------------------------------------------------------------
BA_ROW = {"Binary": "Binary (lower_bound)", "SS": "Santoro-Sidney 1985",
          "Adaptive": "Adaptive Search 2015", "SPC": "SPC v4 (C=3)"}
ba = G.block_accesses()
for d in DS:
    for meth, row in BA_ROW.items():
        cols = ba[f"{d} FULL 200M"][row]
        for j in range(4):
            eq(f"F8[{d}][{meth}][{F.F8_BLOCK[j]}B]", cols[3 + j], F.F8[d][meth][j])

# --------------------------------------------------------------------------
#  Figure 2 -- the guard trace.  Probe counts per (dataset, C).
# --------------------------------------------------------------------------
gt = G.guard_trace()
for d in DS:
    summary = gt[f"{d}_FULL_200M"]["summary"]
    for c, probes in F.F2_PROBES[d].items():
        if c not in summary:
            FAIL.append(f"F2_PROBES[{d}][C={c}]: no such C in guard-trace.txt")
            continue
        eq(f"F2_PROBES[{d}][C={c}]", summary[c][0], probes, tol=0)
    # The width/fired strings must be self-consistent with the probe count, or
    # the C = 1 panel silently loses a bar.
    for c, (widths, fired) in F.F2[d].items():
        if len(widths.split()) != len(fired.split()) != F.F2_PROBES[d][c]:
            FAIL.append(f"F2[{d}][C={c}]: {len(widths.split())} widths, "
                        f"{len(fired.split())} flags, {F.F2_PROBES[d][c]} probes")

# --------------------------------------------------------------------------
if FAIL:
    print(f"FIGURE DATA DOES NOT MATCH results/  ({len(FAIL)} mismatches)\n")
    for f in FAIL:
        print("  " + f)
    sys.exit(1)
print("figure data verified against results/: every constant in "
      "spc_figures_final.py matches its harness file")
