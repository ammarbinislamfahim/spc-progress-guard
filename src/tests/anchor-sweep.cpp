/**
 * @file anchor-sweep.cpp
 * @brief Why four anchors? The one constant that was never swept.
 * @date 2026-11-05
 *
 * WHY THIS EXISTS
 * ---------------
 * Asked where the 4-anchor Lagrange predictor came from, the author answered:
 * "no specific reason to take only 4 points, it is that is it not too little
 * and not too much". Every other constant in SPC has a sweep behind it --
 * alpha (alpha-sweep.txt), and C, rho, beta and the slope clamp each had a
 * sweep of their own on an earlier harness. The anchor count has
 * none. A referee will ask "why 4?" and the honest answer today is a shrug.
 *
 * It is not a formality. The interpolating polynomial has degree A-1, so
 * A = 4 fits a CUBIC through four widely spread points. Two findings already
 * on record point the same way:
 *
 *   - guard-ablation notes that the 4-anchor predictor "over-extrapolates on
 *     smoothly curving data at small n";
 *   - alpha-sweep found that a GLOBAL view of the bracket actively HURTS on
 *     real data (books 1.27x worse), because real key distributions have
 *     unrepresentative extremes -- books spans [0, 4.29e9] with a single key
 *     at the maximum.
 *
 * A high-degree fit through spread-out points has exactly that disease, so
 * the live hypothesis is that A = 2 -- plain linear interpolation across the
 * bracket -- may BEAT A = 4 on the real datasets.
 *
 * WHAT IS MEASURED
 *   anchors in {2,3,4,5,6,8} x C in {2,3} at rho = beta = 0.5, clamp off,
 * through keyed-search.h. Every answer verified against std::lower_bound; a
 * nonzero wrong count voids the cell. Reads are reported alongside probes
 * because each extra interior anchor costs one read, and at n = 2e8 each is
 * its own cache line -- so more anchors must EARN their fetches.
 *
 */

#include "../core/keyed-search.h"
#include "../utils/sosd-loader.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <string>
#include <vector>

namespace {

const int kAnchors[] = {2, 3, 4, 5, 6, 8};
const int kCs[]      = {2, 3};
constexpr int NA = 6, NC = 2;

struct Cell { double probes = 0, reads = 0; long long maxp = 0, wrong = 0; };

Cell run(const std::vector<int64_t>& a, const std::vector<int64_t>& qs,
         const std::vector<int>& want, const keyed::SpcParams& P) {
    Cell c;
    long long p = 0, rd = 0;
    for (size_t i = 0; i < qs.size(); ++i) {
        keyed::Stats s;
        const int got = keyed::spc(a, qs[i], P, &s);
        if (got != want[i]) ++c.wrong;
        p += s.probes; rd += s.reads;
        if (s.probes > c.maxp) c.maxp = s.probes;
    }
    const double q = static_cast<double>(qs.size());
    c.probes = p / q; c.reads = rd / q;
    return c;
}

void sweep(const char* label, const std::vector<int64_t>& a, size_t nq,
           double miss, uint64_t seed) {
    const size_t n = a.size();
    if (n < 4) return;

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
    std::printf(" ANCHOR SWEEP -- %s\n", label);
    std::printf(" n = %zu   %zu queries, %.0f%% absent   alpha=0, rho=beta=0.5\n",
                n, nq, miss * 100.0);
    std::printf(" polynomial degree = anchors-1;  2 = linear, 4 = cubic\n");
    std::printf("=========================================================\n");
    std::printf("  %7s", "anchors");
    for (int C : kCs) std::printf("   C=%d probes  C=%d reads  C=%d max", C, C, C);
    std::printf("\n  %s\n", std::string(7 + 34 * NC, '-').c_str());

    double pr[NA][NC];
    long long wr[NA][NC];
    for (int i = 0; i < NA; ++i) for (int j = 0; j < NC; ++j) { pr[i][j] = -1; wr[i][j] = 1; }

    for (int i = 0; i < NA; ++i) {
        std::printf("  %7d", kAnchors[i]);
        for (int j = 0; j < NC; ++j) {
            keyed::SpcParams P;
            P.anchors = kAnchors[i];
            P.cycle_length = kCs[j];
            const Cell c = run(a, qs, want, P);
            pr[i][j] = c.probes; wr[i][j] = c.wrong;
            if (c.wrong) std::printf("   %10s %10s %8s", "VOID", "", "");
            else std::printf("   %10.2f %10.2f %8lld", c.probes, c.reads, c.maxp);
        }
        std::printf("\n");
    }

    std::printf("\n");
    for (int j = 0; j < NC; ++j) {
        // Index 2 is anchors = 4, the shipped value.
        if (wr[2][j]) { std::printf("  C=%d: VOID at anchors=4\n", kCs[j]); continue; }
        const double four = pr[2][j];
        double best = 1e18; int best_a = 0;
        for (int i = 0; i < NA; ++i)
            if (!wr[i][j] && pr[i][j] < best) { best = pr[i][j]; best_a = kAnchors[i]; }
        const double gain = (best > 0) ? four / best : 0.0;
        std::printf("  C=%d: anchors=4 gives %6.2f;  best is %6.2f at anchors=%d"
                    "  ->  %s (%.3fx)\n",
                    kCs[j], four, best, best_a,
                    best_a == 4 ? "4 IS OPTIMAL"
                                : (gain > 1.005 ? "4 IS NOT OPTIMAL" : "tie"),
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
    std::mt19937 r(42);
    std::vector<int64_t> a(10000);
    std::uniform_int_distribution<int64_t> d(0, 1000000000LL);
    for (auto& v : a) v = d(r);
    std::sort(a.begin(), a.end());
    return a;
}

}  // namespace

int main(int argc, char** argv) {
    const char* data_dir = (argc > 1) ? argv[1] : "benchmarks/data/";
    const size_t nq = (argc > 2) ? std::strtoull(argv[2], nullptr, 10) : 5000;
    const double miss = (argc > 3) ? std::strtod(argv[3], nullptr) : 0.3;

    std::printf("=========================================================\n");
    std::printf(" WHY FOUR ANCHORS?\n");
    std::printf(" Every other SPC constant has a sweep behind it. This one\n");
    std::printf(" was chosen as \"not too little and not too much\". The\n");
    std::printf(" polynomial degree is anchors-1, and a high-degree fit\n");
    std::printf(" through spread-out points is exactly what alpha-sweep\n");
    std::printf(" showed hurts on real data.\n");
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
