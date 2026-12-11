#!/usr/bin/env python3
"""Build the ACM Reference Format list for journal.md from references.bib.

RETARGETED 2026-11-13 from IEEE to ACM. The venue changed to an ACM
Transactions, so the reference list is now emitted in ACM Reference Format:
full given names, the year immediately after the authors, journal volume and
number as "Vol, No (Month Year), pages" -- or "Vol, No, Article N (Month
Year), N pages" where the publisher numbers articles instead of paginating
them -- and the DOI as a resolver URL. The
IEEE formatter is kept below as `ieee_entry` in case the target changes back;
`STYLE` selects which one runs.

WHY THIS IS A SCRIPT AND NOT A HAND-TYPED LIST.
Both styles number references by order of first appearance in the text.
Inserting a single citation renumbers everything after it, so a hand-maintained
list is wrong the moment the paper is edited. journal.md therefore keeps
citations as [@bibkey] -- stable, greppable, and checkable against the .bib --
and this script derives the numbering.

It does two things:

  1. Rewrites the "## References" section of journal.md in place with the
     IEEE-formatted, first-appearance-ordered list.
  2. Emits journal-submission.md, a copy with every [@bibkey] replaced by its
     bracketed number, which is the form to hand to pandoc.

references.bib is publisher-pasted and is NEVER modified by this script; it is
opened read-only.

Usage:  python3 scripts/build_references.py [--check]
        --check exits non-zero if anything is unresolved or uncited, and
        writes nothing. Use it before a build.
"""

from __future__ import annotations

import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BIB = ROOT / "litreview" / "handoff" / "references.bib"
PAPER = ROOT / "journal.md"
OUT = ROOT / "journal-submission.md"

MONTHS = {
    "jan": "Jan.", "feb": "Feb.", "mar": "Mar.", "apr": "Apr.",
    "may": "May", "jun": "Jun.", "jul": "Jul.", "aug": "Aug.",
    "sep": "Sep.", "sept": "Sep.", "oct": "Oct.", "nov": "Nov.",
    "dec": "Dec.",
}


# Macros that carry meaning in a title and must survive as words. Deleting
# them silently corrupts titles: Willard's "...in $\log \log N$ Time" became
# "...in $N$ Time" before these were whitelisted.
KEEP_MACROS = {
    "log", "ln", "lg", "exp", "min", "max", "sqrt", "log2",
    "Theta", "Omega", "alpha", "beta", "rho", "kappa", "sigma", "mu", "epsilon",
}


# BibTeX accent macros, resolved to the character they stand for BEFORE macros
# are stripped. Without this the generic stripper deletes the accent command
# and keeps the bare letter, so the two Patrascu entries printed "Mihai
# Patrascu" in the reference list while the body text said "Pătrașcu" --
# the kind of author-name defect ACM Reference Format should not carry. Keyed
# by (macro, letter) so both brace spellings, {\u a} and \u{a}, resolve.
ACCENTS = {
    ("u", "a"): "ă", ("v", "a"): "ă", ("c", "s"): "ș", ("c", "t"): "ț",
    ("v", "s"): "š", ("v", "c"): "č", ("v", "z"): "ž", ("c", "c"): "ç",
    ("'", "a"): "á", ("'", "e"): "é", ("'", "i"): "í", ("'", "o"): "ó",
    ("'", "u"): "ú", ('"', "a"): "ä", ('"', "o"): "ö", ('"', "u"): "ü",
    ("`", "a"): "à", ("`", "e"): "è", ("^", "a"): "â", ("^", "e"): "ê",
    ("~", "n"): "ñ", ("=", "a"): "ā",
}


