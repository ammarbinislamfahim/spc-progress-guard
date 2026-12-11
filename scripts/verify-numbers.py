#!/usr/bin/env python3
"""Revision item F2: number-by-number re-verification of journal.md.

WHAT THIS IS FOR
----------------
The project rule is that a number is quotable only if the authoritative index
`results/README.md` lists it. This script finds every measurement-shaped
numeral in the manuscript and reports the ones that index does not contain, so
that each can be classified by hand as

    * a measurement that must be indexed or re-sourced   <- a real gap
    * an analytic value (a bound, an equation constant, lg lg n)
    * a figure reproduced from a cited paper, not from our runs
    * arithmetic the reader is meant to do (a ratio of two printed cells)

It CANNOT decide which of those a numeral is, and it must not be read as if it
could: its output is a worklist, not a verdict. Every exclusion below is an
exclusion of something that is *not a measurement of ours*, never of something
merely inconvenient.

WHAT IS COUNTED AS MEASUREMENT-SHAPED
-------------------------------------
    1.52x / 2.33x        ratios
    11.59 / 0.0185       any decimal
    199,999,991 / 50000  integers of four digits or more

Plain small integers are excluded: at one or two digits they are overwhelmingly
section numbers, probe budgets, C values, years in prose and list indices, and
including them buries the real gaps. The bounds (28, 56, 57, 84, 85) are
analytic and are checked by `completeness-correctness`, not by the index.

WHAT IS STRIPPED BEFORE SCANNING, AND WHY
-----------------------------------------
    HTML comments        editorial notes; never reach the PDF
    citation keys        @10.1145/359545.359557 is a DOI, not a number
    \\ref{} \\label{}      cross-references
    Section/Table/Figure/Theorem/Lemma/Algorithm/Appendix N.M  pointers
    \\eqref{} and (7)     equation numbers
    page ranges in the  reference list (the References section is skipped)

TABLE CELLS ARE NOT EXPECTED TO BE IN THE INDEX, AND --prose IS THE REAL CHECK
------------------------------------------------------------------------------
One table is drawn from one file, and the appendix `tab:provenance` maps every
table to that file and to the `make` target that writes it. A fourteen-row
wall-clock table is therefore sourced by naming its file, not by copying 39
cells into the index: copying them would create the second competing numbers
file the project deleted once already. What the index must contain is every
figure quoted in PROSE or in a caption, because those are the ones a reader
cannot locate by looking up one table. `--prose` drops table rows for that
reason, and its output is the list that should be empty.

Run: python3 scripts/verify-numbers.py            # everything
     python3 scripts/verify-numbers.py --prose    # the check that matters
     python3 scripts/verify-numbers.py --summary  # counts only
"""
import re
import sys

MANUSCRIPT = 'journal.md'
INDEX = 'results/README.md'

POINTER = (r'(?:Section|Sections|Table|Tables|Figure|Figures|Theorem|Lemma|'
           r'Algorithm|Appendix|Contribution|Equation|eq\.|item|Item)\s+'
           r'\\?r?e?f?\{?[A-Za-z:_-]*\}?\s*\(?[\d.]+\)?')


def strip_noise(text: str) -> str:
    text = re.sub(r'<!--.*?-->', ' ', text, flags=re.S)        # editorial
    text = re.sub(r'\[@[^\]]*\]', ' ', text)                   # citations
    text = re.sub(r'@[\w.:/]+', ' ', text)
    text = re.sub(r'\\(?:ref|label|eqref)\{[^}]*\}', ' ', text)
    text = re.sub(r'\{#[^}]*\}', ' ', text)
    text = re.sub(POINTER, ' ', text)
    text = re.sub(r'\\eqref\{[^}]*\}|\(\d{1,2}\)', ' ', text)  # equation nos
    return text


def tokens(text: str):
    pat = r'\d[\d,]*\.\d+x?|\d+x\b|\d[\d,]{3,}'
    for m in re.finditer(pat, text):
        yield m.group(0), m.start()


def norm(tok: str) -> str:
    return tok.replace(',', '').rstrip('x').rstrip('.')


