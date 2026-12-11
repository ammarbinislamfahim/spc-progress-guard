#!/usr/bin/env python3
"""
Generate every figure for the SPC paper, PARSED FROM results/ -- never hardcoded.

Author: MD. Ammar Bin Islam Fahim
Rewritten: 2026-11-05  (parse from results/ instead of hardcoding)
Rewritten: 2026-11-24  (journal-grade rendering; see RENDERING below)

WHY THE DATA LAYER WAS REWRITTEN (2026-11-05, still true)
---------------------------------------------------------
The version before that hardcoded every number. Nothing read from results/, so
the figures could not track re-measurement -- and they did not. Spot-checked
against the data, all five data figures were wrong (SPC on cubic 31.97 -> 8.84,
SPC books 6.48 -> 9.17, binary 20.79 -> 26.65, and so on). Two of them also drew
conclusions that have since been retracted.

Every number is therefore parsed out of results/*.txt at render time. If a
results file is missing or a row cannot be parsed, this script RAISES instead of
falling back to a default, because a figure that silently renders stale data is
worse than no figure. THAT LAYER IS UNCHANGED -- do not reintroduce a constant.

RENDERING, rewritten 2026-11-24
-------------------------------
The figures were previously drawn at slide dimensions -- 14.0 x 5.0 in, 11.5 x
7.0 in -- and then scaled into a text column by LaTeX. A 14 in figure set into a
5.48 in column is scaled by 0.39, so its 9 pt tick labels printed at about 3.5 pt
and its 8 pt footnotes at about 3.1 pt. Everything below follows from fixing that.

  1. ONE WIDTH, AND NOTHING IS SCALED. FULL_W = 5.45 in. ACM's acmsmall class --
     the TALG layout -- measures \\textwidth = 395.8225 pt = 5.477 in, verified by
     compiling the class rather than looked up. A 5.45 in figure therefore renders
     at 1:1 both in the present pandoc build (6.5 in column) and after the acmart
     conversion, so the point sizes written here are the point sizes that print.

  2. NO IN-FIGURE TITLES AND NO IN-FIGURE FOOTNOTES. The caption carries them,
     which is what ACM expects and what lets the figure be this small. The prose
     that used to sit inside the image now lives in journal.md's captions --
     moved, not deleted. `main()` prints a CAPTION DATA block of every derived
     quantity so those captions can be written from parsed values and rechecked
     after a re-measurement. Multi-panel figures keep a short panel label
     ("books"), which is a locator, not a title.

  3. THE PALETTE IS VALIDATED, NOT CHOSEN BY EYE. The three identity hues clear
     every gate of the dataviz skill's validator on the all-pairs list against a
     white surface: lightness band, chroma floor, CVD separation (worst pair
     deltaE 13.0 deutan / 17.4 tritan), normal-vision floor (16.3), and 3:1
     contrast. Re-check with:
         node scripts/validate_palette.js "#2a78d6,#eb6834,#4a3aa7" \\
              --mode light --surface "#ffffff" --pairs all
     Binary search is deliberately OUTSIDE that set: it is the control, it
     ignores key values, and it is drawn in neutral ink. Gray fails the chroma
     floor by design -- the floor exists to stop an identity series reading as
     gray, and this series is not an identity, it is the reference.

  4. COLOUR IS NEVER THE ONLY CHANNEL. The two mid-lightness series carry a
     hatch, so all four separate in grayscale and under CVD. _print_contrast_check
     prints the measured luminance spread on every run.

  5. pdf.fonttype = 42. matplotlib defaults to Type 3, which ACM and IEEE both
     reject at submission. This is the single most common technical desk-reject
     in a matplotlib-figured paper and costs one line to avoid.

Regenerate with:  make figures      (or: python3 generate_figures.py)

FIGURE SET. Renamed 2026-12-02 (revision item B8) so that the file number IS
the paper number; the mapping used to be a permutation and was the likeliest
place for a mislabelled figure. journal.md now numbers its figures through
LaTeX \\caption/\\label, so a caption number cannot drift from its image
either.

This is the v1 design, and the stems below were the identity mapping until
2026-12-12. On that date the flowchart moved out of the appendix into
Section 3.8, became Figure 3, and the six data figures shifted up one, so the
live set writes figure4_sosd_probes through figure9_block_accesses instead.
The live generator is spc_figures_final.py and its STEM dict holds the current
names; this script is kept runnable for the result-file parsers that
scripts/verify-figure-data.py checks that set against. Run as a script it
writes to figures/v1-scratch/ for that reason, and `--into figures` is the
override, which is only the right thing if you mean to revert to the v1
design.

  file                     paper, to 2026-12-12   source
  figure1_design_space     Fig 1   hand-drawn taxonomy; no data
  figure2_guard_mechanism  Fig 2   guard-trace.txt
  figure3_sosd_probes      Fig 3   family-comparison.txt (C = 2 rows)
  figure4_guard_ablation   Fig 4   guard-ablation.txt
  figure5_worst_case       Fig 5   guard-ablation.txt + worst-case-verify.txt
  figure6_wall_clock       Fig 6   LEFT  keyed-crossover-dispersion.txt (C = 2,
                                         median + IQR of ten pinned runs)
                                   RIGHT keyed-crossover-branchless.txt (C = 2,
                                         the single full-grid run; the ten-run
                                         sweep measures no bracket)
  figure7_cv_sweep         Fig 7   cv-sweep.txt
  figure8_block_accesses   Fig 8   block-accesses.txt

No flowchart is generated here. The flowchart is TikZ rather than matplotlib
and is built by scripts/make-flowchart.py: once at full size into
figures/supplement/ for the artifact, and once scaled to this set's 5.45 in
width as figures/figure3_flowchart.pdf, the manuscript's Figure 3.
"""

import os
import re
import subprocess
import sys

import matplotlib

# ---------------------------------------------------------------------------
#  THE FIGURES ARE TYPESET BY LaTeX, NOT DRAWN WITH A FONT.
#
#  Every label, tick and legend below is set by xelatex in the SAME font stack
#  the paper uses, because the preamble under `pgf.preamble` is a verbatim copy
#  of acmart.cls's \ifxetex branch (acmart.cls:793-799). Before this change the
#  figures were DejaVu Sans while the submission's body text was Linux
#  Libertine, so all eight read as charts pasted into a paper rather than as
#  part of one. `pdffonts journal-acmart.pdf` is the check: the figure fonts
#  must be a subset of the document's, with no DejaVu and no Computer Modern.
#
#  The cost is that all text now passes through LaTeX, so `_tex` escapes the
#  specials and dataset names are written as \texttt{} -- which is what
#  AUTHORING.md asks for anyway, identifiers being monospace in the prose too.
# ---------------------------------------------------------------------------
matplotlib.use("pgf")
import matplotlib.pyplot as plt
import numpy as np
from matplotlib.patches import FancyBboxPatch
from matplotlib.transforms import Bbox

RESULTS = "results"
FIGDIR = "figures"

# ---------------------------------------------------------------------------
#  Geometry. See RENDERING note 1 -- these are inches, and they are final
#  sizes, not sizes to be scaled by LaTeX.
# ---------------------------------------------------------------------------
FULL_W = 5.45          # one text column: acmsmall is 5.477 in

# Heights were cut on 2026-12-11 for the 15-18 page target: the eight figures
# were measured at 3.0 pages of graphic area (by rebuilding the submission .tex
# with \includegraphics stripped and diffing the page count), and 0.9 in of that
# was figure 2 alone standing portrait. Nothing was dropped to pay for it.
H_WIDE = 2.50          # a two-panel row          (was 2.55)
                       # 2.30 was tried and reverted: figure 6 put its
                       # in-axes legend and the right panel's y label hard
                       # against the top edge. 0.2 in is not worth a
                       # collision.
H_ONE = 2.70           # a single panel           (was 3.05)
H_TRIPLE = 2.15        # a three-panel row        (was 2.35)
H_DIAGRAM = 3.45       # the taxonomy             (was 3.70)
                       # NOT lower: the cell text is in POINTS and the cells
                       # are in DATA UNITS, so shrinking the figure does not
                       # shrink the text. At 3.10 every title collided with
                       # its own body and the fourth line fell out of the box.
H_TRACE = 3.75         # the 2x3 guard trace      (was an inline 4.75)

# ---------------------------------------------------------------------------
#  Type. DejaVu Sans is not a default here -- it is the document's mainfont
#  (scripts/generate_pdf.sh passes -V mainfont="DejaVu Sans"), so figure text
#  and body text are the same face. Sizes are what prints, per note 1.
# ---------------------------------------------------------------------------
FS_AXIS = 8.5          # axis labels
FS_TICK = 7.5          # tick labels
FS_LEGEND = 7.5
FS_PANEL = 8.5         # panel locators on multi-panel figures
FS_VALUE = 6.8         # value labels on bars
FS_INLINE = 7.0        # the few labels that must sit inside the axes

INK = "#0b0b0b"
INK_2 = "#44433e"          # hatch and bar edges are drawn in this, so it is
                           # darker than the #52514e it replaced
INK_MUTED = "#8a8882"
GRID = "#e2e1da"
AXIS = "#b8b7ad"

# ---------------------------------------------------------------------------
#  THE FIGURES ARE GRAYSCALE LINE ART. There is no colour-dependent encoding
#  anywhere in this file: every identity is carried by a gray step and by a
#  second channel -- a hatch on bars, a dash pattern on lines. A journal page
#  is read in print and photocopy, and the figure a reader with any form of
#  colour-vision deficiency sees is the figure everyone else sees.
#
#  The ramp is placed by CIE L*, not by eye, because L* is perceptually
#  uniform where WCAG relative luminance is not: white 100, SS 85.4, AS 65.9,
#  SPC 32.9, so the smallest adjacent gap is 14.6 L* and the largest 33.0.
#  _print_contrast_check measures this on every run and RAISES below 12.
# ---------------------------------------------------------------------------
COLOR_BINARY = "#ffffff"   # the control: ignores key values, so it is the page
COLOR_SS = "#d5d4cf"       # Santoro & Sidney
COLOR_AS = "#a19f98"       # Adaptive Search
COLOR_SPC = "#4b4a45"      # the subject: darkest and unhatched, so the eye
                           # lands on it once per figure
