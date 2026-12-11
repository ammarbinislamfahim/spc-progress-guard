"""SPC paper figures, design v2 (journal style). Writes spc_fig1.pdf .. spc_fig8.pdf."""
import sys
from pathlib import Path
import matplotlib

# ---------------------------------------------------------------------------
#  THE FIGURES ARE TYPESET BY LaTeX, NOT DRAWN WITH A FONT.
#
#  This preamble is a verbatim copy of acmart.cls's \ifxetex branch
#  (acmart.cls:793-799), the same one generate_figures.py uses, so every label,
#  tick and legend is set in the font stack the paper is set in. The check is
#  `pdffonts journal-acmart.pdf`: the figure fonts must be a SUBSET of the
#  document's, adding no DejaVu, no Computer Modern and no STIX.
#
#  The v2 design arrived rendering through matplotlib's own font machinery,
#  which got this wrong twice over: on the machine that produced it the serif
#  fell back to Crimson Text, and even once pointed at Linux Libertine O the
#  mathtext layer could not set `std::lower_bound` without inserting relation
#  spacing around each colon ("std : : lower_bound"), because `:` is a relation
#  in mathtext. Under LaTeX it is \texttt{} and the problem does not arise.
#
#  The cost is that all text passes through xelatex, so `&` must be escaped and
#  identifiers are written \texttt{} -- which AUTHORING.md asks for anyway.
# ---------------------------------------------------------------------------
ACMART_XETEX_FONTS = r"""
\usepackage{amssymb}
\usepackage{unicode-math}
\setmathfont[Scale=MatchUppercase]{LibertinusMath-Regular.otf}
\setmathfont{latinmodern-math.otf}[range={cal}]
\usepackage[tt=false]{libertine}
\setmonofont[StylisticSet=3]{inconsolata}
"""
matplotlib.use("pgf")
import matplotlib.pyplot as plt
from matplotlib.lines import Line2D
from matplotlib.patches import Rectangle, Patch
from matplotlib.transforms import blended_transform_factory
from matplotlib.ticker import FixedLocator, NullLocator, FixedFormatter

W = 5.45
AXIS, TICK, VAL = 8.5, 7.5, 6.8
INK = "#1a1a1a"

plt.rcParams.update({
    "font.family": "serif",
    "pgf.texsystem": "xelatex",
    "pgf.rcfonts": False,          # the preamble owns the fonts, not matplotlib
    "pgf.preamble": ACMART_XETEX_FONTS,
    "font.size": TICK, "axes.labelsize": AXIS, "axes.titlesize": AXIS,
    "axes.titlelocation": "left", "axes.titlepad": 4,
    "xtick.labelsize": TICK, "ytick.labelsize": TICK, "legend.fontsize": TICK,
    "legend.frameon": False, "legend.handlelength": 2.2,
    "legend.columnspacing": 1.3, "legend.handletextpad": 0.45,
    "legend.borderaxespad": 0.1, "legend.borderpad": 0.1,
    "axes.linewidth": 0.6, "axes.edgecolor": INK, "axes.labelcolor": "black",
    "axes.spines.top": False, "axes.spines.right": False,
    "axes.labelpad": 3,
    "xtick.direction": "out", "ytick.direction": "out",
    "xtick.major.width": 0.6, "ytick.major.width": 0.6,
    "xtick.major.size": 2.8, "ytick.major.size": 2.8,
    "xtick.major.pad": 2.5, "ytick.major.pad": 2.5,
    "xtick.color": INK, "ytick.color": INK,
    "lines.solid_capstyle": "butt", "lines.dash_capstyle": "butt",
    "hatch.linewidth": 0.45,
    "savefig.bbox": "standard", "pdf.fonttype": 42, "ps.fonttype": 42,
})

GUIDE = "#e6e6e6"
REF = "#7f7f7f"
STY = {
    "SPC":        dict(color="#000000", marker="o", mfc="#000000", ms=3.8, ls="-",                   lw=1.25),
    "Binary":     dict(color="#6b6b6b", marker="s", mfc="white",   ms=3.3, ls=(0, (1, 1.2)),         lw=0.9),
    "SS":         dict(color="#383838", marker="^", mfc="#383838", ms=3.8, ls=(0, (3.5, 1.5)),       lw=0.9),
    "Adaptive":   dict(color="#9a9a9a", marker="D", mfc="#9a9a9a", ms=3.0, ls=(0, (5, 1.4, 1, 1.4)), lw=0.9),
    "TIP":        dict(color="#555555", marker="P", mfc="#555555", ms=4.4, ls="none",                lw=0.9),
    "LowerBound": dict(color="#a6a6a6", marker="p", mfc="#a6a6a6", ms=4.2, ls="none",                lw=0.9),
}
DS = ["books", "wiki_ts", "fb"]
LET = "abcdef"


def tt(s):
    """An identifier, set monospace. Text mode, so `::` keeps its own spacing."""
    return r"\texttt{" + s.replace("_", r"\_") + "}"


def ptitle(ax, i, ds=None, text=None):
    ax.set_title(f"({LET[i]}) " + (tt(ds) if ds else text), fontsize=AXIS)


def handle(key, label, line=True, **o):
    s = dict(STY[key]); s.update(o)
    return Line2D([], [], color=s["color"], marker=s["marker"], mfc=s["mfc"], mec=s["color"],
                  ms=s["ms"], mew=0.7, ls=s["ls"] if line else "none", lw=s["lw"], label=label)


