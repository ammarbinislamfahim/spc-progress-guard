/**
 * @file sosd-loader.h
 * @brief Loader for real-world sorted-key datasets in SOSD binary format
 * @author MD. Ammar Bin Islam Fahim
 * @date 2026-08-31
 *
 * Reads the datasets produced by benchmarks/data/fetch-real-datasets.sh.
 *
 * File format:
 *   [8 bytes: uint64 little-endian element count]
 *   [count x 8 bytes: uint64 little-endian key, non-decreasing]
 *
 * These are real key distributions (book popularity counts, Wikipedia edit
 * timestamps, Facebook user IDs, OpenStreetMap cell IDs) rather than
 * generated ones, so they exercise the slope predictor against gap
 * structure that synthetic distributions do not reproduce.
 */

#ifndef SOSD_LOADER_H
#define SOSD_LOADER_H

#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace spc {
namespace data {

/**
 * @brief The number of REAL keys in SOSD's `fb` dataset.
 *
 * The file declares 200,000,000 keys, but the last NINE entries
 * (199,999,991 .. 199,999,999) are generated padding: a linear ramp with a
 * constant gap of 2,049,513,130,422,523,904 ~= 2^64/9, terminating exactly at
 * UINT64_MAX. The real Facebook user IDs end at index 199,999,990 with the
 * value 2^50 = 1,125,899,906,842,624.
 *
 * This matters because an interpolating predictor takes its global slope from
 * the entry bounds arr[0] and arr[n-1]. Including the padding inflates the key
 * range by roughly four orders of magnitude while leaving 99.999995% of the
 * keys inside the bottom 2^50 of it. Measured (`make fb-padding-probe`): the
 * full file costs SPC 24.36 mean probes at C = 2 against 20.75 on the real
 * keys, and 25.51 against 20.20 at C = 3, while binary search sits at 26.66
 * either way. That is an artefact of the benchmark generator, not a property
 * of Facebook's data, so `fb` is evaluated over its real keys.
 *
 * Revisions before 2026-12-02 used 199,999,995, which was not chosen on this
 * basis -- it is simply where the keys stop fitting `int64_t`, so it retained
 * four padding keys by accident. Those four cost only +0.02 probes at C = 2
 * and +0.17 at C = 3, so no published figure was materially wrong, but the cut
 * point was arbitrary where it is now principled. Note also that every real
 * key is below 2^50, so `int64_t` is ample at this count and no wider
 * arithmetic is needed anywhere.
 */
constexpr uint64_t kFbRealKeys = 199999991ULL;

/**
 * @brief Outcome of a dataset load attempt.
 */
struct LoadResult {
    bool ok = false;
    std::string error;      // Human-readable reason when !ok
    uint64_t file_count = 0;  // Element count declared in the file header
};

/**
 * @brief Load up to max_keys keys from a SOSD-format file.
 *
 * @param path Path to the .bin file
 * @param out Receives the keys, ascending. Cleared first.
 * @param max_keys Cap on keys read; 0 means read all
 * @return Load outcome; on failure out is left empty
 *
 * KeyT must be wide enough for the dataset. uint64 keys from wiki_ts, fb,
 * and osm_cellids overflow 32-bit types, which would break sortedness and
 * silently invalidate any measurement taken on them, so the load is
 * rejected rather than truncated when a key does not fit.
 */
template <typename KeyT>
LoadResult load_sosd(const std::string& path,
                     std::vector<KeyT>& out,
                     uint64_t max_keys = 0) {
    LoadResult r;
    out.clear();

    std::FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) {
        r.error = "cannot open " + path +
                  " (run benchmarks/data/fetch-real-datasets.sh first)";
        return r;
    }

    uint64_t count = 0;
    if (std::fread(&count, sizeof(count), 1, f) != 1) {
        r.error = path + ": truncated header";
        std::fclose(f);
        return r;
    }
    r.file_count = count;

    const uint64_t want = (max_keys == 0 || max_keys > count) ? count : max_keys;

    std::vector<uint64_t> raw(static_cast<size_t>(want));
    const size_t got = std::fread(raw.data(), sizeof(uint64_t),
                                  static_cast<size_t>(want), f);
    std::fclose(f);

    if (got != want) {
        r.error = path + ": expected " + std::to_string(want) +
                  " keys, read " + std::to_string(got);
        return r;
    }

    out.reserve(got);
    for (size_t i = 0; i < got; ++i) {
        const KeyT k = static_cast<KeyT>(raw[i]);
        if (static_cast<uint64_t>(k) != raw[i]) {
            out.clear();
            r.error = path + ": key " + std::to_string(raw[i]) + " at index " +
                      std::to_string(i) + " does not fit the chosen key type; " +
                      "use a wider KeyT (int64_t)";
            return r;
        }
        if (i > 0 && k < out.back()) {
            out.clear();
            r.error = path + ": keys not non-decreasing at index " +
                      std::to_string(i);
            return r;
        }
        out.push_back(k);
    }

    r.ok = true;
    return r;
}

}  // namespace data
}  // namespace spc

#endif  // SOSD_LOADER_H
