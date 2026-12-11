/**
 * @file itp-verify.cpp
 * @brief Correctness and minmax-bound verification for the ITP baseline.
 * @date 2026-11-04
 *
 * ITP's defining property is its worst-case guarantee: at most ceil(log2 n)
 * bracketing queries in the strict variant, or ceil(log2 n) + 1 in the relaxed
 * variant used here (Oliveira & Takahashi, equation 7). An implementation that
 * violates that bound is not ITP, and publishing against it would be worse
 * than having no ITP baseline at all. This test therefore asserts the bound on
 * every query rather than merely reporting the observed maximum.
 *
 * Two things are checked for every query on every input family:
 *   1. the returned index equals std::lower_bound's first occurrence (or -1);
 *   2. stats.iterations <= ceil(log2 n) + 1.
 *
 * Input families mirror src/tests/int64-equivalence-test.cpp so that ITP is
 * exercised on exactly the inputs the rest of the suite uses.
 */

#include "../core/itp-baseline.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <limits>
#include <random>
#include <string>
#include <vector>

namespace {

long long g_queries = 0;
long long g_wrong = 0;
long long g_bound_violations = 0;

int oracle(const std::vector<int64_t>& a, int64_t t) {
    auto it = std::lower_bound(a.begin(), a.end(), t);
    if (it == a.end() || *it != t) return -1;
    return static_cast<int>(it - a.begin());
}

void check(const std::string& label, const std::vector<int64_t>& arr,
           const std::vector<int64_t>& queries) {
    const int budget = itp::budget_for(arr.size());
    long long wrong = 0, violations = 0;
    int max_iter = 0, max_probes = 0;
    double sum_iter = 0;
    std::string detail;

    for (int64_t t : queries) {
        itp::Stats s;
        const int got = itp::search(arr, t, &s);
        const int want = oracle(arr, t);
        ++g_queries;

        if (got != want) {
            ++wrong; ++g_wrong;
            if (detail.empty())
                detail = "wrong: target=" + std::to_string(t) +
                         " got=" + std::to_string(got) +
                         " want=" + std::to_string(want);
        }
        if (s.iterations > budget) {
            ++violations; ++g_bound_violations;
            if (detail.empty())
                detail = "bound violated: target=" + std::to_string(t) +
                         " iterations=" + std::to_string(s.iterations) +
                         " budget=" + std::to_string(budget);
        }
        max_iter = std::max(max_iter, s.iterations);
        max_probes = std::max(max_probes, s.probes);
        sum_iter += s.iterations;
    }

    const double mean = queries.empty() ? 0.0 : sum_iter / queries.size();
    std::cout << "  " << std::left << std::setw(32) << label
              << std::right << std::setw(10) << arr.size()
              << std::setw(8) << queries.size()
              << std::setw(9) << budget
              << std::setw(8) << max_iter
              << std::setw(10) << std::fixed << std::setprecision(2) << mean
              << std::setw(9) << max_probes
              << "   " << ((wrong || violations) ? "FAIL" : "ok") << "\n";
    if (!detail.empty()) std::cout << "      " << detail << "\n";
}

}  // namespace

