#!/usr/bin/env python3
"""
Assemble the ACM `acmart` submission PDF for TALG, Empirical Track.

WHY THIS EXISTS
---------------
scripts/generate_pdf.sh builds a generic pandoc/xelatex article. That is a
readable draft, not the venue's template. ACM journals require the acmart
class, and TALG is a registered journal inside it -- verified in the installed
class file, not looked up:

    \\or % TALG
      \\def\\@journalName{ACM Transactions on Algorithms}
      \\def\\@permissionCodeOne{1549-6325}

Two formats matter and both were measured by compiling the class:

    manuscript  \\textwidth = 430.00462 pt = 5.958 in   <- review copy
    acmsmall    \\textwidth = 395.8225  pt = 5.477 in   <- final layout

figures/ are rendered at 5.45 in, so they fit BOTH at natural size and are
never scaled. That is why this script passes no width to \\includegraphics.

WHAT IT DOES
------------
journal.md keeps its front matter as Markdown headings, because that is what
makes it editable and greppable. acmart needs the same information as LaTeX
commands issued BEFORE \\maketitle. So this script splits the generated
journal-submission.md into metadata and body, converts each with pandoc, and
assembles a .tex around them. journal.md is never edited by this script.

Run via:  bash scripts/generate_pdf.sh acmart
"""

import os
import re
import shutil
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, "journal-submission.md")
TEX = os.path.join(ROOT, "journal-acmart.tex")
PDF = os.path.join(ROOT, "journal-acmart.pdf")

# Submission copy: single column, line numbers for referees, hyperlinks live.
# Switch to "acmsmall" for the camera-ready two-column layout.
DOCOPTS = os.environ.get("ACMART_OPTS", "manuscript,screen,review")

# ---------------------------------------------------------------------------
#  Glyphs. Tested against acmart + xelatex by compiling every non-ASCII
#  character the manuscript uses: only these two are absent from the ACM
#  font set. Everything else (em/en dashes, arrows, accented Latin, curly
#  quotes) typesets natively and must not be mapped, or it would be replaced
#  by a worse-looking substitute.
# ---------------------------------------------------------------------------
UNICODE_FIXES = r"""
\usepackage{newunicodechar}
\newunicodechar{⁷}{\textsuperscript{7}}
\newunicodechar{⁸}{\textsuperscript{8}}
"""
# U+25A1 □ used to be mapped here: journal.md ended each proof with a literal
# tombstone character. B5 moved the proofs into amsthm's `proof` environment,
# which emits its own QED symbol, so the character is gone from the manuscript
# and the mapping with it. If a □ is ever reintroduced, the missing-glyph
# WARNING at the end of this script is what will say so.

# Theorem environments and the maths packages, shared with the generic build.
# Edit scripts/maths-preamble.tex, not this script.
MATHS_PREAMBLE = os.path.join(os.path.dirname(os.path.abspath(__file__)),
                              "maths-preamble.tex")


def need(tool):
    if not shutil.which(tool):
        sys.exit(f"required tool '{tool}' not found")


def pandoc_fragment(markdown, extra=()):
    """Markdown -> a LaTeX fragment (no preamble, no document environment)."""
    # autolink_bare_uris turns the bare DOI URLs in the ACM Reference Format
    # list into \url{}, which is what xurl can then break. Without it they are
    # plain text, unbreakable, and overflow the column by up to 112 pt.
    cmd = ["pandoc", "-f", "markdown+autolink_bare_uris", "-t", "latex", *extra]
    r = subprocess.run(cmd, input=markdown, capture_output=True, text=True)
    if r.returncode != 0:
        sys.exit("pandoc failed:\n" + r.stderr)
    return r.stdout


def section(text, heading):
    """Body of a top-level '# heading' block, up to the next '# ' heading."""
    pat = re.compile(r"^# " + re.escape(heading) + r".*?$(.*?)(?=^# )",
                     re.M | re.S)
    m = pat.search(text)
    if not m:
        sys.exit(f"front matter section '{heading}' not found in {SRC}. "
                 "Fix this script rather than the manuscript.")
    return m.group(1)


def strip_comments(s):
    return re.sub(r"<!--.*?-->", "", s, flags=re.S)


# ---------------------------------------------------------------------------
#  Table layout.
#
#  A column is set at its natural width unless the table is too wide for the
#  text block, in which case widths are shared out in proportion to the
#  WIDEST CELL each column actually contains. That second clause is the whole
#  point: pandoc also emits proportional p{} widths, but it derives them from
#  the markdown source in a way that gets this backwards. In Table 5 it gave
#  the `method` column -- whose widest cell is "ratio to the stronger rival,
#  probes", 37 characters -- a share of 0.1579, while `bound`, whose widest
#  cell is the 5-character word "bound", got 0.2105. The result in the PDF was
#  a row label broken across three lines beside a column of whitespace.
#
#  CHAR_BUDGET is how many characters of \small Libertine fit across acmart's
#  430.00462 pt manuscript text block. Measured, not guessed: at \small the
#  font is 9 pt and its average lowercase advance is ~4.3 pt, so ~100
#  characters fit; 92 leaves room for \tabcolsep at both edges of every
#  column. Raising it past ~100 buys nothing and starts producing overfull
#  \hbox warnings instead of wrapped cells.
# ---------------------------------------------------------------------------
CHAR_BUDGET = 92

#  acmart's manuscript text block, in points, and the \tabcolsep either side of
#  every column. Needed because a p{} width is a share of
#  (\linewidth - pad\tabcolsep), not of \linewidth, so a column's share has to
#  be inflated by TEXT_PT / (TEXT_PT - pad * TABCOLSEP_PT) before it can be
#  compared against a character count measured across the whole block.
TEXT_PT = 430.00462
TABCOLSEP_PT = 6.0

