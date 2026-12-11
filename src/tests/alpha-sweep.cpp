/**
 * @file alpha-sweep.cpp
 * @brief Does the global/local slope blend do anything? Settle alpha properly.
 * @date 2026-11-05
 *
 * WHY THIS EXISTS -- A GAP FOUND BY AUDITING OUR OWN CITATIONS
 * ------------------------------------------------------------
 * The thesis asserts, twice, that "a sweep of 324 configurations found no
 * value of alpha that improves on alpha = 0". That citation does not hold up:
 *
 *   - The 324-configuration sweep was 6 values of C x 6 values of rho x 3
 *     datasets x 3 sizes. It HELD ALPHA FIXED AT 0 and never varied it. Its
 *     own header said "alpha stays 0 throughout: blending is inert there" --
 *     it assumed the conclusion rather than testing it.
 *
 *   - The only sweep that actually varied alpha ran it over
 *     {0, 0.3, 0.5, 0.7, 0.9, 1.0}.
 *     That one used tunable parameters whose defaults are m_min = 0.01 and
 *     m_max = 100 -- THE SLOPE CLAMP WAS ON. The clamp binds on essentially
 *     every prediction at these key spans and replaces the true slope with one
 *     orders of magnitude too large, so it measured alpha against a crippled
 *     predictor.
 *
 * That is exactly the defect that made C = 2 look optimal: a constant chosen
 * on the strength of a measurement taken with the clamp active. C was re-swept
 * after the clamp finding; alpha never was. So alpha = 0 is currently an
 * ASSUMPTION carrying a citation to a sweep that does not support it.
 *
 * WHAT THIS MEASURES
 *   alpha in {0, 0.1, 0.25, 0.5, 0.75, 0.9, 1.0}   the blend weight
 *   C     in {2, 3, 4}                             the window lengths in use
 * at rho = beta = 0.5 with the clamp OFF, through keyed-search.h, which is the
 * harness every current figure comes from. Every answer is verified against
 * std::lower_bound; a nonzero wrong count voids the cell.
 *
 * HOW TO READ IT. alpha = 0 uses the local slope between the last two probes;
 * alpha = 1 uses the global slope across the current bracket. If a dataset's
 * column is flat, blending genuinely is inert and alpha = 0 is as good as
 * anything, which is what the paper currently claims. If it is not flat, the
 * paper has been quoting the wrong constant and the claim must change.
 *
 */

#include "../core/keyed-search.h"
#include "../utils/sosd-loader.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <string>
#include <vector>