# Reference roles, outside the identity ramp. A LIMIT IS NOT A SERIES, which is
# what the retired red (#d03b3b) was being asked to say with a hue: it is now a
# dashed rule in text ink, and it always carries its label.
COLOR_BOUND = INK
COLOR_REF = INK_MUTED      # lower-bound / reference rules

# Secondary channel on bars. Hatch density rises with the ramp, so the two
# channels reinforce instead of competing. The two unhatched fills are the two
# furthest apart in L*, which is why they can afford to share "no hatch".
HATCH_SS = "///"
HATCH_AS = "xxx"

# Lines need their own steps and must not borrow the bar ramp. A fill at
# L* 85 is correct inside a bar outline and invisible as a 1.5 pt stroke on
# white paper, so the line figures carry identity as three DARK steps plus a
# dash pattern -- two channels again, and the darkest/solid one is the subject.
LINE_1 = INK               # the subject, or `books`
LINE_2 = "#5f5e58"
LINE_3 = "#9b9992"
DASH_1 = "solid"
DASH_2 = (0, (4.5, 1.6))   # dashed
DASH_3 = (0, (1.2, 1.3))   # dotted
DASH_REF = (0, (3.5, 1.2, 0.8, 1.2))   # dash-dot: a REFERENCE, never a series

ACMART_XETEX_FONTS = r"""
\usepackage{amssymb}
\usepackage{unicode-math}
\setmathfont[Scale=MatchUppercase]{LibertinusMath-Regular.otf}
\setmathfont{latinmodern-math.otf}[range={cal}]
\usepackage[tt=false]{libertine}
\setmonofont[StylisticSet=3]{inconsolata}
"""

plt.rcParams.update({
    "pgf.texsystem":      "xelatex",
    "pgf.rcfonts":        False,     # the preamble owns the fonts, not mpl
    "pgf.preamble":       ACMART_XETEX_FONTS,
    "font.family":        "serif",
    "font.size":          FS_TICK,
    "axes.labelsize":     FS_AXIS,
    "axes.titlesize":     FS_PANEL,
    "axes.titleweight":   "bold",
    "axes.labelcolor":    INK,
    "axes.edgecolor":     AXIS,
    "axes.linewidth":     0.7,
    "axes.spines.top":    False,
    "axes.spines.right":  False,
    "axes.axisbelow":     True,      # gridlines behind bars, not through them
    "xtick.labelsize":    FS_TICK,
    "ytick.labelsize":    FS_TICK,
    "xtick.color":        INK_2,
    "ytick.color":        INK_2,
    "xtick.major.width":  0.7,
    "ytick.major.width":  0.7,
    "text.color":         INK,
    "legend.fontsize":    FS_LEGEND,
    "legend.frameon":     False,
    "legend.handlelength": 1.5,
    "legend.handletextpad": 0.5,
    "legend.borderaxespad": 0.2,
    "grid.color":         GRID,
    "grid.linewidth":     0.6,
    "hatch.linewidth":    0.5,
    "lines.linewidth":    1.5,
    "lines.markersize":   4.5,
    "figure.dpi":         150,
    "savefig.bbox":       "tight",
    "savefig.pad_inches": 0.02,
    # ACM and IEEE both reject Type 3 fonts; matplotlib's default is Type 3.
    "pdf.fonttype":       42,
    "ps.fonttype":        42,
})


_TEX_SPECIALS = {"&": r"\&", "%": r"\%", "#": r"\#", "_": r"\_",
                 "{": r"\{", "}": r"\}", "$": r"\$"}


def _tex(s):
    """Escape LaTeX specials in a plain string. Not for strings that are
    already maths or already markup -- those are written as LaTeX directly."""
    return "".join(_TEX_SPECIALS.get(c, c) for c in s)


def _ds(short):
    """A dataset name, set in the monospace face the prose uses for it."""
    return r"\texttt{" + _tex(short) + "}"


def _ygrid(ax):
    """Recessive horizontal grid only. A vertical grid on a categorical axis
    encodes nothing and competes with the bars."""
    ax.grid(axis="y", color=GRID, linewidth=0.6)
    ax.grid(axis="x", visible=False)
    ax.set_axisbelow(True)


def _rel_luminance(hex_colour):
    """WCAG relative luminance -- the grayscale print check of note 4."""
    r, g, b = (int(hex_colour[i:i + 2], 16) / 255 for i in (1, 3, 5))
    f = lambda c: c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4
    return 0.2126 * f(r) + 0.7152 * f(g) + 0.0722 * f(b)


def _cie_lstar(hex_colour):
    """CIE L* from relative luminance. L* is perceptually uniform; relative
    luminance is not, which is why the ramp is spaced in this and checked in
    this rather than in the Y the WCAG ratio uses."""
    y = _rel_luminance(hex_colour)
    return 116.0 * y ** (1.0 / 3.0) - 16.0 if y > 0.008856 else 903.3 * y


L_GAP_FLOOR = 12.0         # the smallest adjacent gap the ramp may print at


def _print_contrast_check():
    """Measured, not asserted, and a GATE rather than a report.

    The figures carry no colour, so the one thing that can silently break them
    is two ramp steps drifting together. This raises instead of printing a
    warning nobody reads: a `make figures` that completes has a ramp whose
    smallest adjacent step is at least L_GAP_FLOOR."""
    series = [("binary (control)", COLOR_BINARY, "none"),
              ("Santoro & Sidney", COLOR_SS, HATCH_SS),
              ("Adaptive Search", COLOR_AS, HATCH_AS),
              ("SPC (the subject)", COLOR_SPC, "none")]
    steps = sorted((_cie_lstar(c), n, h) for n, c, h in series)
    print("  grayscale ramp (CIE L*, hatch is the second channel):")
    worst = None
    for i, (L, n, h) in enumerate(steps):
        gap = L - steps[i - 1][0] if i else None
        print(f"    L* {L:6.1f}  {n:<18} hatch={h:<4}"
              + (f"  gap {gap:+5.1f}" if gap is not None else ""))
        if gap is not None and (worst is None or gap < worst[0]):
            worst = (gap, steps[i - 1][1], n)
    if worst and worst[0] < L_GAP_FLOOR:
        raise SystemExit(
            f"  grayscale ramp FAILS: {worst[1]} and {worst[2]} are only "
            f"{worst[0]:.1f} L* apart, floor is {L_GAP_FLOOR:.0f}. "
            f"Re-space the ramp in generate_figures.py; do not lower the floor.")
    print(f"    smallest adjacent gap {worst[0]:.1f} L* "
          f"({worst[1]} / {worst[2]}), floor {L_GAP_FLOOR:.0f} -- PASS")


# ===========================================================================
#  Parsing. Every helper raises on failure; nothing defaults.
#  UNCHANGED 2026-11-24 -- this is the layer that keeps the figures honest.
# ===========================================================================

def _read(name):
    path = os.path.join(RESULTS, name)
    if not os.path.exists(path):
        raise FileNotFoundError(
            f"{path} missing. Run the matching make target first "
            f"(see the AUTHORITATIVE table in results/README.md)."
        )
    with open(path) as f:
        return f.read()


def _sections(text, marker):
    """Split a results file into (label, body) blocks on a header marker."""
    out = []
    for p in text.split(marker)[1:]:
        lines = p.strip().splitlines()
        label = lines[0].strip(" -") if lines else "?"
        out.append((label, p))
    return out


# Method name, then N numeric columns. Trailing annotations (BREACH:, VOID)
# are tolerated because they follow the last numeric field.
def _rows(body, ncols):
    pat = re.compile(
        r"^\s{2}(\S.*?)\s{2,}((?:(?:[-\d.]+)\s+){%d}[-\d.]+)" % (ncols - 1),
        re.M,
    )
    found = {}
    for m in pat.finditer(body):
        nums = [float(t) if t != "-" else float("nan") for t in m.group(2).split()]
        if len(nums) == ncols:
            found[m.group(1).strip()] = nums
    return found


def _pick(rows, *needles):
    """First row whose name contains all needles (case-insensitive)."""
    for name, nums in rows.items():
        low = name.lower()
        if all(n.lower() in low for n in needles):
            return name, nums
    raise KeyError(
        f"no row matching {needles} in {list(rows)}. "
        "The results file format changed; fix the parser rather than the figure."
    )


def guard_ablation():
    """{dataset: {method: [bound, probes, cmps, reads, max, guards, wrong]}}"""
    out = {}
    for label, body in _sections(_read("guard-ablation.txt"), "GUARD ABLATION --"):
        out[label] = _rows(body, 7)
    if not out:
        raise ValueError("guard-ablation.txt parsed to nothing")
    return out


def family_comparison():
    """{dataset: {method: {'probes','reads','capped','wrong'}}}.

    SOURCE of Table 4 and Table 4a, and from 2026-11-27 of Figure 3 as well
    (revision item X11).

    This file's row format defeats _rows(). The `worst case` column is prose
    ("3*28 = 84", "none / Theta(n)", "29 (optimal)") and one row carries an
    annotation after the name ("SPC pure (C=2)  <-- headline"), so the number of
    numeric fields ahead of `probes` varies from row to row. The pattern is
    therefore anchored on the RIGHT, on the three fields every row ends with --
    the `vs best` ratio, the capped share and the wrong-answer count -- and
    takes the three numerics in front of them.

    The prefix is GREEDY on purpose. With a non-greedy prefix the engine parses
    `SPC pure (C=2)  <-- headline  57  11.59  16.59  1932  3.03x  -  0` as
    probes = 57, reads = 11.59, and the figure would publish the worst-case
    BOUND as a probe count.

    ns/query is matched and then dropped. It is a best-of-three column and the
    project's sourcing rule forbids quoting it -- wall clock comes from
    family-comparison-dispersion.txt (median of ten, with IQR) or the
    eytzinger-baseline runs. Keeping it out
    of the returned dict means misusing it takes a parser edit, not a typo.
    """
    pat = re.compile(
        r"^\s{2}(.*)\s{2,}([\d.]+)\s+([\d.]+)\s+\d+\s+[\d.]+x\s+(\S+)\s+(\d+)\s*$",
        re.M,
    )
    out = {}
    for label, body in _sections(_read("family-comparison.txt"),
                                 "PREDICTIVE FAMILY --"):
        rows = {}
        for m in pat.finditer(body):
            # The greedy prefix holds name + worst case; the name is the field
            # before the first run of two or more spaces.
            name = re.split(r"\s{2,}", m.group(1).strip())[0]
            rows[name] = {"probes": float(m.group(2)),
                          "reads": float(m.group(3)),
                          "capped": m.group(4),
                          "wrong": int(m.group(5))}
        if rows:
            out[label] = rows
    if not out:
        raise ValueError("family-comparison.txt parsed to nothing")
    return out