#  A monospace token wider than this gets explicit break points (item F6).
#  CHAR_BUDGET / 4: a token that cannot fit in a quarter of the text block
#  cannot fit in any share a four-column table can give it, so it has to be
#  allowed to break or it floors its column above what the row can pay. The
#  76-character quarantined-run path in Appendix A's provenance table measures
#  95 units and asked for 1.16 of the block on its own -- which is how that
#  table came to claim 1.91 of \linewidth and overflow by 344 pt. A break
#  point is only USED when the column is narrower than the token, so the
#  shorter names in Table 3's all-\texttt{} column still set on one line.
BREAK_AT = CHAR_BUDGET // 4

#  Above this many body rows a table cannot be a `table` float: it is taller
#  than one page, and LaTeX reports "Float too large for page" and then sets it
#  over the margin rather than breaking it. Appendix A's provenance table has
#  28 rows and was 322 pt too tall; the next largest table in the manuscript
#  has 16, so nothing else is near the threshold.
LONG_TABLE_ROWS = 20

_ALIGN_LETTER = {"raggedright": "l", "raggedleft": "r", "centering": "c"}


def _unminipage(s):
    """Strip pandoc's per-cell \\begin{minipage}[b]{\\linewidth} wrappers.

    pandoc wraps every HEADER cell this way whenever it emits proportional
    widths. Both things we do here need them gone. Measuring a wrapped cell
    reads the markup rather than the text -- `method` came out 34 characters
    wide and `bound` 25, which is what made Table 5 overflow its budget and
    take the wrapping path it did not need. And a minipage of \\linewidth
    inside a natural `l` column would be a full text block wide, so the
    narrow-table path cannot be taken while they are present.
    """
    s = re.sub(r"\\begin\{minipage\}(\[[a-z]\])?\{[^{}]*\}", "", s)
    s = s.replace("\\end{minipage}", "")
    # The alignment command pandoc puts INSIDE each such cell has to go with
    # the wrapper, and not only because the column spec already carries the
    # alignment. \raggedright redefines \\ -- that is the whole reason pandoc
    # writes `>{\raggedright\arraybackslash}` in the spec rather than
    # \raggedright alone. Left loose in a cell it silently turns the row
    # terminator into a line break, and the table dies on the next \midrule
    # with "Misplaced \noalign".
    return re.sub(r"\\(raggedright|raggedleft|centering)(?![a-zA-Z])", "", s)


def _vislen(cell):
    """Roughly how wide a LaTeX table cell renders, in characters.

    Only the relative value between columns matters, so markup is stripped
    rather than measured: \\textbf{57} counts as 2, not as 11.
    """
    # Monospace is WIDER than the proportional text around it -- Inconsolata's
    # fixed advance against Libertine's average is about 5:4 -- so a straight
    # character count under-measures a column of identifiers. That is a real
    # column in this manuscript: the query-protocol table's `harness` column is
    # nothing but \texttt names, and counting them flat broke
    # `family-comparison-dispersion` across two lines. Charge them 1.25.
    mono = sum(len(m.group(1)) for m in
               re.finditer(r"\\texttt\s*\{([^{}]*)\}", cell))
    return len(_plain(cell).strip()) + int(0.25 * mono)


def _plain(s):
    """`s` with LaTeX markup removed, so what is left is what renders.

    A cross-reference is measured as what it PRINTS, not as its key.
    Stripping \\ref and keeping its argument counted
    `\\ref{fig:guard-mechanism}` as 19 characters, where the PDF sets a
    two-digit number: that alone floored the provenance table's first column
    at 0.23 of the text block for cells reading "Figure 2", and inflated the
    same column's proportional share on top of it (item F6).
    """
    s = re.sub(r"\\label\s*\{[^{}]*\}", "", s)
    s = re.sub(r"\\eqref\s*\{[^{}]*\}", "000", s)        # "(7)"
    s = re.sub(r"\\(?:ref|autoref|pageref)\s*\{[^{}]*\}", "00", s)
    s = re.sub(r"\\cite[a-z]*\s*\{[^{}]*\}", "0000", s)  # "[27]"
    s = re.sub(r"\\(?:textbf|emph|textit|texttt|mathit|text|mathrm)\s*\{",
               "{", s)
    s = re.sub(r"\\[a-zA-Z]+\s*", "", s)          # any remaining control seq
    return re.sub(r"[{}$\\]", "", s)


def _split_texttt(cell):
    """Re-wrap each word of a \\texttt group in a \\texttt of its own.

    _unbreakable() splits a cell into words, and pandoc writes a space inside
    \\texttt as the control space `\\ ` -- so `\\texttt{make\\ figures}` split
    into `\\texttt{make` and `figures}`, and the second half lost the 1.25
    monospace charge because its \\texttt had been left behind in the first.
    Re-wrapping first keeps every word's font with it.
    """
    def one(m):
        parts = [p for p in re.split(r"(?:\\ |~|\s)+", m.group(1)) if p]
        return " ".join("\\texttt{%s}" % p for p in parts)
    return re.sub(r"\\texttt\s*\{([^{}]*)\}", one, cell)


def _pieces(token, brk):
    """A token's unbreakable pieces, in _vislen units.

    With `brk`, mirrors exactly what _texttt_breaks() will permit: a token
    over BREAK_AT breaks after every `/` and `-`. Measuring the whole token
    instead floors the column at a width no break can relieve, which is item
    F6. Without `brk` the token is one piece, which is the right answer
    whenever the table fits that way -- see _colspec().
    """
    text = _plain(token).strip()
    charge = 1.25 if re.search(r"\\texttt\b", token) else 1.0
    whole = int(len(text) * charge)
    if not brk or whole <= BREAK_AT:
        return [whole]
    return [int(len(p) * charge)
            for p in re.findall(r"[^/-]*[/-]|[^/-]+", text)] or [0]