namespace {

const double kAlphas[] = {0.0, 0.1, 0.25, 0.5, 0.75, 0.9, 1.0};
const int    kCs[]     = {2, 3, 4};

struct Cell {
    double probes = 0, reads = 0, guards = 0;
    long long maxp = 0, wrong = 0;
};

Cell run(const std::vector<int64_t>& a, const std::vector<int64_t>& qs,
         const std::vector<int>& want, const keyed::SpcParams& P) {
    Cell c;
    long long p = 0, rd = 0, g = 0;
    for (size_t i = 0; i < qs.size(); ++i) {
        keyed::Stats s;
        const int got = keyed::spc(a, qs[i], P, &s);
        if (got != want[i]) ++c.wrong;
        p += s.probes; rd += s.reads; g += s.guard_fires;
        if (s.probes > c.maxp) c.maxp = s.probes;
    }
    const double q = static_cast<double>(qs.size());
    c.probes = p / q; c.reads = rd / q; c.guards = g / q;
    return c;
}

void sweep(const char* label, const std::vector<int64_t>& a, size_t nq,
           double miss, uint64_t seed) {
    const size_t n = a.size();
    if (n < 2) return;

    std::mt19937_64 rng(seed);
    std::uniform_int_distribution<size_t> pick(0, n - 1);
    std::uniform_real_distribution<double> coin(0.0, 1.0);
    std::vector<int64_t> qs(nq);
    for (auto& q : qs) {
        const int64_t k = a[pick(rng)];
        q = (coin(rng) < miss) ? k + 1 : k;
    }
    std::vector<int> want(nq);
    for (size_t i = 0; i < nq; ++i) {
        auto it = std::lower_bound(a.begin(), a.end(), qs[i]);
        want[i] = (it == a.end() || *it != qs[i])
                      ? -1 : static_cast<int>(it - a.begin());
    }

    std::printf("\n=========================================================\n");
    std::printf(" ALPHA SWEEP -- %s\n", label);
    std::printf(" n = %zu   %zu queries, %.0f%% absent   rho = beta = 0.5, "
                "clamp off\n", n, nq, miss * 100.0);
    std::printf(" alpha = 0 is the pure LOCAL slope; alpha = 1 the pure "
                "GLOBAL slope\n");
    std::printf("=========================================================\n");
    std::printf("  %7s", "alpha");
    for (int C : kCs) std::printf("  C=%d probes  C=%d max", C, C);
    std::printf("\n  %s\n", std::string(7 + 22 * 3, '-').c_str());

    // Cache every cell so the verdict block below does not re-run the sweep.
    double pr[7][3];
    long long wr[7][3];
    for (size_t i = 0; i < 7; ++i)
        for (size_t j = 0; j < 3; ++j) { pr[i][j] = -1; wr[i][j] = 1; }

    for (size_t i = 0; i < 7; ++i) {
        std::printf("  %7.2f", kAlphas[i]);
        for (size_t j = 0; j < 3; ++j) {
            keyed::SpcParams P;
            P.alpha = kAlphas[i];
            P.cycle_length = kCs[j];
            const Cell c = run(a, qs, want, P);
            pr[i][j] = c.probes; wr[i][j] = c.wrong;
            if (c.wrong) std::printf("  %10s %8s", "VOID", "");
            else         std::printf("  %10.2f %8lld", c.probes, c.maxp);
        }
        std::printf("\n");
    }

    // The question the paper needs answered, as a number rather than left to
    // the reader: at the SAME C, does any alpha > 0 beat alpha = 0?
    std::printf("\n");
    for (size_t j = 0; j < 3; ++j) {
        if (wr[0][j]) { std::printf("  C=%d: VOID at alpha=0\n", kCs[j]); continue; }
        const double z = pr[0][j];
        double best = 1e18, best_a = 0;
        for (size_t i = 1; i < 7; ++i)
            if (!wr[i][j] && pr[i][j] < best) { best = pr[i][j]; best_a = kAlphas[i]; }
        const double gain = (best > 0) ? z / best : 0.0;
        std::printf("  C=%d: alpha=0 gives %6.2f;  best alpha>0 is %6.2f at "
                    "alpha=%.2f  ->  %-15s (%.3fx)\n",
                    kCs[j], z, best, best_a,
                    gain > 1.005 ? "BLENDING HELPS"
                                 : (gain < 0.995 ? "blending hurts"
                                                 : "no difference"),
                    gain);
    }
    std::fflush(stdout);
}

std::vector<int64_t> analytic(const char* which) {
    if (std::strcmp(which, "linear") == 0) {
        std::vector<int64_t> a(10000);
        for (int i = 0; i < 10000; ++i) a[i] = static_cast<int64_t>(i) * 10;
        return a;
    }
    if (std::strcmp(which, "cubic") == 0) {
        std::vector<int64_t> a(10000);
        for (int i = 0; i < 10000; ++i) { const int64_t v = i / 8; a[i] = v * v * v; }
        return a;
    }
    if (std::strcmp(which, "quadratic") == 0) {
        std::vector<int64_t> a(5000);
        for (int i = 0; i < 5000; ++i) a[i] = static_cast<int64_t>(i) * i;
        return a;
    }
    if (std::strcmp(which, "uniform_random") == 0) {
        std::mt19937 r(42);
        std::vector<int64_t> a(10000);
        std::uniform_int_distribution<int64_t> d(0, 1000000000LL);
        for (auto& v : a) v = d(r);
        std::sort(a.begin(), a.end());
        return a;
    }
    return {};
}

}  // namespace

int main(int argc, char** argv) {
    const char* data_dir = (argc > 1) ? argv[1] : "benchmarks/data/";
    const size_t nq = (argc > 2) ? std::strtoull(argv[2], nullptr, 10) : 20000;
    const double miss = (argc > 3) ? std::strtod(argv[3], nullptr) : 0.3;

    std::printf("=========================================================\n");
    std::printf(" IS THE GLOBAL/LOCAL SLOPE BLEND INERT?\n");
    std::printf(" The thesis claims alpha = 0 is optimal and cites a sweep of\n");
    std::printf(" 324 configurations. That sweep holds alpha AT 0 and never\n");
    std::printf(" varies it; the only sweep that did vary alpha ran with the\n");
    std::printf(" slope clamp ON, against a crippled predictor. This settles\n");
    std::printf(" the question under the harness the paper actually uses.\n");
    std::printf("=========================================================\n");

    for (const char* nm : {"linear", "cubic", "quadratic", "uniform_random"})
        sweep(nm, analytic(nm), 1000, miss, 42);

    for (const char* d : {"books", "wiki_ts", "fb"}) {
        std::vector<int64_t> a;
        const std::string path = std::string(data_dir) + d + "_full_uint64.bin";
        auto r = spc::data::load_sosd<int64_t>(path, a, 0);
        if (!r.ok) r = spc::data::load_sosd<int64_t>(path, a, spc::data::kFbRealKeys);
        if (!r.ok) { std::printf("\n  %s: %s\n", d, r.error.c_str()); continue; }
        sweep((std::string(d) + "_FULL_200M").c_str(), a, nq, miss, 20261105ULL);
    }
    return 0;
}