def _deaccent(s: str) -> str:
    """Resolve BibTeX accent macros to real characters.

    A pair not in the table is left EXACTLY as it was found. The accent
    commands are single letters, so a greedy reading of this pattern also
    matches the head of an ordinary macro -- `\\log N` reads as `\\l` + `o` --
    and rewriting those would corrupt the titles KEEP_MACROS exists to
    protect.
    """
    def sub(m):
        return ACCENTS.get((m.group(1), m.group(2).lower()), m.group(0))
    # {\u a}, {\u{a}}, \u{a}, \u a, and the same with ' " ` ^ ~ = as the macro.
    s = re.sub(r"\{?\\([uvc]|['\"`^~=])\s*\{?([a-zA-Z])\}?\}?", sub, s)
    # Named letters, which are whole macros rather than accents. The negative
    # lookahead keeps \l from eating the head of \log.
    for mac, ch in (("AA", "Å"), ("aa", "å"), ("ss", "ß"), ("AE", "Æ"),
                    ("ae", "æ"), ("OE", "Œ"), ("oe", "œ"), ("O", "Ø"),
                    ("o", "ø"), ("L", "Ł"), ("l", "ł")):
        s = re.sub(r"\{?\\" + mac + r"\}?(?![a-zA-Z])", ch, s)
    return s


def strip_braces(s: str) -> str:
    """Flatten a BibTeX field value to plain text."""
    s = s.replace("\\&", "&").replace("\\%", "%").replace("\\$", "$")
    s = _deaccent(s)
    # Keep meaningful macros as words, then drop formatting macros entirely.
    s = re.sub(r"\\([a-zA-Z]+)\s*",
               lambda m: m.group(1) + " " if m.group(1) in KEEP_MACROS else "", s)
    s = s.replace("{", "").replace("}", "").replace("\\", "").replace("$", "")
    return re.sub(r"\s+", " ", s).strip()


def clean_doi(doi: str) -> str:
    """Strip resolver prefixes so the DOI prints bare, as IEEE style wants."""
    return re.sub(r"^(https?://(dx\.)?doi\.org/|doi:\s*)", "", doi.strip(),
                  flags=re.I)


def split_entries(text: str) -> list[tuple[str, str, str]]:
    """Yield (entry_type, key, body) for each @entry in the bib, brace-matched.

    Brace matching MUST start at the entry's own opening '{'. Starting it after
    the key's trailing comma instead makes the first field's closing brace look
    like the end of the entry, truncating every entry to one field.
    """
    out = []
    for m in re.finditer(r"@([A-Za-z]+)\s*\{", text):
        etype = m.group(1).lower()
        start = m.end() - 1                      # index of the entry's '{'
        depth, i = 0, start
        while i < len(text):
            if text[i] == "{":
                depth += 1
            elif text[i] == "}":
                depth -= 1
                if depth == 0:
                    break
            i += 1
        inner = text[start + 1:i]
        km = re.match(r"\s*([^,]+?)\s*,", inner)
        if not km:
            continue
        out.append((etype, km.group(1).strip(), inner[km.end():]))
    return out


def parse_fields(body: str) -> dict[str, str]:
    """Extract field = {...} / "..." / bareword pairs from an entry body."""
    fields: dict[str, str] = {}
    i = 0
    pat = re.compile(r"([A-Za-z][A-Za-z0-9_-]*)\s*=\s*")
    while i < len(body):
        m = pat.search(body, i)
        if not m:
            break
        name, j = m.group(1).lower(), m.end()
        if j >= len(body):
            break
        if body[j] == "{":
            depth, k = 0, j
            while k < len(body):
                if body[k] == "{":
                    depth += 1
                elif body[k] == "}":
                    depth -= 1
                    if depth == 0:
                        break
                k += 1
            raw, i = body[j + 1:k], k + 1
        elif body[j] == '"':
            k = j + 1
            while k < len(body) and body[k] != '"':
                k += 1
            raw, i = body[j + 1:k], k + 1
        else:
            k = j
            while k < len(body) and body[k] not in ",\n":
                k += 1
            raw, i = body[j:k], k
        if name not in fields:
            fields[name] = raw.strip()
    return fields


