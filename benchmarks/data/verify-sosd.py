#!/usr/bin/env python3
"""
verify-sosd.py - Independent integrity audit of a SOSD .bin file.

Deliberately does NOT reuse convert-sosd-full.py's checks: that script wrote
the file, so trusting its own validation would be circular. This re-derives
everything from the bytes on disk via a read-only memory map.

Checks performed:
  1. Size consistency   - file length must be exactly 8 + count*8 bytes.
  2. Header agreement   - declared count vs. count implied by file size.
  3. Monotonicity       - full scan, every adjacent pair, no sampling.
  4. Distribution stats - min, max, duplicates, longest run.
  5. Degenerate values  - counts of 0, 2^32-1 and 2^64-1, which would
                          indicate sentinel or padding contamination.
  6. Prefix cross-check - if a matching *_1000000_uint64.bin exists, the full
                          file's first 1M keys must equal it exactly. This is
                          independent corroboration between two separately
                          obtained artifacts.

Usage: verify-sosd.py <file.bin> [more.bin ...]
Exit code 0 only if every file passes every check.
"""

import os
import struct
import sys

import numpy as np

KEY = np.dtype("<u8")
CHUNK = 1 << 24          # 16M keys per chunk = 128 MB


def human(nbytes: float) -> str:
    for unit in ("B", "KB", "MB", "GB", "TB"):
        if abs(nbytes) < 1024.0:
            return f"{nbytes:.2f} {unit}"
        nbytes /= 1024.0
    return f"{nbytes:.2f} PB"


def longest_equal_run(eq: np.ndarray) -> int:
    """Longest run of equal adjacent values, given eq = (diff == 0)."""
    if eq.size == 0:
        return 1
    edges = np.flatnonzero(np.diff(np.concatenate(([0], eq.view(np.int8), [0]))) != 0)
    if edges.size < 2:
        return 1
    runs = edges[1::2] - edges[0::2]
    return int(runs.max()) + 1 if runs.size else 1


def verify(path: str) -> bool:
    print(f"\n=== {os.path.basename(path)} ===")
    if not os.path.exists(path):
        print("  FAIL: file does not exist")
        return False

    size = os.path.getsize(path)
    with open(path, "rb") as f:
        head = f.read(8)
    if len(head) < 8:
        print("  FAIL: shorter than 8-byte header")
        return False
    declared = struct.unpack("<Q", head)[0]

    ok = True
    expected = 8 + declared * 8
    implied = (size - 8) // 8

    print(f"  file size        : {size} bytes ({human(size)})")
    print(f"  header count     : {declared}")
    print(f"  implied count    : {implied}")
    if size != expected:
        print(f"  FAIL: size mismatch; header implies {expected} bytes "
              f"(off by {size - expected})")
        ok = False
    elif (size - 8) % 8 != 0:
        print("  FAIL: body is not a whole number of 8-byte keys")
        ok = False
    else:
        print("  size/header      : CONSISTENT")

    keys = np.memmap(path, dtype=KEY, mode="r", offset=8, shape=(implied,))

    # --- monotonicity: full scan, every adjacent pair ---------------------
    descents = 0
    dups = 0
    longest = 1
    first_descent = None
    prev_tail = None

    for start in range(0, implied, CHUNK):
        block = np.asarray(keys[start:start + CHUNK])

        if prev_tail is not None:
            head_v = int(block[0])
            if head_v < prev_tail:
                descents += 1
                if first_descent is None:
                    first_descent = start
            elif head_v == prev_tail:
                dups += 1

        if block.size > 1:
            d = np.diff(block)
            neg = int(np.count_nonzero(d < 0))
            if neg:
                descents += neg
                if first_descent is None:
                    first_descent = start + int(np.argmax(d < 0)) + 1
            eq = d == 0
            dups += int(np.count_nonzero(eq))
            longest = max(longest, longest_equal_run(eq))

        prev_tail = int(block[-1])

    if descents == 0:
        print("  monotonicity     : OK (non-decreasing across all pairs)")
    else:
        print(f"  monotonicity     : FAIL - {descents} descents, "
              f"first near index {first_descent}")
        ok = False

    # --- distribution -----------------------------------------------------
    kmin = int(keys[0])
    kmax = int(keys[implied - 1])
    pct = 100.0 * dups / max(1, implied - 1)
    print(f"  key range        : [{kmin}, {kmax}]")
    print(f"  duplicates       : {dups} ({pct:.2f}%), longest run = {longest}")
    print(f"  distinct (approx): {implied - dups}")

    # --- degenerate values ------------------------------------------------
    U32 = (1 << 32) - 1
    U64 = (1 << 64) - 1
    n_zero = n_u32 = n_u64 = 0
    for start in range(0, implied, CHUNK):
        block = np.asarray(keys[start:start + CHUNK])
        n_zero += int(np.count_nonzero(block == 0))
        n_u32 += int(np.count_nonzero(block == U32))
        n_u64 += int(np.count_nonzero(block == U64))
    print(f"  zeros            : {n_zero}")
    print(f"  == 2^32-1        : {n_u32}")
    print(f"  == 2^64-1        : {n_u64}")
    if n_u64:
        print("  FAIL: 2^64-1 present - almost certainly padding or a sentinel")
        ok = False
    if n_u32 > max(1, implied // 1000):
        print(f"  WARN: {n_u32} keys at exactly 2^32-1 - possible saturation")

    # --- prefix cross-check ----------------------------------------------
    base = os.path.basename(path)
    suffix = "_full_uint64.bin"
    if base.endswith(suffix):
        name = base[: -len(suffix)]
        pref = os.path.join(os.path.dirname(path) or ".",
                            f"{name}_1000000_uint64.bin")
        if os.path.exists(pref):
            pcount = (os.path.getsize(pref) - 8) // 8
            pk = np.memmap(pref, dtype=KEY, mode="r", offset=8, shape=(pcount,))
            m = min(pcount, implied)
            a = np.asarray(keys[:m])
            b = np.asarray(pk[:m])
            print(f"  prefix crosscheck: first {m} keys vs "
                  f"{os.path.basename(pref)}")
            if np.array_equal(a, b):
                print("                     MATCH - independently obtained "
                      "prefix agrees exactly")
            else:
                diff = int(np.argmax(a != b))
                print(f"                     MISMATCH at index {diff}: "
                      f"full={int(a[diff])} prefix={int(b[diff])}")
                print("                     the two artifacts are not from the "
                      "same source revision")
                ok = False
        else:
            print("  prefix crosscheck: no 1M prefix file present, skipped")

    print(f"  VERDICT          : {'TRUSTWORTHY' if ok else 'DO NOT USE'}")
    return ok


def main() -> int:
    if len(sys.argv) < 2:
        print(__doc__)
        return 2
    results = [verify(p) for p in sys.argv[1:]]
    print("\n" + "=" * 62)
    print(f"{sum(results)}/{len(results)} file(s) passed every check")
    return 0 if all(results) else 1


if __name__ == "__main__":
    sys.exit(main())