def regions(lines):
    """Map each line number to the nearest preceding table label or heading.

    The index's rule is one source per table, so a worklist grouped by table
    is actionable where a flat list of 240 values is not.
    """
    where, cur = {}, 'front matter'
    for i, ln in enumerate(lines, 1):
        m = re.search(r'\\label\{(tab:[\w-]+)\}', ln)
        if m:
            cur = m.group(1)
        elif ln.startswith('#'):
            cur = ln.lstrip('# ').strip()[:60]
        elif re.match(r'^!\[', ln):
            f = re.search(r'\{#(fig:[\w-]+)\}', ln)
            cur = f.group(1) if f else 'figure caption'
        where[i] = cur
    return where


def main() -> int:
    body = open(MANUSCRIPT).read()
    # The reference list is bibliographic: volumes, pages, years, DOIs.
    cut = body.find('# References')
    refs_start = cut if cut > 0 else len(body)
    lines = body[:refs_start].splitlines()
    region = regions(lines)

    index = open(INDEX).read()
    # The index prints many values as plain integers inside prose, so take
    # every numeral there as available, not only the measurement-shaped ones.
    have = {t.replace(',', '').rstrip('.') for t in
            re.findall(r'\d[\d,]*\.?\d*', index)}
    # The manuscript legitimately rounds: §6.8 quotes 0.857 for the index's
    # 0.8571 and 4.36 for 4.359. A rounding is the same measurement, so a
    # value counts as indexed if any indexed value rounds to it at the number
    # of decimals the manuscript chose. Without this the worklist is swamped
    # by agreements.
    nums = []
    for t in have:
        try:
            nums.append(float(t))
        except ValueError:
            pass

    def rounds_to(tok: str) -> bool:
        try:
            v = float(tok)
        except ValueError:
            return False
        d = len(tok.split('.')[1]) if '.' in tok else 0
        return any(round(x, d) == v for x in nums)

    # Line by line, so that every reported location is the real one. A
    # substring search for a short token lands on the wrong line.
    prose_only = '--prose' in sys.argv
    found = {}
    for i, raw in enumerate(lines, 1):
        if prose_only and raw.lstrip().startswith('|'):
            continue
        # A cross-reference can straddle a line break ("… and Section\n7.4
        # shows"), so the tail of the previous line is prepended before the
        # pointer patterns are stripped. Otherwise 7.4 reads as a measurement.
        prev = lines[i - 2][-14:] if i > 1 else ''
        # Only carry the tail over when it ends in a word: carrying a digit
        # over splits a number across the join ("… 3" + "3.77" -> 3.77) and
        # invents values that are not in the manuscript at all.
        if not (prev.rstrip()[-1:].isalpha()):
            prev = ''
        # Drop the leading fragment of whatever token the 14-character slice
        # cut in half: "4.58 probes on" is the tail of "24.58 probes on", and
        # 4.58 is not a number in the manuscript.
        prev = prev.partition(' ')[2] if ' ' in prev else ''
        joined = strip_noise(prev + ' ' + raw)
        for tok, at in tokens(joined):
            # A DOI or a citation key can also straddle a line break, leaving
            # its tail at the head of this line ("…@doi:10.1137/" then
            # "0723046]"). Those are identifiers, not measurements.
            before = joined[at - 1] if at else ' '
            after = joined[at + len(tok):at + len(tok) + 1]
            if before in '/:.' or after == ']':
                continue
            found.setdefault(norm(tok), (tok, i, raw.strip()))

    misses = [v for k, v in found.items()
              if k not in have and not rounds_to(k)]
    if '--summary' in sys.argv:
        print(f'{len(found)} distinct measurement-shaped values, '
              f'{len(misses)} not in {INDEX}')
        return 0

    print(f'# F2 worklist: {len(misses)} of {len(found)} distinct '
          f'measurement-shaped values are absent from {INDEX}')
    print('# Classify each: real gap / analytic / from a cited paper / '
          'reader arithmetic\n')
    by_region = {}
    for tok, where, ctx in misses:
        by_region.setdefault(region.get(where, '?'), []).append((tok, where))
    for reg in sorted(by_region, key=lambda r: min(w for _, w in by_region[r])):
        vals = sorted(by_region[reg], key=lambda x: x[1])
        print(f'{reg}  ({len(vals)})')
        print('    ' + '  '.join(f'{t}@{w}' for t, w in vals))
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
