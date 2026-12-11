#!/usr/bin/env python3
"""Across-seed dispersion and CI on the matched-bound probe headline. Item X6.

WHY THIS EXISTS
---------------
`family-comparison.txt` is ONE query seed (20261105, which was hardcoded until
Phase 2). The headline it carries -- 1.52x / 1.32x / 1.29x, SPC pure (C=2)
against the stronger matched-bound rival -- is therefore a point estimate with
no stated uncertainty. This script
reads `results/family-comparison-seeds.txt` (five seeds, `reps = 1`) and turns
that point into an interval.

WHAT IT DOES *NOT* DO: it never touches the `ns` column. The seeds run is
unpinned by design -- probe counts are deterministic given a seed and a
dataset, so they need no pinned host, and a nanosecond from that file is not
quotable under any circumstances. If you want a wall-clock dispersion, that is
`dispersion.py` over `family-comparison-ten`.

THE COMPARATOR IS CHOSEN BY THE DATA, NOT HARDCODED
---------------------------------------------------
`results/README.md` defines the matched-bound comparison as bound = 57, and
names IBS on `books`/`fb` and Adaptive Search on `wiki_ts`. Those are the only
two rivals in the table at that bound (AS at 2*28 = 56, IBS at 2*28+1 = 57);
Willard (84) and Santoro & Sidney (84) are looser and ITP/IOBS (29) are
*tighter*, so none of the four is "matched" and none belongs in this pool. The
script therefore takes `min(probes)` over exactly {Adaptive Search 2015,
IBS 2021} per seed and PRINTS WHICH ONE WON, so that if a seed ever flips the
comparator the output says so instead of hiding it inside a mean.

THE INTERVAL, AND WHY IT IS A t INTERVAL ON FIVE SAMPLES
--------------------------------------------------------
Five seeds is a small sample and the script does not pretend otherwise. The
reported 95% interval is `mean +/- t(4, 0.975) * s / sqrt(5)` with
`t(4, 0.975) = 2.776`, the Student-t form, because the normal quantile 1.96
would understate the width by 42% at this sample size. The observed **min and
max are printed alongside it** and are the honest summary to quote if only one
figure can be given: with n = 5 the extremes are known exactly while the CI
rests on a normality assumption that five points cannot test.

Usage:  python3 scripts/seed-ci.py [results/family-comparison-seeds.txt]
"""
import math
import re
import statistics
import sys

T_CRIT_4DF = 2.776            # t(4, 0.975); 5 seeds -> 4 degrees of freedom
HEADLINE = "SPC pure (C=2)"   # the harness labels this row "<-- headline"
MATCHED_BOUND_POOL = ("Adaptive Search 2015", "IBS 2021 (Mohammed)")
DATASETS = ("books", "wiki_ts", "fb")


def parse(path):
    """-> {seed: {dataset: {'probes': {name: v}, 'dist': {name: (mean,p50,p99,max,n)}}}}"""
    text = open(path).read()
    out = {}
    # Sections are delimited by the driver's own "###SEED <n>" marker.
    chunks = re.split(r"^###SEED (\d+)\s*$", text, flags=re.M)[1:]
    for seed, body in zip(chunks[0::2], chunks[1::2]):
        per_ds = {}
        # One dataset per "PREDICTIVE FAMILY -- <ds>" block; the probe table
        # runs to the distribution table, which is a SECOND table in the same
        # block and must be parsed separately or its columns misalign.
        for m in re.finditer(
                r"PREDICTIVE FAMILY -- (\S+).*?\n(.*?)"
                r"(?=PREDICTIVE FAMILY --|\Z)", body, re.S):
            ds, block = m.group(1), m.group(2)
            main, _, dist = block.partition("PROBE DISTRIBUTION PER QUERY")
            per_ds[ds] = {"probes": _probes(main), "dist": _dist(dist)}
        out[seed] = per_ds
    return out


def _strip_bound(tokens):
    """Algorithm name from the name-plus-worst-case field, by TOKEN not regex.

    ⚠ THIS FUNCTION IS WHERE TWO SILENT FAILURES ALREADY HAPPENED, both from
    regex-stripping the joined string, and both of the same shape: a bound form
    that fails to strip leaves the method under a name the comparator pool does
    not match, so the method VANISHES from the pool without any error and a
    weaker rival stands in for it. The first pattern missed `2*28+1 = 57` and
    dropped IBS; the second was greedy across `[\\d*+\\s]` and ate the year out
    of `Adaptive Search 2015 2*28 = 56`, dropping AS and giving `wiki_ts` the
    wrong comparator (1.378x instead of 1.318x). Both looked plausible.

    Tokens are unambiguous where a regex was not, because the bound column has
    exactly three shapes and each is identifiable from the RIGHT end:

      `... = 56` / `... = 57`  an arithmetic bound: the last THREE tokens
      `none / Theta(n)`        unbounded: everything from the `none` token on
      `28`                     a bare bound: the last ONE token

    No algorithm name in this table contains `=` as its own token or the word
    `none`, which is what makes the rules disjoint.
    """
    t = list(tokens)
    low = [x.lower() for x in t]
    if "none" in low:
        t = t[:low.index("none")]
    elif len(t) >= 3 and t[-2] == "=":
        t = t[:-3]
    elif t and re.fullmatch(r"\d+", t[-1]):
        t = t[:-1]
    # The harness annotates its own headline row; that marker is not a name.
    name = " ".join(t)
    return re.sub(r"\s*<--.*$", "", name).strip()


