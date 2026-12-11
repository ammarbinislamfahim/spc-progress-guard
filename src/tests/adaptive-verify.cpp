/**
 * @file adaptive-verify.cpp
 * @brief Correctness and worst-case verification for the Adaptive Search baseline.
 * @date 2026-11-04
 *
 * Bonasera et al. state (conclusion 2) that AS needs "between log n and
 * 2 log n accesses", and close the paper by asking whether the 2 log n worst
 * case is reachable in practice. Their structural guarantee is that each
 * iteration at least halves the interval ("at the end of the iteration ...
 * clearly |S'| < |S|/2"), so there are at most ceil(log2 n) iterations, each
 * costing one probe plus a second when the median fallback fires.
 *
 * Bracketing probes are therefore exactly `iterations + median_fallbacks`,
 * and the assertion is
 *
 *     iterations + median_fallbacks <= 2 * ceil(log2 n)
 *
 * which is the paper's stated worst case. Duplicate-resolution probes are
 * excluded from the assertion because they are our addition, not AS's - the
 * paper assumes distinct keys.
 *
 * An implementation that violates this is not AS, and benchmarking SPC
 * against it would be worse than having no AS baseline. Input families mirror
 * src/tests/itp-verify.cpp so both competitors are exercised identically.
 */

#include "../core/adaptive-search-baseline.h"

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
    const int budget = adaptive::budget_for(arr.size());
    long long wrong = 0, violations = 0;
    int max_bracket = 0, max_probes = 0, max_fallbacks = 0;
    double sum_bracket = 0;
    std::string detail;

    for (int64_t t : queries) {
        adaptive::Stats s;
        const int got = adaptive::search(arr, t, &s);
        const int want = oracle(arr, t);
        ++g_queries;

        const int bracket = s.iterations + s.median_fallbacks;

        if (got != want) {
            ++wrong; ++g_wrong;
            if (detail.empty())
                detail = "wrong: target=" + std::to_string(t) +
                         " got=" + std::to_string(got) +
                         " want=" + std::to_string(want);
        }
        if (bracket > budget) {
            ++violations; ++g_bound_violations;
            if (detail.empty())
                detail = "bound violated: target=" + std::to_string(t) +
                         " bracketing probes=" + std::to_string(bracket) +
                         " budget=" + std::to_string(budget);
        }
        max_bracket = std::max(max_bracket, bracket);
        max_probes = std::max(max_probes, s.probes);
        max_fallbacks = std::max(max_fallbacks, s.median_fallbacks);
        sum_bracket += bracket;
    }

    const double mean = queries.empty() ? 0.0 : sum_bracket / queries.size();
    std::cout << "  " << std::left << std::setw(32) << label
              << std::right << std::setw(10) << arr.size()
              << std::setw(8) << queries.size()
              << std::setw(9) << budget
              << std::setw(8) << max_bracket
              << std::setw(10) << std::fixed << std::setprecision(2) << mean
              << std::setw(9) << max_probes
              << std::setw(7) << max_fallbacks
              << "   " << ((wrong || violations) ? "FAIL" : "ok") << "\n";
    if (!detail.empty()) std::cout << "      " << detail << "\n";
}

}  // namespace

int main() {
    std::cout << "=== Adaptive Search baseline verification ===\n"
              << "  budget = 2*ceil(log2 n), the paper's stated worst case\n"
              << "  'maxBr' counts bracketing probes (iterations + median\n"
              << "  fallbacks); 'maxProbe' also includes first-occurrence\n"
              << "  resolution on duplicates, which is our addition.\n\n"
              << "  " << std::left << std::setw(32) << "input family"
              << std::right << std::setw(10) << "n" << std::setw(8) << "queries"
              << std::setw(9) << "budget" << std::setw(8) << "maxBr"
              << std::setw(10) << "meanBr" << std::setw(9) << "maxProbe"
              << std::setw(7) << "maxFB"
              << "   status\n"
              << "  " << std::string(103, '-') << "\n";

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

    for (int p : {8, 9, 10, 14}) {
        const int sz = 1 << p;
        std::vector<int64_t> a(sz);
        for (int i = 0; i < sz; ++i) a[i] = i * 7;
        std::vector<int64_t> q;
        for (int k = 0; k < 1000; ++k) q.push_back(a[rng() % sz]);
        check("power of two n=2^" + std::to_string(p), a, q);
    }

    // Adversarial for interpolation: one huge outlier drags every estimate to
    // the bottom of the array. This is the shape the paper's worst case
    // describes, so it is where 2 log n should be approached if anywhere.
    {   std::vector<int64_t> a(n);
        for (int i = 0; i < n - 1; ++i) a[i] = i;
        a[n - 1] = 1000000000LL;
        std::vector<int64_t> q;
        for (int k = 0; k < 2000; ++k) q.push_back(a[rng() % n]);
        check("outlier (IS worst case)", a, q); }

    std::cout << "\n  " << std::string(103, '-') << "\n"
              << "  queries checked  : " << g_queries << "\n"
              << "  wrong answers    : " << g_wrong << "\n"
              << "  bound violations : " << g_bound_violations << "\n";

    if (g_wrong == 0 && g_bound_violations == 0) {
        std::cout << "\nRESULT: Adaptive Search returns the correct first occurrence on\n"
                     "        every query and never exceeds 2*ceil(log2 n) bracketing\n"
                     "        probes.\n";
        return 0;
    }
    std::cout << "\nRESULT: FAILED - do not use these Adaptive Search numbers.\n";
    return 1;
}
