/**
 * @file fb-padding-probe.cpp
 * @brief What the nine synthetic tail keys of `fb` cost every interpolating method.
 * @date 2026-12-02
 *
 * WHY THIS EXISTS
 * ---------------
 * Revision item X15 asked for the five `fb` keys above 2^63 to be restored,
 * on the premise that dropping them makes the dataset non-comparable with
 * published SOSD results "for no gain". Checking the file before doing that
 * showed the premise rests on a misreading of what those keys are.
 *
 * Measured directly from `benchmarks/data/fb_full_uint64.bin`: the real keys
 * end at index 199,999,990 with the value 2^50 = 1,125,899,906,842,624. The
 * last NINE entries (199,999,991 .. 199,999,999) are a linear ramp with a
 * constant gap of 2,049,513,130,422,523,904 ~= 2^64/9, terminating exactly at
 * UINT64_MAX. That is generated padding, not Facebook user IDs.
 *
 * The consequence is the point of this harness. The evaluated prefix
 * n = 199,999,995 keeps FOUR of those nine padding keys -- the ones that
 * happen to fall below 2^63 -- so the array SPC is measured on spans
 * [k0, 8.199e18] while 199,999,991 of its 199,999,995 keys lie inside
 * [k0, 2^50]. The top four keys own 99.99% of the value range, and an
 * interpolating predictor sets its slope from the entry bounds arr[0] and
 * arr[n-1]. Every `fb` figure in the paper is therefore taken on an array
 * whose global slope is set by synthetic padding.
 *
 * WHAT THIS MEASURES: the same query set, present keys drawn only from the
 * real-key region, run against three prefixes --
 *
 *   199,999,995  the evaluated prefix (4 padding keys)
 *   199,999,991  real keys only (0 padding keys)
 *   200,000,000  the whole file, as uint64 (9 padding keys)
 *
 * -- for SPC at C = 2 and C = 3, with binary search as the control that
 * cannot care. If the padding is costing probes, SPC's mean falls on the
 * real-keys-only prefix while binary's does not move.
 *
 * This harness answers a question; it publishes no figure on its own. Any
 * number quoted from it must reach `results/README.md` first.
 *
 */

#include "../core/keyed-search.h"
#include "../utils/sosd-loader.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>
#include <vector>

namespace {

constexpr uint64_t kReal = 199999991ULL;   // real keys only
constexpr uint64_t kEval = 199999995ULL;   // the prefix the paper evaluates
constexpr uint64_t kFull = 200000000ULL;   // the whole file

struct Row {
    const char* label;
    uint64_t n;
    double spc_c2 = 0, spc_c3 = 0, binary_mean = 0;
    double spc_c2_fires = 0, spc_c3_fires = 0;
    long long wrong = 0;
};

/** Mean probes for one algorithm over the shared query set. */
template <typename Arr, typename F>
double mean_probes(const Arr& a, const std::vector<int>& qidx, F run,
                   double* fires, long long* wrong) {
    long long total = 0, total_fires = 0;
    for (int i : qidx) {
        keyed::Stats s;
        const int got = run(a, a[i], &s);
        // First-occurrence semantics: the answer must be the first index
        // holding this key, which for a duplicated key is not i itself.
        auto it = std::lower_bound(a.begin(), a.end(), a[i]);
        if (got != static_cast<int>(it - a.begin())) ++*wrong;
        total += s.probes;
        total_fires += s.guard_fires;
    }
    if (fires) *fires = static_cast<double>(total_fires) / qidx.size();
    return static_cast<double>(total) / qidx.size();
}

Row measure(const std::string& path, const char* label, uint64_t n,
            int n_queries, uint64_t seed) {
    Row r{label, n};

    // uint64_t throughout, so the full file loads without the sortedness
    // failure that forces the int64_t harnesses down to kEval.
    std::vector<uint64_t> a;
    const auto res = spc::data::load_sosd<uint64_t>(path, a, n);
    if (!res.ok) {
        std::printf("  LOAD FAILED (%s): %s\n", label, res.error.c_str());
        return r;
    }

    // Queries are present keys drawn ONLY from the real-key region, so the
    // three prefixes are asked exactly the same questions and no query ever
    // targets a padding key.
    std::mt19937_64 rng(seed);
    std::uniform_int_distribution<int> pick(0, static_cast<int>(kReal) - 1);
    std::vector<int> qidx(n_queries);
    for (int& q : qidx) q = pick(rng);

    keyed::SpcParams P2, P3;
    P2.cycle_length = 2;
    P3.cycle_length = 3;

    r.spc_c2 = mean_probes(a, qidx,
        [&](const std::vector<uint64_t>& arr, uint64_t t, keyed::Stats* s) {
            return keyed::spc(arr, t, P2, s); }, &r.spc_c2_fires, &r.wrong);
    r.spc_c3 = mean_probes(a, qidx,
        [&](const std::vector<uint64_t>& arr, uint64_t t, keyed::Stats* s) {
            return keyed::spc(arr, t, P3, s); }, &r.spc_c3_fires, &r.wrong);
    r.binary_mean = mean_probes(a, qidx,
        [&](const std::vector<uint64_t>& arr, uint64_t t, keyed::Stats* s) {
            return keyed::binary(arr, t, s); }, nullptr, &r.wrong);

    std::printf("  %-28s %12llu %10.2f %10.2f %10.2f %10.2f %10.2f %8lld\n",
                label, static_cast<unsigned long long>(a.size()),
                r.spc_c2, r.spc_c2_fires, r.spc_c3, r.spc_c3_fires,
                r.binary_mean, r.wrong);
    std::fflush(stdout);
    return r;
}

}  // namespace

