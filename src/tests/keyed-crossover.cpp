/**
 * @file keyed-crossover.cpp
 * @brief Expensive-comparison counts and wall clock after all three algorithms
 *        were rewritten to charge the minimum possible comparisons.
 * @date 2026-11-05
 *
 * An earlier sweep measured the UNOPTIMISED implementations and
 * found the headline metric dishonest: SPC reported 8.38 probes but executed
 * 29.29 comparison operations (3.50 per probe), against binary search's 25.31
 * at 1.04 per probe. In real comparison work SPC was LOSING to binary search.
 *
 * src/core/keyed-search.h rewrites SPC, Santoro & Sidney and binary search so
 * each charges the floor: 2 entry-bounds comparisons, one 3-way comparison per
 * probe, and O(log d) only when duplicates exist. Every other test on a key --
 * plateau checks, slope validity, the Lagrange anchors -- runs on a cheap
 * numeric view.
 *
 * This file answers three questions, the first two being the ones a referee
 * will ask:
 *
 *   1. Is it still CORRECT? Every query is checked against std::lower_bound
 *      first-occurrence semantics on distinct, duplicate-heavy, plateau,
 *      adversarial and exhaustive small-n data.
 *   2. Do the comparison counts now track the probe counts? i.e. is
 *      cmps/probe ~= 1 for all three, so the comparison is fair?
 *   3. Given that, at what per-comparison cost does SPC actually overtake
 *      binary search in wall clock?
 *
 * The fairness point is the whole reason this is worth publishing: Santoro &
 * Sidney had MORE to gain from the rewrite than SPC did (3.05 ops/probe on
 * 17.28 probes, against SPC's 3.50 on 8.38), so the optimisation was not
 * applied selectively in SPC's favour.
 *
 */

#include "../core/keyed-search.h"
#include "../utils/sosd-loader.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>
#include <vector>

uint64_t g_burn_state = 0x9E3779B97F4A7C15ULL;
volatile long long g_sink = 0;

namespace {

int g_cost_iters = 0;

inline void burn() {
    const int c = g_cost_iters;
    if (c <= 0) return;
    uint64_t x = g_burn_state;
    for (int k = 0; k < c; ++k)
        x = x * 6364136223846793005ULL + 1442695040888963407ULL;
    g_burn_state = x;
}

/**
 * @brief Key whose 3-way comparison is expensive and whose numeric view is free.
 *
 * Models a string key: comparing two full keys costs real work, while the
 * first 8 bytes read as an integer are available for free and are monotone
 * with respect to the true ordering.
 */
struct CostlyKey {
    int64_t v = 0;
    CostlyKey() = default;
    explicit CostlyKey(int64_t x) : v(x) {}
};

}  // namespace

// The ONLY expensive operation. Everything else must go through num().
template <>
struct keyed::KeyOps<CostlyKey> {
    static int cmp(const CostlyKey& a, const CostlyKey& b) {
        burn();
        return (a.v < b.v) ? -1 : ((a.v > b.v) ? 1 : 0);
    }
    static int64_t num(const CostlyKey& a) { return a.v; }
};