def block_accesses():
    """{dataset: {method: [probes, touches, keys, 64B, 512B, 4KiB, 16KiB, wrong]}}"""
    out = {}
    for label, body in _sections(_read("block-accesses.txt"),
                                 "DISTINCT BLOCKS TOUCHED PER QUERY --"):
        out[label] = _rows(body, 8)
    if not out:
        raise ValueError("block-accesses.txt parsed to nothing")
    return out


# ---- REVISION ITEM X12: the ten-run dispersion behind the left panel --------
# name, then min q1 median q3 max IQR (IQR%, range% and /base are ignored here;
# trailing "<-- unstable ..." annotations follow the last field read).
_DISP_ROW = re.compile(
    r"^(\S.*?)\s{2,}([\d.]+)\s+([\d.]+)\s+([\d.]+)\s+([\d.]+)\s+([\d.]+)\s+([\d.]+)",
    re.M)

# The dispersion file names algorithms as the harness prints them; map to this
# module's keys. A row not in this map is ignored, a key missing from a block is
# an error -- silence in either direction is how a figure comes to plot three
# algorithms and claim four.
_DISP_KEY = {
    "SPC": "spc",
    "Santoro-Sidney": "ss",
    "binary (lower_bound)": "binary",
    "binary (branchless)": "binary_bl",
}


def crossover_medians():
    """{label: {'spc','ss','binary','binary_bl', +_q1/_q3/_iqr}} from ten runs.

    SOURCE: keyed-crossover-dispersion.txt (`make keyed-crossover-ten`).

    Revision item X12, resolved as option (c) and measured 2026-11-28. The ten
    pinned runs sweep ONLY the zero-cost row (argv[6] = 2), which is the one row
    this figure's left panel plots; ten passes over the full threshold grid would
    be hours of host time to give dispersion to a single row.

    So this file carries NO crossover bracket at all, by construction. The right
    panel's brackets still come from the single full-grid run in
    keyed-crossover-branchless.txt, and wall_clock() merges the two rather than
    choosing between them. That asymmetry is the caption's to declare.

    Quartiles are Hyndman-Fan type 7 as printed in the file's own header. q1 and
    q3 are both read so the figure can draw the real interquartile range instead
    of a symmetric +/- IQR/2, which the median does not sit in the middle of.
    """
    text = _read("keyed-crossover-dispersion.txt")
    # Blocks are headed "[books FULL 200M C=2]   base = ... at 850 ns"; the
    # branchless file heads the same block "books FULL 200M C=2", so the label
    # matches once the brackets are gone.
    parts = re.split(r"^\[(.+?)\]", text, flags=re.M)
    out = {}
    for i in range(1, len(parts) - 1, 2):
        label, body = parts[i].strip(), parts[i + 1]
        vals = {}
        for m in _DISP_ROW.finditer(body):
            key = _DISP_KEY.get(m.group(1).strip())
            if not key:
                continue
            vals[key] = float(m.group(4))           # median
            vals[key + "_q1"] = float(m.group(3))
            vals[key + "_q3"] = float(m.group(5))
            vals[key + "_iqr"] = float(m.group(7))
        missing = sorted(set(_DISP_KEY.values()) - set(vals))
        if missing:
            raise ValueError(
                f"keyed-crossover-dispersion.txt block [{label}] is missing "
                f"rows for {missing}")
        out[label] = vals
    if not out:
        raise ValueError("keyed-crossover-dispersion.txt parsed to nothing")
    return out


def wall_clock():
    """{dataset: {'spc','ss','binary','binary_bl','crossover_*'}} at zero cost.

    SOURCE: keyed-crossover-branchless.txt, NOT keyed-crossover.txt.

    Revision item X4/W8. The figure must plot what the caption claims, and the
    caption now quotes the crossover against BRANCH-FREE binary search, which
    only the -branchless file measures. keyed-crossover.txt is kept on disk as
    the provenance record for the superseded std::lower_bound threshold and must
    not be read here -- its zero-cost row has three columns where this one has
    four, so pointing this parser back at it would silently mis-assign binary's
    time to Santoro & Sidney.

    Thresholds are BRACKETS, so both ends are returned. Plot crossover_bl_hi if
    one number is needed: it is the first measured cost at which SPC led.
    """
    out = {}
    for label, body in _sections(_read("keyed-crossover-branchless.txt"),
                                 "Minimum-comparison rewrite:"):
        # four algorithm columns: SPC, S&S, binary lower_bound, binary branchless
        m = re.search(r"^\s*0\s+0\.0\s*\|\s*(\d+)\s+(\d+)\s+(\d+)\s+(\d+)",
                      body, re.M)
        if not m:
            raise ValueError(f"no zero-cost wall-clock row for {label}")
        bl = re.search(r"BRANCHLESS BINARY in wall clock\s*\n\s*"
                       r"between (\d+) and (\d+) ns", body)
        lb = re.search(r"BINARY \(lower_bound\) between (\d+) and (\d+) ns", body)
        if not bl:
            raise ValueError(f"no branchless crossover bracket for {label}")
        out[label] = {
            "spc": float(m.group(1)),
            "ss": float(m.group(2)),
            "binary": float(m.group(3)),
            "binary_bl": float(m.group(4)),
            "crossover_bl_lo": float(bl.group(1)),
            "crossover_bl_hi": float(bl.group(2)),
            "crossover_lb_lo": float(lb.group(1)) if lb else float("nan"),
            "crossover_lb_hi": float(lb.group(2)) if lb else float("nan"),
            # back-compatible alias: the figure's single-value crossover bar
            "crossover_ns": float(bl.group(2)),
        }
    if not out:
        raise ValueError("keyed-crossover-branchless.txt parsed to nothing")

    # ---- REVISION ITEM X12: bar heights become medians of TEN pinned runs ----
    # Only the four zero-cost bar heights are re-sourced. The crossover brackets
    # parsed above stay from this single full-grid run, because the ten-run sweep
    # does not measure them. Both panels therefore read the same harness at the
    # same C, from different runs -- which the caption must say.
    med = crossover_medians()
    for label, vals in out.items():
        if label not in med:
            raise ValueError(
                f"block '{label}' is in keyed-crossover-branchless.txt but not "
                f"in keyed-crossover-dispersion.txt -- the full-grid run and the "
                f"ten-run sweep must cover the same blocks, or the panels of "
                f"Figure 6 are describing different data")
        vals.update(med[label])
    return out


def cv_sweep():
    """Rows of (target_cv, realised_cv, kappa, spc_probes, binary_probes)."""
    rows = []
    for m in re.finditer(
            r"^\s+([\d.]+)\s+([\d.]+)\s+([\d.]+)\s+([\d.]+)\s+([\d.]+)\s+([\d.]+)x",
            _read("cv-sweep.txt"), re.M):
        rows.append(tuple(float(m.group(i)) for i in range(1, 6)))
    if len(rows) < 5:
        raise ValueError(f"cv-sweep.txt gave only {len(rows)} rows")
    return rows


def worst_case_verify():
    """
    {dataset: (bound, mean, max)} from worst-case-verify.txt.

    Separate from guard-ablation because it runs a heavier workload -- 50,000
    queries per dataset against the ablation's 20,000 -- and therefore finds
    strictly worse maxima. The paper must quote these, not the ablation's.
    """
    out = {}
    for m in re.finditer(
            r"^\s+(\S.*?)\s+n=(\d+)\s+bound=\s*([\d.]+)\s+mean=\s*([\d.]+)"
            r"\s+MAX=\s*(\d+)",
            _read("worst-case-verify.txt"), re.M):
        out[m.group(1).strip()] = (float(m.group(3)), float(m.group(4)),
                                   int(m.group(5)))
    if not out:
        raise ValueError("worst-case-verify.txt parsed to nothing")
    return out


_TR_HEAD = re.compile(r"^TRACE C=(\d+) steps=(\d+) (\S+)", re.M)
_TR_ROW = re.compile(r"^\s+(\d+)((?:\s+-?[\d.]+){11})\s*$", re.M)


def guard_trace():
    """
    {dataset: {"n", "sample", "subpop", "subpop_of", "median_c1", "query",
               "key", "summary": {C: (probes, fires, bound)},
               "traces": {C: [ {probe, idx, lo, hi, width, cyc, l_before,
                                checkpoint, reduction, fired, hit, next} ]}}}

    Source: results/guard-trace.txt, `make guard-trace`. Every field is read;
    nothing here is synthesised, including the bisection reference curve, which
    is computed from the parsed n.
    """
    text = _read("guard-trace.txt")
    out = {}
    for label, body in _sections(text, "SPC GUARD TRACE --"):
        d = {"summary": {}, "traces": {}}

        m = re.search(r"n = (\d+)\s+log2n = [\d.]+\s+sample = (\d+)", body)
        if not m:
            raise ValueError(f"{label}: no n/sample header in guard-trace.txt")
        d["n"], d["sample"] = int(m.group(1)), int(m.group(2))

        m = re.search(r"subpopulation = (\d+) / (\d+)", body)
        if not m:
            raise ValueError(
                f"{label}: no subpopulation line. Either the guard never fired "
                "at C=1 or the harness VOIDed; read results/guard-trace.txt."
            )
        d["subpop"], d["subpop_of"] = int(m.group(1)), int(m.group(2))

        m = re.search(r"median C=1 probes = (\d+)", body)
        d["median_c1"] = int(m.group(1))
        m = re.search(r"selected query index = (\d+)\s+key = (-?\d+)", body)
        d["query"], d["key"] = int(m.group(1)), int(m.group(2))

        for C, p, f, b in re.findall(
                r"C=(\d+): probes = (\d+)\s+fires = (\d+)\s+bound = (\d+)", body):
            d["summary"][int(C)] = (int(p), int(f), int(b))

        for m in _TR_HEAD.finditer(body):
            C, nsteps = int(m.group(1)), int(m.group(2))
            block = body[m.end():body.index("END TRACE", m.end())]
            steps = []
            for r in _TR_ROW.finditer(block):
                v = [float(t) for t in r.group(2).split()]
                steps.append({
                    "probe": int(r.group(1)), "idx": int(v[0]),
                    "lo": int(v[1]), "hi": int(v[2]), "width": int(v[3]),
                    "cyc": int(v[4]), "l_before": int(v[5]),
                    "checkpoint": int(v[6]), "reduction": v[7],
                    "fired": int(v[8]), "hit": int(v[9]), "next": int(v[10]),
                })
            # The declared step count is the integrity check on the parse: a
            # silently dropped row would flatten part of the trajectory.
            if len(steps) != nsteps:
                raise ValueError(
                    f"{label} C={C}: header declares {nsteps} steps, parsed "
                    f"{len(steps)}. Fix the parser, not the figure."
                )
            d["traces"][C] = steps

        if not d["traces"]:
            raise ValueError(f"{label}: no TRACE block parsed")
        out[label] = d

    if not out:
        raise ValueError("guard-trace.txt parsed to nothing")
    return out


