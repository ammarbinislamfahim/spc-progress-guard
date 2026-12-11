#!/usr/bin/env python3
"""make-synthetic.py - Generate the two synthetic key sets in SOSD format.

WHY THESE TWO, AND WHY THEY ARE NOT A CONVENIENCE. Uniform and lognormal are
the distributions IBS (2021), IOBS
(2024), Adaptive Search (2015) and SIP/TIP (2019) were originally evaluated
on, so their absence here means every comparison against those methods runs
only on inputs their authors did not use. They are generated rather than
downloaded because SOSD publishes its real sets on the Dataverse DOI but
generates its synthetic ones, as this does.

DEFINITIONS, mirroring SOSD's own generators so the sets are the literature's
rather than this project's:

  uniform     n keys drawn uniformly from [0, 2^63), sorted.
  lognormal   n keys, lognormal(mu = 0, sigma = 1) scaled by 1e9 and
              truncated to an integer, sorted. Scaling by 1e9 is SOSD's, and
              it is what makes the set a hard one: the keys concentrate in a
              narrow band and then run a long thin tail, so a linear
              predictor is wrong in a way that varies with position.

THE ONE DEVIATION, WHICH MUST BE DISCLOSED WHEREVER THESE SETS ARE REPORTED.
SOSD's uniform_sparse draws from the whole uint64 range. These keys are loaded
as int64_t (src/utils/sosd-loader.h rejects any key that does not fit the
chosen type), so the draw is capped at 2^63. That is the same signedness
constraint that produced the fb exclusion this revision had to undo under
X15 -- met here by construction instead of by dropping keys.

DUPLICATES ARE KEPT. lognormal(0,1) * 1e9 over 2e8 keys repeats values in the
dense part of the distribution, exactly as SOSD's own lognormal set does. The
loader requires non-decreasing keys, not distinct ones, and every harness
verifies against std::lower_bound, whose first-occurrence contract is what
keyed::binary implements. Removing them would make the set smoother than the
published one and quietly easier.

SEEDS ARE FIXED AND PRINTED (revision item A4): uniform 20261205, lognormal
20261206, both through numpy's PCG64. The file is reproducible from this
script plus its seed, which is what the artifact appendix claims for it.

Output format, as benchmarks/data/convert-sosd-full.py writes and
src/utils/sosd-loader.h reads: 8-byte little-endian key count, then that many
8-byte little-endian keys, non-decreasing.

Usage:
  python3 benchmarks/data/make-synthetic.py                  # both, n = 2e8
  python3 benchmarks/data/make-synthetic.py uniform          # one
  KEYS=1000000 python3 benchmarks/data/make-synthetic.py     # smaller
  FORCE=1 python3 benchmarks/data/make-synthetic.py          # overwrite

Existing outputs are skipped unless FORCE=1, so a re-run cannot silently
replace a file a measurement was taken from.
"""

import os
import struct
import sys

import numpy as np

OUT_DIR = os.path.dirname(os.path.abspath(__file__))
KEYS = int(os.environ.get("KEYS", "0") or 0) or 200_000_000
FORCE = os.environ.get("FORCE", "0") == "1"

SEEDS = {"uniform": 20261205, "lognormal": 20261206}
CHUNK = 25_000_000          # 200 MB per chunk at 8 bytes, to bound peak RSS


def generate(name, n, seed):
    """Return a sorted uint64 array of n keys for the named distribution."""
    rng = np.random.default_rng(seed)
    out = np.empty(n, dtype=np.uint64)
    done = 0
    while done < n:
        m = min(CHUNK, n - done)
        if name == "uniform":
            # high is exclusive, so the largest possible key is 2^63 - 1,
            # which is exactly int64_t's maximum.
            out[done:done + m] = rng.integers(0, 2**63, size=m, dtype=np.uint64)
        else:
            v = rng.lognormal(mean=0.0, sigma=1.0, size=m) * 1e9
            # Clip before casting: a float64 above 2^63 would wrap on cast.
            # lognormal(0,1)*1e9 reaching 9.2e18 needs a z-score of ~22, so
            # this clip is a guard that should never fire, not a shaping step.
            np.clip(v, 0.0, float(2**63 - 1), out=v)
            out[done:done + m] = v.astype(np.uint64)
        done += m
    out.sort(kind="stable")
    return out


def write(path, keys):
    with open(path, "wb") as f:
        f.write(struct.pack("<Q", len(keys)))
        keys.tofile(f)


def verify(path, name, n, seed, keys):
    """Check the file against what it claims, and print the provenance line."""
    size = os.path.getsize(path)
    expect = 8 + 8 * n
    assert size == expect, f"{path}: {size} bytes, expected {expect}"
    with open(path, "rb") as f:
        declared = struct.unpack("<Q", f.read(8))[0]
        head = np.fromfile(f, dtype=np.uint64, count=min(n, 1 << 20))
    assert declared == n, f"{path}: header says {declared}, wrote {n}"
    assert np.all(np.diff(head.astype(object)) >= 0), f"{path}: head not sorted"
    nondec = bool(np.all(keys[1:] >= keys[:-1]))
    dups = int(np.count_nonzero(keys[1:] == keys[:-1]))
    fits = int(keys.max()) < 2**63
    print(f"  {name}: n = {n}, seed = {seed}")
    print(f"    min {int(keys.min())}  max {int(keys.max())}  "
          f"distinct {n - dups}  duplicate-adjacent {dups}")
    print(f"    non-decreasing {nondec}   fits int64_t {fits}   "
          f"{size / 1e9:.2f} GB")
    if not (nondec and fits):
        raise SystemExit(f"error: {name} failed verification; file left in place "
                         "for inspection but must not be measured from")


def main():
    wanted = sys.argv[1:] or list(SEEDS)
    unknown = [w for w in wanted if w not in SEEDS]
    if unknown:
        raise SystemExit(f"error: unknown set(s) {unknown}; choose from {list(SEEDS)}")

    print(f"Output directory: {OUT_DIR}")
    print(f"Keys per set: {KEYS}")
    for name in wanted:
        path = os.path.join(OUT_DIR, f"{name}_full_uint64.bin")
        if os.path.exists(path) and not FORCE:
            print(f"  {name}: already present "
                  f"({os.path.getsize(path) / 1e9:.2f} GB), skipping "
                  "(FORCE=1 to redo)")
            continue
        print(f"  {name}: generating ...")
        keys = generate(name, KEYS, SEEDS[name])
        tmp = path + ".part"
        write(tmp, keys)
        os.replace(tmp, path)
        verify(path, name, KEYS, SEEDS[name], keys)
        del keys
    print("Done. Verify with: make sosd-full")


if __name__ == "__main__":
    main()