def ieee_author(raw: str) -> str:
    """Format a BibTeX author list in IEEE style: 'A. B. Surname, C. Surname'."""
    raw = strip_braces(raw.replace("\n", " "))
    people = [p.strip() for p in re.split(r"\s+and\s+", raw) if p.strip()]
    names = []
    for p in people:
        if "," in p:
            last, first = (x.strip() for x in p.split(",", 1))
        else:
            parts = p.split()
            last, first = (parts[-1], " ".join(parts[:-1])) if len(parts) > 1 else (p, "")
        initials = " ".join(
            f"{w[0]}." for w in re.split(r"[\s.\-]+", first) if w and w[0].isalpha()
        )
        names.append(f"{initials} {last}".strip())
    if not names:
        return ""
    if len(names) == 1:
        return names[0]
    if len(names) == 2:
        return f"{names[0]} and {names[1]}"
    return ", ".join(names[:-1]) + f", and {names[-1]}"


def page_range(raw: str, dash: str) -> str:
    """A page range with every separator spelling normalised to one dash.

    references.bib is publisher-pasted and is never edited, so it carries the
    separator each publisher happened to use: `550--553` (BibTeX), `550–553`
    (already an en dash), and `1072-1079` (a plain hyphen). Printed as pasted
    that put eight hyphen ranges beside twenty-one en-dash ones in the same
    reference list (item F7). Only a separator BETWEEN the two halves is
    rewritten, so `5--es` keeps its form and the single-page `103719` and the
    dotted article number `1.3` are left alone.
    """
    s = strip_braces(raw)
    return re.sub(r"\s*(?:--+|[-‒–—−])\s*", dash, s)


def article_no(f: dict[str, str]) -> str:
    """The article number, under whichever of three field names carries it.

    ACM-native and MDPI entries number the article instead of paginating it,
    and spell the field differently: `articleno` (ACM's own .bib export),
    `article-number` (MDPI's ARTICLE-NUMBER, which parse_fields lowercases)
    and `eid`. Reading only `pages` dropped all three, which cost those
    references their only locator -- [27] RadixSpline ended at its publisher,
    and [14] and [30] at their DOI (item F7).
    """
    return strip_braces(
        f.get("articleno") or f.get("article-number") or f.get("eid") or ""
    )


def ieee_entry(etype: str, f: dict[str, str]) -> str:
    """Render one reference in IEEE style."""
    author = ieee_author(f.get("author", ""))
    title = strip_braces(f.get("title", ""))
    year = strip_braces(f.get("year", ""))
    mkey = strip_braces(f.get("month", "")).lower()[:4].rstrip(".")
    month = MONTHS.get(mkey, "")
    vol = strip_braces(f.get("volume", ""))
    num = strip_braces(f.get("number", ""))
    pages = page_range(f.get("pages", ""), "-")
    # IEEE spells an article-numbered work "Art. no. 5", not "pp. ...", so this
    # formatter does not reuse locator(); only the dash rule is shared.
    artno = article_no(f)
    doi = clean_doi(strip_braces(f.get("doi", "")))
    venue = strip_braces(
        f.get("journal") or f.get("booktitle") or f.get("journaltitle") or ""
    )
    publisher = strip_braces(f.get("publisher", ""))

    bits = [f"{author}," if author else "", f'"{title},"' if title else ""]
    if etype in ("inproceedings", "conference"):
        if venue:
            bits.append(f"in *{venue}*,")
    elif etype in ("inbook", "incollection"):
        if venue:
            bits.append(f"in *{venue}*,")
        if publisher:
            bits.append(f"{publisher},")
    elif venue:
        bits.append(f"*{venue}*,")

    if vol:
        bits.append(f"vol. {vol},")
    if num:
        bits.append(f"no. {num},")
    if pages:
        bits.append(f"pp. {pages},")
    elif artno:
        bits.append(f"Art. no. {artno},")
    if month:
        bits.append(month)
    if year:
        bits.append(f"{year}.")
    out = re.sub(r"\s+", " ", " ".join(b for b in bits if b)).replace(" ,", ",").strip()
    if not out.endswith("."):
        out += "."
    if doi:
        out += f" doi: {doi}."
    return out