int main() {
    std::cout << "=== ITP baseline verification ===\n"
              << "  budget = ceil(log2 n) + 1 (relaxed variant, equation 7)\n"
              << "  'iters' counts ITP bracketing queries only; 'probes' also\n"
              << "  includes first-occurrence resolution on duplicates.\n\n"
              << "  " << std::left << std::setw(32) << "input family"
              << std::right << std::setw(10) << "n" << std::setw(8) << "queries"
              << std::setw(9) << "budget" << std::setw(8) << "maxIt"
              << std::setw(10) << "meanIt" << std::setw(9) << "maxProbe"
              << "   status\n"
              << "  " << std::string(96, '-') << "\n";

    std::mt19937 rng(42);
    const int n = 10000;

    {   std::vector<int64_t> a(n);
        for (int i = 0; i < n; ++i) a[i] = i;
        std::vector<int64_t> q;
        for (int k = 0; k < 2000; ++k) q.push_back(rng() % n);
        check("linear y=x", a, q); }

    {   std::vector<int64_t> a(n);
        for (int i = 0; i < n; ++i) a[i] = i * 10;
        std::vector<int64_t> q;
        for (int k = 0; k < 2000; ++k) q.push_back(a[rng() % n]);
        check("linear y=10x", a, q); }

    {   std::vector<int64_t> a(n);
        std::uniform_int_distribution<int> d(0, 10 * n);
        for (int i = 0; i < n; ++i) a[i] = d(rng);
        std::sort(a.begin(), a.end());
        std::vector<int64_t> q;
        for (int k = 0; k < 2000; ++k) q.push_back(a[rng() % n]);
        check("uniform random", a, q); }

    {   std::vector<int64_t> a(n);
        for (int i = 0; i < n; ++i) a[i] = static_cast<int64_t>(i) * i;
        std::vector<int64_t> q;
        for (int k = 0; k < 2000; ++k) q.push_back(a[rng() % n]);
        check("quadratic y=x^2", a, q); }

    {   std::vector<int64_t> a(n);
        for (int i = 0; i < n; ++i) { int64_t s = i / 8; a[i] = s * s * s; }
        std::vector<int64_t> q;
        for (int k = 0; k < 2000; ++k) q.push_back(a[rng() % n]);
        check("cubic y=(x/8)^3", a, q); }

    {   std::vector<int64_t> a(n);
        for (int i = 0; i < n; ++i) a[i] = (i / 100) * 100;
        std::vector<int64_t> q;
        for (int k = 0; k < 2000; ++k) q.push_back(a[rng() % n]);
        check("plateau (100x100 duplicates)", a, q); }

    {   std::vector<int64_t> a(n, 7);
        std::vector<int64_t> q(500, 7);
        check("all-equal", a, q); }

    {   std::vector<int64_t> a(n);
        for (int i = 0; i < n; ++i) a[i] = i * 4;
        std::vector<int64_t> q;
        for (int k = 0; k < 1000; ++k) q.push_back((rng() % (4 * n)) | 1);
        q.push_back(-99999);
        q.push_back(4LL * n + 99999);
        check("absent + out-of-range keys", a, q); }

    {   std::vector<int64_t> a;
        for (int i = 0; i < 500; ++i) a.push_back(static_cast<int64_t>(i) * 4000000);
        a.push_back(std::numeric_limits<int>::max());
        std::sort(a.begin(), a.end());
        std::vector<int64_t> q = a;
        q.push_back(0);
        check("large values", a, q); }

    {   std::vector<int64_t> a;
        a.push_back(std::numeric_limits<int64_t>::min() / 2);
        for (int i = 0; i < 500; ++i) a.push_back(static_cast<int64_t>(i) * 1000);
        a.push_back(std::numeric_limits<int64_t>::max() / 2);
        std::sort(a.begin(), a.end());
        std::vector<int64_t> q = a;
        check("int64 extremes", a, q); }

    for (int sz = 1; sz <= 6; ++sz) {
        std::vector<int64_t> a(sz);
        for (int i = 0; i < sz; ++i) a[i] = i * 3;
        std::vector<int64_t> q;
        for (int v = -2; v <= sz * 3 + 2; ++v) q.push_back(v);
        check("tiny n=" + std::to_string(sz), a, q);
    }

    // Powers of two: the strict variant degenerates to bisection here, which
    // is exactly why the relaxed variant is used.
    for (int p : {8, 9, 10, 14}) {
        const int sz = 1 << p;
        std::vector<int64_t> a(sz);
        for (int i = 0; i < sz; ++i) a[i] = i * 7;
        std::vector<int64_t> q;
        for (int k = 0; k < 1000; ++k) q.push_back(a[rng() % sz]);
        check("power of two n=2^" + std::to_string(p), a, q);
    }

    std::cout << "\n  " << std::string(96, '-') << "\n"
              << "  queries checked  : " << g_queries << "\n"
              << "  wrong answers    : " << g_wrong << "\n"
              << "  bound violations : " << g_bound_violations << "\n";

    if (g_wrong == 0 && g_bound_violations == 0) {
        std::cout << "\nRESULT: ITP returns the correct first occurrence on every query\n"
                     "        and never exceeds ceil(log2 n) + 1 bracketing queries.\n";
        return 0;
    }
    std::cout << "\nRESULT: FAILED - do not use these ITP numbers.\n";
    return 1;
}
