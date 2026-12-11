/**
 * @file gap-dispersion.cpp
 * @brief Measure the key-gap dispersion that governs linear prediction.
 * @date 2026-11-05
 *
 * WHY THIS EXISTS
 * ---------------
 * SPC needs 9.17 probes on books, 10.80 on wiki_ts and 20.38 on fb. We have
 * never explained that ordering. The first explanation offered -- that fb's
 * outliers are intrinsically hard -- was RETRACTED: the cause was the
 * m_min = 0.01 slope clamp, which is now removed, and fb still trails. So the
 * spread is currently unexplained, which is the weakest point in the paper's
 * analysis: a referee can ask "when should I use SPC?" and we cannot answer.
 *
 * Ferragina, Lillo & Vinciguerra (ICML 2020), "Why are learned indexes so
 * effective?", supplies a candidate answer with a proof behind it. Modelling
 * the sorted keys as a stream of gaps g_i = x_i - x_{i-1} that are i.i.d.
 * with mean mu and variance sigma^2, their Theorem 1 states that a straight
 * line of slope 1/mu, permitted error eps, covers in expectation
 *
 *     E[keys covered] = kappa * eps^2,   where kappa = mu^2 / sigma^2
 *
 * and their Theorem 2 states that 1/mu is the OPTIMAL slope. Two consequences
 * for SPC, which is a fixed-slope linear predictor over its current interval:
 *
 *   1. kappa = 1/CV^2, the reciprocal squared coefficient of variation of the
 *      gaps, should order the datasets by how well SPC does. High kappa
 *      (regular gaps) => a line reaches further => fewer probes.
 *   2. SPC v4 estimates its slope as (i_hi - i_lo)/(v_hi - v_lo) over the
 *      tightest PROBED bracket, which is an empirical estimate of 1/mu over
 *      that bracket. Theorem 2 says that is the right target, which is why
 *      alpha = 0 (local slope only) beat every blend with the global slope.
 *
 * WHAT IS REPORTED, AND WHY BOTH VARIANTS ARE NEEDED
 * --------------------------------------------------
 *   global CV   over all n-1 adjacent pairs of the whole array. This is the
 *               statistic for a predictor fitted once to the entire array.
 *   window CV   per-window CV over contiguous windows of W keys, reported as
 *               a median over windows. THIS is the one that should predict
 *               SPC, because after the first two or three probes SPC is
 *               predicting inside a narrow interval, not over the whole
 *               array. A dataset can be globally wild and locally tame.
 *
 * Duplicates contribute gaps of ZERO and are kept, not filtered. They are
 * part of the key-to-position map that SPC has to predict -- wiki_ts is
 * 54.78% duplicates, and dropping them would measure a different array than
 * the one we search. A distinct-keys-only CV is also printed, for contrast.
 *
 * The predicted coverage kappa*eps^2 is printed at two error budgets that
 * have a physical meaning on this hardware:
 *   eps = 8    one 64-byte cache line of 8-byte keys
 *   eps = 512  one 4 KiB page of 8-byte keys
 * Coverage at eps = 512 is the directly interesting number: it estimates how
 * many keys a single straight line locates to within the correct 4 KiB page,
 * which is exactly what our headline block-access result measures.
 *
 * NUMERICS. fb's span is 8.2e18, so a single squared gap reaches 6.7e37 and
 * overflows unsigned 128-bit when summed. All second moments are accumulated
 * in long double (64-bit mantissa, ~19 significant digits), which is ample:
 * we quote CV to three significant figures. Sums of gaps are exact in
 * __int128. The mean is computed first and deviations are accumulated about
 * it in a single pass per window, so no catastrophic cancellation arises.
 *
 * This file only READS the datasets. It includes no search algorithm, and
 */

#include "../utils/sosd-loader.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace {

/** Dispersion of a gap sequence: mean, standard deviation, CV, kappa. */
struct Disp {
    long double mu = 0;        // mean gap
    long double sigma = 0;     // standard deviation of the gaps
    long double cv = 0;        // sigma / mu
    long double kappa = 0;     // mu^2 / sigma^2 = 1 / cv^2
    bool valid = false;        // false when fewer than 2 points, or mu == 0
};

