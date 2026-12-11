# X20's first eleven-algorithm sweep, and the control that diagnosed it

**A RECORD. NEVER QUOTED.** Archived 2026-12-04 before the page-warm re-run
overwrote it.

## `decoded-blocks.txt`

The first run of the widened harness: all eleven Table 4 methods, three
datasets, C ∈ {2,3}, on a pinned host green on all six `pin-check` lines.
0 wrong answers in all 66 algorithm-configurations.

**Superseded because it is ordering-sensitive.** `reset_cache()` clears the
harness's software decode cache but cannot clear the page tables of a 228 MB
compressed buffer, so an algorithm measured late in the sequence runs warm.
Widening the harness moved the binaries from positions 3–4 to 8–9 and
`binary (branchless)` gained 3.9% from that alone. Its SPC ÷ best-binary count,
**30 of 36**, is therefore not comparable with the four-algorithm harness's
**34 of 36**, and no cell within ~4% of 1.00× in this file is quotable.

Its *conclusions* were not affected and are carried forward: ITP 2026 beats SPC
on `wiki_ts` up-to-offset by up to 1.33×, TIP 2019 beats it on `books` by
1.34–1.38×, and SPC leads every bounded rival on `books` at both C values.
Those margins are an order of magnitude outside the effect.

## `4alg-control-books-C3.txt`

The diagnosis. The **pre-X20 four-algorithm harness**, rebuilt from
`git show HEAD:` and run in the same session on the same pinned host, `books`
C = 3 only. It reproduced the (destroyed) 2026-12-03 file to within 0.4% —
SPC 6455 ns against 6475, best binary 13376 against 13436, ratio 0.48× against
0.48× — which is what established that the host was sound, the published table
was correctly measured, and the 34 → 30 change was the harness rather than the
machine.

Within the same session, `binary (branchless)` read **13376 ns** here at
position 4 of 4 and **12860 ns** in `decoded-blocks.txt` at position 9 of 11.
That pair of numbers is the whole finding.

## What replaced them

`decoded-blocks.cpp` now warms the page tables uniformly before every timed
pass — one touch per 4 KiB of the compressed buffer and the offsets,
deliberately not through `operator[]`, so every algorithm starts warm-paged and
decode-cache-cold — and gained an `argv[7] == "rev"` knob that measures the
eleven algorithms in reverse order purely to test that the equalisation holds.