def series(ax, key, x, y, **o):
    s = dict(STY[key]); s.update(o)
    ax.plot(x, y, color=s["color"], marker=s["marker"], mfc=s["mfc"], mec=s["color"],
            ms=s["ms"], mew=0.7, ls=s["ls"], lw=s["lw"],
            zorder=o.get("zorder", 5 if key == "SPC" else 3), clip_on=False)


# The manuscript references figures by these stems, and scripts/build_acmart.py
# keys its ACM \Description text off them, so the drawing name is not free.
# The spc_figN keys are this script's own draw order and the names it writes
# outside figures/; they are deliberately NOT the paper numbers and this dict
# is a permutation on purpose. It stopped being the identity on 2026-12-12,
# when the flowchart moved into Section 3.8 as Figure 3 and these six shifted
# up one. The rule AUTHORING.md states is that the stem number on the right
# equals the printed figure number, which still holds; renumbering the keys on
# the left would only move the permutation, not remove it.
STEM = {
    "spc_fig1": "figure1_design_space",
    "spc_fig2": "figure2_guard_mechanism",
    "spc_fig3": "figure4_sosd_probes",
    "spc_fig4": "figure5_guard_ablation",
    "spc_fig5": "figure6_worst_case",
    "spc_fig6": "figure7_wall_clock",
    "spc_fig7": "figure8_cv_sweep",
    "spc_fig8": "figure9_block_accesses",
}


def save(fig, out, name):
    assert abs(fig.get_size_inches()[0] - W) < 1e-9
    stem = STEM.get(name, name) if out.name == "figures" else name
    fig.savefig(out / f"{stem}.pdf", facecolor="white", transparent=False)

    # The PNG is for Markdown preview only, and is rendered from the PDF rather
    # than drawn again: a second savefig is a second chance to differ. It is
    # flattened to opaque RGB at a modest DPI on purpose -- written at dpi=300
    # with matplotlib's default RGBA these embed as multi-megapixel images each
    # carrying its own /SMask, and compositing those hung PDF readers outright
    # (learned 2026-11-11, see generate_figures.py:_save).
    import subprocess
    subprocess.run(["pdftoppm", "-r", "200", "-png", "-singlefile",
                    str(out / f"{stem}.pdf"), str(out / stem)], check=True)
    return fig


# ---------------------------------------------------------------- data (unchanged from brief)
F3_BOUND = {"Binary": 28, "SS": 84, "Adaptive": 56, "TIP": None, "SPC": 57}
F3_PROBES = {
    "Binary":   {"books": 26.65, "wiki_ts": 25.23, "fb": 26.65},
    "SS":       {"books": 21.05, "wiki_ts": 18.59, "fb": 29.28},
    "Adaptive": {"books": 23.38, "wiki_ts": 16.68, "fb": 27.68},
    "TIP":      {"books": 9.68,  "wiki_ts": 8.65,  "fb": 23.46},
    "SPC":      {"books": 11.59, "wiki_ts": 12.66, "fb": 20.86},
}
F3_CAPPED = {("TIP", "wiki_ts")}
F3_LGLGN = 4.79
F4_C = [1, 2, 3, 4, 5, 6, 8, 12, 16, 24, 32, 64, 128]
F4_PROBES = {
    "books":   [24.58, 11.68, 9.26, 8.76, 8.74, 8.79, 8.78, 8.78, 8.78, 8.78, 8.78, 8.78, 8.78],
    "wiki_ts": [25.29, 12.82, 10.99, 9.71, 9.47, 9.43, 9.39, 9.39, 9.39, 9.39, 9.39, 9.39, 9.39],
    "fb":      [25.90, 21.03, 20.52, 15.66, 15.31, 15.20, 15.22, 15.25, 15.26, 15.27, 15.27, 15.27, 15.27],
}
F4_FIRINGS = {
    "books":   [22.60, 1.82, 0.52, 0.19, 0.09, 0.01, 0.00, 0.00, 0.00, 0.00, 0.00, 0.00, 0.00],
    "wiki_ts": [23.81, 2.20, 1.03, 0.22, 0.07, 0.03, 0.00, 0.00, 0.00, 0.00, 0.00, 0.00, 0.00],
    "fb":      [24.10, 5.84, 3.30, 0.62, 0.28, 0.15, 0.05, 0.01, 0.00, 0.00, 0.00, 0.00, 0.00],
}
F4_ADAPTIVE = {"books": 24.28, "wiki_ts": 16.99, "fb": 28.06}
F5_BOUND = {2: 57, 3: 85, 4: 113}
F5_WORST = {2: {"books": 44, "wiki_ts": 41, "fb": 50},
            3: {"books": 66, "wiki_ts": 70, "fb": 76},
            4: {"books": 39, "wiki_ts": 57, "fb": 42}}
F5_BINARY = 28
F6_NS = {"Binary": {"books": 836, "wiki_ts": 834, "fb": 837},
         "LowerBound": {"books": 1282, "wiki_ts": 1280, "fb": 1282},
         "SS": {"books": 1650, "wiki_ts": 1930, "fb": 2466},
         "SPC": {"books": 1861, "wiki_ts": 2168, "fb": 2869}}
