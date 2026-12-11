#!/usr/bin/env python3
"""Check the SPC flowchart against src/core/keyed-search.h, then render it.

SUPPLEMENTARY, NOT A PAPER FIGURE. The manuscript carries this content as
Algorithm 1; `figures/` holds exactly the eight published figures and a ninth
would renumber the set and Appendix A for no gain. Output therefore goes to
`figures/supplement/`, which `scripts/check-figure-edges.py` does not glob.

THE DRAWING IS `figures/supplement/spc-flowchart.tex`, a TikZ source, and it is
drawn by hand rather than generated: the generated Graphviz version it replaces
was laid out by the tool and read badly. What a hand drawing brings back is the
failure the drawio file it replaces actually suffered, a constants box that
drifts away from the code (that one ended up reading C = 3, rho = 0.20,
alpha = 0.7, m_min = 0.01, m_max = 100.0, and drawing a global/local slope
blend, none of which the evaluated algorithm does). So the drawing declares its
constants twice: once in a plain-text block at the top of the .tex, and once in
the typeset box the reader sees. This script reads the same constants out of
the header and fails the build if any of the three disagree.

The shape assertions are kept from the generator that preceded this script,
because the shape is the other thing the old XML got wrong: a blend that is not
drawn, and a guard that bisects rather than probing inside a band.

The configuration drawn is the published one: binary_prefix = 0, no pre-fitted
first-probe model, PF = kPfNone, AB = kAbNone. The optional paths are listed in
the notes box instead of drawn, because drawing them would depict four
algorithms at once.

    python3 scripts/make-flowchart.py            # check, then render pdf/svg/png
    python3 scripts/make-flowchart.py --check    # assertions only, no render
"""

import math
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
HEADER = ROOT / "src" / "core" / "keyed-search.h"
HARNESS = ROOT / "src" / "tests" / "family-comparison.cpp"
OUTDIR = ROOT / "figures" / "supplement"
FIGDIR = ROOT / "figures"
STEM = "spc-flowchart"
PAPER_STEM = "figure3_flowchart"
TEX = OUTDIR / f"{STEM}.tex"
FIGURE_WIDTH_PT = 392.4   # 5.45 in, the width check-figure-edges.py enforces


def fail(msg):
    sys.exit(f"make-flowchart: {msg}")


def spc_params(text):
    """Default field values of struct SpcParams, as written."""
    body = re.search(r"struct SpcParams \{(.*?)\n\};", text, re.S)
    if not body:
        fail(f"struct SpcParams not found in {HEADER.name}")
    fields = {}
    for name, value in re.findall(
        r"^\s*(?:double|int|void\*|double \(\*)\s*(\w+)[^=\n]*=\s*([^;]+);",
        body.group(1),
        re.M,
    ):
        fields[name] = value.strip()
    return fields


def check_numbers(f):
    """The constants the diagram prints. Each one the old XML had wrong."""
    expected = {
        "alpha": "0.0",          # pure secant: there is no blend to draw
        "m_min": "0.0",          # clamp off
        "m_max": "1e18",         # clamp off
        "rho": "0.5",            # the evaluated progress requirement
        "guard_slack": "0.5",    # with rho, gives a shrink factor s of 1/2
        "anchors": "4",          # anchor-sweep.cpp is the sweep behind it
        "binary_prefix": "0",    # the hardware inversion is off by default
        "first_probe_model": "nullptr",
        "cycle_length": "3",     # struct default; harnesses set 2 and 3
    }
    for name, want in expected.items():
        got = f.get(name)
        if got is None:
            fail(f"SpcParams::{name} is gone; the diagram's constants box is stale")
        if got != want:
            fail(
                f"SpcParams::{name} is now {got}, diagram says {want}. "
                "Fix the diagram, do not loosen this check."
            )
    return expected


