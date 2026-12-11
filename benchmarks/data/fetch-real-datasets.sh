#!/usr/bin/env bash
#
# fetch-real-datasets.sh: Download bounded prefixes of the SOSD real-world
# key datasets for SPC algorithm benchmarking.
#
# Rationale: the full SOSD datasets are 200M-800M keys (1.6-6.4 GB each,
# tens of GB total). SPC benchmarks run at n <= 10^7, so we only need a
# prefix. HTTP range requests let us fetch ~30 MB per dataset instead.
#
# A prefix of a sorted array is itself a sorted array, so correctness and
# complexity measurements remain valid; only the key range is narrower
# than the full dataset.
#
# Output format (matches SOSD):
#   [8 bytes: uint64 LE element count][count x uint64 LE key, ascending]
#
# Usage:
#   ./fetch-real-datasets.sh              # default 10,000,000 keys each
#   KEYS=1000000 ./fetch-real-datasets.sh # smaller, faster
#
# Author: MD. Ammar Bin Islam Fahim

set -euo pipefail

KEYS="${KEYS:-10000000}"
OUT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

DV="https://dataverse.harvard.edu/api/access/datafile/:persistentId?persistentId=doi:10.7910/DVN/JGVF9A"

# name|source_url|source_key_width_bytes
DATASETS=(
  "books|${DV}/5YTV8K|4"
  "wiki_ts|${DV}/SVN8PI|8"
  "fb|${DV}/EATHF7|8"
  "osm_cellids|https://www.dropbox.com/s/j1d4ufn4fyb4po2/osm_cellids_800M_uint64.zst?dl=1|8"
)

for tool in curl zstd python3; do
  command -v "$tool" >/dev/null 2>&1 || { echo "error: $tool not found" >&2; exit 1; }
done

echo "Fetching ${KEYS} keys per dataset into ${OUT_DIR}"
echo

for entry in "${DATASETS[@]}"; do
  IFS='|' read -r name url width <<<"$entry"
  out="${OUT_DIR}/${name}_${KEYS}_uint64.bin"

  if [ -f "$out" ]; then
    echo "${name}: already present, skipping"
    continue
  fi

  need=$(( 8 + KEYS * width ))
  tmp="${out}.zst.part"
  raw="${out}.raw.part"

  # Compression ratios vary widely across these datasets (measured: ~1.4x on
  # books, ~6.4x on wiki_ts), so a single fixed multiplier either falls short
  # or wastes minutes of download. Start optimistic and grow only if the
  # decoded prefix is too short.
  ok=0
  for mult in 1 2 4 8; do
    fetch=$(( need / mult + 1048576 ))
    echo "${name}: requesting $(( fetch / 1048576 )) MiB compressed ..."
    if ! curl -fsSL --retry 3 --retry-delay 2 -r "0-${fetch}" "$url" -o "$tmp"; then
      echo "  error: download failed" >&2
      rm -f "$tmp"
      exit 1
    fi

    # A truncated .zst ends mid-frame; zstd exits nonzero after emitting all
    # complete blocks. That partial output is exactly what we want.
    zstd -d -c "$tmp" >"$raw" 2>/dev/null || true

    have=$(( ( $(stat -c%s "$raw") - 8 ) / width ))
    if [ "$have" -ge "$KEYS" ]; then
      ok=1
      break
    fi
    echo "  decoded ${have} keys, need ${KEYS}; fetching more ..."
  done

  if [ "$ok" -ne 1 ]; then
    echo "  error: ${name}: could not obtain ${KEYS} keys" >&2
    rm -f "$tmp" "$raw"
    exit 1
  fi

  KEYS="$KEYS" WIDTH="$width" NAME="$name" \
  python3 "${OUT_DIR}/convert-sosd-prefix.py" "$raw" "$out"

  rm -f "$tmp" "$raw"
  echo
done

echo "Done. Files in ${OUT_DIR}:"
ls -lh "${OUT_DIR}"/*_uint64.bin 2>/dev/null || true