def _unbreakable(cell, brk):
    """The longest run in a cell that LaTeX cannot break, in _vislen units.

    A proportional share can be made smaller than the column's own widest
    WORD, and then the cell does not wrap -- it protrudes. That is what made
    Table 6's `bound` column overfull by 2.26 pt: its widest cell is the
    5-character header, 5/100 of that table's content, and five characters of
    \\small Libertine are about 21 pt against the 18 pt the share bought. Cells
    whose widest content contains a space are free to wrap and need no floor,
    which is why this measures tokens and not cells.
    """
    parts = [p for p in re.split(r"(?:\s|~|\\,|\\quad|\\;|\\ )+",
                                 _split_texttt(cell)) if p]
    return max([max(_pieces(p, brk)) for p in parts] or [0])


def _texttt_breaks(inner):
    """Let an over-long monospace token break after each `/` and `-`.

    \\texttt sets \\hyphenchar to -1, so a 76-character path is a single
    unbreakable word with nowhere to wrap. \\allowbreak is a zero penalty: it
    adds a legal break point WITHOUT printing a hyphen, which is what a
    filename needs -- a printed hyphen would be read as part of the name. The
    trailing space after the control word is gobbled by TeX and prints
    nothing. Only tokens above BREAK_AT are touched, and _pieces() measures on
    the same rule so the column floor matches what is actually set.
    """
    def word(w):
        if int(len(w) * 1.25) <= BREAK_AT or not re.search(r"[/-]", w):
            return w
        return re.sub(r"([/-])(?=.)", r"\1\\allowbreak ", w)

    def one(m):
        # Split on the separators keeping them, so the BREAK_AT test is made
        # per word -- the same unit _pieces() measures.
        parts = re.split(r"(\\ |~|\s+)", m.group(1))
        return "\\texttt{" + "".join(
            p if i % 2 else word(p) for i, p in enumerate(parts)) + "}"
    return re.sub(r"\\texttt\s*\{([^{}]*)\}", one, inner)


def _alignments(spec):
    """The l/r/c alignment of each column, from either shape pandoc emits."""
    if "p{" in spec or "\\real" in spec:
        return [_ALIGN_LETTER[m.group(1)] for m in
                re.finditer(r"\\(raggedright|raggedleft|centering)", spec)]
    return [c for c in spec if c in "lrc"]


def _cell_widths(inner, ncols, brk=False):
    """Widest cell per column and widest unbreakable run, header row included."""
    body = re.sub(r"\\(?:top|mid|bottom)rule(?:\\noalign\{\})?", "", inner)
    widths = [0] * ncols
    toks = [0] * ncols
    for line in body.split("\\\\"):
        cells = line.strip().split("&")
        if len(cells) != ncols:
            continue                               # \caption line, stray rule
        for i, c in enumerate(cells):
            widths[i] = max(widths[i], _vislen(c))
            toks[i] = max(toks[i], _unbreakable(c, brk))
    return widths, toks


def _colspec(spec, inner):
    """Natural widths if the table fits; otherwise content-proportional p{}.

    Returns (spec, break_long_tokens); see _texttt_breaks() for the second.
    """
    aligns = _alignments(spec)
    if not aligns:
        return spec, False                         # unrecognised; leave alone
    widths, toks = _cell_widths(inner, len(aligns))
    total = sum(widths)
    if total + 2 * len(aligns) <= CHAR_BUDGET or total == 0:
        return "@{}" + "".join(aligns) + "@{}", False
    pad = 2 * len(aligns)

    #  Proportional shares, then a FLOOR per column at its own widest
    #  unbreakable word. Squeezing is only legitimate for a column that can
    #  wrap; a one-word column has nowhere to put the overflow and protrudes
    #  into the gutter instead. The floor is taken back from the columns that
    #  can wrap, in proportion to how much slack each has above its own floor,
    #  so the row still fills the text block exactly once.
    inflate = TEXT_PT / (TEXT_PT - pad * TABCOLSEP_PT)
    floors = [t / CHAR_BUDGET * inflate for t in toks]

    #  Breaking a filename is a cosmetic cost -- `family-comparison-dispersion`
    #  over two lines reads as two names -- so it is paid only when the floors
    #  cannot all be met at once, which is when the row would otherwise be set
    #  over the margin (item F6). Table 3's harness column is nothing but
    #  \texttt names and still fits at its floors; it keeps them whole.
    brk = sum(floors) > 0.97
    if brk:
        widths, toks = _cell_widths(inner, len(aligns), brk=True)
        total = sum(widths)
        floors = [t / CHAR_BUDGET * inflate for t in toks]

    shares = [max(0.97 * w / total, f) for w, f in zip(widths, floors)]
    excess = sum(shares) - 0.97
    slack = [max(0.0, s - f) for s, f in zip(shares, floors)]
    if excess > 0 and sum(slack) > 0:
        #  If the floors alone exceed the block the table cannot be made to fit
        #  by sharing out width, and min() leaves it at its floors rather than
        #  pushing a column below a word it must print.
        take = min(excess, sum(slack))
        shares = [s - take * k / sum(slack) for s, k in zip(shares, slack)]

    cols = []
    for a, share in zip(aligns, shares):
        cols.append("  >{\\%s\\arraybackslash}p{(\\linewidth - %d\\tabcolsep)"
                    " * \\real{%.4f}}" % (
                        {"l": "raggedright", "r": "raggedleft",
                         "c": "centering"}[a], pad, share))
    return "@{}\n" + "\n".join(cols) + "@{}", brk


