/**
 * @file santoro-sidney-verify.cpp
 * @brief Correctness + cost verification for the Santoro & Sidney (1985) baseline.
 * @date 2026-11-05
 *
 * Follows the pattern of itp-verify.cpp and adaptive-verify.cpp. Two things are
 * checked, and the second matters as much as the first:
 *
 *   1. CORRECTNESS. Every query must return exactly what std::lower_bound
 *      returns -- the FIRST occurrence for present keys, -1 for absent keys --
 *      across distinct, duplicate-heavy, plateau, clustered, adversarial and
 *      degenerate inputs. A baseline that is merely fast is worthless.
 *
 *   2. THEOREM 2.1. The paper proves at most floor(log2 n) ITERATIONS. Because
 *      each iteration charges at most 3 probes (two window ends plus the
 *      unconditional binary step), the probe count must never exceed
 *      3 * (floor(log2 n) + 1) plus the O(log d) first-occurrence tail. If any
 *      query breaches that, the implementation has broken the guard and the
 *      comparison against SPC would be meaningless.
 */

#include "../core/fair-baselines.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <random>
#include <string>
#include <vector>

namespace {

struct Outcome {
    long long queries = 0;
    long long failures = 0;
    long long max_probes = 0;
    long long sum_probes = 0;
    long long bound_breaches = 0;
};

int expected_first_occurrence(const std::vector<int64_t>& a, int64_t t) {
    auto it = std::lower_bound(a.begin(), a.end(), t);
    if (it == a.end() || *it != t) return -1;
    return static_cast<int>(it - a.begin());
}

/** The paper's Theorem 2.1 budget, expressed in probes, plus the duplicate tail. */
long long probe_budget(size_t n, int run_length) {
    const int iters = (n <= 1) ? 1 : (static_cast<int>(std::floor(std::log2(n))) + 1);
    const int dup_tail = (run_length <= 1)
                             ? 0
                             : 2 * (static_cast<int>(std::floor(std::log2(run_length))) + 2);
    return 3LL * iters + dup_tail + 4;   // +4 slack for boundary rounding
}

int longest_run_at(const std::vector<int64_t>& a, int64_t t) {
    auto lo = std::lower_bound(a.begin(), a.end(), t);
    auto hi = std::upper_bound(a.begin(), a.end(), t);
    return static_cast<int>(hi - lo);
}

Outcome run_case(const std::string& name, const std::vector<int64_t>& a,
                 const std::vector<int64_t>& queries, bool verbose) {
    Outcome o;
    for (int64_t t : queries) {
        fair::Stats st;
        const int got = fair::santoro_sidney(a, t, &st);
        const int want = expected_first_occurrence(a, t);

        ++o.queries;
        if (got != want) {
            ++o.failures;
            if (o.failures <= 5) {
                std::printf("    FAIL [%s] target=%lld got=%d want=%d (n=%zu)\n",
                            name.c_str(), static_cast<long long>(t), got, want, a.size());
            }
        }

        o.sum_probes += st.probes;
        o.max_probes = std::max<long long>(o.max_probes, st.probes);

        const long long budget = probe_budget(a.size(), longest_run_at(a, t));
        if (st.probes > budget) {
            ++o.bound_breaches;
            if (o.bound_breaches <= 5) {
                std::printf("    BOUND BREACH [%s] target=%lld probes=%d budget=%lld (n=%zu)\n",
                            name.c_str(), static_cast<long long>(t), st.probes, budget, a.size());
            }
        }
    }

    if (verbose) {
        std::printf("  %-34s n=%-10zu queries=%-7lld fail=%-4lld "
                    "mean_probes=%6.2f max=%-4lld breach=%lld\n",
                    name.c_str(), a.size(), o.queries, o.failures,
                    o.queries ? static_cast<double>(o.sum_probes) / o.queries : 0.0,
                    o.max_probes, o.bound_breaches);
    }
    return o;
}

void accumulate(Outcome& total, const Outcome& part) {
    total.queries += part.queries;
    total.failures += part.failures;
    total.sum_probes += part.sum_probes;
    total.bound_breaches += part.bound_breaches;
    total.max_probes = std::max(total.max_probes, part.max_probes);
}

/** Build a query set that mixes present keys, absent keys and out-of-range keys. */
std::vector<int64_t> make_queries(const std::vector<int64_t>& a, std::mt19937_64& rng,
                                  int count) {
    std::vector<int64_t> q;
    if (a.empty()) {
        q.push_back(0);
        q.push_back(-1);
        return q;
    }
    std::uniform_int_distribution<size_t> pick(0, a.size() - 1);
    for (int i = 0; i < count; ++i) {
        const int64_t v = a[pick(rng)];
        q.push_back(v);                 // present
        q.push_back(v + 1);             // probably absent
        q.push_back(v - 1);             // probably absent
    }
    q.push_back(a.front());
    q.push_back(a.back());
    q.push_back(a.front() - 1000);      // below range
    q.push_back(a.back() + 1000);       // above range
    return q;
}

}  // namespace

