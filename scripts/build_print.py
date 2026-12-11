#!/usr/bin/env python3
"""Build journal-print.pdf -- the reading copy, for paper.

This is NOT the submission artifact. journal-acmart.pdf is, and nothing here
may change a word of it: this script does not read journal.md or
journal-submission.md at all. It reads the GENERATED journal-acmart.tex and
changes only typesetting -- class options, page geometry, break penalties,
float placement. Same prose, same tables, same figures, same numbers.

What it changes and why:

  * drops the acmart "review" option, which prints a line number beside every
    line. Those exist so a referee can write "line 158" in a report; on a
    handed-in copy they are noise.
  * drops "screen", so hyperlinks print as black text instead of blue.
  * A4 paper with the text block recentred. acmart targets US Letter, and
    Letter content sent to an A4 printer comes out either scaled down or
    off-centre.
  * widow, orphan and broken-word penalties at 10000, so no page ends on the
    first line of a paragraph, begins with its last line, or splits a
    hyphenated word across the page break.
  * \\needspace before every heading, so a heading cannot sit at the foot of a
    page with one line of its section under it. Standard LaTeX only guarantees
    the heading is not completely alone.
  * \\raggedbottom, which lets a page end slightly short instead of stretching
    the gaps around headings and displays to force a flush bottom. The acmart
    build logs seven underfull \\vbox warnings at badness up to 10000; every
    one of those is a stretched page.

Usage:  python3 scripts/build_print.py
Chain:  build_references.py -> build_acmart.py -> this.
"""

import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
MD = os.path.join(ROOT, "journal.md")
GEN_MD = os.path.join(ROOT, "journal-submission.md")
ACMTEX = os.path.join(ROOT, "journal-acmart.tex")
TEX = os.path.join(ROOT, "journal-print.tex")
PDF = os.path.join(ROOT, "journal-print.pdf")
LOG = os.path.join(ROOT, "journal-print.log")

# Inserted immediately before \begin{document}. Everything here is layout; if
# a line in this block could change what the paper SAYS, it is in the wrong file.
PRINT_PREAMBLE = r"""
% ======================================================================
% PRINT COPY ONLY -- added by scripts/build_print.py, not in the submission.
% ======================================================================

% acmart lays out for US Letter. Recentre the same text block on A4 rather
% than letting the printer scale it. geometry is already loaded by the class,
% so this is \geometry{} and not a second \usepackage.
\geometry{paperwidth=210mm,paperheight=297mm,centering}

\usepackage{needspace}

% No page may end on a paragraph's first line, start on its last, or split a
% hyphenated word across the break.
\widowpenalty=10000
\clubpenalty=10000
\displaywidowpenalty=10000
\brokenpenalty=10000

% A bottom margin that can give by 2pt, and no more.
%
% \raggedbottom was tried here first and was much worse. Under \raggedbottom a
% short page has zero badness, so TeX accepts any negative penalty it meets --
% the -300 before every \section, the -100 inside \needspace -- the moment it
% appears. Page 3 came out 41% empty, and so did most section boundaries.
% Plain \flushbottom is the other extreme: the page is forced full and the
% slack lands in the gaps around headings, which is the seven underfull \vbox
% warnings at badness up to 10000 in the acmart log.
%
% 2pt of give splits them. Breaking early still costs real badness, so TeX
% will not do it for a -300 penalty, and the small stretch absorbs the
% rounding that made pages visibly loose. \flushbottom sets \@textbottom to
% \relax, so this has to be redefined after it runs.
\makeatletter
\AtBeginDocument{\flushbottom\def\@textbottom{\vskip\z@\@plus 2pt}}
\makeatother

% Float placement. The defaults are tuned to keep text and floats apart, which
% on a figure-heavy paper produces float-only pages and half-empty text pages.
% Allow a float to take more of a page, allow text to share a page with one,
% and only break to a float page when it would be three-quarters full.
\renewcommand{\topfraction}{0.85}
\renewcommand{\bottomfraction}{0.65}
\renewcommand{\textfraction}{0.10}
\renewcommand{\floatpagefraction}{0.75}
\setcounter{topnumber}{3}
\setcounter{bottomnumber}{2}
\setcounter{totalnumber}{4}

% A caption sits closer to its float than to the text underneath it.
\setlength{\textfloatsep}{18pt plus 4pt minus 4pt}
\setlength{\intextsep}{16pt plus 4pt minus 4pt}
"""

# Heading commands that must not be stranded at the foot of a page, and how
# many lines of their own section have to follow them on the same page.
NEEDSPACE = (
    (r"\section", 5),
    (r"\subsection", 4),
    (r"\subsubsection", 4),
    (r"\paragraph", 3),
)


def read_current():
    """Refuse to build a print copy of prose that is already superseded.

    Same failure this repo has hit twice: a build that reports a clean page
    count while the text layer is one edit behind. Here the chain is one
    link longer -- journal.md -> journal-submission.md -> journal-acmart.tex
    -- so check both links, not just the near one.
    """
    for src, dst, fix in (
        (MD, GEN_MD, "python3 scripts/build_references.py"),
        (GEN_MD, ACMTEX, "python3 scripts/build_acmart.py"),
    ):
        if not os.path.exists(dst):
            sys.exit(f"{os.path.basename(dst)} missing; run:  {fix}")
        if os.path.exists(src) and os.path.getmtime(src) > os.path.getmtime(dst):
            sys.exit(
                f"{os.path.basename(src)} is NEWER than "
                f"{os.path.basename(dst)}, which is what this script builds "
                f"from.\nRun:  {fix}\n"
                "or:   bash scripts/generate_pdf.sh   (runs the whole chain)")
    return open(ACMTEX).read()


