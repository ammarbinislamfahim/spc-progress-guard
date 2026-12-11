#!/usr/bin/env python3
"""
convert-sosd-prefix.py: Normalize a truncated SOSD dump into a uint64 prefix.

Reads a (possibly truncated) decompressed SOSD file, takes the first KEYS
keys, widens uint32 sources to uint64, verifies the result is
non-decreasing, and writes it back in SOSD format.

Environment:
  KEYS   number of keys to keep
  WIDTH  source key width in bytes (4 or 8)
  NAME   dataset name, for logging

Usage: convert-sosd-prefix.py <input_raw> <output_bin>

Author: MD. Ammar Bin Islam Fahim
"""

import os
import struct
import sys

import numpy as np


def main() -> int:
    src, dst = sys.argv[1], sys.argv[2]
    keys = int(os.environ["KEYS"])
    width = int(os.environ["WIDTH"])
    name = os.environ.get("NAME", "dataset")

    with open(src, "rb") as f:
        header = f.read(8)
        if len(header) < 8:
            print(f"  error: {name}: file shorter than header", file=sys.stderr)
            return 1
        total = struct.unpack("<Q", header)[0]
        body = f.read(keys * width)

    dtype = np.uint32 if width == 4 else np.uint64
    body = body[: len(body) // width * width]
    arr = np.frombuffer(body, dtype=dtype).astype(np.uint64)

    if arr.size < keys:
        print(
            f"  error: {name}: got {arr.size} keys, need {keys}; "
            f"increase the fetch multiplier in fetch-real-datasets.sh",
            file=sys.stderr,
        )
        return 1

    arr = arr[:keys]

    # Sortedness is the algorithm's precondition, so check rather than trust.
    # Compare in Python ints: uint64 subtraction wraps on decrease.
    diffs = np.diff(arr.astype(object))
    if any(d < 0 for d in diffs):
        print(f"  error: {name}: prefix is not non-decreasing", file=sys.stderr)
        return 1

    dups = sum(1 for d in diffs if d == 0)

    with open(dst, "wb") as f:
        f.write(struct.pack("<Q", arr.size))
        arr.tofile(f)

    print(
        f"  {name}: {arr.size} keys "
        f"(source total {total}), "
        f"min={int(arr[0])} max={int(arr[-1])}, "
        f"duplicates={dups} "
        f"({100.0 * dups / max(1, arr.size - 1):.2f}% plateau)"
    )
    return 0


if __name__ == "__main__":
    sys.exit(main())