def _pagebreaking(caption, spec, inner):
    """A real longtable, for a table too tall to be a float (item F6).

    A `table` float cannot break, so a table taller than the page gets
    "Float too large for page" and is then set over the bottom margin --
    Appendix A's provenance table, 28 rows, was 322 pt too tall. longtable
    breaks, repeats the header and still takes a real \\caption and \\label,
    so the number and the title stay with the rows on every page it covers.

    Returns None if `inner` is not the \\toprule / header / \\midrule / body
    shape this reads, so an unrecognised table keeps the float rather than
    being emitted as a malformed longtable.

    ⚠ The closing rule needs \\endfoot as well as \\endlastfoot. The caller
    appends one \\bottomrule to the end of the body, which under longtable
    prints beneath the last page's rows and nowhere else -- so every earlier
    page's portion ends in mid-air with no rule under it. Found 2026-12-12
    reading the print PDF: Appendix A's table broke at page 39 after the
    `Figure 2` row and simply stopped, which reads as a truncated table rather
    than a continued one. \\endfoot gives the intervening pages their rule and
    \\endlastfoot gives the final one its, instead of the body carrying it.
    """
    head, sep, body = inner.partition("\\midrule\\noalign{}")
    if not sep or not body.strip():
        return None
    head = head.strip() + "\n" + sep + "\n"
    body = body.strip("\n")
    foot = "\\bottomrule\\noalign{}"
    if body.endswith(foot):
        body = body[:-len(foot)].rstrip("\n")
    return ("{\\small\n\\begin{longtable}{%s}\n"
            "\\caption{%s}\\tabularnewline\n"
            "%s\\endfirsthead\n"
            "%s\\endhead\n"
            "%s\n\\endfoot\n"
            "%s\n\\endlastfoot\n"
            "%s\\end{longtable}\n}"
            % (spec, caption, head, head, foot, foot, body + "\n"))


def delongtable(tex):
    """Rewrite pandoc's longtables as captioned `table` floats.

    pandoc's longtable output does not compose with acmart AS PANDOC WRITES
    IT: the build dies with "No counter 'none' defined" at the first
    \\begin{longtable}. ⚠ The cause is the `{\\def\\LTcaptype{none} ...}`
    wrapper pandoc puts around it, not the environment -- verified 2026-12-08
    by compiling a longtable under acmart[manuscript,screen,review], which is
    clean. So a table that genuinely needs to break across pages can still be
    one; see _pagebreaking().

    Until 2026-11-29 the replacement was a bare centred tabular, because the
    manuscript numbered its tables by hand with a bold "**Table 5**"
    paragraph above them, and a float would have carried the table away from
    its own number. That convention is gone (item B6): tables now carry a
    real \\caption and LaTeX numbers them, so a float is both safe and
    required -- it is what keeps the number, the title and the rows together
    on one page. The old inline form put Table 5's number at the foot of
    page 21 and its rows on page 22.

    The uncaptioned fallback is kept for tables that are genuinely incidental,
    but every table in the manuscript is captioned and none should take it.
    """
    def one(m):
        # The column spec contains braces of its own (@{}, >{\\raggedright...},
        # \\real{0.33}) and pandoc breaks it across lines -- including a blank
        # one, which is a \\par inside tabular's argument and is the second
        # source of "Paragraph ended before \\@@array was complete". Collapse it.
        spec = re.sub(r"\n[ \t]*\n+", "\n", m.group(1))
        inner = m.group(2)
        # Drop the repeated-header block: pandoc emits the header twice, once
        # for the first page and once for continuations we no longer have.
        # Captioned tables repeat the header between \endfirsthead and
        # \endhead; uncaptioned ones emit a bare \endhead and no repeat. Both
        # shapes occur in this manuscript, so handle the block first and the
        # leftover marker second.
        inner = re.sub(r"\\endfirsthead.*?\\endhead", "", inner, flags=re.S)
        inner = inner.replace("\\endhead", "")
        # The foot marker carries the \bottomrule; move it to the real end.
        inner = re.sub(r"\\bottomrule\\noalign\{\}\s*\\endlastfoot", "", inner)
        # A blank line inside tabular is a \par, which ends the array mid-build
        # ("Paragraph ended before \\@@array was complete"). longtable tolerates
        # them; tabular does not, and pandoc emits them freely.
        inner = re.sub(r"\n[ \t]*\n+", "\n", inner)
        # Lift the caption out of the table body. pandoc puts it inside the
        # longtable, terminated by \tabularnewline; acmart sets table captions
        # above the rules (\floatstyle{plaintop}), so position in the source
        # does not matter, but it must sit inside the float and outside the
        # tabular or the \label would resolve to the enclosing section.
        caption = None
        cm = re.search(r"\\caption\{(.*?)\}\\tabularnewline\n?", inner, re.S)
        if cm:
            caption = cm.group(1).strip()
            inner = inner[:cm.start()] + inner[cm.end():]
        inner = _unminipage(inner.rstrip()) + "\n\\bottomrule\\noalign{}\n"
        spec, brk = _colspec(spec, inner)
        # Measured first, then broken: _colspec decides whether breaks are
        # needed at all, and its floors already assume the ones it asks for.
        if brk:
            inner = _texttt_breaks(inner)
        if caption is None:
            return ("\\begin{center}\n\\begin{tabular}{%s}\n%s\\end{tabular}\n"
                    "\\end{center}" % (spec, inner))
        if len(re.findall(r"\\\\", inner)) > LONG_TABLE_ROWS:
            kept = _pagebreaking(caption, spec, inner)
            if kept:
                return kept
        return ("\\begin{table}[htbp]\n\\caption{%s}\n\\centering\\small\n"
                "\\begin{tabular}{%s}\n%s\\end{tabular}\n"
                "\\end{table}" % (caption, spec, inner))

    # pandoc wraps each longtable in `{\def\LTcaptype{none} ... }`, and that
    # \LTcaptype is the source of acmart's "No counter 'none' defined". Consume
    # the wrapper with the table so no orphan brace is left behind.
    out, n = re.subn(
        r"\{\\def\\LTcaptype\{none\}[^\n]*\n"
        r"\\begin\{longtable\}\[\]\{(.*?@\{\})\}(.*?)\\end\{longtable\}\s*\}",
        one, tex, flags=re.S)
    out, n2 = re.subn(
        r"\\begin\{longtable\}\[\]\{(.*?@\{\})\}(.*?)\\end\{longtable\}",
        one, out, flags=re.S)
    n += n2
    nat = len(re.findall(r"begin\{tabular\}\{@\{\}[lrc]*@\{\}\}", out))
    lt = len(re.findall(r"\\begin\{longtable\}", out))
    print(f"  rewrote {n} longtable(s) as table floats "
          f"({nat} at natural width, {n - nat - lt} wrapped to fit, "
          f"{lt} kept page-breaking)")
    return out