F6_IQR = {"Binary": {"books": (834, 841), "wiki_ts": (832, 842), "fb": (835, 842)},
          "SPC": {"books": (1861, 1862), "wiki_ts": (2166, 2170), "fb": (2867, 2870)}}
F6_CROSS = {"books": (62, 68), "wiki_ts": (80, 86), "fb": (111, 124)}
F7_CV = [0.10, 0.20, 0.30, 0.40, 0.50, 1.00, 2.00, 2.99, 3.98, 9.90]
F7_SPC = [2.44, 2.86, 3.25, 3.56, 3.79, 4.93, 6.81, 8.42, 9.74, 14.79]
F7_BIN = [22.31] * 10
F7_REAL = {"books": 1.08, "wiki_ts": 1.32, "fb": 3.13}
F8_BLOCK = [64, 512, 4096, 16384]
F8 = {"books": {"Binary": [24.38, 21.48, 18.49, 16.48], "SS": [20.63, 18.39, 16.66, 15.59],
                "Adaptive": [19.74, 17.49, 15.65, 14.67], "SPC": [11.27, 9.88, 9.01, 8.59]},
      "wiki_ts": {"Binary": [24.22, 21.44, 18.49, 16.48], "SS": [19.33, 17.28, 15.59, 14.43],
                  "Adaptive": [17.81, 16.43, 15.19, 14.27], "SPC": [13.56, 12.26, 11.39, 10.82]},
      "fb": {"Binary": [24.37, 21.47, 18.49, 16.48], "SS": [27.22, 22.49, 17.17, 14.01],
             "Adaptive": [25.42, 20.85, 16.51, 13.94], "SPC": [18.83, 14.55, 11.35, 9.76]}}
F2_N = {"books": 200000000, "wiki_ts": 200000000, "fb": 199999991}
F2 = {
    "books": {
        1: ("151768900 75884450 37942225 18971112 9485556 4742778 2371388 1185694 592847 296423 148211 74105 37052 18526 9263 4631 2315 1157 578 288 143 71 35 17 8 3 1",
            "F F F F F F F F F F F F F F F F F F F F F F F F F F ."),
        2: ("151768900 4930165 2773826 28750 28535 26 22 21 10 1", ". . . . . . . F . ."),
        4: ("151768900 4930165 2773826 28750 28535 26 22 21 20 1", ". . . . . . . . . ."),
    },
    "wiki_ts": {
        1: ("160298922 80149461 40074730 20037365 10018682 5009341 2504670 1252335 626167 313083 156541 78270 39134 19567 9783 4891 2445 1222 610 304 151 75 37 18 8 1",
            "F F F F F F F F F F F F F F F F F F F F F F F F F ."),
        2: ("160298922 159901905 79950952 862835 49436 7439 6526 1", ". F . . . . . ."),
        4: ("160298922 159901905 850581 33897 3498 3192 31 1", ". . . . . . . ."),
    },
    "fb": {
        1: ("87594216 87556232 43778116 21889058 10944529 5472264 2736132 1368066 684033 342016 171008 85504 42752 21376 10688 5344 2672 1335 667 333 166 83 41 20 10 4 1",
            ". F F F F F F F F F F F F F F F F F F F F F F F F F ."),
        2: ("87594216 87556232 3949 1457 51 48 1", ". . . . . . ."),
        4: ("87594216 87556232 3949 1457 51 48 1", ". . . . . . ."),
    },
}
F2_PROBES = {"books": {1: 27, 2: 10, 4: 10}, "wiki_ts": {1: 26, 2: 8, 4: 8}, "fb": {1: 27, 2: 7, 4: 7}}