def _c_values(ga, label):
    """The C values actually present in guard-ablation.txt, ascending.

    Read from the file rather than fixed in code, so extending the sweep in
    src/tests/guard-ablation.cpp appears in the figures without a code edit --
    and so a figure can never silently plot fewer configurations than were run.
    """
    cs = sorted(int(re.match(r"spc c=(\d+)", k.lower()).group(1))
                for k in ga[label] if re.match(r"spc c=\d+", k.lower()))
    if not cs:
        raise ValueError(f"no 'SPC C=' rows for {label} in guard-ablation.txt")
    return cs


def real_sets(d, required=True, full_only=True):
    """
    The three real SOSD datasets, in a stable order.

    With required=True a missing dataset is an error, because a figure that
    quietly drops one would misrepresent the evidence. With required=False the
    caller accepts partial coverage -- used only for wall clock, where fb may
    legitimately be absent if the int64-safe prefix was not run -- and the
    omission is printed so it cannot pass unnoticed.

    full_only is what keeps a figure off a small-n block: guard-ablation.txt and
    block-accesses.txt label the full-scale runs `books_FULL_200M` and sit them
    beside analytic blocks at n = 10,000 and synthetic ones at n = 10^7, so a
    bare `startswith` there could plot a 10,000-key array as the real dataset.
    Pass full_only=False ONLY for a file whose every block is a real dataset at
    full scale -- family-comparison.txt, which has exactly three and carries no
    FULL tag to require (its headers print `n = 200000000` instead).
    """
    out, missing = [], []
    for want in ("books", "wiki_ts", "fb"):
        for label in d:
            if label.lower().startswith(want) and ("FULL" in label
                                                   or not full_only):
                out.append((want, label))
                break
        else:
            missing.append(want)
    if missing:
        msg = f"missing dataset(s) {missing}; found {list(d)}"
        if required:
            raise ValueError(msg + ". Run the matching make target.")
        print(f"  WARNING: {msg} -- figure will omit it")
    return out


def _fixed_width_bbox():
    """The tight crop, widened symmetrically to exactly FULL_W inches.

    WHY THIS EXISTS. `bbox_inches="tight"` crops to the ink, so each figure
    used to be saved at whatever width its own labels happened to need --
    4.26, 4.74, 4.73, 4.80, 4.80, 4.86, 4.66 and 4.66 in across the eight.
    build_acmart.py passes no width to \\includegraphics, by design, so those
    eight widths printed as eight different figure widths on the page: the
    narrowest was 88% of the widest and none filled the measure. One width
    across a paper's figure set is the difference between a typeset paper and
    an assembled one.

    Cropping tight and then widening (never narrowing) keeps every bit of the
    tuning that depends on the tight crop -- figure 1's grid is sized to finish
    clear of its xlim because tight CUTS rather than scales -- while making the
    saved page exactly FULL_W wide. The vertical crop stays tight, so a figure
    still costs only the height its content needs.
    """
    fig = plt.gcf()
    fig.canvas.draw()
    tb = fig.get_tightbbox(fig.canvas.get_renderer())
    pad = 0.02
    x0, y0, x1, y1 = tb.x0 - pad, tb.y0 - pad, tb.x1 + pad, tb.y1 + pad
    short = FULL_W - (x1 - x0)
    if short > 0:
        x0 -= short / 2.0
        x1 += short / 2.0
    return Bbox([[x0, y0], [x1, y1]])


def _save(stem):
    """Write a vector PDF and a flattened raster PNG for each figure.

    THE PDF IS THE ONE THAT MATTERS and is what the LaTeX build consumes
    (scripts/build_references.py rewrites .png references to .pdf in the
    generated submission copy). It is vector, so it renders instantly at any
    zoom and costs ~50 KB instead of ~300.

    THE PNG IS FOR MARKDOWN PREVIEW ONLY, and it is deliberately flattened to
    OPAQUE RGB at a modest DPI. Both details were learned the hard way on
    2026-11-11: these were previously written at dpi=300 with matplotlib's
    default RGBA, which embedded in the PDF as seven ~4.5-megapixel images at
    425-525 ppi, each carrying its own alpha soft mask. Compositing those
    masks hung PDF readers outright. An alpha channel becomes a per-image
    /SMask in any PDF that embeds the raster, so the alpha has to be removed
    at source rather than worked around downstream.
    """
    os.makedirs(FIGDIR, exist_ok=True)
    bbox = _fixed_width_bbox()

    plt.savefig(os.path.join(FIGDIR, f"{stem}.pdf"), bbox_inches=bbox,
                facecolor="white", transparent=False)

    plt.close()

    # The PNG is for Markdown preview only and is now RENDERED FROM THE PDF
    # rather than drawn a second time: under the pgf backend a second savefig
    # would be a second xelatex run, and two runs are two chances to differ.
    png = os.path.join(FIGDIR, f"{stem}.png")
    subprocess.run(["pdftoppm", "-r", "200", "-png", "-singlefile",
                    os.path.join(FIGDIR, f"{stem}.pdf"), png[:-4]], check=True)

    print(f"  saved {stem}.pdf (vector) / .png (flattened)")


# ===========================================================================
#  Figure 1 -- guard taxonomy. Hand-drawn: carries no measurements.
# ===========================================================================

def figure1_design_space():
    """
    The axes encode the distinction the paper's contribution turns on: WHEN the
    guard fires, and WHAT the corrective action is.

    Cell text was cut hard in the 2026-11-24 rewrite. At 5.45 in a three-column
    grid gives each cell about 1.6 in, which will not hold a five-line body at a
    legible size. Each cell now carries its attributions and one consequence;
    the reasoning that used to sit under the grid is in the caption.
    """
    fig, ax = plt.subplots(figsize=(FULL_W, H_DIAGRAM))
    # savefig(bbox="tight") crops to the axes, so anything past xlim is CUT --
    # not merely tight. The third column previously ended at 10.03 against an
    # xlim of 10 and lost its right border and the last letter of its title.
    # The grid is now sized to finish clear of the limit.
    ax.set_xlim(0, 10)
    ax.set_ylim(0, 10)
    ax.axis("off")

    # A real 3x3 matrix: laying it out as a grid makes the EMPTY cells visible,
    # which is the point of a taxonomy. SIP/TIP is progress-triggered, so it
    # belongs in the "on measured stall" column, not under two columns.
    col_x = [2.00, 4.65, 7.30]
    row_y = [5.80, 3.35, 0.90]
    CW, RH = 2.45, 2.25
    grid_mid = col_x[1] + CW / 2

    ax.text(grid_mid, 9.55, "When the guarantee is enforced",
            ha="center", va="center", fontsize=FS_AXIS, color=INK)
    for cx, head in zip(col_x, ["never", "every cycle", "on measured stall"]):
        ax.text(cx + CW / 2, 8.75, head, ha="center", va="center",
                fontsize=FS_INLINE, style="italic", color=INK_2)

    ax.text(0.30, (row_y[0] + row_y[2] + RH) / 2, "Corrective action",
            ha="center", va="center", fontsize=FS_AXIS, color=INK, rotation=90)
    for ry, lab in zip(row_y, ["none", "forced\nhalving", "sequential\nscan"]):
        ax.text(col_x[0] - 0.22, ry + RH / 2, lab, ha="right", va="center",
                fontsize=FS_INLINE, style="italic", color=INK_2, linespacing=1.4)

    # (column, row) -> cell. Anything not listed is an empty cell, drawn as a
    # faint dashed outline so the reader can see it is empty on purpose.
    # Grayscale, so the FOCAL cell is the one this paper occupies and it is
    # marked by weight rather than by hue: the darkest fill, black border,
    # heaviest rule. Exactly one cell carries it. The other three sit at one
    # light step so they read as a set the focal cell stands out from.
    FOCAL = "Progress-triggered"
    cells = {
        (0, 0): ("#ffffff", INK_MUTED, "Unguarded",
                 "Interpolation search\n[Peterson 1957]\n"
                 "$\\Theta(\\log\\log n)$ expected\n$\\Theta(n)$ worst case"),
        (1, 1): ("#f0efeb", INK_2, "Unconditional guard",
                 "Santoro \\& Sidney 1985\nWillard 1985\n"
                 "bounded, but halving is\npaid every cycle"),
        (2, 1): ("#d9d8d2", INK, FOCAL,
                 "Adaptive Search 2015\n($C=1$ analogue)\n"
                 "$\\mathbf{SPC}$: a window of $C$\ncycles (this work)"),
        (2, 2): ("#f0efeb", INK_2, "Triggered, unbounded",
                 "SIP / TIP 2019\nprogress-triggered, yet\n"
                 "the correction bounds\nnothing"),
    }

    for c in range(3):
        for r in range(3):
            x, y = col_x[c], row_y[r]
            if (c, r) not in cells:
                ax.add_patch(FancyBboxPatch(
                    (x, y), CW, RH, boxstyle="round,pad=0.08",
                    facecolor="none", edgecolor=AXIS, linewidth=0.7,
                    linestyle=(0, (3, 3))))
                continue
            face, edge, title, body = cells[(c, r)]
            ax.add_patch(FancyBboxPatch(
                (x, y), CW, RH, boxstyle="round,pad=0.08",
                facecolor=face, edgecolor=edge,
                linewidth=1.7 if title == FOCAL else 1.0))
            ax.text(x + CW / 2, y + RH - 0.16, title, ha="center", va="top",
                    fontsize=6.3, fontweight="bold", color=edge)
            # Centre the body in the space left under the title, so a four-line
            # cell does not run out of the bottom while a three-line one gaps.
            ax.text(x + CW / 2, y + (RH - 0.62) / 2, body, ha="center",
                    va="center", fontsize=6.1, color=INK, linespacing=1.32)

    _save("figure1_design_space")