# ---------------------------------------------------------------------------
#  FIGURES (item B4). ACM requires a \Description for every figure -- the
#  class emits "A possible missing \Description" for each one that lacks it,
#  and the description is read instead of the image by a screen reader. It is
#  NOT the caption: the caption interprets the result for a reader who can see
#  the plot, the description says what is drawn.
#
#  The text lives here rather than in journal.md for the same reason the CCS
#  block does: \Description is an acmart command, so it would break the
#  generic build, and item B11 keeps non-manuscript material out of the
#  manuscript. Keyed by figure stem, which since item B8 is also the figure
#  number.
#
#  Plain ASCII only, and escape what LaTeX reads: `wiki\_ts`, "and" for "&",
#  no ^ or $. These strings are injected verbatim.
# ---------------------------------------------------------------------------
FIGURE_DESCRIPTIONS = {
    "figure1_design_space":
        "A three-by-three grid classifying guards for interpolation search. "
        "The columns are when the guarantee is enforced: never, every cycle, "
        "on measured stall. The rows are the corrective action: none, forced "
        "halving, sequential scan. Four cells are occupied: unguarded "
        "interpolation search, under never and no action; Santoro and Sidney "
        "1985 with Willard 1985, under every cycle and forced halving; "
        "Adaptive Search 2015 and this work's SPC, under measured stall and "
        "forced halving; and SIP and TIP 2019, under measured stall and "
        "sequential scan, whose correction bounds nothing. The other five "
        "cells are drawn empty, filled only with diagonal hatching, marking "
        "combinations no published method occupies. The progress-triggered "
        "cell holding this work is shaded and drawn with a heavy border.",
    "figure2_guard_mechanism":
        "Nine panels in a three-by-three grid: one column per dataset, books, "
        "wiki\\_ts and fb, and one row per window length, C = 1, C = 2 and "
        "C = 4. In each panel the horizontal axis is probe number and each "
        "probe is drawn as a bar whose height is the base-two logarithm of "
        "the interval still live after it. A filled bar is a probe at which "
        "the guard fired; a hollow bar is one where the prediction was "
        "trusted. A dotted line is the trajectory of pure bisection. Every "
        "panel is annotated with its total probe count. In the C = 1 row the "
        "bars lie along the bisection line and almost every one is filled; in "
        "the C = 2 and C = 4 rows the bars fall away from it within a few "
        "probes and almost none are filled.",
    "figure4_sosd_probes":
        "Three panels, one per dataset: books, wiki\\_ts and fb at 200 "
        "million keys. The vertical axis is mean probes per search. The "
        "horizontal axis is the worst-case bound each method proves, with "
        "ticks at 28, 56 and 84 probes and, after an axis break, a separate "
        "position labelled none for the method that proves no bound at all. "
        "Each method is one marker: binary search a hollow square, Adaptive "
        "Search 2015 a grey diamond, Santoro and Sidney 1985 a filled "
        "triangle, SPC at C = 2 a black circle, and TIP 2019 at guard = 4 a "
        "cross in the none column. On wiki\\_ts the TIP marker is hollow and "
        "carries an upward arrow, marking a mean that includes queries "
        "abandoned at the probe cap and is therefore a lower bound rather "
        "than an estimate. A dotted horizontal rule marks lg lg n and lies "
        "below every marker.",
    "figure5_guard_ablation":
        "Six panels in two rows of three, one column per dataset, sharing a "
        "logarithmic horizontal axis of window length C swept from 1 to 128. "
        "Top row: mean probes per search falls steeply as the window widens "
        "and then flattens to a floor, with a dash-dot rule giving Adaptive "
        "Search's own measured probe count on that dataset. Bottom row: "
        "guard firings per search over the same sweep, on a linear axis "
        "because the rate reaches exactly zero, falling from more than twenty "
        "firings per query at C = 1 to none.",
    "figure6_worst_case":
        "A horizontal bar chart in three groups, one per window length: "
        "C = 2, C = 3 and C = 4. Each group has one row per dataset. Each row "
        "is a pale bar running the full length of the proved bound for that "
        "window length, with a dark bar drawn over it at the worst single "
        "query's probe count observed. The pale remainder is therefore "
        "guarantee that went unspent. Each group's bound is marked by a "
        "vertical rule labelled with its value: 57, 85 and 113. A dotted "
        "vertical rule at 28 marks the minimax cost of binary search. No dark "
        "bar reaches its bound.",
    "figure7_wall_clock":
        "Two panels, each with one row per dataset. Left: time per search in "
        "nanoseconds, with one marker per method; both binary searches lie to "
        "the left of, that is are faster than, SPC on every dataset. Right: "
        "the per-comparison cost at which SPC overtakes branch-free binary "
        "search, drawn for each dataset as a bracket spanning the last swept "
        "cost at which SPC was behind and the first at which it led, on a "
        "horizontal axis zoomed to the region the brackets occupy and "
        "annotated SPC behind to the left and SPC leads to the right.",
    "figure8_cv_sweep":
        "A single-panel line chart. The horizontal axis is the coefficient of "
        "variation of the key gaps, logarithmic from 0.1 to 10; the vertical "
        "axis is mean probes per search. The SPC curve rises monotonically "
        "with dispersion from about two probes to about fifteen. Binary "
        "search, the control, is a flat dotted line at 22.31 probes "
        "throughout. Three labelled vertical rules mark the median local gap "
        "CV of books, wiki\\_ts and fb over 512-key windows.",
    "figure9_block_accesses":
        "Three panels, one per dataset, sharing a horizontal axis of distinct "
        "blocks accessed per search and a single legend above. Each panel has "
        "one row per method, with SPC's row shaded. Along each row are four "
        "joined markers, one per block size, graded from hollow at 64 bytes "
        "to solid at 16 kibibytes, so the row's extent shows how far that "
        "method's block count falls as blocks grow. SPC's markers lie to the "
        "left of every other method's on all three datasets; the counts at a "
        "4 KiB page are quoted in the caption.",
    "figure3_flowchart":
        "A flow diagram of the search in three framed phases. Phase one, "
        "entry and bounds, is a left-to-right chain of five tests, for an "
        "empty array, a single element, a target below the first key, equal "
        "to it, and above the last key, each branching up to a terminal. "
        "Phase two runs right to left: the known bracket is set from the two "
        "endpoint values, a cubic Lagrange polynomial through four anchors "
        "gives the first index, then the interval, the cycle counter and the "
        "checkpoint width are initialised. Phase three is the probe loop. Its "
        "spine descends through the loop test, one heavily outlined probe box "
        "marking the only array access, an equality test, the narrowing step "
        "that also keeps the probed bound, an emptiness test and the cycle "
        "counter. At the counter the diagram splits. A shaded checkpoint "
        "region measures the window's reduction against the previous "
        "checkpoint and compares it with rho. Failing that test crosses into "
        "a second, double-ruled region where the corrective probe bisects, "
        "the checkpoint advances to the width that bisection guarantees, and "
        "the counter resets, after which a heavy dashed edge returns to the "
        "loop test with the prediction step skipped. Passing it, or not "
        "reaching a checkpoint at all, enters the predict region, where the "
        "slope is the secant through the last two probes or the bracket, a "
        "clamped step is taken from the current probe, and a heavy solid edge "
        "carries the search back to the loop test. A legend along the foot "
        "names the line and shape conventions.",
}