/**
 * @brief Gap dispersion over arr[lo..hi] inclusive.
 *
 * The gaps telescope, so their sum is exactly arr[hi] - arr[lo] and the mean
 * needs no accumulation loop. Squared deviations are then accumulated in one
 * pass. Gaps are differences of a non-decreasing array, so none is negative.
 */
Disp dispersion(const std::vector<uint64_t>& arr, size_t lo, size_t hi) {
    Disp d;
    if (hi <= lo) return d;
    const size_t m = hi - lo;                 // number of gaps
    const __int128 total = static_cast<__int128>(arr[hi]) -
                           static_cast<__int128>(arr[lo]);
    d.mu = static_cast<long double>(total) / static_cast<long double>(m);
    if (!(d.mu > 0)) return d;                // a constant run: no dispersion
    long double ss = 0;
    for (size_t i = lo + 1; i <= hi; ++i) {
        const long double g = static_cast<long double>(arr[i] - arr[i - 1]);
        const long double dv = g - d.mu;
        ss += dv * dv;
    }
    d.sigma = std::sqrt(ss / static_cast<long double>(m));
    d.cv = d.sigma / d.mu;
    d.kappa = (d.cv > 0) ? 1.0L / (d.cv * d.cv) : 0.0L;
    d.valid = true;
    return d;
}

/** Median by partial sort; permutes v. Empty -> 0. */
long double median(std::vector<long double>& v) {
    if (v.empty()) return 0;
    const size_t k = v.size() / 2;
    std::nth_element(v.begin(), v.begin() + static_cast<long>(k), v.end());
    return v[k];
}

/** Quantile q in [0,1] by partial sort; permutes v. Empty -> 0. */
long double quantile(std::vector<long double>& v, double q) {
    if (v.empty()) return 0;
    size_t k = static_cast<size_t>(q * static_cast<double>(v.size() - 1));
    if (k >= v.size()) k = v.size() - 1;
    std::nth_element(v.begin(), v.begin() + static_cast<long>(k), v.end());
    return v[k];
}

/** Expected keys covered by one optimal-slope line at error eps (Thm 1). */
long double coverage(long double kappa, double eps) {
    return kappa * static_cast<long double>(eps) * static_cast<long double>(eps);
}

void report(const char* label, const std::vector<uint64_t>& arr, size_t W) {
    const size_t n = arr.size();
    if (n < 2) { std::printf("  %s: too small\n\n", label); return; }

    // --- duplicate census, needed to interpret the global figure ---
    size_t dups = 0;
    for (size_t i = 1; i < n; ++i) if (arr[i] == arr[i - 1]) ++dups;

    // --- global dispersion, duplicates included ---
    const Disp g = dispersion(arr, 0, n - 1);

    // --- global dispersion over distinct keys only, for contrast ---
    Disp gd;
    {
        std::vector<uint64_t> u;
        u.reserve(n - dups + 1);
        u.push_back(arr[0]);
        for (size_t i = 1; i < n; ++i) if (arr[i] != arr[i - 1]) u.push_back(arr[i]);
        if (u.size() >= 2) gd = dispersion(u, 0, u.size() - 1);
    }

    // --- windowed dispersion: the statistic SPC actually faces ---
    std::vector<long double> cvs, kaps;
    const size_t nw = n / W;
    cvs.reserve(nw);
    kaps.reserve(nw);
    size_t flat = 0;                           // windows that are entirely duplicates
    for (size_t w = 0; w < nw; ++w) {
        const size_t lo = w * W;
        const Disp d = dispersion(arr, lo, lo + W - 1);
        if (!d.valid) { ++flat; continue; }
        cvs.push_back(d.cv);
        kaps.push_back(d.kappa);
    }

    std::vector<long double> tmp = cvs;
    const long double cv_med = median(tmp);
    tmp = cvs;
    const long double cv_p90 = quantile(tmp, 0.90);
    tmp = kaps;
    const long double kap_med = median(tmp);

    std::printf("  %-22s n=%-10zu dup=%5.2f%%  all-duplicate windows=%5.2f%%\n",
                label, n,
                100.0 * static_cast<double>(dups) / static_cast<double>(n - 1),
                nw ? 100.0 * static_cast<double>(flat) / static_cast<double>(nw) : 0.0);
    std::printf("    global  (all pairs)  mu=%-11.4Lg sigma=%-11.4Lg CV=%10.3Lf  kappa=%.4Lg\n",
                g.mu, g.sigma, g.cv, g.kappa);
    if (gd.valid)
        std::printf("    global  (distinct)   mu=%-11.4Lg sigma=%-11.4Lg CV=%10.3Lf  kappa=%.4Lg\n",
                    gd.mu, gd.sigma, gd.cv, gd.kappa);
    std::printf("    window W=%-6zu        CV median=%10.3Lf  CV p90=%10.3Lf  kappa median=%.4Lg\n",
                W, cv_med, cv_p90, kap_med);
    std::printf("    predicted keys covered by ONE optimal-slope line (Thm 1, kappa*eps^2):\n");
    std::printf("      global : eps=8 -> %-12.4Lg eps=512 -> %.4Lg\n",
                coverage(g.kappa, 8), coverage(g.kappa, 512));
    std::printf("      window : eps=8 -> %-12.4Lg eps=512 -> %.4Lg\n",
                coverage(kap_med, 8), coverage(kap_med, 512));
    std::printf("\n");
}

}  // namespace

