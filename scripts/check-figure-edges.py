#!/usr/bin/env python3
"""Fail if any figure has ink touching the canvas edge, or is the wrong width.

The v2 figures are saved with `savefig.bbox = "standard"`, not "tight": the
width has to be exactly 5.45 in because the manuscript embeds figures at
natural size with no scaling, and a tight bbox would shrink the canvas to the
drawn content and give eight different widths.  The cost of a fixed canvas is
that anything overrunning it is silently CUT rather than resized -- which is
how "Santoro & Sidney 1985; Willard 1985" lost its tail when the design was
re-rendered in Linux Libertine, a wider face at 6.8 pt than the one it was
first drawn in.

Ink in the outermost ring of pixels is the tell: a label that stops short of
the boundary was laid out, one that reaches it was almost certainly truncated.

Usage:  python3 scripts/check-figure-edges.py [figdir]
"""
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
FIGDIR = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / "figures"
WIDTH_PT = 392.4          # 5.45 in
RING_PT = 1.0             # how far in from the edge counts as "the edge"
DPI = 200
DARK = 160                # 0-255; below this is ink, not antialiasing

fails = []
pdfs = sorted(FIGDIR.glob("figure[1-9]_*.pdf"))
if len(pdfs) != 9:
    sys.exit(f"expected 9 figures in {FIGDIR}, found {len(pdfs)}")

try:
    from PIL import Image
except ImportError:
    sys.exit("check-figure-edges.py needs Pillow (python3 -m pip install Pillow)")

for pdf in pdfs:
    info = subprocess.run(["pdfinfo", str(pdf)], capture_output=True, text=True).stdout
    size = next(l for l in info.splitlines() if l.startswith("Page size"))
    w = float(size.split()[2])
    if abs(w - WIDTH_PT) > 0.15:
        fails.append(f"{pdf.name}: width {w} pt, must be {WIDTH_PT} pt (5.45 in)")

    with tempfile.TemporaryDirectory() as td:
        stem = Path(td) / "p"
        subprocess.run(["pdftoppm", "-r", str(DPI), "-png", "-singlefile",
                        str(pdf), str(stem)], check=True,
                       stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        im = Image.open(str(stem) + ".png").convert("L")

    px = im.load()
    W, H = im.size
    ring = max(1, int(RING_PT / 72.0 * DPI))
    hits = []
    for y in range(H):
        for x in range(W):
            edge = x < ring or x >= W - ring or y < ring or y >= H - ring
            if edge and px[x, y] < DARK:
                hits.append((x, y))
    if hits:
        where = sorted({("left" if x < ring else "right" if x >= W - ring else
                         "top" if y < ring else "bottom") for x, y in hits})
        fails.append(f"{pdf.name}: ink touches the canvas edge "
                     f"({len(hits)} px on the {', '.join(where)}) -- "
                     f"something is clipped")

if fails:
    print("FIGURE EDGE CHECK FAILED\n")
    for f in fails:
        print("  " + f)
    sys.exit(1)
print(f"figure edges clean: {len(pdfs)} figures, all {WIDTH_PT} pt wide, "
       "no ink in the outer ring")