# ---------------------------------------------------------------- Figure 1
def fig1(out):
    H = 3.1
    fig = plt.figure(figsize=(W, H))
    ax = fig.add_axes([0, 0, 1, 1]); ax.set_xlim(0, W); ax.set_ylim(0, H); ax.axis("off")
    x0, x1 = 1.02, W - 0.02           # grid left/right
    cw = (x1 - x0) / 3
    ytop = H - 0.32                    # top of header row
    hh = 0.22                          # header row height
    ch = (ytop - hh - 0.03) / 3
    gy0 = ytop - hh - 3 * ch           # grid bottom
    cols = ["never", "every cycle", "on measured stall"]
    rows = ["none", "forced halving", "sequential scan"]
    ax.text((x0 + x1) / 2, H - 0.04, "When progress is tested", ha="center", va="top",
            fontsize=AXIS, style="italic")
    ax.plot([x0 + 0.05, x1 - 0.05], [H - 0.24, H - 0.24], color=INK, lw=0.5)
    for i, c in enumerate(cols):
        ax.text(x0 + (i + 0.5) * cw, ytop - hh / 2, c, ha="center", va="center", fontsize=AXIS)
    ax.text(0.02, ytop - hh / 2, "Corrective action", ha="left", va="center",
            fontsize=AXIS, style="italic")
    for r, lab in enumerate(rows):
        yc = ytop - hh - (r + 0.5) * ch
        ax.text(0.02, yc, lab, ha="left", va="center", fontsize=AXIS)
    cells = {
        # Set through mathtext, not as literal Θ / 𝑛: as literals matplotlib looks
        # them up in the text font, Linux Libertine O has no MATHEMATICAL ITALIC
        # SMALL N (U+1D45B), and the whole run falls back to STIXGeneral -- which
        # shows up in `pdffonts journal-acmart.pdf` as a font the document does
        # not otherwise use.
        (0, 0): ("Unguarded", "Interpolation search [Peterson 1957]\n"
                 r"$\Theta$(log log $n$) expected, $\Theta$($n$) worst"),
        # Wrapped at the semicolon: on one line this overruns the cell rule in
        # Linux Libertine, which is wider at 6.8 pt than the face the design was
        # first rendered in.
        (1, 1): ("Unconditional guard", "Santoro \\& Sidney 1985;\nWillard 1985\n"
                 "Bounded; halving paid every cycle"),
        (1, 2): ("Progress-triggered", "Adaptive Search 2015\n($C$ = 1 analogue)"),
        (2, 2): ("Triggered, unbounded", "SIP / TIP 2019\nTriggered, but bounds nothing"),
    }
    for r in range(3):
        for c in range(3):
            x = x0 + c * cw; y = ytop - hh - (r + 1) * ch
            if (r, c) not in cells:
                ax.add_patch(Rectangle((x, y), cw, ch, fc="white", ec="#c4c4c4", lw=0,
                                       hatch="//////", zorder=1))
                continue
            t, b = cells[(r, c)]
            focal = (r, c) == (1, 2)
            if focal:
                ax.add_patch(Rectangle((x, y), cw, ch, fc="#e9e9e9", lw=0, zorder=1))
            ax.text(x + 0.07, y + ch - 0.07, t, ha="left", va="top", fontsize=TICK,
                    weight="bold", zorder=4)
            ax.text(x + 0.07, y + ch - 0.24, b, ha="left", va="top", fontsize=VAL,
                    linespacing=1.12, zorder=4)
            if focal:
                ax.text(x + 0.07, y + ch - 0.53, "SPC: a window of $C$ cycles\n(this work)",
                        ha="left", va="top", fontsize=VAL, weight="bold", zorder=4,
                        linespacing=1.12)
    # grid rules
    for i in range(4):
        xx = x0 + i * cw
        ax.plot([xx, xx], [gy0, ytop - hh], color="#8a8a8a", lw=0.5, zorder=2)
    for r in range(4):
        yy = ytop - hh - r * ch
        ax.plot([x0, x1], [yy, yy], color="#8a8a8a", lw=0.5, zorder=2)
    ax.plot([0.02, x1], [ytop - hh, ytop - hh], color=INK, lw=0.8, zorder=3)
    # focal border
    fx, fy = x0 + 2 * cw, ytop - hh - 2 * ch
    ax.add_patch(Rectangle((fx, fy), cw, ch, fill=False, ec="black", lw=1.6,
                           joinstyle="miter", zorder=5))
    return save(fig, out, "spc_fig1")


# ---------------------------------------------------------------- Figure 2
F2_STY = {1: dict(color="#8c8c8c", mfc="#8c8c8c", ms=2.2, ls="-", lw=0.75),
          2: dict(color="#000000", mfc="#000000", ms=2.9, ls="-", lw=1.2),
          4: dict(color="#4a4a4a", mfc="white", ms=4.3, ls=(0, (3, 1.4)), lw=0.9)}