int main() {
    std::mt19937_64 rng(20261105);
    Outcome total;

    std::printf("Santoro & Sidney (1985) baseline verification\n");
    std::printf("Reference: std::lower_bound first-occurrence semantics\n");
    std::printf("Budget:    3*(floor(log2 n)+1) probes + O(log d) duplicate tail\n\n");

    // ---- degenerate and tiny inputs -------------------------------------
    std::printf("Degenerate inputs:\n");
    {
        std::vector<int64_t> empty;
        accumulate(total, run_case("empty array", empty, {0, 1, -1}, true));

        accumulate(total, run_case("single element", {42}, {41, 42, 43}, true));
        accumulate(total, run_case("two elements", {1, 2}, {0, 1, 2, 3}, true));
        accumulate(total, run_case("all identical (n=1000)",
                                   std::vector<int64_t>(1000, 7),
                                   {6, 7, 8}, true));
    }

    // ---- distinct keys, several scales -----------------------------------
    std::printf("\nDistinct keys (uniform):\n");
    for (size_t n : {size_t(10), size_t(1000), size_t(100000), size_t(2000000)}) {
        std::vector<int64_t> a(n);
        std::uniform_int_distribution<int64_t> d(0, static_cast<int64_t>(n) * 10);
        for (auto& v : a) v = d(rng);
        std::sort(a.begin(), a.end());
        a.erase(std::unique(a.begin(), a.end()), a.end());
        accumulate(total, run_case("uniform distinct", a, make_queries(a, rng, 400), true));
    }

    // ---- duplicate-heavy, mirroring wiki_ts' 54.78% duplicate rate -------
    std::printf("\nDuplicate-heavy (mirrors wiki_ts ~55%% duplicates):\n");
    for (int dup_pct : {30, 55, 90}) {
        const size_t n = 200000;
        std::vector<int64_t> a;
        a.reserve(n);
        std::uniform_int_distribution<int> coin(1, 100);
        int64_t v = 0;
        while (a.size() < n) {
            const int runlen = (coin(rng) <= dup_pct) ? (1 + coin(rng) % 40) : 1;
            for (int k = 0; k < runlen && a.size() < n; ++k) a.push_back(v);
            v += 1 + coin(rng) % 5;
        }
        std::sort(a.begin(), a.end());
        accumulate(total, run_case("dup " + std::to_string(dup_pct) + "%", a,
                                   make_queries(a, rng, 400), true));
    }

    // ---- adversarial shapes that defeat interpolation --------------------
    std::printf("\nAdversarial (interpolation-hostile):\n");
    {
        // Exponential: a handful of huge values after a dense low cluster.
        // This is the classic O(n) worst case for unguarded interpolation.
        const size_t n = 100000;
        std::vector<int64_t> a(n);
        for (size_t i = 0; i < n; ++i) {
            a[i] = (i < n - 20) ? static_cast<int64_t>(i)
                                : static_cast<int64_t>(1) << (40 + (i - (n - 20)));
        }
        std::sort(a.begin(), a.end());
        accumulate(total, run_case("exponential tail", a, make_queries(a, rng, 400), true));
    }
    {
        // Two dense clusters separated by an enormous gap, like fb's outliers.
        const size_t half = 50000;
        std::vector<int64_t> a;
        a.reserve(half * 2);
        for (size_t i = 0; i < half; ++i) a.push_back(static_cast<int64_t>(i));
        for (size_t i = 0; i < half; ++i)
            a.push_back(static_cast<int64_t>(1e15) + static_cast<int64_t>(i));
        accumulate(total, run_case("bimodal, huge gap", a, make_queries(a, rng, 400), true));
    }
    {
        // Single enormous outlier: y collapses toward 0 for almost every query.
        const size_t n = 100000;
        std::vector<int64_t> a(n);
        for (size_t i = 0; i < n - 1; ++i) a[i] = static_cast<int64_t>(i);
        a[n - 1] = static_cast<int64_t>(1) << 62;
        accumulate(total, run_case("single huge outlier", a, make_queries(a, rng, 400), true));
    }
    {
        // Negative keys, to confirm no unsigned/sign assumptions leaked in.
        const size_t n = 50000;
        std::vector<int64_t> a(n);
        for (size_t i = 0; i < n; ++i) a[i] = static_cast<int64_t>(i) - 25000;
        accumulate(total, run_case("spans zero (negatives)", a, make_queries(a, rng, 400), true));
    }

    // ---- exhaustive small-n sweep: every array, every query --------------
    std::printf("\nExhaustive small-n sweep (every size, every in/out-of-range query):\n");
    {
        Outcome sweep;
        for (size_t n = 1; n <= 64; ++n) {
            for (int rep = 0; rep < 20; ++rep) {
                std::vector<int64_t> a(n);
                std::uniform_int_distribution<int64_t> d(0, static_cast<int64_t>(n));
                for (auto& x : a) x = d(rng);       // duplicates intentionally likely
                std::sort(a.begin(), a.end());
                std::vector<int64_t> q;
                for (int64_t t = -2; t <= static_cast<int64_t>(n) + 2; ++t) q.push_back(t);
                accumulate(sweep, run_case("sweep", a, q, false));
            }
        }
        std::printf("  %-34s %lld queries, fail=%lld, max_probes=%lld, breach=%lld\n",
                    "n = 1..64 x 20 reps", sweep.queries, sweep.failures,
                    sweep.max_probes, sweep.bound_breaches);
        accumulate(total, sweep);
    }

    std::printf("\n=====================================================\n");
    std::printf("TOTAL queries          : %lld\n", total.queries);
    std::printf("Correctness failures   : %lld\n", total.failures);
    std::printf("Theorem 2.1 breaches   : %lld\n", total.bound_breaches);
    std::printf("Max probes seen        : %lld\n", total.max_probes);
    std::printf("=====================================================\n");

    const bool ok = (total.failures == 0 && total.bound_breaches == 0);
    std::printf("%s\n", ok ? "PASS - baseline is correct and respects its own bound"
                           : "FAIL - do not use this baseline for any reported number");
    return ok ? 0 : 1;
}