ACM_MONTHS = {
    "jan": "January", "feb": "February", "mar": "March", "apr": "April",
    "may": "May", "jun": "June", "jul": "July", "aug": "August",
    "sep": "September", "sept": "September", "oct": "October",
    "nov": "November", "dec": "December",
}


def acm_author(raw: str) -> str:
    """Format an author list in ACM style: full given names, serial comma.

    ACM prints 'Gaston H. Gonnet, Lawrence D. Rogers, and J. Alan George' --
    given names in full, NOT initialised as IEEE does. Only abbreviate what the
    .bib already abbreviates.
    """
    raw = strip_braces(raw.replace("\n", " "))
    people = [p.strip() for p in re.split(r"\s+and\s+", raw) if p.strip()]
    names = []
    for p in people:
        if "," in p:
            last, first = (x.strip() for x in p.split(",", 1))
            names.append(f"{first} {last}".strip())
        else:
            names.append(p)
    if not names:
        return ""
    if len(names) == 1:
        return names[0]
    if len(names) == 2:
        return f"{names[0]} and {names[1]}"
    return ", ".join(names[:-1]) + f", and {names[-1]}"


def acm_entry(etype: str, f: dict[str, str]) -> str:
    """Render one reference in ACM Reference Format."""
    author = acm_author(f.get("author", ""))
    title = strip_braces(f.get("title", "")).rstrip(".")
    year = strip_braces(f.get("year", ""))
    mkey = strip_braces(f.get("month", "")).lower()[:4].rstrip(".")
    month = ACM_MONTHS.get(mkey, "")
    vol = strip_braces(f.get("volume", ""))
    num = strip_braces(f.get("number", ""))
    pages = page_range(f.get("pages", ""), "–")
    art = article_no(f)
    numpages = strip_braces(f.get("numpages", ""))
    doi = clean_doi(strip_braces(f.get("doi", "")))
    venue = strip_braces(
        f.get("journal") or f.get("booktitle") or f.get("journaltitle") or ""
    )
    publisher = strip_braces(f.get("publisher", ""))

    out = []
    if author:
        out.append(f"{author}.")
    if year:
        out.append(f"{year}.")
    if title:
        out.append(f"{title}.")

    if etype in ("inproceedings", "conference", "inbook", "incollection"):
        if venue:
            out.append(f"In {venue}.")
        if publisher:
            out.append(f"{publisher},")
        if pages:
            out.append(f"{pages}.")
        elif art:
            # An article-numbered proceedings paper: "Article 5, 5 pages."
            out.append(f"Article {art}"
                       + (f", {numpages} pages." if numpages else "."))
    else:
        # Journal article: "Venue Vol, No, Article N (Month Year), pages."
        # ACM Reference Format puts an article number with the volume and
        # number, before the parenthesised date, and its page count after it;
        # a page range goes after the date instead. Both shapes are in this
        # .bib -- [30] is Article 1.3, 39 pages and [14] is Article 1394.
        tail = venue
        if vol:
            tail += f" {vol}"
            if num:
                tail += f", {num}"
        if art:
            tail += f", Article {art}"
        paren = " ".join(x for x in (month, year) if x)
        if paren:
            tail += f" ({paren})"
        if pages:
            tail += f", {pages}"
        elif art and numpages:
            tail += f", {numpages} pages"
        if tail:
            out.append(tail.strip() + ".")

    s = re.sub(r"\s+", " ", " ".join(out)).replace(" ,", ",").strip()
    s = re.sub(r"\.\.+$", ".", s)
    if doi:
        s += f" https://doi.org/{doi}"
    return s


# Which formatter main() uses. "acm" for the current ACM Transactions target;
# "ieee" restores the previous IEEE Trans. Computers formatting.
STYLE = "acm"
FORMATTERS = {"acm": acm_entry, "ieee": ieee_entry}
STYLE_LABEL = {"acm": "ACM Reference Format", "ieee": "IEEE style"}


