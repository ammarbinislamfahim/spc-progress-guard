#!/usr/bin/env bash
#
# fetch-sosd-full.sh - Download the FULL SOSD key datasets (200M keys each).
#
# Companion to fetch-real-datasets.sh, which fetches bounded PREFIXES via HTTP
# range requests. A prefix of a sorted file is the smallest N values, i.e. the
# left tail, not a sample of the distribution - and smoothness is exactly the
# property SPC's performance depends on. It also pins log2(n) at 19.93 instead
# of 27.63. This script fetches the whole file so results are not conditioned
# on that bias.
#
# Streams curl -> zstd -> convert-sosd-full.py, so the decompressed
# intermediate is never written to disk. Peak disk cost is just the output
# .bin (1.6 GB per dataset).
#
# Measured sizes (Harvard Dataverse, 2026-11-03; osm added 2026-12-05):
#   books        0.54 GB compressed, 200M keys, 4-byte source -> 1.6 GB out
#   wiki_ts      0.11 GB compressed, 200M keys, 8-byte source -> 1.6 GB out
#   fb           0.29 GB compressed, 200M keys, 8-byte source -> 1.6 GB out
#   osm_cellids  1.21 GB compressed, 200M keys, 8-byte source -> 1.6 GB out
#   total       ~2.15 GB download, ~6.4 GB written
#
# osm_cellids, ADDED 2026-12-05. The
# note this replaced said osm was excluded because it is 800M keys, 6.4 GB and
# Dropbox-only. That is true of osm_cellids_800M_uint64, and it is not the set
# this DOI publishes: the Dataverse record for doi:10.7910/DVN/JGVF9A carries
# osm_cellids_200M_uint64.zst (file DOI .../8FX9BV, MD5
# 42575cb58f24bb7ea0a623d422d4c9a6, 1.21 GB), queried from the Dataverse API
# on 2026-12-05. So osm arrives at the same n = 2e8 as the other three, from
# the same citable DOI, and needs neither a prefix cap nor a Dropbox link.
# It is the largest download of the four because its keys are the least
# compressible, not because it has more of them.
#
# Usage:
#   bash benchmarks/data/fetch-sosd-full.sh              # all four
#   bash benchmarks/data/fetch-sosd-full.sh books        # one dataset
#   KEYS=50000000 bash benchmarks/data/fetch-sosd-full.sh  # cap keys
#
# Existing outputs are skipped unless FORCE=1.

set -euo pipefail

OUT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
KEYS="${KEYS:-0}"          # 0 = all keys
FORCE="${FORCE:-0}"

DV="https://dataverse.harvard.edu/api/access/datafile/:persistentId?persistentId=doi:10.7910/DVN/JGVF9A"

# name|url|source_key_width_bytes
DATASETS=(
  "books|${DV}/5YTV8K|4"
  "wiki_ts|${DV}/SVN8PI|8"
  "fb|${DV}/EATHF7|8"
  "osm_cellids|${DV}/8FX9BV|8"
)

for tool in curl zstd python3; do
  command -v "$tool" >/dev/null 2>&1 || { echo "error: $tool not found" >&2; exit 1; }
done
python3 -c 'import numpy' 2>/dev/null || { echo "error: numpy not available" >&2; exit 1; }

WANTED=("$@")

selected() {
  [ ${#WANTED[@]} -eq 0 ] && return 0
  local n="$1"
  for w in "${WANTED[@]}"; do [ "$w" = "$n" ] && return 0; done
  return 1
}

echo "Output directory: ${OUT_DIR}"
[ "$KEYS" != "0" ] && echo "Key cap: ${KEYS}"

rc=0
for entry in "${DATASETS[@]}"; do
  IFS='|' read -r name url width <<<"$entry"
  selected "$name" || continue

  out="${OUT_DIR}/${name}_full_uint64.bin"
  if [ -s "$out" ] && [ "$FORCE" != "1" ]; then
    echo "${name}: already present ($(du -h "$out" | cut -f1)), skipping (FORCE=1 to redo)"
    continue
  fi

  echo "${name}: downloading and converting (source width ${width}B) ..."
  tmp="${out}.part"
  rm -f "$tmp"

  # pipefail makes a failure anywhere in the chain fail the whole pipeline.
  if KEYS="$KEYS" WIDTH="$width" NAME="$name" \
     bash -o pipefail -c \
       'curl -fsSL --retry 3 --retry-delay 2 "$0" | zstd -dc | python3 "$1" "$2"' \
       "$url" "${OUT_DIR}/convert-sosd-full.py" "$tmp"; then
    mv "$tmp" "$out"
    echo "${name}: wrote $(du -h "$out" | cut -f1) -> ${out}"
  else
    echo "error: ${name}: download or conversion failed; leaving no output" >&2
    rm -f "$tmp"
    rc=1
  fi
done

if [ "$rc" -eq 0 ]; then
  echo "Done. Verify with: make sosd-full"
else
  echo "Completed with errors." >&2
fi
exit "$rc"