# ===========================================================================
#  Figure 3 -- probes on the real datasets
#  The "(paper Fig 2)" this header used to read was wrong, back when filenames
#  and paper numbers were a permutation. Since B8 (2026-12-02) the stem number
#  is the paper number, and journal.md's third figure is this file.
# ===========================================================================

def figure3_sosd_probes(fc):
    """Figure 3 -- probes per search at the matched bound, as a DOT PLOT.

    SOURCE: family-comparison.txt at C = 2, the same harness, query set and
    configuration as Table 3, so every marker reproduces its table cell.

    FORM, CHANGED 2026-12-11. This was five hatched bars per dataset, fifteen
    in all. Grouped bars spend a lot of ink on a baseline every reader already
    knows is zero, and the hatching needed to separate five series in
    grayscale turned the panel into texture. A dot plot spends ink only on the
    value: the eye compares positions along one axis, which is the comparison
    this figure is for, and the method names can be read horizontally instead
    of rotated under a tick.

    `binary, branchless` is in this file and is deliberately NOT plotted: its
    flat 28.00 is an ASSERTED CONSTANT, not a measurement.
    """
    sets = real_sets(fc, full_only=False)
    # (row label, marker face, marker, needles). The subject is the only
    # FILLED marker; every rival is hollow. That is the whole encoding -- no
    # hatching, no fills, nothing that depends on colour.
    methods = [("Binary search",        "none", "o", ("binary search",)),
               ("Santoro \\& Sidney",   "none", "o", ("santoro",)),
               ("Adaptive Search",      "none", "o", ("adaptive",)),
               ("TIP 2019 \\emph{(no bound)}", "none", "D", ("tip 2019 (guard=4)",)),
               ("\\textbf{SPC} ($C\\!=\\!2$)", INK, "o", ("spc pure (c=2)",))]

    fig, axes = plt.subplots(1, 3, figsize=(FULL_W, H_TRIPLE + 0.1),
                             sharey=True, sharex=True)
    ys = np.arange(len(methods))

    capped_cells = []
    for ax, (short, label) in zip(axes, sets):
        for y, (lbl, face, mark, needles) in zip(ys, methods):
            name, row = _pick(fc[label], *needles)
            if row["wrong"] != 0:
                raise ValueError(
                    f"{name} on {label} reports {row['wrong']} wrong answers; "
                    "Figure 3's caption claims zero at every marker")
            v = row["probes"]
            dag = row["capped"] != "-"
            if dag:
                capped_cells.append(f"{name} on {label} ({row['capped']})")
            subject = face != "none"
            # The rule is the lollipop stem: it carries the eye from the
            # category to the value and nothing else, so it is the lightest
            # thing on the panel.
            ax.plot([0, v], [y, y], lw=0.7, color=AXIS, zorder=1,
                    solid_capstyle="butt")
            ax.plot([v], [y], marker=mark, ms=5.2 if subject else 4.4,
                    markerfacecolor=face if subject else "white",
                    markeredgecolor=INK if subject else INK_2,
                    markeredgewidth=1.0, zorder=3)
            ax.annotate(f"{v:.1f}" + ("$\\,\\dagger$" if dag else ""),
                        (v, y), textcoords="offset points", xytext=(7, 0),
                        va="center", fontsize=FS_VALUE,
                        color=INK if subject else INK_2)

        # lg lg n, for scale only -- an average under a model, not a floor.
        floor = 4.79
        ax.axvline(floor, color=COLOR_REF, ls=DASH_REF, lw=1.0, zorder=0)
        ax.set_title(_ds(short), fontsize=FS_PANEL)
        ax.set_xlim(0, 34)
        ax.set_ylim(-0.7, len(methods) - 0.3)
        ax.invert_yaxis()
        # A dot plot reads along the value axis, so the grid runs that way --
        # the opposite of the bar panels this replaced.
        ax.grid(axis="x", color=GRID, linewidth=0.6)
        ax.grid(axis="y", visible=False)
        ax.set_axisbelow(True)
        ax.spines["left"].set_visible(False)
        ax.tick_params(axis="y", length=0)

    axes[0].set_yticks(ys)
    axes[0].set_yticklabels([m[0] for m in methods], fontsize=FS_TICK)
    axes[1].set_xlabel("Mean probes per search ($n = 2 \\times 10^{8}$)")

    proxy = [plt.Line2D([], [], ls=DASH_REF, lw=1.0, color=COLOR_REF,
                        label="$\\lg\\lg n = 4.79$")]
    fig.legend(handles=proxy, loc="lower center", bbox_to_anchor=(0.5, 0.985),
               ncol=1, frameon=False, fontsize=FS_LEGEND)
    fig.subplots_adjust(wspace=0.08)

    if capped_cells:
        print("    capped (dagger) cells: " + "; ".join(capped_cells))

    _save("figure3_sosd_probes")


# ===========================================================================
#  Figure 4 -- the guard ablation. This is the contribution figure.
#  The stem was figure5_guard_ablation until B8 (2026-12-02); its header had
#  already had to be corrected twice while the numbers disagreed.
# ===========================================================================

def figure4_guard_ablation(ga):
    sets = real_sets(ga)
    Cs = _c_values(ga, sets[0][1])

    fig, (ax1, ax2) = plt.subplots(1, 2, figsize=(FULL_W, H_WIDE))

    colours = {"books": LINE_1, "wiki_ts": LINE_2, "fb": LINE_3}
    dashes = {"books": DASH_1, "wiki_ts": DASH_2, "fb": DASH_3}
    marks = {"books": "o", "wiki_ts": "s", "fb": "^"}
    for short, label in sets:
        rows = ga[label]
        ax1.plot(Cs, [_pick(rows, f"spc c={C}")[1][1] for C in Cs],
                 marker=marks[short], color=colours[short], ls=dashes[short],
                 zorder=3, label=_ds(short))
        ax2.plot(Cs, [_pick(rows, f"spc c={C}")[1][5] for C in Cs],
                 marker=marks[short], color=colours[short], ls=dashes[short],
                 zorder=3, label=_ds(short))

    # Adaptive Search reference lines, matched to the SPC line for the same
    # dataset by gray step. They carry NO inline text: a per-line label
    # collides with the legend at every position tried. Dash-dot is reserved
    # for a reference throughout this file, so the style says "not a series"
    # and the step says which dataset; the SPC lines also carry markers and
    # these do not. One proxy entry explains the style in the legend.
    for short, label in sets:
        v = _pick(ga[label], "adaptive")[1][1]
        ax1.axhline(v, ls=DASH_REF, lw=1.0, color=colours[short], zorder=1)
    ax1.plot([], [], ls=DASH_REF, lw=1.0, color=INK_MUTED, marker="",
             label="Adaptive Search")

    # LOG x, because the sweep now spans C = 1..128. On a linear axis the
    # decision-relevant range [1,12] would occupy under a tenth of the width.
    for ax in (ax1, ax2):
        ax.set_xscale("log", base=2)
        # Label POWERS OF TWO only. Every measured C is still plotted; it is
        # the labels that are thinned. Labelling all thirteen put "12 16" and
        # "24 32" hard against each other on a log2 axis at any readable size.
        ticks = [c for c in Cs if c & (c - 1) == 0]
        ax.set_xticks(ticks)
        ax.set_xticklabels([str(c) for c in ticks], fontsize=FS_TICK)
        ax.set_xticks(Cs, minor=True)
        ax.set_xticklabels([], minor=True)
        ax.set_xlim(Cs[0] * 0.85, Cs[-1] * 1.18)
        ax.set_xlabel("Window length $C$")

    ax1.set_ylabel("Mean probes per search")
    _ygrid(ax1)

    ax2.set_ylabel("Guard firings per search")
    # SYMLOG, NOT LOG. This axis was log until 2026-11-25 on the stated
    # grounds that "all firing rates are strictly positive". Extending the
    # sweep past C = 6 made that false: the guard fires 0.00 times per query
    # on books and wiki_ts from C = 8 and on fb from C = 16. A log axis drops
    # zeros SILENTLY, so the published panel would have shown each line simply
    # stopping, with nothing to say the remaining points existed and were
    # zero -- which is the finding. linthresh sits below the smallest non-zero
    # rate measured (0.01), so every decade above it is still log-spaced.
    ax2.set_yscale("symlog", linthresh=0.01, linscale=0.4)
    ax2.set_ylim(0, 40)
    _ygrid(ax2)

    # ONE legend, above both panels. Per-axes legends were placed upper-right
    # in each, which is exactly where the Adaptive Search reference rules run
    # in the left panel -- the fb rule at 28.1 passed straight through the
    # legend text. Both panels share every series, so one legend also removes
    # a duplicate.
    handles, labels = ax1.get_legend_handles_labels()
    fig.legend(handles, labels, loc="lower center", bbox_to_anchor=(0.5, 0.99),
               ncol=4, columnspacing=1.2, frameon=False)

    fig.subplots_adjust(wspace=0.34)
    _save("figure4_guard_ablation")


# ===========================================================================
#  Figure 2 -- WHAT THE WINDOW DOES. The guard mechanism.
# ===========================================================================

def _collapsed_C(gt, sets):
    """The largest traced C, after VERIFYING that every C >= 4 is identical.

    The figure draws one representative of the collapsed class. If a future
    re-measurement made those traces differ, drawing one of them as "C >= 4"
    would be a lie, so this raises instead of quietly mislabelling.
    """
    rep = max(gt[sets[0][1]]["traces"])
    for short, label in sets:
        tr = gt[label]["traces"]
        big = [C for C in sorted(tr) if C >= 4]
        sig = {tuple(s["width"] for s in tr[C]) for C in big}
        if len(sig) != 1:
            raise ValueError(
                f"{short}: traces for C >= 4 are no longer identical "
                f"({len(sig)} distinct). The 'C >= 4' label in figure 2 is "
                "wrong; re-pick the drawn series rather than keeping it.")
    return rep


