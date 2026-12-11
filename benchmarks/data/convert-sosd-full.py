#!/usr/bin/env python3
"""
convert-sosd-full.py - Stream a FULL SOSD dump into uint64 SOSD format.

Companion to convert-sosd-prefix.py, which handles bounded prefixes. That
script cannot be reused at full scale: its sortedness check does
`np.diff(arr.astype(object))`, which materializes one Python int per key.
At 200M keys that is roughly 7 GB of PyLong objects plus another object
array for the diff, so it exhausts memory before it finishes.

This version reads stdin in chunks, never holding more than one chunk in
memory, and checks sortedness with unsigned comparisons (`>=`) rather than
subtraction. Comparison is safe on uint64; only subtraction wraps on a
decrease, which is what forced the object conversion in the prefix script.

Input  (stdin): SOSD binary - 8-byte LE uint64 key count, then count keys of
                WIDTH bytes LE, non-decreasing.
Output (file):  same format, keys always widened to 8 bytes, which is what
                src/utils/sosd-loader.h expects.

Environment:
  WIDTH  source key width in bytes (4 or 8)
  NAME   dataset name, for logging
  KEYS   optional cap on keys written; 0 or unset means all of them

Usage: ... | convert-sosd-full.py <output_bin>

Exits non-zero on a truncated stream, a short read, or any ordering
violation, so a bad download fails loudly instead of silently producing
numbers.
"""

import os
import struct
import sys

import numpy as np

CHUNK_KEYS = 8 << 20  # 8M keys per chunk: 64 MB at width 8


def main() -> int:
    if len(sys.argv) < 2:
        print("usage: convert-sosd-full.py <output_bin>", file=sys.stderr)
        return 2

    dst = sys.argv[1]
    width = int(os.environ.get("WIDTH", "8"))
    name = os.environ.get("NAME", "dataset")
    cap = int(os.environ.get("KEYS", "0") or 0)

    if width not in (4, 8):
        print(f"  error: {name}: WIDTH must be 4 or 8, got {width}", file=sys.stderr)
        return 2

    src = sys.stdin.buffer

    header = src.read(8)
    if len(header) < 8:
        print(f"  error: {name}: stream shorter than 8-byte header", file=sys.stderr)
        return 1
    declared = struct.unpack("<Q", header)[0]

    want = declared if cap == 0 else min(cap, declared)
    dtype = np.uint32 if width == 4 else np.uint64

    written = 0
    dups = 0
    prev = None          # last key of the previous chunk, as a Python int
    kmin = None
    kmax = None

    # Reserve the count slot; rewrite it at the end with what we actually wrote.
    with open(dst, "wb") as out:
        out.write(struct.pack("<Q", 0))

        while written < want:
            n = min(CHUNK_KEYS, want - written)
            need = n * width
            buf = bytearray()
            while len(buf) < need:
                part = src.read(need - len(buf))
                if not part:
                    break
                buf.extend(part)
            if not buf:
                break

            # A truncated zstd frame can end mid-key; drop any partial tail.
            usable = len(buf) // width * width
            if usable == 0:
                break
            arr = np.frombuffer(bytes(buf[:usable]), dtype=dtype)

            # Ordering check, unsigned and allocation-light.
            if arr.size > 1:
                if not bool(np.all(arr[1:] >= arr[:-1])):
                    bad = int(np.argmax(arr[1:] < arr[:-1]))
                    print(
                        f"  error: {name}: keys decrease at absolute index "
                        f"{written + bad + 1}",
                        file=sys.stderr,
                    )
                    return 1
                dups += int(np.count_nonzero(arr[1:] == arr[:-1]))

            first = int(arr[0])
            if prev is not None:
                if first < prev:
                    print(
                        f"  error: {name}: keys decrease across chunk boundary "
                        f"at index {written}",
                        file=sys.stderr,
                    )
                    return 1
                if first == prev:
                    dups += 1

            if width == 4:
                arr = arr.astype(np.uint64)
            arr.tofile(out)

            if kmin is None:
                kmin = first
            kmax = int(arr[-1])
            prev = kmax
            written += int(arr.size)

        out.seek(0)
        out.write(struct.pack("<Q", written))

    if written != want:
        print(
            f"  error: {name}: wrote {written} keys, expected {want} "
            f"(stream truncated - re-run the download)",
            file=sys.stderr,
        )
        return 1

    pct = 100.0 * dups / max(1, written - 1)
    print(
        f"  {name}: {written} keys (source declared {declared}), "
        f"min={kmin} max={kmax}, duplicates={dups} ({pct:.2f}% plateau)"
    )
    return 0


if __name__ == "__main__":
    sys.exit(main())
