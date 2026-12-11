# Artifact changelog

Corrections made to the reference implementation, and what each one did to the
published measurements.

This file exists so that the manuscript does not have to carry it. A journal
paper states the algorithm as evaluated; the history of how the code reached
that state belongs with the artifact, where a reviewer reproducing a figure can
check it. Moved out of `journal.md` §4.6 on 2026-11-29 under revision item B9.

**Scope.** This is the changelog for `src/core/keyed-search.h`, which is the
algorithm as evaluated and the only implementation the artifact carries.

---

## The shrink factor in the per-window reduction (equation 8)

**What changed.** The implementation previously computed the shrink factor as
`max(1 - rho, 1 - beta)`, omitting the `min(beta, 1/2)`. That credits the
corrective probe with a reduction of `1 - beta` even where the code bisects and
can deliver only `1/2`.

**What it produced.** At `rho = beta = 0.9` the old form returned a probe budget
of 19 at `C = 2` where the bisecting guard supports only 57 — while returning 57
for the behaviourally identical setting `rho = 0.9, beta = 0.5`.

**Effect on published figures: none.** The defect was latent rather than active.
The two forms agree whenever `rho <= 1/2` or `beta <= 1/2`, and every harness in
the artifact pins one of the two at `1/2`, so no measurement was ever taken from
the divergent quadrant.

## The direction of the rho condition in `probe_budget`'s comment

**What changed.** The comment above `probe_budget` stated that the tightest
bound the family admits needs `guard_slack >= 0.5` **and `rho <= 0.5`**. The
second half is the wrong way round: below 0.5 it is `rho` that binds. The same
condition was stated the same wrong way in the manuscript and in the flow
diagram's constants box. It now reads `rho >= 0.5` in all three.

**What it produced.** Nothing, in any measurement. At `rho = 0.25` the function
returns 0.75 and `probe_budget(2e8)` is 135 probes rather than 57, which is the
behaviour the code always had; the comment simply described the wrong half of
the parameter space.

**Effect on published figures: none.** Every harness here pins `rho` at 0.5,
where both readings agree, so no reported number was ever taken from the region
the two statements disagree about. The defect was in what three documents
claimed about the parameter space, not in the code and not in any measurement.

## The small-interval band inversion

Corrected at the same time. Described in the manuscript at §4.1, where it is a
property of the algorithm as evaluated rather than a change to it.

## Verification that no figure moved

After both corrections the four deterministic verification harnesses — bound
utilisation, the guard ablation, the adversarial scaling check and the
168,000-check correctness suite — produce **byte-identical output** before and
after. Every figure in the paper stands unchanged.

These four are the deterministic harnesses: their output is a function of the
code and the input alone, so byte-identity is the available check. The
wall-clock harnesses are not deterministic and are not part of this check; they
are governed by the repeated-run protocol in §5.5 of the manuscript.
