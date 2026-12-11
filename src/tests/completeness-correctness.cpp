/**
 * @file completeness-correctness.cpp
 * @brief Correctness and worst-case-bound verification for the four
 *        completeness members of group A.
 * @date 2026-11-05
 *
 * WHAT THIS CHECKS, and why the second half matters more than the first.
 *
 * Correctness against std::lower_bound over seven adversarial shapes is the
 * easy part. The part that actually feeds the paper is the BOUND column: two
 * of these algorithms are quoted in the family table with a proved worst
 * case, and one of them -- IBS at 2*ceil(log2 n) -- lands on the SAME bound as
 * Adaptive Search, which puts it inside the matched-bound comparison the
 * headline claim rests on. A bound we assert but never test is exactly the
 * kind of thing a referee instruments, so every shape here reports the
 * observed maximum probe count beside the stated bound.
 *
 *   IOBS                     ceil(log2 n) + 1     one interpolation, then binary
 *   IBS                      2*ceil(log2 n) + 1   interp + forced bisect, per iter
 *   Willard SIMPLE.RETRIEVE  3*ceil(log2 n)       bisect every third iteration
 *   Interpolation-Sequential NONE                 Theta(n); cap-checked only
 *
 * The +1 on IBS is ours, not Mohammed et al.'s: their loop condition is
 * `left < right`, so a one-element interval leaves the loop unprobed and is
 * tested by lines 28-29 afterwards. That trailing probe can land on top of a
 * full halving schedule, so the honest bound carries it.
 *
 */

#include "../core/keyed-search.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <random>
#include <string>
#include <vector>

namespace {

struct Budget {
    long long iobs = 0, ibs = 0, willard = 0;
};

Budget budgets_for(size_t n) {
    Budget b;
    if (n < 2) { b.iobs = b.ibs = b.willard = 2; return b; }
    const long long c = static_cast<long long>(
        std::ceil(std::log2(static_cast<double>(n))));
    b.iobs    = c + 1;
    b.ibs     = 2 * c + 1;
    b.willard = 3 * c;
    return b;
}

}  // namespace

int main() {
    std::mt19937_64 rng(20261105ULL);

    auto uni = [](std::mt19937_64& r) {
        std::vector<int64_t> a(5000);
        std::uniform_int_distribution<int64_t> d(0, 1000000);
        for (auto& v : a) v = d(r);
        std::sort(a.begin(), a.end()); return a;
    };
    auto dup = [](std::mt19937_64& r) {
        std::vector<int64_t> a(5000);
        std::uniform_int_distribution<int64_t> d(0, 50);
        for (auto& v : a) v = d(r);
        std::sort(a.begin(), a.end()); return a;
    };
    auto quad = [](std::mt19937_64&) {
        std::vector<int64_t> a(5000);
        for (int i = 0; i < 5000; ++i) a[i] = static_cast<int64_t>(i) * i;
        return a;
    };
    auto expo = [](std::mt19937_64&) {
        std::vector<int64_t> a; int64_t v = 1;
        while (a.size() < 40) { a.push_back(v); v *= 2; }
        return a;
    };
    auto flat = [](std::mt19937_64&) { return std::vector<int64_t>(3000, 42); };
    auto tiny = [](std::mt19937_64&) { return std::vector<int64_t>{1, 5, 5, 9}; };
    // The shape that breaks naive interpolation: one colossal gap at the top,
    // so the slope computed from the endpoints is wrong everywhere else.
    auto cliff = [](std::mt19937_64&) {
        std::vector<int64_t> a(5000);
        for (int i = 0; i < 4999; ++i) a[i] = i;
        a[4999] = 1000000000000LL;
        return a;
    };

    std::vector<std::pair<std::string, std::vector<int64_t>>> sets = {
        {"uniform",     uni(rng)},  {"heavy-dup",   dup(rng)},
        {"quadratic",   quad(rng)}, {"exponential", expo(rng)},
        {"all-equal",   flat(rng)}, {"tiny",        tiny(rng)},
        {"cliff",       cliff(rng)}};

    std::printf("\n=================================================================\n");
    std::printf(" COMPLETENESS MEMBERS -- correctness and worst-case bound\n");
    std::printf(" IOBS (Lin 2024) | IBS (Mohammed 2021) | Willard SIMPLE.RETRIEVE\n");
    std::printf(" | Interpolation-Sequential (unbounded, cap-checked)\n");
    std::printf("=================================================================\n");
    std::printf("  %-12s %-24s %7s %9s %8s %7s\n",
                "shape", "algorithm", "wrong", "max probe", "bound", "verdict");
    std::printf("  %s\n", std::string(74, '-').c_str());

    long long total = 0, bad = 0, breaches = 0;

    for (auto& [nm, a] : sets) {
        const Budget bud = budgets_for(a.size());
        const auto wsc = keyed::WillardScale::build(a);

        long long w_iobs = 0, w_ibs = 0, w_wil = 0, w_seq = 0;
        long long m_iobs = 0, m_ibs = 0, m_wil = 0;
        long long capped_seq = 0;

        for (size_t q = 0; q < 6000; ++q) {
            int64_t t;
            if (q % 3 == 0 && !a.empty()) t = a[rng() % a.size()];
            else t = static_cast<int64_t>(rng() % 2000000) - 100;

            auto it = std::lower_bound(a.begin(), a.end(), t);
            const int want = (it == a.end() || *it != t)
                                 ? -1 : static_cast<int>(it - a.begin());

            keyed::Stats s1, s2, s3, s4;
            const int g1 = keyed::iobs(a, t, &s1);
            const int g2 = keyed::ibs(a, t, &s2);
            const int g3 = keyed::willard(a, t, wsc, &s3);
            const int g4 = keyed::interpolation_sequential(a, t, &s4);

            if (g1 != want) ++w_iobs;
            if (g2 != want) ++w_ibs;
            if (g3 != want) ++w_wil;
            if (s4.capped) ++capped_seq; else if (g4 != want) ++w_seq;
            total += 4;

            m_iobs = std::max(m_iobs, s1.probes);
            m_ibs  = std::max(m_ibs,  s2.probes);
            m_wil  = std::max(m_wil,  s3.probes);
        }

        struct Line { const char* nm; long long wrong, maxp, bound; };
        const Line lines[] = {
            {"IOBS",                     w_iobs, m_iobs, bud.iobs},
            {"IBS",                      w_ibs,  m_ibs,  bud.ibs},
            {"Willard SIMPLE.RETRIEVE",  w_wil,  m_wil,  bud.willard},
        };
        for (const auto& L : lines) {
            const bool over = L.maxp > L.bound;
            if (over) ++breaches;
            bad += L.wrong;
            std::printf("  %-12s %-24s %7lld %9lld %8lld %7s\n",
                        nm.c_str(), L.nm, L.wrong, L.maxp, L.bound,
                        (L.wrong || over) ? "FAIL" : "ok");
        }
        bad += w_seq;
        std::printf("  %-12s %-24s %7lld %9s %8s %7s\n",
                    nm.c_str(), "Interpolation-Seq", w_seq,
                    capped_seq ? "capped" : "-", "none",
                    w_seq ? "FAIL" : "ok");
    }

    std::printf("\n  %lld checks, %lld wrong, %lld bound breaches -> %s\n",
                total, bad, breaches,
                (bad || breaches) ? "FAIL" : "PASS");
    return (bad || breaches) ? 1 : 0;
}