def figure2_guard_mechanism(gt):
    """The mechanism figure: WHY the window helps, on one query per dataset.

    FORM, CHANGED 2026-12-11. This was a 2x3 grid whose lower row was a raster
    of thirteen marker rows, one per swept C. That row carried real
    information -- the whole sweep collapsing to a few distinct trajectories --
    but it is a chart type a reader has to be taught before it says anything,
    and it cost half the figure's height to say what one sentence of the
    caption says. It is gone. What remains is an ordinary convergence plot,
    which is the conventional form for this claim: interval width against
    probe number, log scale, one line per C, with the guard's firings marked
    ON the line that produced them rather than in a separate panel underneath.

    Nothing is lost that the figure was relied on for. The degeneracy at C = 1
    now reads as a line sitting on the bisection reference with a firing mark
    at nearly every probe. The window's effect reads as C = 2 leaving that
    reference immediately. The collapse of the sweep is one clause of the
    caption, and Table 4 has the sweep itself.
    """
    sets = real_sets(gt)
    collapsed = _collapsed_C(gt, sets)
    # C = 2 is the evaluated configuration, so it is the solid black one.
    lines = [(1, LINE_2, "o", DASH_3, "$C = 1$"),
             (2, LINE_1, "s", DASH_1, "$C = 2$"),
             (collapsed, LINE_3, "^", DASH_2, r"$C \geq 4$")]

    fig, axes = plt.subplots(1, 3, figsize=(FULL_W, H_TRIPLE + 0.25),
                             sharey=True)

    for col, (short, label) in enumerate(sets):
        d = gt[label]
        tr = d["traces"]
        ax = axes[col]
        xmax = max(max(s["probe"] for s in t) for t in tr.values()) + 1

        # Pure bisection, for scale: the trajectory a method with no predictor
        # at all would follow. C = 1 lies on it, which is the degeneracy.
        ks = np.arange(0, int(xmax) + 1)
        ax.plot(ks + 1, [max(1.0, np.ceil(d["n"] / 2.0 ** k)) for k in ks],
                lw=2.6, color=AXIS, solid_capstyle="round", zorder=0,
                label="bisection" if col == 0 else None)

        for C, colour, mark, dash, lbl in lines:
            steps = tr[C]
            xs = [s["probe"] for s in steps]
            ys = [max(1, s["width"]) for s in steps]
            ax.plot(xs, ys, lw=1.2, color=colour, ls=dash, marker=mark,
                    markersize=2.6, markeredgewidth=0, zorder=3,
                    label=lbl if col == 0 else None)
            # Firings, on the line that produced them. These are the figure's
            # subject: at C = 1 they cover the line, at C = 2 there is one.
            fx = [s["probe"] for s in steps if s["fired"]]
            fy = [max(1, s["width"]) for s in steps if s["fired"]]
            ax.plot(fx, fy, ls="none", marker="s", ms=3.6,
                    markerfacecolor="none", markeredgecolor=INK,
                    markeredgewidth=0.8, zorder=5,
                    label="guard fired" if (col == 0 and C == 1) else None)

        ax.set_yscale("log")
        ax.set_title(_ds(short), fontsize=FS_PANEL)
        ax.set_xlim(0, xmax)
        ax.tick_params(axis="y", which="minor", left=False)
        _ygrid(ax)

    axes[0].set_ylabel("Live interval width (keys)")
    axes[1].set_xlabel("Probe")

    handles, labels = axes[0].get_legend_handles_labels()
    order = [labels.index(l) for l in
             ["$C = 1$", "$C = 2$", r"$C \geq 4$", "guard fired", "bisection"]]
    fig.legend([handles[i] for i in order], [labels[i] for i in order],
               loc="lower center", bbox_to_anchor=(0.5, 0.985), ncol=5,
               columnspacing=1.1, frameon=False, fontsize=FS_LEGEND)
    fig.subplots_adjust(wspace=0.10)

    _save("figure2_guard_mechanism")


# ===========================================================================
#  Figure 5 -- worst case against the CORRECTED bound
# ===========================================================================

def figure5_worst_case(wcv):
    """Figure 5 -- worst observed probes against the proved bound, as a
    DUMBBELL, from worst-case-verify.

    SOURCE, CORRECTED 2026-12-11. This figure used to be passed `ga`, the
    guard-ablation parse, while its caption credited `worst-case-verify` and
    Section 6.3's utilisation percentages were quoted from worst-case-verify
    too. The two harnesses do not agree -- they run 20,000 and 50,000 queries
    over different query sets -- and at C = 4 on wiki_ts they report a worst
    query of 35 probes against 57. So the figure was drawing one harness under
    another's name, which is the defect items C9, X11 and X12 were each opened
    for. It now reads the file its caption names, and the three window lengths
    plotted are the three that file covers. The full C sweep is Figure 4's
    job and Table 4's; this figure's job is the distance to the bound.

    FORM, CHANGED 2026-12-11. Previously hatched bars against a bound curve,
    on a linear axis running to 3,585, where the bars were a flat band a few
    pixels high. A dumbbell draws the quantity the figure exists to report --
    the distance between what was observed and what was guaranteed -- as the
    length of the connector.
    """
    want = [("books", "books"), ("wiki_ts", "wiki\\_ts"), ("fb", "fb")]
    Cs = [2, 3, 4]

    def cell(short, C):
        for nm, (bound, _mean, mx) in wcv.items():
            if nm.startswith(short) and "FULL" in nm and nm.endswith(f"C={C}"):
                return bound, mx
        raise KeyError(f"worst-case-verify.txt has no FULL row for "
                       f"{short} at C={C}")

    fig, axes = plt.subplots(1, 3, figsize=(FULL_W, H_TRIPLE - 0.05),
                             sharex=True, sharey=True)
    ys = np.arange(len(want))

    for ax, C in zip(axes, Cs):
        for y, (short, _) in zip(ys, want):
            bound, mx = cell(short, C)
            # The connector is the finding: guarantee that went unspent.
            ax.plot([mx, bound], [y, y], lw=3.0, color=GRID, zorder=1,
                    solid_capstyle="round")
            ax.plot([mx], [y], marker="o", ms=4.6, markerfacecolor=INK,
                    markeredgecolor=INK, zorder=4)
            ax.plot([bound], [y], marker="o", ms=5.4, markerfacecolor="white",
                    markeredgecolor=INK, markeredgewidth=1.1, zorder=3)
            ax.annotate(f"{mx:.0f}", (mx, y), textcoords="offset points",
                        xytext=(-7, 0), ha="right", va="center",
                        fontsize=FS_VALUE, color=INK)
            ax.annotate(f"{100.0 * mx / bound:.0f}\\%", (bound, y),
                        textcoords="offset points", xytext=(8, 0),
                        va="center", fontsize=FS_VALUE, color=INK_2)
        ax.set_title(f"$C = {C}$,  bound {int(cell('books', C)[0])}",
                     fontsize=FS_PANEL)
        ax.set_ylim(-0.7, len(want) - 0.3)
        ax.invert_yaxis()
        ax.set_xlim(0, 132)
        # Ticks stop at 100: with three shared-x panels, a tick at the right
        # limit printed its label hard against the next panel's zero.
        ax.set_xticks([0, 50, 100])
        ax.grid(axis="x", color=GRID, linewidth=0.6)
        ax.grid(axis="y", visible=False)
        ax.set_axisbelow(True)
        ax.spines["left"].set_visible(False)
        ax.tick_params(axis="y", length=0)
        # Binary search's minimax, as a reference rule and never a series.
        ax.axvline(28, color=COLOR_REF, ls=DASH_REF, lw=1.0, zorder=0)

    axes[0].set_yticks(ys)
    axes[0].set_yticklabels([_ds(s) for s, _ in want], fontsize=FS_TICK)
    axes[1].set_xlabel("Probes per query: worst single query, and the proved bound")

    handles = [
        plt.Line2D([], [], ls="none", marker="o", ms=4.6, color=INK,
                   label="worst single query"),
        plt.Line2D([], [], ls="none", marker="o", ms=5.4,
                   markerfacecolor="white", markeredgecolor=INK,
                   markeredgewidth=1.1, color=INK,
                   label="proved bound $C\\lceil\\log_2 n\\rceil + 1$"),
        plt.Line2D([], [], ls=DASH_REF, lw=1.0, color=COLOR_REF,
                   label="$\\lceil\\log_2 n\\rceil = 28$ (binary)")]
    fig.legend(handles=handles, loc="lower center", bbox_to_anchor=(0.5, 0.985),
               ncol=3, columnspacing=1.1, frameon=False, fontsize=FS_LEGEND)
    fig.subplots_adjust(wspace=0.08)

    _save("figure5_worst_case")


# ===========================================================================
#  Figure 6 -- wall clock, stated honestly
# ===========================================================================