def _strip_alt(tex):
    """Remove graphicx's `alt=` key from every \\includegraphics.

    pandoc writes the alt text (which is now the caption, item B4) into the
    key as well as into \\caption, and it transliterates badly on the way --
    `$\\lg\\lg n$` arrives as `\\textbackslash lg\\textbackslash lg n`. Two
    descriptions of one image, one of them mangled, is worse than one; the
    \\Description below is the ACM mechanism and is the one that stays.

    The value cannot be matched with a non-greedy pattern: it contains braces
    of its own, from both pandoc's escaping (`{[}12{]}`) and superscripts, so
    the closing brace is found by balancing.
    """
    out, n = [], 0
    i = 0
    while True:
        j = tex.find("alt={", i)
        if j < 0:
            out.append(tex[i:])
            break
        start = j - 1 if tex[j - 1] == "," else j
        depth, k = 0, j + 4
        while k < len(tex):
            if tex[k] == "{":
                depth += 1
            elif tex[k] == "}":
                depth -= 1
                if depth == 0:
                    break
            k += 1
        out.append(tex[i:start])
        i = k + 1
        n += 1
    print(f"  stripped {n} pandoc alt= key(s) from \\includegraphics")
    return "".join(out)


#  Every figure gets [htbp] unless it is named here. The flowchart is the one
#  exception and needs to be: it is 391 pt tall against 392 pt wide, so with
#  its caption it comes to about 0.7 of acmsmall's text height, which is
#  exactly LaTeX's default \topfraction. On 2026-12-12 that put it two pages
#  past the Algorithm 1 listing it explains and one page into Section 4, which
#  defeats the reason it was moved out of the appendix. The `!` tells LaTeX to
#  ignore \topfraction and \textfraction for this float alone, so it tops the
#  nearest page that will take it instead of waiting for a float page.
#  build_print.py raises \topfraction to 0.85 globally and does not need this.
PLACEMENT = {
    "figure3_flowchart": "!t",
}


def defigure(tex):
    """Give every pandoc figure a placement specifier and a \\Description."""
    tex = _strip_alt(tex)
    seen = []

    def one(m):
        body = m.group(1)
        im = re.search(r"\\includegraphics\[[^\]]*\]\{figures/([A-Za-z0-9_]+)\."
                       r"(?:pdf|png)\}", body)
        if not im:
            sys.exit("a figure float carries no figures/ image:\n" + body)
        stem = im.group(1)
        if stem not in FIGURE_DESCRIPTIONS:
            sys.exit(f"no \\Description for figures/{stem}: add one to "
                     "FIGURE_DESCRIPTIONS in this script. ACM requires one "
                     "per figure (item B4).")
        seen.append(stem)
        desc = "\\Description{%s}\n" % FIGURE_DESCRIPTIONS[stem]
        # Before the \caption, so that the description reads as part of the
        # image rather than of the numbered caption.
        body = body.replace("\\caption{", desc + "\\caption{", 1)
        return "\\begin{figure}[%s]" % PLACEMENT.get(stem, "htbp") + body + \
               "\\end{figure}"

    out, n = re.subn(r"\\begin\{figure\}(.*?)\\end\{figure\}", one, tex,
                     flags=re.S)
    unused = set(FIGURE_DESCRIPTIONS) - set(seen)
    if unused:
        sys.exit("FIGURE_DESCRIPTIONS has entries for figures the manuscript "
                 "does not include: " + ", ".join(sorted(unused)))
    if len(seen) != len(set(seen)):
        sys.exit("the same figure file is included twice: " + ", ".join(seen))
    print(f"  gave {n} figure float(s) a \\Description, in document order: "
          + ", ".join(seen))
    return out