namespace {

std::vector<int64_t> subsample(const std::vector<int64_t>& full, size_t n) {
    std::vector<int64_t> out;
    out.reserve(n);
    const double stride = static_cast<double>(full.size()) / static_cast<double>(n);
    for (size_t i = 0; i < n; ++i) {
        size_t idx = static_cast<size_t>(static_cast<double>(i) * stride);
        if (idx >= full.size()) idx = full.size() - 1;
        out.push_back(full[idx]);
    }
    return out;
}

double calibrate() {
    const int it = 20; const long long calls = 2000000;
    g_cost_iters = it;
    for (long long i = 0; i < 200000; ++i) burn();
    const auto t0 = std::chrono::steady_clock::now();
    for (long long i = 0; i < calls; ++i) burn();
    const auto t1 = std::chrono::steady_clock::now();
    g_sink += static_cast<long long>(g_burn_state);
    const double tot = std::chrono::duration<double, std::nano>(t1 - t0).count();
    g_cost_iters = 0;
    return tot / (static_cast<double>(calls) * it);
}

struct R { double ns = 0, cmps = 0, probes = 0, reads = 0; long long wrong = 0; };

template <typename F>
R run(const std::vector<CostlyKey>& a, const std::vector<CostlyKey>& qs,
      const std::vector<int>& want, F&& f) {
    constexpr int kReps = 7;
    R r;
    {   // untimed: correctness + counters
        long long c = 0, p = 0, rd = 0;
        for (size_t i = 0; i < qs.size(); ++i) {
            keyed::Stats s;
            const int got = f(a, qs[i], &s);
            if (got != want[i]) ++r.wrong;
            c += s.cmps; p += s.probes; rd += s.reads;
            g_sink += got;
        }
        const double q = static_cast<double>(qs.size());
        r.cmps = c / q; r.probes = p / q; r.reads = rd / q;
    }
    std::vector<double> t;
    for (int rep = 0; rep < kReps; ++rep) {
        long long sink = 0;
        const auto t0 = std::chrono::steady_clock::now();
        for (size_t i = 0; i < qs.size(); ++i) {
            keyed::Stats s;
            sink += f(a, qs[i], &s);
        }
        const auto t1 = std::chrono::steady_clock::now();
        g_sink += sink;
        t.push_back(std::chrono::duration<double, std::nano>(t1 - t0).count() /
                    static_cast<double>(qs.size()));
    }
    std::sort(t.begin(), t.end());
    r.ns = t.front();
    return r;
}

keyed::SpcParams g_P;    // defaults: alpha 0, clamp off, C=3, rho .5, beta .5

int spc_f(const std::vector<CostlyKey>& a, const CostlyKey& t, keyed::Stats* s) {
    return keyed::spc(a, t, g_P, s);
}
int ss_f(const std::vector<CostlyKey>& a, const CostlyKey& t, keyed::Stats* s) {
    return keyed::santoro_sidney(a, t, s);
}
int bin_f(const std::vector<CostlyKey>& a, const CostlyKey& t, keyed::Stats* s) {
    return keyed::binary(a, t, s);
}
// Revision item X4. The crossover was previously measured against
// std::lower_bound-equivalent binary() only, which is the WEAKER of the two
// binary baselines on wall clock: results/family-comparison.txt has branchless
// binary at 638/580/588 ns against branchy binary's higher figures. A threshold
// quoted against the weaker rival is the one number the paper's whole argument
// rests on, so it has to be measured against the stronger one.
int binbl_f(const std::vector<CostlyKey>& a, const CostlyKey& t, keyed::Stats* s) {
    return keyed::binary_branchless(a, t, s);
}

/** Correctness gate over shapes that stress the guard, plateaus and edges. */
bool correctness_gate() {
    std::mt19937_64 rng(4242);
    struct Case { std::string name; std::vector<int64_t> a; };
    std::vector<Case> cases;
    cases.push_back({"empty", {}});
    cases.push_back({"single", {42}});
    cases.push_back({"two", {1, 2}});
    cases.push_back({"all identical", std::vector<int64_t>(500, 7)});
    {
        std::vector<int64_t> a(3000);
        for (size_t i = 0; i < a.size(); ++i) a[i] = static_cast<int64_t>(i) * 10;
        cases.push_back({"linear", a});
    }
    {
        std::vector<int64_t> a(3000);
        for (size_t i = 0; i < a.size(); ++i) {
            const int64_t q = static_cast<int64_t>(i) / 8; a[i] = q * q * q;
        }
        cases.push_back({"cubic", a});
    }
    {
        std::vector<int64_t> a(3000);
        for (size_t i = 0; i < a.size(); ++i)
            a[i] = static_cast<int64_t>(i / 50) * 50;              // plateaus
        cases.push_back({"plateau", a});
    }
    {
        std::vector<int64_t> a(3000);
        for (size_t i = 0; i < a.size(); ++i) a[i] = static_cast<int64_t>(i) - 1500;
        cases.push_back({"spans zero", a});
    }
    {
        std::vector<int64_t> a(3000);
        for (size_t i = 0; i + 1 < a.size(); ++i) a[i] = static_cast<int64_t>(i);
        a[a.size() - 1] = int64_t(1) << 61;                        // huge outlier
        cases.push_back({"huge outlier", a});
    }
    for (size_t n = 1; n <= 40; ++n) {         // exhaustive small n, dups likely
        std::vector<int64_t> a(n);
        std::uniform_int_distribution<int64_t> d(0, static_cast<int64_t>(n));
        for (auto& x : a) x = d(rng);
        std::sort(a.begin(), a.end());
        cases.push_back({"small n=" + std::to_string(n), a});
    }

    g_cost_iters = 0;
    long long total = 0, bad = 0;
    for (const auto& c : cases) {
        std::vector<CostlyKey> keys;
        for (int64_t v : c.a) keys.emplace_back(v);
        std::vector<int64_t> probes;
        for (int64_t v : c.a) {
            probes.push_back(v); probes.push_back(v + 1); probes.push_back(v - 1);
        }
        probes.push_back(-99999); probes.push_back(99999999);
        for (int64_t tv : probes) {
            const CostlyKey t(tv);
            auto it = std::lower_bound(c.a.begin(), c.a.end(), tv);
            const int exp = (it == c.a.end() || *it != tv)
                                ? -1 : static_cast<int>(it - c.a.begin());
            keyed::Stats s1, s2, s3, s4;
            const int r1 = keyed::spc(keys, t, g_P, &s1);
            const int r2 = keyed::santoro_sidney(keys, t, &s2);
            const int r3 = keyed::binary(keys, t, &s3);
            const int r4 = keyed::binary_branchless(keys, t, &s4);
            total += 4;
            if (r1 != exp) { ++bad; if (bad <= 4) std::printf("    SPC [%s] t=%lld got %d want %d\n", c.name.c_str(), (long long)tv, r1, exp); }
            if (r2 != exp) { ++bad; if (bad <= 4) std::printf("    S&S [%s] t=%lld got %d want %d\n", c.name.c_str(), (long long)tv, r2, exp); }
            if (r3 != exp) { ++bad; if (bad <= 4) std::printf("    BIN [%s] t=%lld got %d want %d\n", c.name.c_str(), (long long)tv, r3, exp); }
            if (r4 != exp) { ++bad; if (bad <= 4) std::printf("    BINBL [%s] t=%lld got %d want %d\n", c.name.c_str(), (long long)tv, r4, exp); }
        }
    }
    std::printf("  %lld checks over %zu shapes, %lld failures -> %s\n",
                total, cases.size(), bad, bad ? "*** FAIL ***" : "PASS");
    return bad == 0;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: %s <sosd_full.bin> <label> [n]\n", argv[0]);
        return 1;
    }
    const std::string path = argv[1], label = argv[2];
    const size_t n_want = (argc > 3) ? std::strtoull(argv[3], nullptr, 10) : 20000000;
    // DEFAULT 200,000, NOT 5,000. With 5,000 queries x ~25 reads the touched
    // working set is ~1 MB, which fits in cache; after the warm-up pass the
    // timed passes then measure cache-hot behaviour and SPC appears to BEAT
    // binary search (606 ns vs 777 ns). That is an artifact. At 50,000 and
    // 200,000 queries SPC measures 1220 and 1260 ns against binary's stable
    // 842 and 850 -- binary is cache-insensitive, SPC is not. Do not lower this.
    const size_t kQarg  = (argc > 4) ? std::strtoull(argv[4], nullptr, 10) : 200000;
    // Window length C. The paper leads with C = 2, whose bound
    // 2*ceil(log2 n) + 1 matches Adaptive Search's 2*ceil(log2 n), and
    // reports C = 3 and C = 4 as the rest of the curve. Quoting probes at
    // one C and a bound at another would be the same mixing error as
    // comparing across harnesses.
    if (argc > 5) g_P.cycle_length = std::atoi(argv[5]);
    // argv[6] selects the cost grid; see the grid comment in [3].
    //   0 (default) THRESHOLD   1 CONVERGENCE   2 ZERO COST ONLY
    //
    // Mode 2 is revision item X5/X12. Figure 7's left panel plots the zero-cost
    // row of section [3] and nothing else from the grid, and that row was a
    // single pinned run where Table 7 is a median of three. Ten runs of the
    // full threshold grid is hours of host time for one row, so mode 2 runs the
    // ci = 0 point alone and the ten-run median and IQR are taken over that.
    // It deliberately prints NO crossover bracket: a bracket needs the grid.
    const int grid_sel = (argc > 6) ? std::atoi(argv[6]) : 0;
    const bool high      = (grid_sel == 1);
    const bool zero_only = (grid_sel == 2);