def check_shape(text):
    """The two things the old diagram got structurally wrong, plus eq. (7)."""
    shape = [
        (
            r"if \(P\.guard_slack >= 0\.5\) \{\s*\n\s*p = lo \+ \(hi - lo\) / 2;",
            "the guard no longer bisects at guard_slack >= 0.5; the diagram's "
            "corrective probe is drawn as a bisection",
        ),
        (
            r"double m = P\.alpha \* m_global \+ \(1\.0 - P\.alpha\) \* m_local;",
            "the slope blend has changed form; at alpha = 0 the diagram draws "
            "the local secant alone",
        ),
        (
            r"const double shrink = 1\.0 - std::min\(P\.guard_slack, 0\.5\);\s*\n"
            r"\s*L_before = std::max\(1, static_cast<int>\(\s*\n?"
            r"\s*shrink \* static_cast<double>\(L\)\)\);",
            "eq. (7) no longer advances the checkpoint to the GUARANTEED width; "
            "that update is the box the diagram exists to make visible",
        ),
        (
            r"m_local = static_cast<double>\(std::abs\(cur - prev_i\)\) /\s*\n"
            r"\s*static_cast<double>\(std::llabs\(cv - prev_v\)\);",
            "the secant is no longer taken between the last two probes",
        ),
    ]
    for pattern, why in shape:
        if not re.search(pattern, text):
            fail(why)


def published_cycle_lengths(text):
    """C as the published harness sets it, so the diagram does not hardcode one."""
    if "C = 2 is the HEADLINE configuration" not in text:
        fail(f"{HARNESS.name} no longer names C = 2 as the headline configuration")
    found = sorted({int(c) for c in re.findall(r"\.cycle_length = (\d+);", text)})
    if found != [2, 3]:
        fail(f"{HARNESS.name} publishes C = {found}, diagram says C in 2, 3")
    return found


def declared(tex):
    """The .tex's own plain-text declaration of what it draws.

    A comment block, so it costs the drawing nothing and can be read without a
    LaTeX parser. It is the hand-drawn file's half of the contract.
    """
    block = re.search(r"CONSTANTS AS DRAWN.*?\n(%.*?)\n% =====", tex, re.S)
    if not block:
        fail(f"{TEX.name} has no 'CONSTANTS AS DRAWN' block to check against")
    body = block.group(1)

    def one(name, pattern):
        m = re.search(pattern, body, re.M)
        if not m:
            fail(f"{TEX.name}: the constants block no longer declares {name}")
        return m

    cs = one("C", r"^%\s*C\s*=\s*(\d+)\s*\(headline\),\s*(\d+)")
    clamp = one("[m_min, m_max]",
                r"^%\s*\[m_min,\s*m_max\]\s*=\s*\[\s*([^,\]]+),\s*([^\]]+)\]")
    return {
        "cycle_lengths": [int(cs.group(1)), int(cs.group(2))],
        "rho": float(one("rho", r"^%\s*rho\s*=\s*([-\d.eE+]+)").group(1)),
        "guard_slack": float(one("beta", r"^%\s*beta\s*=\s*([-\d.eE+]+)").group(1)),
        "alpha": float(one("alpha", r"^%\s*alpha\s*=\s*([-\d.eE+]+)").group(1)),
        "anchors": int(one("A", r"^%\s*A\s*=\s*(\d+)").group(1)),
        "m_min": float(clamp.group(1)),
        "m_max": float(clamp.group(2)),
    }