def join_displays(tex):
    """Keep a display equation on the same page as the sentence it completes.

    Every display in this manuscript is the end of a clause -- "the predicted
    index is", "displaced from the current probe by" -- and pandoc emits a
    blank line before it, which makes it its own paragraph and a legal place
    to break. Pages 8 and 12 of the first print build did break there, leaving
    an equation stranded at the top of a page away from the words that
    introduce it.

    Closing the blank line puts the display back inside its paragraph, where
    TeX's \\predisplaypenalty of 10000 forbids the break outright. The same is
    done after \\end{equation} when the text continues in lower case, which
    both keeps the continuation with the display and drops the paragraph
    indent pandoc gives it -- "in index units per key unit" is not a new
    paragraph.
    """
    before = re.compile(r"(?m)^(?P<lead>(?!\\)\S.*[^\\])\n\n(?=\\begin\{equation\})")
    tex, n_before = before.subn(lambda m: m.group("lead") + "\n", tex)

    after = re.compile(r"(?m)^(\\end\{equation\})\n\n(?=[a-z]|\\\()")
    tex, n_after = after.subn(lambda m: m.group(1) + "\n", tex)

    print(f"displays      : {n_before} joined to lead-in, "
          f"{n_after} to continuation")
    return tex


def main():
    tex = read_current()

    m = re.search(r"\\documentclass\[([^\]]*)\]\{acmart\}", tex)
    if not m:
        sys.exit("no \\documentclass[...]{acmart} line in journal-acmart.tex")
    opts = [o.strip() for o in m.group(1).split(",")]
    kept = [o for o in opts if o not in ("review", "screen")]
    dropped = [o for o in opts if o in ("review", "screen")]
    tex = tex[:m.start()] + f"\\documentclass[{','.join(kept)}]{{acmart}}" \
        + tex[m.end():]
    print(f"class options : {','.join(kept)}"
          + (f"   (dropped {', '.join(dropped)})" if dropped else ""))

    tex = tex.replace(
        "% GENERATED by scripts/build_acmart.py -- do not edit.",
        "% GENERATED by scripts/build_print.py from journal-acmart.tex "
        "-- do not edit.\n"
        "% READING COPY, NOT THE SUBMISSION. Layout differs; the text does not.")

    if "\\begin{document}" not in tex:
        sys.exit("no \\begin{document} in journal-acmart.tex")
    tex = tex.replace("\\begin{document}",
                      PRINT_PREAMBLE + "\n\\begin{document}", 1)

    tex = join_displays(tex)

    # Keep a heading with the start of its own section. Done on the generated
    # tex rather than by patching \section with etoolbox, because acmart's
    # sectioning commands are robust and \pretocmd on them is fragile across
    # class versions -- this is visible in the file instead.
    # \Needspace*, not \needspace. The unstarred one reserves the space with a
    # stretchable \vskip and a -100 penalty, and on this document that penalty
    # was taken at section boundaries with most of the page still empty: page 3
    # came out 40% short, pages 4 and 7 around 20%. \Needspace* instead
    # compares \pagegoal-\pagetotal and breaks only when the space really is
    # not there. Same intent, no guessing. Both are safe here because every
    # insertion point is between paragraphs.
    counts = {}
    for cmd, lines in NEEDSPACE:
        pat = re.compile(r"^(" + re.escape(cmd) + r")\{", re.M)
        tex, n = pat.subn(
            lambda mm, L=lines: "\\Needspace*{%d\\baselineskip}\n%s{" % (L, mm.group(1)),
            tex)
        if n:
            counts[cmd] = n
    print("needspace     : "
          + ", ".join(f"{k} x{v}" for k, v in counts.items()))

    open(TEX, "w").write(tex)

    for pass_no in (1, 2, 3):
        # Three passes, not two: \needspace moves content across page
        # boundaries, which moves floats, which moves page numbers in the
        # table of contents and in every \ref.
        r = subprocess.run(
            ["xelatex", "-interaction=nonstopmode", "-halt-on-error",
             os.path.basename(TEX)],
            cwd=ROOT, capture_output=True, text=True)
        if r.returncode != 0:
            tail = "\n".join(r.stdout.splitlines()[-40:])
            sys.exit(f"xelatex pass {pass_no} failed:\n{tail}")

    log = open(LOG, errors="ignore").read()

    # Report what would look wrong on paper, with the numbers, instead of
    # printing a page count and calling it clean.
    big = [(float(w), ln) for w, ln in
           re.findall(r"Overfull \\hbox \(([\d.]+)pt too wide\) in "
                      r"paragraph at lines (\d+)", log)
           if float(w) > 10]
    floats = re.findall(r"Float too large for page by ([\d.]+)pt on input line (\d+)", log)
    stretch = re.findall(r"Underfull \\vbox \(badness (\d+)\) has occurred "
                         r"while \\output is active", log)

    print(f"overfull >10pt: {len(big)}"
          + ("  " + ", ".join(f"{w:.0f}pt@L{ln}" for w, ln in big[:6]) if big else ""))
    print(f"oversize float: {len(floats)}"
          + ("  " + ", ".join(f"{w}pt@L{ln}" for w, ln in floats[:6]) if floats else ""))
    print(f"stretched page: {len(stretch)}")

    pages = re.search(r"Output written on .*?\((\d+) pages", log)
    print(f"built {os.path.basename(PDF)}"
          + (f", {pages.group(1)} pages" if pages else ""))


if __name__ == "__main__":
    main()