    std::printf("=========================================================\n");
    std::printf(" Minimum-comparison rewrite: %s\n", label.c_str());
    std::printf(" all four algorithms charge 2 bounds + 1 cmp/probe + O(log d)\n");
    std::printf(" bookkeeping runs on a cheap numeric key view (free)\n");
    std::printf(" BRANCHLESS BINARY IS THE FOURTH ALGORITHM (revision item X4).\n");
    std::printf(" Its comparisons are COUNTED here, not assumed: family-comparison.cpp\n");
    std::printf(" hardcodes ceil(log2 n) = 28 for it and charges nothing for the\n");
    std::printf(" lower_bound fixup or the membership test. See keyed-search.h.\n");
    std::printf("=========================================================\n");

    std::printf("\n[1] CORRECTNESS\n");
    if (!correctness_gate()) return 1;

    std::vector<int64_t> raw;
    {
        std::vector<int64_t> full;
        // Cap at LOAD time, not after. fb's last 5 of 200M keys exceed
        // INT64_MAX and break sortedness, so loading the whole file and
        // trimming afterwards fails outright -- which is exactly what happened
        // here: this site passed 0 (load everything) and ignored n_want, so fb
        // was never measured for wall clock at all and the figure silently
        // omitted it. block-accesses.cpp already did this correctly.
        auto res = spc::data::load_sosd<int64_t>(path, full, n_want);
        if (!res.ok) {
            res = spc::data::load_sosd<int64_t>(path, full, spc::data::kFbRealKeys);
        }
        if (!res.ok) { std::fprintf(stderr, "load failed: %s\n", res.error.c_str()); return 1; }
        raw = (n_want >= full.size()) ? full : subsample(full, n_want);
    }
    std::vector<CostlyKey> keys;
    keys.reserve(raw.size());
    for (int64_t v : raw) keys.emplace_back(v);
    const size_t n = keys.size();
    raw.clear(); raw.shrink_to_fit();