def typeset(tex):
    """The constants the reader actually sees, out of the figure's own box.

    Whitespace is stripped first: the box is laid out for the page, and a line
    break inside it is not a change to the diagram.
    """
    box = re.search(r"Evaluated configuration\.(.*?)\\textbf\{Space", tex, re.S)
    if not box:
        fail(f"{TEX.name}: the 'Evaluated configuration' box is gone")
    flat = re.sub(r"\s+", "", box.group(1))

    def one(name, pattern):
        m = re.search(pattern, flat)
        if not m:
            fail(f"{TEX.name}: the printed box no longer states {name} in the "
                 "form this check reads; update the drawing or this regex")
        return m

    cs = one("C", r"C=(\d+)\$\(headline\),\$(\d+)\$")
    bound = one("the worst case",
                r"\((\d+)at\$C=(\d+)\$,\$n=2\\times10\^\{?8\}?\$\)")
    if not re.search(r"\[m_\{\\min\},m_\{\\max\}\]=\[0,\\,1\\mathrm\{e\}18\]", flat):
        fail(f"{TEX.name}: the printed slope clamp is no longer [0, 1e18]")
    return {
        "cycle_lengths": [int(cs.group(1)), int(cs.group(2))],
        "rho": float(one("rho", r"\\rho=([\d.]+)").group(1)),
        "guard_slack": float(one("beta", r"\\beta=([\d.]+)").group(1)),
        "alpha": float(one("alpha", r"\\alpha=([\d.]+)").group(1)),
        "anchors": int(one("A", r"\$A=(\d+)\$").group(1)),
        "bound_probes": int(bound.group(1)),
        "bound_C": int(bound.group(2)),
    }


def check_drawing(tex, fields, cs):
    """Header, the .tex's declaration, and its printed box, all three agree."""
    dec, box = declared(tex), typeset(tex)

    for name in ("alpha", "m_min", "m_max", "rho", "guard_slack"):
        want = float(fields[name])
        if dec[name] != want:
            fail(f"{TEX.name} draws {name} = {dec[name]}, "
                 f"SpcParams has {want}. Fix the drawing.")
    if dec["anchors"] != int(fields["anchors"]):
        fail(f"{TEX.name} draws A = {dec['anchors']}, "
             f"SpcParams has {fields['anchors']}. Fix the drawing.")
    if dec["cycle_lengths"] != cs:
        fail(f"{TEX.name} draws C in {dec['cycle_lengths']}, "
             f"{HARNESS.name} publishes {cs}. Fix the drawing.")

    for name in ("alpha", "rho", "guard_slack", "anchors", "cycle_lengths"):
        if box[name] != dec[name]:
            fail(f"{TEX.name}: the printed box says {name} = {box[name]} but the "
                 f"constants block declares {dec[name]}. One of them was edited "
                 "alone.")

    # The stated worst case, recomputed. s = 1/2 at rho = beta = 0.5, so the
    # bound of Section 4 instantiates to C*ceil(log2 n) + 1.
    n = 2 * 10 ** 8
    want = box["bound_C"] * math.ceil(math.log2(n)) + 1
    if box["bound_probes"] != want:
        fail(f"{TEX.name}: the box states {box['bound_probes']} probes at "
             f"C = {box['bound_C']}, n = 2e8; the bound gives {want}")
    if box["bound_C"] != cs[0]:
        fail(f"{TEX.name}: the box states the worst case at C = {box['bound_C']}, "
             f"which is not the headline C = {cs[0]}")
    return dec


def latex(paper):
    """Compile the one source, with \\SPCPAPER defined or not. Returns the pdf."""
    td = tempfile.mkdtemp()
    arg = f"\\def\\SPCPAPER{{}}\\input{{{TEX}}}" if paper else str(TEX)
    run = subprocess.run(
        ["pdflatex", "-interaction=nonstopmode", "-halt-on-error",
         "-jobname", STEM, "-output-directory", td, arg],
        capture_output=True, text=True,
    )
    if run.returncode != 0:
        tail = "\n".join(run.stdout.splitlines()[-25:])
        fail(f"pdflatex failed on {TEX.name} "
             f"({'manuscript' if paper else 'artifact'} build):\n{tail}")
    return Path(td) / f"{STEM}.pdf"


def width_pt(pdf):
    info = subprocess.run(["pdfinfo", str(pdf)], capture_output=True, text=True)
    line = next(l for l in info.stdout.splitlines() if l.startswith("Page size"))
    return float(line.split()[2])