def figure6_wall_clock(wc):
    """Figure 6 -- wall clock and the measured crossover.

    FORM, CHANGED 2026-12-11. Both panels were grouped bars. The left is now a
    dot plot, for the reason Figure 3's is: the comparison is of positions
    along one axis and bars spent their ink on a baseline nobody doubts. The
    right panel is now a DUMBBELL, and that is a correctness fix as much as a
    design one -- a crossover is a BRACKET, the last swept cost at which SPC
    was behind and the first at which it led, and drawing a bracket as a bar
    with an error whisker asserted that the lower end is a measured value and
    the upper end an uncertainty about it. They are the two ends of one
    interval and the dumbbell draws them as such.

    Replaces a version that reported ~121 ns for binary search and ~166 ns for
    SPC -- figures from a 5,000-query working set that fitted in cache -- and
    labelled one bar green with "SPC faster!". Binary search is faster on
    in-DRAM integers and the figure says so.
    """
    sets = real_sets(wc, required=False)

    fig, (ax1, ax2) = plt.subplots(1, 2, figsize=(FULL_W, H_WIDE + 0.15),
                                   gridspec_kw={"width_ratios": [1.3, 1]})

    # ---- left: time per search, one dot per method per dataset ------------
    # real_sets takes the FIRST matching block, which is C = 2.
    rows = [("binary_bl", "Binary, branch-free", "o", False),
            ("binary",    "Binary, \\texttt{lower\\_bound}", "o", False),
            ("ss",        "Santoro \\& Sidney", "D", False),
            ("spc",       "\\textbf{SPC} ($C\\!=\\!2$)", "o", True)]

    nrow = len(rows)
    gap = 1.0
    ylab, ypos = [], []
    for g, (short, label) in enumerate(sets):
        base = g * (nrow + gap)
        for r, (key, lbl, mark, subject) in enumerate(rows):
            y = base + r
            v = wc[label][key]
            ax1.plot([0, v], [y, y], lw=0.7, color=AXIS, zorder=1,
                     solid_capstyle="butt")
            # X12: each point is a median of ten pinned runs, so it carries
            # its real interquartile range. Asymmetric on purpose -- the
            # median does not sit in the middle of q1..q3.
            q1 = wc[label].get(key + "_q1")
            q3 = wc[label].get(key + "_q3")
            if q1 is not None and q3 is not None:
                ax1.plot([q1, q3], [y, y], lw=1.8, color=INK_2, zorder=2,
                         solid_capstyle="butt")
            ax1.plot([v], [y], marker=mark, ms=5.0 if subject else 4.2,
                     markerfacecolor=INK if subject else "white",
                     markeredgecolor=INK if subject else INK_2,
                     markeredgewidth=1.0, zorder=4)
            ax1.annotate(f"{v:.0f}", (v, y), textcoords="offset points",
                         xytext=(7, 0), va="center", fontsize=FS_VALUE,
                         color=INK if subject else INK_2)
            ylab.append(lbl if g == 0 else "")
            ypos.append(y)
        # The dataset name sits in the gap above its block.
        ax1.annotate(_ds(short), (0, base - 0.85), xycoords=("axes fraction",
                     "data"), fontsize=FS_PANEL, fontweight="bold",
                     va="center", ha="left", annotation_clip=False)

    ax1.set_yticks(ypos)
    ax1.set_yticklabels(ylab, fontsize=FS_TICK)
    ax1.set_ylim(-1.6, max(ypos) + 0.7)
    ax1.invert_yaxis()
    ax1.set_xlim(0, 3650)
    ax1.set_xlabel("Time per search (ns)")
    ax1.grid(axis="x", color=GRID, linewidth=0.6)
    ax1.grid(axis="y", visible=False)
    ax1.set_axisbelow(True)
    ax1.spines["left"].set_visible(False)
    ax1.tick_params(axis="y", length=0)

    # ---- right: the crossover bracket, drawn as the interval it is --------
    lo = np.array([wc[l]["crossover_bl_lo"] for _, l in sets], dtype=float)
    hi = np.array([wc[l]["crossover_bl_hi"] for _, l in sets], dtype=float)
    ys = np.arange(len(sets))
    for y, a, z in zip(ys, lo, hi):
        ax2.plot([a, z], [y, y], lw=4.0, color=GRID, zorder=1,
                 solid_capstyle="round")
        ax2.plot([a], [y], marker="|", ms=10, markeredgewidth=1.5,
                 color=INK, zorder=3)
        ax2.plot([z], [y], marker="|", ms=10, markeredgewidth=1.5,
                 color=INK, zorder=3)
        ax2.annotate(f"{a:.0f}--{z:.0f} ns", ((a + z) / 2.0, y),
                     textcoords="offset points", xytext=(0, 7), ha="center",
                     va="bottom", fontsize=FS_VALUE, color=INK)
    ax2.set_yticks(ys)
    ax2.set_yticklabels([_ds(s) for s, _ in sets], fontsize=FS_TICK)
    ax2.set_ylim(-0.75, len(sets) - 0.25)
    ax2.invert_yaxis()
    # Zoomed to the region the brackets occupy. On a 0-150 axis a 6 ns
    # bracket is four pixels wide and reads as a single tick, which hides the
    # one thing the panel is for: that each threshold is an interval between
    # two swept costs and not a point estimate.
    ax2.set_xlim(48, 138)
    ax2.set_xlabel("Comparison cost at crossover (ns)")
    ax2.grid(axis="x", color=GRID, linewidth=0.6)
    ax2.grid(axis="y", visible=False)
    ax2.set_axisbelow(True)
    ax2.spines["left"].set_visible(False)
    ax2.tick_params(axis="y", length=0)

    handles = [
        plt.Line2D([], [], ls="none", marker="o", ms=5.0, color=INK,
                   label="SPC (the subject)"),
        plt.Line2D([], [], ls="none", marker="o", ms=4.2,
                   markerfacecolor="white", markeredgecolor=INK_2,
                   markeredgewidth=1.0, color=INK_2, label="baselines"),
        plt.Line2D([], [], lw=1.8, color=INK_2, label="interquartile range of ten runs"),
    ]
    fig.legend(handles=handles, loc="lower center", bbox_to_anchor=(0.5, 0.985),
               ncol=3, columnspacing=1.1, frameon=False, fontsize=FS_LEGEND)
    fig.subplots_adjust(wspace=0.42)

    _save("figure6_wall_clock")


# ===========================================================================
#  Figure 7 -- applicability
# ===========================================================================

def figure7_cv_sweep(rows):
    cv = [r[1] for r in rows]
    spc = [r[3] for r in rows]
    binary = [r[4] for r in rows]

    fig, ax = plt.subplots(figsize=(FULL_W, H_ONE))
    ax.plot(cv, spc, marker="o", ls=DASH_1, color=LINE_1, zorder=3,
            label="SPC ($C\\!=\\!3$)")
    ax.plot(cv, binary, marker="s", ls=DASH_2, color=LINE_2, zorder=3,
            label="Binary search (control)")
    ax.set_xscale("log")
    ax.set_xlabel("Coefficient of variation of the key gaps, $\\sigma/\\mu$")
    ax.set_ylabel("Mean probes per search")
    _ygrid(ax)

    # books (1.08) and wiki_ts (1.32) are a third of a decade apart on a log
    # axis, so centred labels run into each other -- an earlier revision
    # rendered them as "bookswiki_ts" / "CV=1CV8=1.32". Alternate the vertical
    # position and anchor each label away from its neighbour.
    top = max(binary)
    # Both the labels and the binary control line want the top of the panel.
    # Lifts of 1.02 put two of the three labels ON the flat line at 22.31; they
    # now sit entirely above it, still alternating so neighbours do not touch.
    marks = [("books", 1.08, "right", 1.10),
             ("wiki_ts", 1.32, "left", 1.24),
             ("fb", 3.13, "center", 1.10)]
    for name, c, ha, lift in marks:
        ax.axvline(c, color=INK_MUTED, ls=DASH_REF, lw=1.0, zorder=1)
        pad = {"right": 0.96, "left": 1.04, "center": 1.0}[ha]
        # An opaque mask behind the label: the rule it names runs vertically
        # through this spot, and on `fb` -- the only centred one -- it struck
        # the text out.
        ax.text(c * pad, top * lift, f"{_ds(name)}\nCV = {c}", fontsize=FS_VALUE,
                color=INK_2, ha=ha, va="bottom", linespacing=1.3, zorder=4,
                bbox=dict(facecolor="white", edgecolor="none", pad=1.0))

    ax.legend(loc="upper left", bbox_to_anchor=(0.01, 0.99))
    ax.set_ylim(0, top * 1.42)

    _save("figure7_cv_sweep")


# ===========================================================================
#  Figure 8 -- distinct block accesses
# ===========================================================================

def figure8_block_accesses(ba):
    """
    NOTE, 2026-11-24. This figure used to carry a footnote calling block
    accesses "the cost that dominates whenever the array is not cache-resident".
    That is the off-DRAM claim the out-of-core experiment REFUTED on 2026-11-05;
    Section 7.2 of the manuscript now reports the refutation. The claim was
    scrubbed from the abstract and the tables on 2026-11-10 but survived inside
    this image, where a text search could not find it. The figure now reports
    the block counts and nothing more -- the counts were never wrong, they
    simply do not mean what was claimed of them.
    """
    sets = real_sets(ba)
    gran = ["64 B", "512 B", "4 KiB", "16 KiB"]
    cols = [3, 4, 5, 6]                      # positions in the parsed row

    fig, axes = plt.subplots(1, 3, figsize=(FULL_W, H_TRIPLE), sharey=True)
    series = [("Binary search", COLOR_BINARY, None, ("binary",)),
              ("Santoro \\& Sidney", COLOR_SS, HATCH_SS, ("santoro",)),
              ("Adaptive Search", COLOR_AS, HATCH_AS, ("adaptive",)),
              ("SPC", COLOR_SPC, None, ("spc",))]

    # LINES OVER A LOG AXIS, NOT GROUPED BARS. Block size is a quantity that
    # doubles -- 64 B to 16 KiB is eight doublings -- and drawing it as four
    # categories threw that away, spent 48 bars on 48 numbers, and made the one
    # thing the figure is for (the gap between SPC and the rest, and how it
    # narrows as blocks grow) something the reader had to assemble bar by bar.
    # Bars would also have forced a zero baseline on an axis whose interesting
    # range is 8 to 30. Identity is carried by the dark/light step and by the
    # dash pattern, as everywhere else in this file.
    styles = [DASH_2, DASH_3, (0, (5, 1.4, 1, 1.4)), DASH_1]
    marks = ["s", "^", "D", "o"]
    greys = [LINE_3, LINE_2, LINE_2, LINE_1]
    xs = np.array([64, 512, 4096, 16384], dtype=float)

    for ax, (short, label) in zip(axes, sets):
        rows = ba[label]
        for i, (lbl, colour, hatch, needles) in enumerate(series):
            v = [_pick(rows, *needles)[1][c] for c in cols]
            ax.plot(xs, v, ls=styles[i], color=greys[i], marker=marks[i],
                    ms=3.4, markerfacecolor="white" if i == 2 else greys[i],
                    markeredgewidth=0.9, lw=1.2, label=lbl, zorder=3)
        ax.set_xscale("log", base=2)
        ax.set_xticks(xs)
        ax.set_xlim(xs[0] / 1.7, xs[-1] * 1.7)
        ax.tick_params(axis="x", which="minor", bottom=False)
        # Horizontal: "16 KiB" at 7.5 pt is about 0.30 in against a 0.45 in
        # slot, so the 30-degree rotation bought nothing and cost two lines of
        # height on a figure that is already only 2.35 in tall.
        # 6.5 pt, not the 7.5 pt default: three panels across 5.45 in give each
        # block-size slot about 0.40 in, and "512 B" at 7.5 pt left only a
        # hairline between neighbouring labels.
        ax.set_xticklabels(gran, fontsize=6.5)
        ax.set_title(_ds(short), fontsize=FS_PANEL)
        _ygrid(ax)

    axes[0].set_ylabel("Distinct blocks per search")
    # One x label for the row, under the middle panel: the axis means the same
    # thing in all three, and repeating it three times is noise.
    axes[1].set_xlabel("Block size")
    # A single figure-level legend above all three panels. Inside panel 1 it sat
    # over the 512 B bars, and repeating it per panel wastes the width.
    handles, labels = axes[0].get_legend_handles_labels()
    fig.legend(handles, labels, loc="lower center", bbox_to_anchor=(0.5, 0.99),
               ncol=4, columnspacing=1.2, frameon=False)

    fig.subplots_adjust(wspace=0.10)
    _save("figure8_block_accesses")