int main(int argc, char** argv) {
    const std::string path = (argc > 1) ? argv[1]
                                        : "benchmarks/data/fb_full_uint64.bin";
    const int n_queries = (argc > 2) ? std::atoi(argv[2]) : 20000;

    std::printf("=============================================================\n");
    std::printf(" WHAT THE NINE SYNTHETIC TAIL KEYS OF `fb` COST\n");
    std::printf("\n");
    std::printf(" Real keys end at index 199,999,990 (value 2^50). The last\n");
    std::printf(" nine entries are a linear ramp of constant gap 2^64/9 ending\n");
    std::printf(" exactly at UINT64_MAX -- generated padding. The evaluated\n");
    std::printf(" prefix n = 199,999,995 keeps FOUR of them.\n");
    std::printf("\n");
    std::printf(" Same query set in every row: %d present keys drawn only from\n",
                n_queries);
    std::printf(" the real-key region. Keys loaded as uint64_t throughout.\n");
    std::printf(" Binary search is the control: it cannot care about the span.\n");
    std::printf("=============================================================\n");
    std::printf("  %-28s %12s %10s %10s %10s %10s %10s %8s\n",
                "prefix", "n", "SPC C=2", "fires", "SPC C=3", "fires",
                "binary", "wrong");
    std::printf("  %s\n", std::string(104, '-').c_str());

    const Row real = measure(path, "real keys only", kReal, n_queries, 42);
    const Row eval = measure(path, "evaluated (4 padding keys)", kEval, n_queries, 42);
    const Row full = measure(path, "whole file (9 padding keys)", kFull, n_queries, 42);

    std::printf("\n");
    if (real.spc_c2 > 0 && eval.spc_c2 > 0) {
        std::printf("  SPC C=2: evaluated %.2f vs real-only %.2f  =>  padding costs"
                    " %+.2f probes (%+.1f%%)\n",
                    eval.spc_c2, real.spc_c2, eval.spc_c2 - real.spc_c2,
                    100.0 * (eval.spc_c2 - real.spc_c2) / real.spc_c2);
        std::printf("  SPC C=3: evaluated %.2f vs real-only %.2f  =>  padding costs"
                    " %+.2f probes (%+.1f%%)\n",
                    eval.spc_c3, real.spc_c3, eval.spc_c3 - real.spc_c3,
                    100.0 * (eval.spc_c3 - real.spc_c3) / real.spc_c3);
        std::printf("  binary : evaluated %.2f vs real-only %.2f  (control; should"
                    " move only with ceil(log2 n))\n",
                    eval.binary_mean, real.binary_mean);
    }
    if (full.spc_c2 > 0) {
        std::printf("  whole file, SPC C=2: %.2f  (all nine padding keys)\n",
                    full.spc_c2);
    }
    const long long wrong = real.wrong + eval.wrong + full.wrong;
    std::printf("\n  wrong answers across all rows: %lld%s\n", wrong,
                wrong == 0 ? "  (first-occurrence semantics verified)" : "  <-- INVALID");
    return 0;
}