def check_equation_number(tex):
    """The diagram prints the checkpoint update's equation number as (7).

    That numeral is the one thing in the drawing that depends on the
    manuscript rather than on the code, so it is read back out of the last
    acmart build rather than trusted. No build yet, no check: this runs in
    repositories that have never compiled the paper.
    """
    aux = ROOT / "journal-acmart.aux"
    if not aux.exists():
        return None
    m = re.search(r"newlabel\{eq:checkpoint\}\{\{(\d+)\}", aux.read_text())
    if not m:
        return None
    drawn = re.search(r"guaranteed\} width\}\\?\s*\((\d+)\)", tex)
    if drawn and drawn.group(1) != m.group(1):
        fail(f"{TEX.name} labels the checkpoint update ({drawn.group(1)}) but "
             f"the manuscript numbers eq:checkpoint ({m.group(1)})")
    return m.group(1)


def render():
    """Both builds: the artifact sheet, and Figure 3 for the manuscript."""
    if shutil.which("pdflatex") is None:
        print("make-flowchart: pdflatex not on PATH; nothing rendered")
        return
    OUTDIR.mkdir(parents=True, exist_ok=True)
    cairo = shutil.which("pdftocairo") is not None
    if not cairo:
        print("make-flowchart: pdftocairo not on PATH; only the .pdf builds")

    # --- the artifact sheet: full size, notes, constants box ---
    pdf = latex(paper=False)
    shutil.copyfile(pdf, OUTDIR / f"{STEM}.pdf")
    print(f"make-flowchart: wrote {(OUTDIR / f'{STEM}.pdf').relative_to(ROOT)}")
    if cairo:
        subprocess.run(["pdftocairo", "-svg", str(pdf),
                        str(OUTDIR / f"{STEM}.svg")], check=True)
        subprocess.run(["pdftocairo", "-png", "-r", "200", "-singlefile",
                        str(pdf), str(OUTDIR / STEM)], check=True)
        for fmt in ("svg", "png"):
            print(f"make-flowchart: wrote "
                  f"{(OUTDIR / f'{STEM}.{fmt}').relative_to(ROOT)}")

    # --- the manuscript's Figure 3, which the figure set's width rule governs ---
    pdf = latex(paper=True)
    w = width_pt(pdf)
    if abs(w - FIGURE_WIDTH_PT) > 0.15:
        fail(f"the manuscript build is {w} pt wide and the figure set is "
             f"{FIGURE_WIDTH_PT} pt (5.45 in). Adjust the \\resizebox width in "
             f"{TEX.name}; check-figure-edges.py would reject it.")
    shutil.copyfile(pdf, FIGDIR / f"{PAPER_STEM}.pdf")
    print(f"make-flowchart: wrote {(FIGDIR / f'{PAPER_STEM}.pdf').relative_to(ROOT)}"
          f" ({w} pt wide)")
    if cairo:
        subprocess.run(["pdftocairo", "-png", "-r", "200", "-singlefile",
                        str(pdf), str(FIGDIR / PAPER_STEM)], check=True)
        print(f"make-flowchart: wrote "
              f"{(FIGDIR / f'{PAPER_STEM}.png').relative_to(ROOT)}")


def main():
    check_only = "--check" in sys.argv[1:]

    header = HEADER.read_text()
    harness = HARNESS.read_text()
    if not TEX.exists():
        fail(f"{TEX.relative_to(ROOT)} is missing; it is the drawing itself")
    tex = TEX.read_text()

    fields = spc_params(header)
    check_numbers(fields)
    check_shape(header)
    cs = published_cycle_lengths(harness)
    check_drawing(tex, fields, cs)
    eq = check_equation_number(tex)
    print(f"make-flowchart: {TEX.name} agrees with {HEADER.name} and "
          f"{HARNESS.name}: alpha={fields['alpha']} rho={fields['rho']} "
          f"beta={fields['guard_slack']} A={fields['anchors']} C={cs}"
          + (f", checkpoint eq ({eq})" if eq else ""))
    if check_only:
        return
    render()


if __name__ == "__main__":
    main()
