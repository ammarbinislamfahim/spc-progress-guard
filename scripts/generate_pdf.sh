#!/bin/bash
# Generate the journal paper PDF from the Markdown source.
#
# RETARGETED 2026-11-11. This used to build THESIS_FINAL.pdf from the thesis,
# which is now archived under documentation/archived/ and is not a source for
# anything. The live manuscript is journal.md.
#
# The build runs scripts/build_references.py first, which regenerates the
# IEEE reference list in first-appearance order and emits journal-submission.md
# with [@bibkey] citations replaced by [n]. That generated file, not journal.md,
# is what pandoc consumes -- journal.md keeps the stable keys so it stays
# editable.
#
# Prerequisites (install these yourself first; this script does not
# perform privileged package installation):
#   sudo apt install pandoc texlive-xetex texlive-latex-recommended \
#     texlive-latex-extra texlive-fonts-recommended
#
# XeLaTeX is required (not pdflatex): the text contains Unicode
# math symbols (Θ, ×, ², ³, ⁶, em-dashes, etc.) that pdflatex cannot
# typeset without extra Unicode setup, while XeLaTeX handles UTF-8
# natively.
#
# Usage: bash scripts/generate_pdf.sh

set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"

for tool in pandoc xelatex python3; do
    if ! command -v "$tool" >/dev/null 2>&1; then
        echo "❌ Required tool '$tool' not found. Install it with:"
        echo "   sudo apt install pandoc texlive-xetex texlive-latex-recommended texlive-latex-extra texlive-fonts-recommended"
        exit 1
    fi
done

echo "Building reference list..."
python3 scripts/build_references.py

# ---------------------------------------------------------------------------
#  TARGET. `acmart` is the venue's template (ACM TALG, Empirical Track) and is
#  what a submission must use; `generic` is the readable draft this script
#  built before the conversion and is kept as a fallback, because the acmart
#  path depends on the class being installed under ~/texmf.
#
#  Usage: bash scripts/generate_pdf.sh [acmart|generic|both]
# ---------------------------------------------------------------------------
TARGET="${1:-both}"

if [ "$TARGET" = "acmart" ] || [ "$TARGET" = "both" ]; then
    echo "Generating ACM acmart submission PDF..."
    python3 scripts/build_acmart.py
fi

if [ "$TARGET" = "acmart" ]; then
    exit 0
fi

echo "Generating PDF..."
# -H adds the shared maths preamble: journal.md opens its theorem environments
# with \lemmaopen / \theoremopen / \proofopen, which are defined there and
# nowhere else. The acmart build inlines the same file, so the two PDFs cannot
# drift apart in theorem numbering.
#
# monofontoptions Scale=0.80 is load-bearing, not taste. DejaVu Sans Mono is an
# unusually wide face (0.602 em per character) and was set here unscaled beside
# an 11pt DejaVu Sans, so Algorithm 1's widest line -- 84 characters -- wanted
# 556pt of a 469pt measure and came out wrapped mid-token with the columns
# destroyed. 84 characters fit at 0.845 and below; 0.80 leaves 25pt of margin.
# Scale=MatchLowercase was tried first and is not enough, landing near 0.87.
# This build only: acmart sets a narrower mono and the listing fits there
# unscaled. Re-measure if a pseudocode line ever grows past 84 characters.
pandoc journal-submission.md \
  -o journal.pdf \
  --pdf-engine=xelatex \
  -H scripts/maths-preamble.tex \
  -V geometry:margin=1in \
  -V fontsize=11pt \
  -V mainfont="DejaVu Sans" \
  -V monofont="DejaVu Sans Mono" \
  -V monofontoptions="Scale=0.80" \
  --toc \
  --number-sections \
  -V colorlinks=true \
  -V linkcolor=blue \
  -V urlcolor=blue

echo ""
if [ -f journal.pdf ]; then
    echo "✓ PDF created successfully!"
    ls -lh journal.pdf
else
    echo "❌ PDF generation failed"
    exit 1
fi