def author_block(name, f):
    """One acmart \\author/\\orcid/\\affiliation/\\email group.

    \\orcid goes directly after \\author, which is where acmart's own samples
    put it. It is emitted only when the front matter carries a real iD: TALG
    requires one per submitting author, but a \\orcid{ORCID-REQUIRED} would
    typeset the placeholder into the PDF as though it were an identifier.
    """
    orcid = (f"\\orcid{{{f['orcid']}}}\n"
             if f.get("orcid") and not f["orcid"].startswith("ORCID-REQUIRED")
             else "")
    return (f"\\author{{{name}}}\n"
            f"{orcid}"
            f"\\affiliation{{%\n"
            f"  \\institution{{{f['institution']}}}\n"
            f"  \\city{{{f['city']}}}\n"
            f"  \\country{{{f['country']}}}}}\n"
            f"\\email{{{f['email']}}}")


def main():
    for t in ("pandoc", "xelatex"):
        need(t)
    if not os.path.exists(SRC):
        sys.exit(f"{SRC} missing; run scripts/build_references.py first")

    # This script reads the GENERATED journal-submission.md, never journal.md.
    # So running it alone after editing the manuscript builds the OLD prose and
    # still reports "N pages, 0 LaTeX errors" -- a clean build of stale text.
    # That really happened on 2026-12-05 (revision item X20): Section 7.4 was
    # rewritten, this script was run by itself, and every retired figure was
    # still in the PDF's text layer. Refuse the build instead of lying about it.
    # scripts/generate_pdf.sh already chains the two in order.
    src_md = os.path.join(ROOT, "journal.md")
    if os.path.exists(src_md) and os.path.getmtime(src_md) > os.path.getmtime(SRC):
        if os.environ.get("ACMART_ALLOW_STALE") != "1":
            sys.exit(
                "journal.md is NEWER than journal-submission.md, which is what "
                "this script actually reads.\n"
                "Building now would silently produce a clean-looking PDF of the "
                "PREVIOUS prose.\n"
                "Run:  python3 scripts/build_references.py   (then re-run this)\n"
                "or:   bash scripts/generate_pdf.sh          (runs both in order)\n"
                "Set ACMART_ALLOW_STALE=1 only if you deliberately want the "
                "stale copy."
            )
        print("  WARNING: journal-submission.md is stale; ACMART_ALLOW_STALE=1 "
              "is set, so the PREVIOUS prose is being built.")

    raw = open(SRC).read()

    # U+2061 FUNCTION APPLICATION is invisible, carries no meaning here, and
    # has no glyph in any font -- it only produces a missing-character warning.
    raw = raw.replace("⁡", "")

    ym = re.match(r"^---\n(.*?)\n---\n", raw, re.S)
    if not ym:
        sys.exit("no YAML front matter in journal-submission.md")
    meta = dict(re.findall(r'^(\w+):\s*"?([^"\n]+)"?\s*$', ym.group(1), re.M))
    # Affiliation comes from journal.md's front matter, not from this script.
    # ACM requires \institution and \country at minimum; \department is
    # optional and is deliberately omitted rather than guessed.
    need_meta = ("title", "author", "institution", "city", "country", "email")
    missing = [k for k in need_meta if not meta.get(k)]
    if missing:
        sys.exit(f"journal.md front matter is missing {missing}. Add them "
                 "there rather than hardcoding an affiliation here.")
    title = meta["title"]

    # Authors are numbered in the front matter: author, author2, author3...
    # LISTED ORDER IS PUBLISHED ORDER -- ACM applies no alphabetisation -- so
    # the order in journal.md is a deliberate statement, not a detail.
    authors = []
    for n in ("", "2", "3", "4"):
        if not meta.get("author" + n):
            continue
        fields = {k: meta.get(k + n) for k in
                  ("institution", "city", "country", "email")}
        absent = [k for k, v in fields.items() if not v]
        if absent:
            sys.exit(f"author{n or ' 1'} is listed but missing {absent} in "
                     "journal.md front matter")
        # ORCID is optional to the BUILD and mandatory to the SUBMISSION, so a
        # missing one warns rather than failing -- a draft must still compile.
        fields["orcid"] = meta.get("orcid" + n)
        authors.append((meta["author" + n], fields))
    author_tex = "\n\n".join(author_block(a, f) for a, f in authors)
    for a, f in authors:
        if f["email"].startswith("EMAIL-REQUIRED"):
            print(f"  WARNING: {a} has no email address. ACM requires one per "
                  "author; set it in journal.md front matter before submitting.")
        if not f["orcid"] or f["orcid"].startswith("ORCID-REQUIRED"):
            print(f"  WARNING: {a} has no ORCID iD. TALG requires one from "
                  "every submitting author at submission time (revision item "
                  "B14); register free at https://orcid.org and set it in "
                  "journal.md front matter.")

    abstract = strip_comments(section(raw, "Abstract")).strip()
    keywords = strip_comments(section(raw, "Keywords")).strip()
    # The Keywords block is followed by a '---' horizontal rule before
    # '# Introduction'; section() captures up to the next heading, so strip it
    # or it renders as a trailing em-dash on the ACM keywords line.
    keywords = re.sub(r"^-{3,}\s*$", "", keywords, flags=re.M)
    keywords = " ".join(keywords.split()).rstrip(". ")

    # The body is everything from the first numbered section onward. The
    # CCS block is deliberately not carried across: acmart wants the CCSXML +
    # \ccsdesc form from ACM's own tool, which is emitted verbatim below.
    # journal.md's bullet list is the human-readable copy of the same three.
    i = raw.index("\n# Introduction")
    body_md = raw[i:]

    body = pandoc_fragment(body_md, ("--number-sections", "--top-level-division=section"))
    abstract_tex = pandoc_fragment(abstract)

    body = delongtable(body)
    body = defigure(body)

    if not os.path.exists(MATHS_PREAMBLE):
        sys.exit(f"{MATHS_PREAMBLE} missing. It carries the theorem "
                 "environments journal.md opens with \\lemmaopen etc.; "
                 "without it the build fails on the first one.")
    maths = open(MATHS_PREAMBLE).read()

    tex = f"""% GENERATED by scripts/build_acmart.py -- do not edit.
% Source of truth is journal.md; regenerate with: bash scripts/generate_pdf.sh acmart
\\documentclass[{DOCOPTS}]{{acmart}}

\\acmJournal{{TALG}}
\\acmYear{{2026}}
\\copyrightyear{{2026}}
\\setcopyright{{none}}
\\acmDOI{{}}
% printacmref MUST stay true: TALG's author guidelines require the ACM
% Reference Format block on every article over one page, and acmart itself
% emits "ACM reference format is mandatory for papers over one page" when it
% is false. It was false until 2026-11-27, which the class had been warning
% about in every build log. The volume/number/DOI it prints are placeholders
% until acceptance -- that is item B13, not a reason to suppress the block.
\\settopmatter{{printacmref=true, printfolios=true}}
{UNICODE_FIXES}
\\usepackage{{graphicx}}
\\usepackage{{booktabs}}
\\usepackage{{longtable}}
\\usepackage{{array}}
\\usepackage{{calc}}
% Long DOI URLs in the ACM Reference Format list have no break points and
% overflow the column by up to 112 pt. xurl permits a break anywhere in a URL.
\\usepackage{{xurl}}
% Long \\texttt{{}} identifiers (family-comparison-median, worst-case-verify)
% cannot hyphenate and overflow acmsmall's 395 pt column. emergencystretch
% lets TeX relax interword space as a last resort instead of overflowing;
% hyphenat's htt option allows a break inside the monospace token itself.
\\usepackage[htt]{{hyphenat}}
\\setlength{{\\emergencystretch}}{{3em}}

% Pandoc emits these helpers but defines them in ITS OWN template, which we
% are replacing with acmart's. Without them the build dies on the first
% bullet list (\\tightlist) or the first table (\\real).
\\providecommand{{\\tightlist}}{{%
  \\setlength{{\\itemsep}}{{0pt}}\\setlength{{\\parskip}}{{0pt}}}}
\\providecommand{{\\passthrough}}[1]{{#1}}
\\providecommand{{\\pandocbounded}}[1]{{#1}}

{maths}
\\begin{{document}}

\\title{{{title}}}

% Authors and affiliations are read from journal.md's front matter, in the
% order listed there. \\department is omitted deliberately: it is optional in
% acmart and was not stated by the authors.
{author_tex}

\\begin{{abstract}}
{abstract_tex}
\\end{{abstract}}

% CCS CONCEPTS -- generated 2026-11-25 from ACM's official tool
% (https://dl.acm.org/ccs) and verified against ACM's authoritative taxonomy
% dump, dl.acm.org/pb-assets/dl_ccs/acm_ccs2012-1626988337597.xml: all three
% dotted concept_ids resolve, every level of each path exists, and the
% concept_desc root~leaf labels match the taxonomy exactly. The \\ccsdesc
% weights match <concept_significance> (500 high / 300 medium / 100 low).
% DO NOT hand-edit the ids -- regenerate from the tool if concepts change.
\\begin{{CCSXML}}
<ccs2012>
   <concept>
       <concept_id>10003752.10003809.10010031.10010033</concept_id>
       <concept_desc>Theory of computation~Sorting and searching</concept_desc>
       <concept_significance>500</concept_significance>
       </concept>
   <concept>
       <concept_id>10002951.10002952.10002971.10003450.10010829</concept_id>
       <concept_desc>Information systems~Point lookups</concept_desc>
       <concept_significance>300</concept_significance>
       </concept>
   <concept>
       <concept_id>10002944.10011123.10011674</concept_id>
       <concept_desc>General and reference~Performance</concept_desc>
       <concept_significance>100</concept_significance>
       </concept>
 </ccs2012>
\\end{{CCSXML}}

\\ccsdesc[500]{{Theory of computation~Sorting and searching}}
\\ccsdesc[300]{{Information systems~Point lookups}}
\\ccsdesc[100]{{General and reference~Performance}}

\\keywords{{{keywords}}}

\\maketitle

{body}

\\end{{document}}
"""
    open(TEX, "w").write(tex)
    print(f"wrote {os.path.basename(TEX)} ({DOCOPTS})")

    for pass_no in (1, 2):
        r = subprocess.run(
            ["xelatex", "-interaction=nonstopmode", "-halt-on-error",
             os.path.basename(TEX)],
            cwd=ROOT, capture_output=True, text=True)
        if r.returncode != 0:
            tail = "\n".join(r.stdout.splitlines()[-40:])
            sys.exit(f"xelatex pass {pass_no} failed:\n{tail}")

    log = open(os.path.join(ROOT, "journal-acmart.log"),
               errors="ignore").read()
    missing = sorted(set(re.findall(r"Missing character: There is no (.) ", log)))
    if missing:
        print(f"  WARNING: glyphs absent from the ACM fonts: {missing} "
              "-- add them to UNICODE_FIXES")

    pages = re.search(r"Output written on .*?\((\d+) pages", log)
    print(f"built {os.path.basename(PDF)}"
          + (f", {pages.group(1)} pages" if pages else ""))


if __name__ == "__main__":
    main()