    const double ns_it = calibrate();

    std::mt19937_64 rng(20261105);
    const size_t kQ = kQarg;
    std::vector<CostlyKey> qs(kQ);
    {
        std::uniform_int_distribution<size_t> pick(0, n - 1);
        for (auto& t : qs) t = keys[pick(rng)];
    }
    std::vector<int> want(kQ);
    {
        g_cost_iters = 0;
        for (size_t i = 0; i < kQ; ++i) {
            keyed::Stats s;
            want[i] = keyed::binary(keys, qs[i], &s);
        }
    }

    std::printf("\n[2] COMPARISON ACCOUNTING   n = %zu, log2n = %.2f, %.3f ns/burn-iter\n",
                n, std::log2(static_cast<double>(n)), ns_it);
    g_cost_iters = 0;
    const R s0 = run(keys, qs, want, spc_f);
    const R t0 = run(keys, qs, want, ss_f);
    const R b0 = run(keys, qs, want, bin_f);
    const R l0 = run(keys, qs, want, binbl_f);
    std::printf("  %-22s %9s %9s %10s %9s %7s\n",
                "algorithm", "probes", "cmps", "cmps/prb", "reads", "wrong");
    std::printf("  %s\n", std::string(72, '-').c_str());
    char spc_lbl[24];
    std::snprintf(spc_lbl, sizeof spc_lbl, "SPC v3 (C=%d)", g_P.cycle_length);
    std::printf("  %-22s %9.2f %9.2f %10.2f %9.2f %7lld\n", spc_lbl,
                s0.probes, s0.cmps, s0.cmps / s0.probes, s0.reads, s0.wrong);
    std::printf("  %-22s %9.2f %9.2f %10.2f %9.2f %7lld\n", "Santoro-Sidney 1985",
                t0.probes, t0.cmps, t0.cmps / t0.probes, t0.reads, t0.wrong);
    std::printf("  %-22s %9.2f %9.2f %10.2f %9.2f %7lld\n", "Binary (lower_bound)",
                b0.probes, b0.cmps, b0.cmps / b0.probes, b0.reads, b0.wrong);
    std::printf("  %-22s %9.2f %9.2f %10.2f %9.2f %7lld\n", "Binary (branchless)",
                l0.probes, l0.cmps, l0.cmps / l0.probes, l0.reads, l0.wrong);
    std::printf("\n  SPC saves %.2fx the expensive comparisons of binary (lower_bound),\n"
                "            %.2fx of binary (branchless), %.2fx of S&S\n",
                b0.cmps / s0.cmps, l0.cmps / s0.cmps, t0.cmps / s0.cmps);
    // X4's point in one line: branchless does not early-exit on equality, so it
    // charges MORE comparisons than lower_bound binary even though it is faster.
    std::printf("  branchless/lower_bound comparisons: %.2fx  (ceil(log2 n) = %d)\n",
                l0.cmps / b0.cmps,
                static_cast<int>(std::ceil(std::log2(static_cast<double>(n)))));