# ===========================================================================
#  Caption data. The prose moved to journal.md's captions on 2026-11-24, so
#  every derived number a caption quotes is printed here, from the parsed
#  files, and can be rechecked after a re-measurement.
# ===========================================================================

def caption_data(ga, fc, ba, wc, cv, gt):
    print("\n" + "=" * 70)
    print("CAPTION DATA -- derived from results/, for journal.md's captions")
    print("=" * 70)

    print("\nFig 2 (figure2_guard_mechanism), the traced query per dataset:")
    for short, label in real_sets(gt):
        d = gt[label]
        print(f"  {short:<8} query #{d['query']} of {d['sample']}  key {d['key']}")
        print(f"           subpopulation {d['subpop']}/{d['subpop_of']} fire at "
              f"C=1; its median C=1 probe count {d['median_c1']}")
        p1 = d["summary"][1][0]
        for C in sorted(d["summary"]):
            p, f, b = d["summary"][C]
            gain = f"  ({p1 / p:.2f}x vs C=1)" if C != 1 else ""
            print(f"           C={C}: {p:3d} probes, {f:3d} fires "
                  f"(bound {b}){gain}")

    sets = real_sets(ga)
    print("\nFig 3 (figure3_sosd_probes), probes, C=2:")
    print("  source: family-comparison.txt, the harness of Table 4 (X11).")
    print("  50,000 queries, all present keys. NOT guard-ablation.")
    for short, label in real_sets(fc, full_only=False):
        rows = fc[label]
        spc = _pick(rows, "spc pure (c=2)")[1]["probes"]
        bina = _pick(rows, "binary search")[1]["probes"]
        ad = _pick(rows, "adaptive")[1]["probes"]
        ss = _pick(rows, "santoro")[1]["probes"]
        ibs = _pick(rows, "ibs 2021")[1]["probes"]
        ip = _pick(rows, "interpolation (unguarded)")[1]
        print(f"  {short:<8} SPC {spc:6.2f} | binary {bina:6.2f} "
              f"({bina / spc:.2f}x) | AS {ad:6.2f} ({ad / spc:.2f}x) "
              f"| S&S {ss:6.2f} ({ss / spc:.2f}x) "
              f"| IBS {ibs:6.2f} ({ibs / spc:.2f}x, matched bound 57)")
        print(f"           unguarded interpolation {ip['probes']:7.2f} probes, "
              f"capped on {ip['capped']} of queries "
              f"-- a capped mean is a LOWER bound")
        # X2: the bar that costs us the comparison, reported with what it
        # costs TIP. Reads are the metric the scan shows up in.
        tip = _pick(rows, "tip 2019 (guard=4)")[1]
        print(f"           TIP 2019 g=4 {tip['probes']:7.2f} probes "
              f"({tip['probes'] / spc:.2f}x SPC), {tip['reads']:7.2f} reads "
              f"({tip['reads'] / _pick(rows, 'spc pure (c=2)')[1]['reads']:.2f}x), "
              f"no bound, capped on {tip['capped']}")

    print("\nFig 4 (figure4_guard_ablation), probes and guard firings vs C:")
    for short, label in sets:
        f1 = _pick(ga[label], "spc c=1")[1][5]
        f3 = _pick(ga[label], "spc c=3")[1][5]
        print(f"  {short:<8} C=1 {f1:6.2f} -> C=3 {f3:5.2f}")

    k = int(np.ceil(np.log2(2e8)))
    print(f"\nFig 5 (figure5_worst_case), ceil(log2 n) = {k}:")
    for C in (1, 2, 3, 4, 6):
        b = C * k + 1
        obs = max(_pick(ga[l], f"spc c={C}")[1][4] for _, l in sets)
        print(f"  C={C}  bound {b:3d}  worst observed (20k queries) {obs:3.0f} "
              f"({100.0 * obs / b:.0f}%)")
    wcv = worst_case_verify()
    hard = max((v[2], nm) for nm, v in wcv.items() if "FULL" in nm)
    print(f"  heavier 50k-query run: {hard[0]} probes on "
          f"{hard[1].split()[0]} = {100.0 * hard[0] / (3 * k + 1):.0f}% "
          f"of the C=3 bound")

    print("\nFig 6 (figure6_wall_clock), ns per search and crossover:")
    print("  source: BAR HEIGHTS + IQR from keyed-crossover-dispersion.txt "
          "(median of ten pinned runs, X12);")
    print("          CROSSOVER BRACKETS from keyed-crossover-branchless.txt "
          "(the single full-grid run).")
    print("          Same harness and same C = 2, DIFFERENT runs -- the caption "
          "must say so.")
    for short, label in real_sets(wc, required=False):
        d = wc[label]
        print(f"  {short:<8} bin_bl {d['binary_bl']:6.0f} "
              f"bin_lb {d['binary']:6.0f} | SPC {d['spc']:6.0f} "
              f"({d['spc'] / d['binary_bl']:.2f}x slower than branch-free, "
              f"{d['spc'] / d['binary']:.2f}x than lower_bound) | crossover "
              f"{d['crossover_bl_lo']:.0f}-{d['crossover_bl_hi']:.0f} ns "
              f"(lower_bound {d['crossover_lb_lo']:.0f}-"
              f"{d['crossover_lb_hi']:.0f})")
        print(f"           block label: {label}")

    print("\nFig 7 (figure7_cv_sweep), controlled dispersion:")
    print(f"  CV {cv[0][1]:.2f} -> {cv[-1][1]:.2f}: SPC {cv[0][3]:.2f} -> "
          f"{cv[-1][3]:.2f} probes; binary flat at {cv[0][4]:.2f}")

    print("\nFig 8 (figure8_block_accesses), distinct blocks per search:")
    for short, label in real_sets(ba):
        rows = ba[label]
        s4 = _pick(rows, "spc")[1][5]
        b4 = _pick(rows, "binary")[1][5]
        s64 = _pick(rows, "spc")[1][3]
        b64 = _pick(rows, "binary")[1][3]
        s16 = _pick(rows, "spc")[1][6]
        b16 = _pick(rows, "binary")[1][6]
        print(f"  {short:<8} 4 KiB: SPC {s4:5.2f} vs binary {b4:5.2f} "
              f"({b4 / s4:.2f}x) | 64 B {b64 / s64:.2f}x | "
              f"16 KiB {b16 / s16:.2f}x")
    print("  REMINDER: these are block COUNTS. The off-DRAM latency claim was")
    print("  refuted (out-of-core-querysweep.txt); no caption may restore it.")
    print("=" * 70 + "\n")


# ===========================================================================

def main():
    if not os.path.isdir(RESULTS):
        sys.exit(f"no {RESULTS}/ directory; run from the project root")

    print("Generating figures from results/ (nothing hardcoded)\n")
    print(f"  target width {FULL_W} in "
          f"(acmsmall textwidth = 395.82 pt = 5.477 in; no LaTeX scaling)")
    _print_contrast_check()
    print()

    ga = guard_ablation()
    fc = family_comparison()
    ba = block_accesses()
    wc = wall_clock()
    cv = cv_sweep()
    gt = guard_trace()
    print(f"  parsed guard-ablation:  {len(ga)} datasets")
    print(f"  parsed family-compar.:  {len(fc)} datasets, "
          f"{sum(len(r) for r in fc.values())} rows")
    print(f"  parsed block-accesses:  {len(ba)} datasets")
    print(f"  parsed keyed-crossover: {len(wc)} datasets")
    print(f"  parsed cv-sweep:        {len(cv)} rows")
    wcv = worst_case_verify()
    print(f"  parsed worst-case-ver.: {len(wcv)} rows")
    print(f"  parsed guard-trace:     {len(gt)} datasets\n")

    figure1_design_space()
    figure2_guard_mechanism(gt)
    figure3_sosd_probes(fc)
    figure4_guard_ablation(ga)
    figure5_worst_case(wcv)
    figure6_wall_clock(wc)
    figure7_cv_sweep(cv)
    figure8_block_accesses(ba)

    caption_data(ga, fc, ba, wc, cv, gt)
    print("All figures regenerated. Captions live in journal.md and must be "
          "written from the CAPTION DATA block above.")


if __name__ == "__main__":
    #  WRITES TO figures/v1-scratch/ BY DEFAULT, NOT figures/.
    #
    #  This set's stems are the pre-2026-12-12 numbering, one below the live
    #  set's from figure4_sosd_probes on, so writing into figures/ leaves both
    #  numberings side by side: check-figure-edges.py then counts more than
    #  nine and fails, and the stale pair is what a reader picks up by name.
    #  Until now the only thing stopping that was a line of prose telling you
    #  to use a scratch directory. Pass `--into figures` if reverting to the
    #  v1 design is what you actually mean.
    if "--into" in sys.argv:
        FIGDIR = sys.argv[sys.argv.index("--into") + 1]
    else:
        FIGDIR = os.path.join("figures", "v1-scratch")
    print(f"v1 figure set, writing to {FIGDIR}/\n")
    main()