int main(int argc, char** argv) {
    // usage: gap-dispersion [--window=N] path1 label1 [path2 label2 ...]
    size_t W = 4096;
    // X16, 2026-12-05. 0 = load all keys, which is what every published row
    // of this file was produced with. It exists because osm_cellids is
    // searched at a 1.6e8 prefix -- 18.93% of its keys exceed INT64_MAX, so
    // the search harnesses cannot load the rest -- and a difficulty statistic
    // taken over 2e8 keys would not be the statistic for the keys the search
    // tables actually ran on. Same keys or the two cannot be compared.
    uint64_t max_keys = 0;
    int i = 1;
    for (; i < argc; ++i) {
        if (std::strncmp(argv[i], "--window=", 9) == 0) {
            W = static_cast<size_t>(std::atoll(argv[i] + 9));
            if (W < 2) W = 2;
        } else if (std::strncmp(argv[i], "--max=", 6) == 0) {
            max_keys = static_cast<uint64_t>(std::atoll(argv[i] + 6));
        } else {
            break;
        }
    }

    std::printf("=========================================================\n");
    std::printf(" KEY-GAP DISPERSION -- the statistic that governs linear prediction\n");
    std::printf(" Ferragina, Lillo & Vinciguerra, ICML 2020, Theorems 1-2:\n");
    std::printf("   optimal slope = 1/mu;  E[keys per line] = kappa*eps^2,\n");
    std::printf("   kappa = mu^2/sigma^2 = 1/CV^2 of the key gaps.\n");
    std::printf(" HIGH kappa (= LOW CV) should mean FEWER probes for SPC.\n");
    std::printf(" window W = %zu keys; duplicates contribute zero gaps and are kept.\n", W);
    if (max_keys) std::printf(" key cap: first %llu keys of each file.\n",
                              static_cast<unsigned long long>(max_keys));
    std::printf("=========================================================\n\n");

    for (; i + 1 < argc; i += 2) {
        const char* path = argv[i];
        const char* label = argv[i + 1];
        std::vector<uint64_t> arr;
        const auto r = spc::data::load_sosd<uint64_t>(path, arr, max_keys);
        if (!r.ok) {
            std::printf("  %-22s SKIPPED: %s\n\n", label, r.error.c_str());
            continue;
        }
        report(label, arr, W);
    }

    std::printf("Interpretation: compare the kappa median column against SPC's\n");
    std::printf("measured mean probes (books 9.17, wiki_ts 10.80, fb 20.38).\n");
    std::printf("If the ordering matches, the paper gains a cheap, theory-backed\n");
    std::printf("predictor of when SPC is the right choice. If it does not, the\n");
    std::printf("i.i.d. gap model is too weak for this data and we say so.\n");
    return 0;
}