def main() -> int:
    check_only = "--check" in sys.argv
    bib_text = BIB.read_text(encoding="utf-8")
    paper = PAPER.read_text(encoding="utf-8")

    entries = {k: (t, parse_fields(b)) for t, k, b in split_entries(bib_text)}

    # First-appearance order, ignoring the convention example in the header.
    order, seen = [], set()
    for m in re.finditer(r"\[@([^\]]+)\]", paper):
        key = m.group(1).strip()
        if key == "bibkey" or key in seen:
            continue
        seen.add(key)
        order.append(key)

    unresolved = [k for k in order if k not in entries]
    uncited = [k for k in entries if k not in seen]

    print(f"bib entries : {len(entries)}")
    print(f"cited       : {len(order)}")
    print(f"unresolved  : {unresolved or 'none'}")
    print(f"uncited     : {uncited or 'none'}")

    if unresolved:
        print("ERROR: citation keys with no bib entry; refusing to write.",
              file=sys.stderr)
        return 1
    if check_only:
        return 1 if uncited else 0

    numbers = {k: i + 1 for i, k in enumerate(order)}
    render = FORMATTERS[STYLE]
    body = "\n".join(
        f"[{numbers[k]}] {render(entries[k][0], entries[k][1])}  " for k in order
    )

    refs = (
        "# References {.unnumbered}\n\n"
        "<!-- GENERATED by scripts/build_references.py -- do not hand-edit.\n"
        f"     Numbered by order of first appearance, in {STYLE_LABEL[STYLE]}.\n"
        "     Regenerate after any citation change:\n"
        "     python3 scripts/build_references.py -->\n\n"
        f"{body}\n"
    )

    # The reference list is regenerated in place. It used to be replaced to END
    # OF FILE, which was safe only while nothing followed it -- then revision
    # item A1 added an appendix after it (ACM puts appendices after the
    # bibliography) and that rule would have DELETED the appendix on the next
    # run, silently. So the replacement now stops at the \appendix marker, and
    # the post-condition below refuses to write if anything that was after the
    # references went missing. Do not relax either half.
    APPENDIX = "\n\\appendix\n"
    had_appendix = APPENDIX in paper
    new_paper = re.sub(r"# References \{\.unnumbered\}\n.*?(?=" + re.escape(APPENDIX) + r"|\Z)",
                       refs + "\n", paper, flags=re.S)
    if had_appendix and APPENDIX not in new_paper:
        print("ERROR: the appendix was lost while rewriting the references; "
              "refusing to write. The replacement regex and the \\appendix "
              "marker have drifted apart.", file=sys.stderr)
        return 1
    if had_appendix:
        tail = new_paper.split(APPENDIX, 1)[1]
        if "{#app:provenance}" not in tail:
            print("ERROR: the appendix survived but its provenance heading did "
                  "not; refusing to write.", file=sys.stderr)
            return 1
    PAPER.write_text(new_paper, encoding="utf-8")

    sub = new_paper
    for k, n in numbers.items():
        sub = sub.replace(f"[@{k}]", f"[{n}]")

    # Hand LaTeX the VECTOR figures. journal.md references .png so that it
    # previews as markdown, but embedding those rasters produced a PDF that
    # hung readers: seven ~4.5-megapixel images at 425-525 ppi, each with an
    # alpha soft mask to composite. The .pdf figures are vector, ~50 KB each,
    # and render instantly.
    #
    # The pattern matches the PATH ONLY, not `![](`. Since B4 (2026-12-02) the
    # alt text carries the whole caption, so an alt-anchored pattern silently
    # matches nothing -- and the captions contain `[n]` citations, so no
    # bracket-counting pattern over the alt text is safe either.
    sub, nfig = re.subn(r"\(figures/([^)\s]+?)\.png\)", r"(figures/\1.pdf)", sub)

    OUT.write_text(sub, encoding="utf-8")
    print(f"figures      : {nfig} .png references rewritten to vector .pdf")

    print(f"wrote {len(order)} references into {PAPER.name}")
    print(f"wrote {OUT.name} with numeric citations")
    return 0


if __name__ == "__main__":
    sys.exit(main())