    std::printf("\n[3] WALL CLOCK vs PER-COMPARISON COST   grid = %s\n",
                zero_only ? "ZERO COST ONLY (X5/X12 dispersion run)"
                          : high ? "CONVERGENCE (to 400 burn iters)"
                                 : "THRESHOLD (to 110 burn iters)");
    // The limit each SPC/rival column must approach in a comparison-dominated
    // regime is the reciprocal of that rival's comparison ratio. Printed here so
    // the convergence claim can be checked against the table without arithmetic
    // done elsewhere.
    std::printf("  comparison-dominated limits: SPC/binlb -> %.2fx, SPC/binbl -> %.2fx,"
                " SPC/S&S -> %.2fx\n",
                s0.cmps / b0.cmps, s0.cmps / l0.cmps, s0.cmps / t0.cmps);
    std::printf("  %10s %10s | %10s %10s %10s %10s | %9s %9s %9s\n",
                "burn it.", "cost ns", "SPC ns", "S&S ns", "bin_lb ns",
                "bin_bl ns", "SPC/binlb", "SPC/binbl", "SPC/S&S");
    std::printf("  %s\n", std::string(112, '-').c_str());
    // Each threshold is reported as a BRACKET: the last grid cost at which SPC
    // was still behind, and the first at which it led. A single number implies a
    // precision this timing does not have.
    double win_bin = -1, win_bl = -1, win_ss = -1;
    double lose_bin = 0, lose_bl = 0, lose_ss = 0;
    // Two grids, selected by argv[6].
    //
    // THRESHOLD (default): finer than the 2026-11-05 run's
    // {0,2,5,10,15,20,30,45,70,110}. That grid jumped 61.9 -> 92.9 ns across the
    // crossover, so "about 93 ns" was the first GRID POINT at which SPC led, not
    // a resolved threshold. W8 makes this threshold the paper's headline, so it
    // is worth resolving. The old grid's points are all retained.
    //
    // CONVERGENCE: reaches far enough up the cost axis for the timing ratio to
    // approach the reciprocal of the comparison ratio. This is not a cosmetic
    // extension. The cost axis is calibrated per run (ns/burn-iter), and on a
    // fast host state 110 burn iterations buys only ~100 ns per comparison --
    // not yet comparison-dominated. The 2026-11-05 run reached 340 ns on the
    // same grid purely because its host state was 3.3x slower per iteration.
    // Quoting a converged ratio therefore requires choosing the grid by
    // measured cost, not by iteration count.
    const std::vector<int> grid_threshold = {0, 2, 5, 10, 15, 18, 20, 22, 24, 26,
                                             28, 30, 33, 36, 40, 45, 55, 70, 90, 110};
    const std::vector<int> grid_converge  = {0, 30, 70, 110, 150, 200, 260, 330, 400};
    // ZERO COST ONLY: the one row Figure 7's left panel reads.
    const std::vector<int> grid_zero      = {0};
    for (int ci : (zero_only ? grid_zero
                             : (high ? grid_converge : grid_threshold))) {
        g_cost_iters = ci;
        const R a = run(keys, qs, want, spc_f);
        const R b = run(keys, qs, want, ss_f);
        const R c = run(keys, qs, want, bin_f);
        const R d = run(keys, qs, want, binbl_f);
        const double cost = ci * ns_it;
        std::printf("  %10d %10.1f | %10.0f %10.0f %10.0f %10.0f | %8.2fx %8.2fx %8.2fx%s\n",
                    ci, cost, a.ns, b.ns, c.ns, d.ns,
                    a.ns / c.ns, a.ns / d.ns, a.ns / b.ns,
                    (a.wrong || b.wrong || c.wrong || d.wrong) ? "  VOID" : "");
        if (win_bin < 0) { if (a.ns < c.ns) win_bin = cost; else lose_bin = cost; }
        if (win_bl  < 0) { if (a.ns < d.ns) win_bl  = cost; else lose_bl  = cost; }
        if (win_ss  < 0) { if (a.ns < b.ns) win_ss  = cost; else lose_ss  = cost; }
        std::fflush(stdout);
    }
    std::printf("\n");
    if (zero_only) {
        // No bracket is printed, and that is load-bearing: generate_figures.py's
        // wall_clock() REQUIRES the bracket lines and will raise on this file,
        // so a dispersion run cannot be silently substituted for the full-grid
        // run that owns Figure 7's right panel. The brackets stay sourced from
        // the full-grid pinned run of this same harness.
        std::printf("  => ZERO COST ONLY: no crossover bracket measured here.\n"
                    "     Brackets come from the full THRESHOLD-grid run of this\n"
                    "     harness. See scripts/dispersion.py --harness crossover.\n");
        std::printf("\n(sink %lld)\n", g_sink);
        return 0;
    }
    if (win_bl >= 0)
        std::printf("  => X4 HEADLINE: SPC overtakes BRANCHLESS BINARY in wall clock\n"
                    "     between %.0f and %.0f ns per comparison\n", lose_bl, win_bl);
    else
        std::printf("  => X4 HEADLINE: SPC never beat branchless binary in the tested\n"
                    "     cost range (max %.0f ns per comparison)\n",
                    (high ? grid_converge.back() : grid_threshold.back()) * ns_it);
    if (win_bin >= 0)
        std::printf("  => SPC overtakes BINARY (lower_bound) between %.0f and %.0f ns per comparison\n",
                    lose_bin, win_bin);
    else
        std::printf("  => SPC never beat binary (lower_bound) in the tested cost range\n");
    if (win_ss >= 0)
        std::printf("  => SPC overtakes SANTORO-SIDNEY between %.0f and %.0f ns per comparison\n",
                    lose_ss, win_ss);

    std::printf("\n(sink %lld)\n", g_sink);
    return 0;
}
