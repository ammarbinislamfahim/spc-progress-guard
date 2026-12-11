# Real-World Datasets

Real sorted-integer-key datasets for SPC benchmarking, so results do not rest
on generated data alone.

## Why prefixes, not full datasets

The [SOSD benchmark](https://github.com/learnedsystems/SOSD) datasets are
200M–800M keys each: 1.6–6.4 GB per file, tens of GB for the suite, plus a
Rust toolchain to build the RMI models SOSD compares against.

SPC benchmarks run at n ≤ 10⁷, so the full files are unnecessary. A prefix of
a sorted array is itself a sorted array, so correctness and comparison-count
measurements remain valid on a prefix; only the key range is narrower than the
full dataset. `fetch-real-datasets.sh` uses HTTP range requests to download
only the leading bytes of each compressed file.

At the default `KEYS=1000000`: ~15–26 MiB downloaded per dataset, 8 MB on disk
per dataset, 8 MB resident when loaded. Runs comfortably on a laptop.

## Usage

From the repository root:

```sh
make fetch-data            # 1M keys per dataset (default)
KEYS=10000000 make fetch-data   # 10M keys, ~150 MiB per dataset download

make real-data             # run the benchmark
KEYS=10000000 make real-data    # must match the fetched KEYS
```

Files already present are skipped, so re-running is cheap.

## Datasets

| File | Source | Keys fit int32 | Notes |
|---|---|---|---|
| `books_*` | Amazon book sale popularity | yes | Dense, near-uniform gaps |
| `wiki_ts_*` | Wikipedia edit timestamps | yes | Duplicate-heavy — real plateaus |
| `fb_*` | Facebook user IDs (upsampled) | yes | Highly non-uniform |

`osm_cellids` (OpenStreetMap S2 cell IDs) is deliberately excluded: its keys
reach ~4.3×10¹⁶ and overflow the `int` key type in `spc::search`. Adding it
requires widening the algorithm to `int64_t` first. The maxima above were
verified on prefixes, not on the full datasets.

## File format

Matches SOSD, with keys always widened to uint64:

```
[8 bytes: uint64 little-endian element count]
[count × 8 bytes: uint64 little-endian key, non-decreasing]
```

Read from C++ with `spc::data::load_sosd<KeyT>` in `src/utils/sosd-loader.h`.
It validates sortedness and rejects keys that do not fit `KeyT` rather than
wrapping them silently.

## Files

- `fetch-real-datasets.sh` — downloader
- `convert-sosd-prefix.py` — truncated-dump → validated uint64 prefix
- `*.bin` — datasets (gitignored; re-fetch rather than commit)

## Citation

Kipf et al., *SOSD: A Benchmark for Learned Indexes*, NeurIPS 2019 ML for
Systems Workshop. <https://arxiv.org/abs/1911.13014>