def _probes(block):
    """The `probes` column of the main table, keyed by algorithm name.

    Rows are matched on SHAPE, not on a leading name: result files interleave
    prose with tables (see results/README.md), and a name-prefix match once
    read a section heading as a measurement.
    """
    rows = {}
    for ln in block.split("\n"):
        if not ln.startswith("  ") or ln.startswith("  -"):
            continue
        f = ln.split()
        if len(f) < 7:
            continue
        try:                      # ... probes reads ns vs-best capped wrong
            int(f[-1])            # wrong
            probes = float(f[-6])
            float(f[-5])          # reads
        except ValueError:
            continue
        name = _strip_bound(f[:len(f) - 6])
        rows[name] = probes
    return rows


def _dist(block):
    """The X6 distribution table: mean, p50, p99, max, samples."""
    rows = {}
    for ln in block.split("\n"):
        if not ln.startswith("  ") or ln.startswith("  -"):
            continue
        f = ln.split()
        if len(f) < 6:
            continue
        try:
            vals = (float(f[-5]), float(f[-4]), float(f[-3]),
                    float(f[-2]), int(f[-1]))
        except ValueError:
            continue
        # No bound column in this table, but it DOES repeat the harness's
        # "<-- headline" marker, so the same annotation strip is needed or the
        # headline row is keyed under a name no caller looks up.
        name = re.sub(r"\s*<--.*$", "", " ".join(f[:len(f) - 5])).strip()
        rows[name] = vals
    return rows


def ci(xs):
    """mean, half-width of the 95% t interval, min, max."""
    n = len(xs)
    mean = statistics.fmean(xs)
    if n < 2:
        return mean, float("nan"), min(xs), max(xs)
    half = T_CRIT_4DF * statistics.stdev(xs) / math.sqrt(n)
    return mean, half, min(xs), max(xs)


def main():
    path = sys.argv[1] if len(sys.argv) > 1 else \
        "results/family-comparison-seeds.txt"
    data = parse(path)
    seeds = sorted(data)
    print("=" * 74)
    print(" ACROSS-SEED CI ON THE MATCHED-BOUND PROBE HEADLINE -- item X6")
    print(" source: %s" % path)
    print(" seeds:  %s  (n = %d)" % (", ".join(seeds), len(seeds)))
    print(" ratio:  min(Adaptive Search, IBS) probes / %s probes" % HEADLINE)
    print(" 95%% CI: mean +/- t(4,0.975)=%.3f * s/sqrt(n), Student-t" % T_CRIT_4DF)
    print(" NOT A TIMING. The seeds run is unpinned; no ns from it is quotable.")
    print("=" * 74)

    bad = []
    for ds in DATASETS:
        if not any(ds in data[s] for s in seeds):
            print("\n %s: ABSENT from the file" % ds)
            continue
        ratios, rows, spc_tail = [], [], []
        for s in seeds:
            p = data[s].get(ds, {}).get("probes", {})
            if HEADLINE not in p:
                bad.append("%s/%s: no %r row" % (s, ds, HEADLINE))
                continue
            pool = {k: p[k] for k in MATCHED_BOUND_POOL if k in p}
            # ⚠ A PARTIAL pool is the dangerous case, not an empty one. If one
            # of the two matched-bound rivals is missing -- which is exactly
            # what a name-parsing slip produces -- `min` still returns an
            # answer, just the wrong one, and the ratio is silently inflated.
            # So require BOTH and name the absentee. Do not relax this to
            # "at least one".
            missing = [k for k in MATCHED_BOUND_POOL if k not in p]
            if missing:
                bad.append("%s/%s: matched-bound rival(s) ABSENT from the "
                           "parse: %s -- the ratio below would have used the "
                           "wrong comparator" % (s, ds, ", ".join(missing)))
                continue
            rival = min(pool, key=pool.get)
            r = pool[rival] / p[HEADLINE]
            ratios.append(r)
            rows.append((s, p[HEADLINE], pool[rival], rival, r))
            d = data[s][ds]["dist"].get(HEADLINE)
            if d:
                spc_tail.append(d)

        print("\n %s" % ds)
        print("   seed        SPC   rival  ratio   comparator")
        for s, spc, riv, rival, r in rows:
            print("   %-10s %6.2f  %6.2f  %5.3fx  %s" % (s, spc, riv, r, rival))
        if ratios:
            mean, half, lo, hi = ci(ratios)
            print("   ---")
            print("   mean %.3fx   95%% CI [%.3fx, %.3fx]   observed [%.3fx, %.3fx]"
                  % (mean, mean - half, mean + half, lo, hi))
            print("   spread %.3fx (%.2f%% of the mean)"
                  % (hi - lo, 100.0 * (hi - lo) / mean))
            comparators = {row[3] for row in rows}
            if len(comparators) > 1:
                print("   !! THE COMPARATOR FLIPS ACROSS SEEDS: %s"
                      % ", ".join(sorted(comparators)))
        if spc_tail:
            print("   %s tail across seeds (from the distribution table):"
                  % HEADLINE)
            for label, idx in (("mean", 0), ("p50", 1), ("p99", 2), ("max", 3)):
                vs = [t[idx] for t in spc_tail]
                print("     %-4s min %.2f  max %.2f  spread %.2f"
                      % (label, min(vs), max(vs), max(vs) - min(vs)))
            ns = {t[4] for t in spc_tail}
            if len(ns) != 1:
                print("     !! SAMPLE COUNT VARIES ACROSS SEEDS: %s" % sorted(ns))

    if bad:
        print("\n !! PARSE GAPS -- do not quote this run until they are explained:")
        for b in bad:
            print("    %s" % b)
    else:
        print("\n parse clean: every seed x dataset yielded a headline row and"
              " a matched-bound rival.")


if __name__ == "__main__":
    main()