def fig2(out):
    fig = plt.figure(figsize=(W, 3.5))
    gs = fig.add_gridspec(2, 3, height_ratios=[3.3, 1.0], left=0.14, right=0.99,
                          top=0.875, bottom=0.125, wspace=0.12, hspace=0.14)
    top = [fig.add_subplot(gs[0, i]) for i in range(3)]
    bot = [fig.add_subplot(gs[1, i], sharex=top[i]) for i in range(3)]
    for a in top[1:]: a.sharey(top[0])
    for a in bot[1:]: a.sharey(bot[0])
    for j, ds in enumerate(DS):
        ax, rb = top[j], bot[j]
        n = F2_N[ds]; ks, ws, k = [], [], 0
        while True:
            w = -(-n // (2 ** k)); ks.append(k); ws.append(w)
            if w == 1: break
            k += 1
        ax.plot(ks, ws, color="#b5b5b5", lw=0.8, ls=(0, (1, 1.1)), zorder=1)
        for C in (1, 2, 4):
            wv = [int(v) for v in F2[ds][C][0].split()]
            fired = [v == "F" for v in F2[ds][C][1].split()]
            assert len(wv) == len(fired) == F2_PROBES[ds][C]
            s = F2_STY[C]; x = list(range(1, len(wv) + 1))
            ax.plot(x, wv, color=s["color"], marker="o", mfc=s["mfc"], mec=s["color"],
                    ms=s["ms"], mew=0.65, ls=s["ls"], lw=s["lw"],
                    zorder={1: 2, 2: 4, 4: 3}[C], clip_on=False)
            yr = {1: 0, 2: 1, 4: 2}[C]
            rb.plot([i for i, f in zip(x, fired) if not f], [yr] * fired.count(False),
                    ls="none", marker="o", ms=1.5, mfc="#a0a0a0", mec="none", clip_on=False)
            rb.plot([i for i, f in zip(x, fired) if f], [yr] * fired.count(True),
                    ls="none", marker="s", ms=3.0, mfc="black", mec="none", clip_on=False)
        ax.set_yscale("log"); ax.set_ylim(0.6, 4e8)
        ax.yaxis.set_major_locator(FixedLocator([1, 1e2, 1e4, 1e6, 1e8]))
        ax.yaxis.set_major_formatter(FixedFormatter(["1", "100", "10k", "1M", "100M"]))
        ax.yaxis.set_minor_locator(NullLocator())
        ax.set_xlim(0, 28); ax.xaxis.set_major_locator(FixedLocator([0, 5, 10, 15, 20, 25]))
        ax.tick_params(labelbottom=False)
        ptitle(ax, j, ds)
        rb.set_ylim(2.6, -0.6)
        rb.yaxis.set_major_locator(FixedLocator([0, 1, 2]))
        rb.yaxis.set_major_formatter(FixedFormatter(["$C$ = 1", "$C$ = 2", "$C$ = 4"]))
        rb.tick_params(axis="y", length=0); rb.spines["left"].set_visible(False)
        if j:
            ax.tick_params(labelleft=False); rb.tick_params(labelleft=False)
    top[0].set_ylabel("live interval width")
    bot[0].text(-0.33, 0.5, "guard\nfired", transform=bot[0].transAxes, ha="center",
                va="center", fontsize=AXIS, rotation=90, linespacing=1.0)
    bot[1].set_xlabel("probe number")
    h = [Line2D([], [], color=F2_STY[C]["color"], marker="o", mfc=F2_STY[C]["mfc"],
                mec=F2_STY[C]["color"], ms=F2_STY[C]["ms"], mew=0.65, ls=F2_STY[C]["ls"],
                lw=F2_STY[C]["lw"], label=f"$C$ = {C}") for C in (1, 2, 4)]
    h += [Line2D([], [], color="#b5b5b5", lw=0.8, ls=(0, (1, 1.1)), label="pure bisection"),
          Line2D([], [], ls="none", marker="s", ms=3.0, mfc="black", mec="none", label="guard fired"),
          Line2D([], [], ls="none", marker="o", ms=1.5, mfc="#a0a0a0", mec="none", label="no firing")]
    fig.legend(handles=h, loc="upper center", bbox_to_anchor=(0.55, 1.0), ncol=6,
               handlelength=1.9, columnspacing=1.0)
    return save(fig, out, "spc_fig2")


# ---------------------------------------------------------------- Figure 4
def fig3(out):
    NX = 104
    fig, axs = plt.subplots(1, 3, figsize=(W, 2.45), sharey=True)
    fig.subplots_adjust(left=0.085, right=0.99, top=0.76, bottom=0.17, wspace=0.12)
    for j, (ax, ds) in enumerate(zip(axs, DS)):
        ax.axhline(F3_LGLGN, color=REF, lw=0.6, ls=(0, (1, 1.4)), zorder=1)
        for m in ["Binary", "SS", "Adaptive", "TIP", "SPC"]:
            x = NX if F3_BOUND[m] is None else F3_BOUND[m]
            y = F3_PROBES[m][ds]
            if (m, ds) in F3_CAPPED:
                series(ax, m, [x], [y], mfc="white", ls="none")
                ax.annotate("", xy=(x, y + 4.4), xytext=(x, y + 0.9),
                            arrowprops=dict(arrowstyle="-|>", lw=0.7, color=STY[m]["color"],
                                            mutation_scale=5.5, shrinkA=0, shrinkB=0))
            else:
                series(ax, m, [x], [y], ls="none")
        ax.set_xlim(18, 111); ax.set_ylim(0, 31)
        ax.xaxis.set_major_locator(FixedLocator([28, 56, 84, NX]))
        ax.xaxis.set_major_formatter(FixedFormatter(["28", "56", "84", "none"]))
        ax.yaxis.set_major_locator(FixedLocator([0, 10, 20, 30]))
        ax.spines["bottom"].set_bounds(18, 93)
        tr = blended_transform_factory(ax.transData, ax.transAxes)
        ax.add_line(Line2D([97, 111], [0, 0], transform=tr, color=INK, lw=0.6, clip_on=False))
        for xb in (93, 97):
            ax.add_line(Line2D([xb - 1.1, xb + 1.1], [-0.022, 0.022], transform=tr, color=INK,
                               lw=0.6, clip_on=False))
        ptitle(ax, j, ds)
    axs[-1].text(111, F3_LGLGN + 0.6, "lg lg $n$", ha="right", va="bottom", fontsize=VAL, color="#555555")
    axs[0].set_ylabel("mean probes per search")
    axs[1].set_xlabel("proved worst-case bound (probes)")
    h = [handle("Binary", "binary search", False), handle("SS", "Santoro \\& Sidney 1985", False),
         handle("Adaptive", "Adaptive Search 2015", False), handle("TIP", "TIP 2019 (guard = 4)", False),
         handle("SPC", "SPC ($C$ = 2)", False),
         Line2D([], [], color=STY["TIP"]["color"], marker="P", mfc="white", mec=STY["TIP"]["color"],
                ms=4.4, mew=0.7, ls="none", label=r"capped mean (lower bound, $\uparrow$)")]
    fig.legend(handles=h, loc="upper center", bbox_to_anchor=(0.53, 1.0), ncol=3,
               handletextpad=0.3)
    return save(fig, out, "spc_fig3")


# ---------------------------------------------------------------- Figure 5
def fig4(out):
    fig, axs = plt.subplots(2, 3, figsize=(W, 2.95), sharex=True, sharey="row")
    fig.subplots_adjust(left=0.1, right=0.99, top=0.9, bottom=0.155, wspace=0.12, hspace=0.2)
    for j, ds in enumerate(DS):
        a, b = axs[0, j], axs[1, j]
        s = STY["Adaptive"]
        a.axhline(F4_ADAPTIVE[ds], color=s["color"], ls=s["ls"], lw=s["lw"], zorder=2)
        series(a, "SPC", F4_C, F4_PROBES[ds], ms=3.0)
        series(b, "SPC", F4_C, F4_FIRINGS[ds], ms=3.0)
        for ax in (a, b):
            ax.set_xscale("log", base=2); ax.set_xlim(0.85, 150)
            ax.xaxis.set_major_locator(FixedLocator([1, 2, 4, 8, 16, 32, 64, 128]))
            ax.xaxis.set_major_formatter(FixedFormatter(["1", "2", "4", "8", "16", "32", "64", "128"]))
            ax.xaxis.set_minor_locator(NullLocator())
        a.set_ylim(0, 30); a.yaxis.set_major_locator(FixedLocator([0, 10, 20, 30]))
        b.set_ylim(0, 25); b.yaxis.set_major_locator(FixedLocator([0, 10, 20]))
        ptitle(a, j, ds)
    axs[0, 0].text(150, F4_ADAPTIVE["books"] + 0.8, "Adaptive Search 2015", ha="right",
                   va="bottom", fontsize=VAL, color="#555555")
    axs[0, 0].text(20, 8.78 + 1.8, "SPC", ha="center", va="bottom", fontsize=VAL)
    axs[0, 0].set_ylabel("mean probes")
    axs[1, 0].set_ylabel("guard firings")
    axs[1, 1].set_xlabel("window length $C$ (cycles)")
    return save(fig, out, "spc_fig4")


# ---------------------------------------------------------------- Figure 6
def fig5(out):
    fig, ax = plt.subplots(figsize=(W, 2.45))
    fig.subplots_adjust(left=0.19, right=0.975, top=0.87, bottom=0.17)
    ticks, labs = [], []
    for g, C in enumerate((2, 3, 4)):
        base = g * 3.7
        bnd = F5_BOUND[C]
        for i, ds in enumerate(DS):
            y = base + i
            ax.barh(y, bnd, height=0.72, color="#dcdcdc", lw=0, zorder=1)
            ax.barh(y, F5_WORST[C][ds], height=0.30, color="#262626", lw=0, zorder=2)
            ticks.append(y); labs.append(tt(ds))
        ax.plot([bnd, bnd], [base - 0.36, base + 2.36], color="black", lw=1.1, zorder=3)
        ax.text(bnd + 1.3, base + 1, f"{bnd}", ha="left", va="center", fontsize=VAL)
        ax.text(-0.17, base + 1, f"$C$ = {C}", transform=blended_transform_factory(ax.transAxes, ax.transData),
                ha="left", va="center", fontsize=AXIS)
    ax.axvline(F5_BINARY, color=REF, lw=0.7, ls=(0, (1, 1.4)), zorder=4)
    ax.set_ylim(9.9, -0.7); ax.set_xlim(0, 122)
    ax.yaxis.set_major_locator(FixedLocator(ticks)); ax.yaxis.set_major_formatter(FixedFormatter(labs))
    ax.tick_params(axis="y", length=0); ax.spines["left"].set_visible(False)
    ax.xaxis.set_major_locator(FixedLocator([0, 20, 40, 60, 80, 100, 120]))
    ax.set_xlabel("probes in one search")
    h = [Patch(fc="#dcdcdc", lw=0, label="proved bound"),
         Patch(fc="#262626", lw=0, label="worst observed query"),
         Line2D([], [], color=REF, lw=0.7, ls=(0, (1, 1.4)), label="binary search worst case (28)")]
    fig.legend(handles=h, loc="upper center", bbox_to_anchor=(0.58, 1.0), ncol=3, handlelength=1.6)
    return save(fig, out, "spc_fig5")


# ---------------------------------------------------------------- Figure 7
def fig6(out):
    fig, (a, b) = plt.subplots(1, 2, figsize=(W, 2.0), sharey=True, width_ratios=[1.45, 1])
    fig.subplots_adjust(left=0.115, right=0.985, top=0.72, bottom=0.23, wspace=0.08)
    ypos = {ds: i for i, ds in enumerate(DS)}
    for ax, lo, hi in ((a, 0, 3100), (b, 30, 135)):
        for y in range(3):
            ax.plot([lo, hi], [y, y], color=GUIDE, lw=0.6, zorder=0)
    for m in ["Binary", "LowerBound", "SS", "SPC"]:
        for ds in DS:
            y = ypos[ds]
            series(a, m, [F6_NS[m][ds]], [y], ls="none")
    a.set_xlim(0, 3100)
    a.xaxis.set_major_locator(FixedLocator([0, 1000, 2000, 3000]))
    a.set_xlabel("time per search (ns)")
    ptitle(a, 0, text="wall-clock time, median of 10 runs")
    hb = 0.16; d = 1.3
    for ds in DS:
        y = ypos[ds]; lo, hi = F6_CROSS[ds]
        b.plot([lo, hi], [y, y], color="black", lw=0.6, zorder=3)
        b.plot([lo + d, lo, lo, lo + d], [y - hb, y - hb, y + hb, y + hb], color="black", lw=1.2,
               solid_joinstyle="miter", zorder=4)
        b.plot([hi - d, hi, hi, hi - d], [y - hb, y - hb, y + hb, y + hb], color="black", lw=1.2,
               solid_joinstyle="miter", zorder=4)
    lo, hi = F6_CROSS["books"]
    b.text(lo - 2.2, 0, "SPC behind", ha="right", va="center", fontsize=VAL, color="#444444")
    b.text(hi + 2.2, 0, "SPC leads", ha="left", va="center", fontsize=VAL, color="#444444")
    b.set_xlim(30, 135)
    b.xaxis.set_major_locator(FixedLocator([40, 60, 80, 100, 120]))
    b.set_xlabel("comparison cost (ns per comparison)")
    ptitle(b, 1, text="crossover vs. branch-free binary")
    a.set_ylim(2.5, -0.5)
    a.yaxis.set_major_locator(FixedLocator([0, 1, 2])); a.yaxis.set_major_formatter(FixedFormatter([tt(d_) for d_ in DS]))
    for ax in (a, b):
        ax.tick_params(axis="y", length=0); ax.spines["left"].set_visible(False)
    h = [handle("Binary", "binary search, branch-free", False),
         # An identifier, so monospace -- the prose sets it that way too.
         handle("LowerBound", "binary search, " + tt("std::lower_bound"), False),
         handle("SS", "Santoro \\& Sidney", False), handle("SPC", "SPC ($C$ = 2)", False)]
    fig.legend(handles=h, loc="upper center", bbox_to_anchor=(0.53, 1.0), ncol=2,
               handletextpad=0.3, columnspacing=1.6)
    return save(fig, out, "spc_fig6")


# ---------------------------------------------------------------- Figure 8
def fig7(out):
    fig, ax = plt.subplots(figsize=(W, 2.3))
    fig.subplots_adjust(left=0.085, right=0.985, top=0.97, bottom=0.19)
    for cv in F7_REAL.values():
        ax.axvline(cv, color="#c2c2c2", lw=0.6, zorder=1)
    ax.text(F7_REAL["books"] / 1.035, 25.8, tt("books"), ha="right", va="top", fontsize=VAL)
    ax.text(F7_REAL["wiki_ts"] * 1.035, 25.8, tt("wiki_ts"), ha="left", va="top", fontsize=VAL)
    ax.text(F7_REAL["fb"] * 1.035, 25.8, tt("fb"), ha="left", va="top", fontsize=VAL)
    series(ax, "Binary", F7_CV, F7_BIN)
    series(ax, "SPC", F7_CV, F7_SPC)
    ax.text(0.10, 22.31 - 1.2, "binary search (control)", ha="left", va="top", fontsize=VAL)
    ax.text(0.10, 2.44 + 1.3, "SPC ($C$ = 3)", ha="left", va="bottom", fontsize=VAL)
    ax.set_xscale("log"); ax.set_xlim(0.085, 11.5)
    ax.xaxis.set_major_locator(FixedLocator([0.1, 0.2, 0.5, 1, 2, 5, 10]))
    ax.xaxis.set_major_formatter(FixedFormatter(["0.1", "0.2", "0.5", "1", "2", "5", "10"]))
    ax.xaxis.set_minor_locator(NullLocator())
    ax.set_ylim(0, 26); ax.yaxis.set_major_locator(FixedLocator([0, 5, 10, 15, 20, 25]))
    ax.set_xlabel("coefficient of variation of key gaps")
    ax.set_ylabel("mean probes per search")
    return save(fig, out, "spc_fig7")


# ---------------------------------------------------------------- Figure 9
def fig8(out):
    fig, axs = plt.subplots(1, 3, figsize=(W, 2.35), sharey=True)
    fig.subplots_adjust(left=0.085, right=0.985, top=0.8, bottom=0.19, wspace=0.12)
    for j, (ax, ds) in enumerate(zip(axs, DS)):
        for m in ["Binary", "SS", "Adaptive", "SPC"]:
            series(ax, m, F8_BLOCK, F8[ds][m])
        ax.set_xscale("log", base=2); ax.set_xlim(48, 21500)
        ax.xaxis.set_major_locator(FixedLocator(F8_BLOCK))
        ax.xaxis.set_major_formatter(FixedFormatter(["64 B", "512 B", "4 KiB", "16 KiB"]))
        ax.xaxis.set_minor_locator(NullLocator())
        ax.set_ylim(0, 28); ax.yaxis.set_major_locator(FixedLocator([0, 5, 10, 15, 20, 25]))
        ptitle(ax, j, ds)
    axs[0].set_ylabel("distinct blocks per search")
    axs[1].set_xlabel("block size")
    h = [handle("Binary", "binary search"), handle("SS", "Santoro \\& Sidney"),
         handle("Adaptive", "Adaptive Search"), handle("SPC", "SPC ($C$ = 3)")]
    fig.legend(handles=h, loc="upper center", bbox_to_anchor=(0.53, 1.0), ncol=4)
    return save(fig, out, "spc_fig8")


FIGS = [fig1, fig2, fig3, fig4, fig5, fig6, fig7, fig8]


# ================================================================ v3 redesigns
import math as _math


def fig2(out):
    """3 x 3 small multiples: rows C, columns datasets; bars = log2(live width)."""
    fig, axs = plt.subplots(3, 3, figsize=(W, 3.85), sharex=True, sharey=True)
    fig.subplots_adjust(left=0.15, right=0.99, top=0.865, bottom=0.115, wspace=0.07, hspace=0.16)
    for r, C in enumerate((1, 2, 4)):
        for j, ds in enumerate(DS):
            ax = axs[r, j]
            n = F2_N[ds]
            ks, bs, k = [], [], 0
            while True:
                w = -(-n // (2 ** k)); ks.append(k); bs.append(_math.log2(w))
                if w == 1: break
                k += 1
            ax.plot(ks, bs, color="#8a8a8a", lw=0.7, ls=(0, (1, 1.1)), zorder=1)
            wv = [int(v) for v in F2[ds][C][0].split()]
            fired = [v == "F" for v in F2[ds][C][1].split()]
            assert len(wv) == len(fired) == F2_PROBES[ds][C]
            for i, (w, f) in enumerate(zip(wv, fired), start=1):
                b = _math.log2(w)
                if b > 0:
                    ax.bar(i, b, width=0.72, color="black" if f else "white",
                           ec="black" if f else "#6e6e6e", lw=0.5, zorder=2)
                else:
                    ax.plot([i - 0.36, i + 0.36], [0, 0], color="black" if f else "#6e6e6e",
                            lw=1.2, zorder=3, solid_capstyle="butt", clip_on=False)
            ax.text(0.98, 0.95, f"{len(wv)} probes", transform=ax.transAxes, ha="right",
                    va="top", fontsize=VAL)
            ax.set_xlim(0, 28); ax.set_ylim(0, 29)
            ax.xaxis.set_major_locator(FixedLocator([1, 5, 10, 15, 20, 25]))
            ax.yaxis.set_major_locator(FixedLocator([0, 10, 20]))
            if r == 0:
                ptitle(ax, j, ds)
        axs[r, 0].set_ylabel(f"$C$ = {C}", rotation=0, ha="right", va="center", labelpad=5)
    fig.text(0.004, 0.49, "log$_2$ of live interval width (bits)", rotation=90,
             ha="left", va="center", fontsize=AXIS)
    axs[2, 1].set_xlabel("probe number")
    h = [Patch(fc="black", ec="black", lw=0.5, label="guard fired"),
         Patch(fc="white", ec="#6e6e6e", lw=0.5, label="prediction trusted"),
         Line2D([], [], color="#8a8a8a", lw=0.7, ls=(0, (1, 1.1)), label="pure bisection")]
    fig.legend(handles=h, loc="upper center", bbox_to_anchor=(0.55, 1.0), ncol=3,
               handlelength=1.6, columnspacing=2.0)
    return save(fig, out, "spc_fig2")


BS_LABEL = ["64 B", "512 B", "4 KiB", "16 KiB"]
BS_FILL = ["white", "#c4c4c4", "#6e6e6e", "black"]
BS_OFF = [-0.27, -0.09, 0.09, 0.27]


def fig8(out):
    """Per dataset: one row per method; four block sizes as a staircase of graded dots."""
    meths = [("Binary", "binary search"), ("SS", "Santoro \\& Sidney"),
             ("Adaptive", "Adaptive Search"), ("SPC", "SPC ($C$ = 3)")]
    fig, axs = plt.subplots(1, 3, figsize=(W, 2.3), sharey=True)
    fig.subplots_adjust(left=0.17, right=0.99, top=0.79, bottom=0.18, wspace=0.08)
    for j, (ax, ds) in enumerate(zip(axs, DS)):
        for r, (m, _) in enumerate(meths):
            v = F8[ds][m]
            spc = m == "SPC"
            if spc:
                ax.axhspan(r - 0.45, r + 0.45, color="#efefef", lw=0, zorder=0)
            ys = [r + o for o in BS_OFF]
            ax.plot(v, ys, color="black" if spc else "#8a8a8a", lw=1.0 if spc else 0.7, zorder=2)
            for x, y, fc in zip(v, ys, BS_FILL):
                ax.plot(x, y, ls="none", marker="o", ms=3.9, mfc=fc, mec="black", mew=0.6,
                        zorder=3, clip_on=False)
        ax.set_xlim(0, 28.5); ax.set_ylim(3.6, -0.6)
        ax.xaxis.set_major_locator(FixedLocator([0, 5, 10, 15, 20, 25]))
        ax.yaxis.set_major_locator(FixedLocator(range(4)))
        ax.yaxis.set_major_formatter(FixedFormatter([lab for _, lab in meths]))
        ax.tick_params(axis="y", length=0)
        ax.spines["left"].set_visible(False)
        ptitle(ax, j, ds)
    axs[1].set_xlabel("distinct blocks accessed per search")
    h = [Line2D([], [], ls="none", label="block size:")]
    h += [Line2D([], [], ls="none", marker="o", ms=3.9, mfc=fc, mec="black", mew=0.6, label=l)
          for fc, l in zip(BS_FILL, BS_LABEL)]
    fig.legend(handles=h, loc="upper center", bbox_to_anchor=(0.58, 1.0), ncol=5,
               handlelength=0.8, handletextpad=0.35, columnspacing=1.4)
    return save(fig, out, "spc_fig8")


FIGS = [fig1, fig2, fig3, fig4, fig5, fig6, fig7, fig8]


if __name__ == "__main__":
    out = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(__file__).parent
    out.mkdir(parents=True, exist_ok=True)
    print("typeset by xelatex in the paper's own font stack "
          "(libertine + inconsolata); see ACMART_XETEX_FONTS")
    for f in FIGS:
        plt.close(f(out))
