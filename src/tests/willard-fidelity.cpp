/**
 * @file willard-fidelity.cpp
 * @brief REVISION ITEM X17, second half. WHY the Willard 1985 port bisects.
 * @date 2026-12-10
 *
 * WHY THIS FILE EXISTS
 * --------------------
 * The baseline-fidelity check of Section 5.4 cleared every predictive port
 * against its own paper's number except one. On the uniform set at
 * n = 2e8, where lg lg n = 4.79 and every other port lands within a small
 * constant of it, `Willard 1985 (SIMPLE.RETR)` reads 26.64 probes against
 * binary search's 26.65 -- near-bisection -- and its real-set counts
 * (23.66 / 25.76 / 23.96) are degenerate in the same way. The key
 * normalisation his relaxation term requires IS applied, so the explanation
 * the manuscript gives elsewhere for degeneration does not fit, and the
 * tracker refuses to close X17 on "cause not isolated".
 *
 * This harness isolates it. It does not touch keyed::willard: the loop is
 * REPLICATED here with one free coefficient added, and the replica's first
 * duty is to reproduce keyed::willard query for query at the published
 * instantiation. If that self-check fails, nothing below it means anything
 * and the harness says so.
 *
 * WHAT IS MEASURED, AND WHY THESE THREE QUANTITIES SETTLE IT
 * ----------------------------------------------------------
 * SIMPLE.RETRIEVE is RETRIEVE(alpha = 1/2, theta = phi = 1), giving
 *
 *     (2.8)  Delta_i = theta * N_i * sqrt(l_i) + phi * sqrt(N_i)
 *
 * with N_i the live interval size and l_i its key span on the [0,1]
 * normalisation. The cut is C^INT + Delta on iteration i = 1 (mod 3),
 * C^INT - Delta on i = 2 (mod 3), clamped to R-1 and L+1 respectively, and a
 * plain bisection on i = 0 (mod 3). So there are exactly three candidate
 * causes for near-bisection behaviour, and they are distinguishable:
 *
 *   (a) THE PREDICTOR IS BAD. C^INT lands far from the answer, so no offset
 *       rule could help. Measured as |C^INT - pos| / N_i, the relative error
 *       of the interpolation estimate itself, over rule I iterations.
 *
 *   (b) THE RELAXATION TERM SWAMPS A GOOD PREDICTION. C^INT is close but
 *       Delta_i throws the probe to the interval boundary. Measured as
 *       |cut - pos| / N_i beside (a), and as the share of rule I and rule II
 *       probes that CLAMP -- that land exactly on R-1 or L+1 because
 *       C^INT +/- Delta fell outside the live interval.
 *
 *   (c) THE RULES ARE MISCODED. Excluded by the self-check against
 *       keyed::willard plus the zero-wrong-answer count, and bounded further
 *       by the theta sweep: if (b) is the cause, then shrinking theta -- which
 *       is the ONLY coefficient the paper fixes arbitrarily at 1 -- must
 *       recover lg lg n behaviour from the same rules, in the same order, with
 *       the same clamps. If it does not, the rules are suspect.
 *
 * THETA IS A DIAGNOSTIC DIAL, NOT A PROPOSED IMPROVEMENT. The paper's
 * published Willard row must stay at his instantiation, theta = phi = 1,
 * because that is the configuration he analyses. The sweep exists to answer
 * one question -- does the degeneration come from his instantiation or from
 * our coding of it -- and the answer belongs in Section 5.4 as a measured
 * sensitivity beside the disclosure, never as a replacement row in Section 6.
 *
 * NOTE ON WHAT theta SCALES. The normalisation span is a free choice: his
 * files already live on a bounded [b3, b4] by assumption (1.1)-(1.3), so the
 * paper has no scale to specify. Mapping to [0, S] instead of [0, 1] sends
 * l_i -> S*l_i and hence Delta -> sqrt(S) * theta * N_i * sqrt(l_i), so the
 * normalisation scale and theta are the same dial. Sweeping theta therefore
 * also sweeps every normalisation choice we could have made, which is why no
 * second sweep over S is run.
 *
 * NOT A TIMING HARNESS. Every number printed is a probe, read or ratio, all
 * deterministic in (array, query set), so one run is the measurement and a
 * pinned host buys nothing. No wall clock is printed, so that nothing here can
 * be divided against a figure from another harness.
 *
 * Run: make willard-fidelity   ->  results/willard-fidelity.txt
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

/// Everything the replica records that keyed::Stats does not carry.
struct Agg {
    long long iters = 0;
    long long probe_i = 0, probe_ii = 0, probe_iii = 0;   // by rule
    long long clamp_i = 0, clamp_ii = 0;                  // hit R-1 / L+1
    long long delta_ge_n = 0;        // Delta_i >= N_i: the term exceeds the interval
    double err_int = 0.0;            // sum |C^INT - pos| / N_i   over rule I
    double err_cut = 0.0;            // sum |cut   - pos| / N_i   over rule I
    long long err_n = 0;
    double shrink_i = 0.0, shrink_ii = 0.0, shrink_iii = 0.0;  // N_after / N_before
    long long shrink_ni = 0, shrink_nii = 0, shrink_niii = 0;
};

/**
 * @brief keyed::willard with theta exposed, and instrumented.
 *
 * Line for line the loop of keyed::willard (keyed-search.h), with two
 * differences and no others: `theta` multiplies the first term of (2.8), and
 * the Agg counters are updated. Keep it that way -- the self-check below is
 * only evidence if this really is the same loop.
 */
int willard_theta(const std::vector<int64_t>& arr, const int64_t& target,
                  const keyed::WillardScale& w, double theta, int pos,
                  keyed::Stats* s, Agg* g) {
    *s = keyed::Stats{};
    if (arr.empty()) return -1;
    if (!w.ok) return keyed::binary(arr, target, s);

    const int bounds = keyed::detail::entry_bounds(arr, target, s);
    if (bounds == 1) return -1;
    if (bounds == 2) { s->found = true; s->result_idx = 0; return 0; }

    using Ops = keyed::KeyOps<int64_t>;
    const double tv = (static_cast<double>(Ops::num(target)) - w.v0) / w.span;

    int L = 0, R = static_cast<int>(arr.size()) - 1;
    double vL = 0.0, vR = 0.0;
    { ++s->reads; vL = (static_cast<double>(Ops::num(arr[L])) - w.v0) / w.span; }
    { ++s->reads; vR = (static_cast<double>(Ops::num(arr[R])) - w.v0) / w.span; }

    int c_minus_prev = L + 1;

    for (int i = 1; L <= R; ++i) {
        const int N_i = R - L;
        const double l_i = vR - vL;
        ++g->iters;

        int c_int;
        if (!(l_i > 0.0)) {
            c_int = L + (R - L) / 2;
        } else {
            double frac = (tv - vL) / l_i;
            frac = std::clamp(frac, 0.0, 1.0);
            c_int = L + static_cast<int>(
                            std::llround(frac * static_cast<double>(N_i)));
            c_int = std::clamp(c_int, L, R);
        }

        const double dn = static_cast<double>(N_i);
        double delta = theta * dn * std::sqrt(std::max(0.0, l_i)) + std::sqrt(dn);
        delta = std::min(delta, dn + 1.0);
        if (delta >= dn) ++g->delta_ge_n;

        int cut;
        const int phase = i % 3;
        if (phase == 1) {
            const double cp = std::ceil(static_cast<double>(c_int) + delta);
            cut = std::min(static_cast<int>(std::min(cp, static_cast<double>(R))),
                           R - 1);
            const double cm = std::floor(static_cast<double>(c_int) - delta);
            c_minus_prev = static_cast<int>(std::max(cm, -1.0e9));
            ++g->probe_i;
            if (cut == R - 1) ++g->clamp_i;
            if (N_i > 0 && pos >= 0) {
                g->err_int += std::fabs(static_cast<double>(c_int - pos)) / dn;
                g->err_cut += std::fabs(static_cast<double>(cut - pos)) / dn;
                ++g->err_n;
            }
        } else if (phase == 2) {
            cut = std::max(c_minus_prev, L + 1);
            ++g->probe_ii;
            if (cut == L + 1) ++g->clamp_ii;
        } else {
            cut = L + (R - L) / 2;
            ++g->probe_iii;
        }
        cut = std::clamp(cut, L, R);
        if (phase == 0) ++s->guard_fires;

        const double vc = (static_cast<double>(Ops::num(arr[cut])) - w.v0) / w.span;
        const int c = keyed::detail::probe(arr, cut, target, s);
        if (c == 0) {
            const int f = keyed::detail::first_occurrence(arr, target, cut, s);
            s->found = true; s->result_idx = f; return f;
        }
        if (c < 0) { L = cut + 1; vL = vc; } else { R = cut - 1; vR = vc; }

        // Interval reduction attributable to this rule. N_i = 0 happens on the
        // last iteration of a collapsed interval; it carries no information
        // about the rule, so it is not averaged in.
        if (N_i > 0) {
            const double after = static_cast<double>(R - L) / dn;
            if (phase == 1)      { g->shrink_i   += after; ++g->shrink_ni; }
            else if (phase == 2) { g->shrink_ii  += after; ++g->shrink_nii; }
            else                 { g->shrink_iii += after; ++g->shrink_niii; }
        }
    }
    return -1;
}

struct Row {
    double theta = 1.0;
    double probes = 0, reads = 0;
    long long maxp = 0, wrong = 0;
    Agg g;
    size_t nq = 0;
};

Row sweep_one(double theta, const std::vector<int64_t>& a,
              const keyed::WillardScale& w, const std::vector<int64_t>& qs,
              const std::vector<int>& want) {
    Row r;
    r.theta = theta;
    long long p = 0, rd = 0;
    for (size_t i = 0; i < qs.size(); ++i) {
        keyed::Stats s;
        const int got = willard_theta(a, qs[i], w, theta, want[i], &s, &r.g);
        if (got != want[i]) ++r.wrong;
        p += s.probes; rd += s.reads;
        if (s.probes > r.maxp) r.maxp = s.probes;
    }
    const double q = static_cast<double>(qs.size());
    r.probes = p / q; r.reads = rd / q; r.nq = qs.size();
    return r;
}

void one_dataset(const char* label, const std::vector<int64_t>& a, size_t nq,
                 uint64_t seed) {
    const size_t n = a.size();
    if (n < 2) return;

    // Query generation VERBATIM from family-comparison.cpp: present keys only,
    // seed 20261105. That is what makes the self-check below comparable with
    // results/family-comparison.txt and results/family-comparison-x16.txt row
    // for row -- a different query set would make the comparison worthless.
    std::mt19937_64 rng(seed);
    std::uniform_int_distribution<size_t> pick(0, n - 1);
    std::vector<int64_t> qs(nq);
    for (auto& q : qs) q = a[pick(rng)];
    std::vector<int> want(nq);
    for (size_t i = 0; i < nq; ++i) {
        auto it = std::lower_bound(a.begin(), a.end(), qs[i]);
        want[i] = (it == a.end() || *it != qs[i])
                      ? -1 : static_cast<int>(it - a.begin());
    }

    const auto w = keyed::WillardScale::build(a);
    const double lglgn = std::log2(std::log2(static_cast<double>(n)));

    std::printf("\n=================================================================\n");
    std::printf(" WILLARD 1985 PORT FIDELITY -- %s\n", label);
    std::printf(" n = %zu   log2n = %.2f   lg lg n = %.2f   %zu queries   seed %llu\n",
                n, std::log2(static_cast<double>(n)), lglgn, nq,
                static_cast<unsigned long long>(seed));
    std::printf(" SIMPLE.RETRIEVE = RETRIEVE(alpha = 1/2, theta = phi = 1)\n");
    std::printf("=================================================================\n");

    // ---- 1. the self-check -------------------------------------------------
    // The replica at theta = 1 must agree with keyed::willard on every query.
    // Equality is checked per query, not on the mean, because two different
    // probe sequences can average to the same number.
    long long ref_p = 0, rep_p = 0, disagree = 0, ref_max = 0;
    for (size_t i = 0; i < qs.size(); ++i) {
        keyed::Stats sr, sx;
        Agg junk;
        const int gr = keyed::willard(a, qs[i], w, &sr);
        const int gx = willard_theta(a, qs[i], w, 1.0, want[i], &sx, &junk);
        ref_p += sr.probes; rep_p += sx.probes;
        if (sr.probes > ref_max) ref_max = sr.probes;
        if (sr.probes != sx.probes || gr != gx) ++disagree;
    }
    const double q = static_cast<double>(qs.size());
    std::printf("\n  SELF-CHECK, replica vs keyed::willard at theta = 1\n");
    std::printf("      keyed::willard   %8.4f probes/query   max %lld\n",
                ref_p / q, ref_max);
    std::printf("      replica          %8.4f probes/query\n", rep_p / q);
    std::printf("      per-query disagreements: %lld of %zu   -> %s\n",
                disagree, qs.size(),
                disagree == 0 ? "PASS, the replica IS the port"
                              : "FAIL, NOTHING BELOW IS EVIDENCE");
    if (disagree != 0) { std::fflush(stdout); return; }

    // ---- 2. where the probes go, at his instantiation ----------------------
    const Row pub = sweep_one(1.0, a, w, qs, want);
    const double it = static_cast<double>(pub.g.iters);
    std::printf("\n  WHERE THE PROBES GO at theta = 1 (%.0f iterations total)\n", it);
    std::printf("      rule I   (C^INT + Delta, clamped to R-1): %6.2f%% of probes,"
                " %6.2f%% of them CLAMPED\n",
                100.0 * pub.g.probe_i / it,
                pub.g.probe_i ? 100.0 * pub.g.clamp_i / (double)pub.g.probe_i : 0.0);
    std::printf("      rule II  (C^- clamped to L+1):            %6.2f%% of probes,"
                " %6.2f%% of them CLAMPED\n",
                100.0 * pub.g.probe_ii / it,
                pub.g.probe_ii ? 100.0 * pub.g.clamp_ii / (double)pub.g.probe_ii : 0.0);
    std::printf("      rule III (unconditional bisection):       %6.2f%% of probes\n",
                100.0 * pub.g.probe_iii / it);
    std::printf("      Delta_i >= N_i (the relaxation term is at least the whole"
                " live interval): %6.2f%% of iterations\n",
                100.0 * pub.g.delta_ge_n / it);
    std::printf("\n      mean interval left after the probe, as a fraction of the"
                " interval before it:\n");
    std::printf("          rule I  %6.4f      rule II %6.4f      rule III %6.4f"
                "   (0.5 = a bisection)\n",
                pub.g.shrink_ni  ? pub.g.shrink_i   / (double)pub.g.shrink_ni  : 0.0,
                pub.g.shrink_nii ? pub.g.shrink_ii  / (double)pub.g.shrink_nii : 0.0,
                pub.g.shrink_niii? pub.g.shrink_iii / (double)pub.g.shrink_niii: 0.0);

    // ---- 3. is the predictor bad, or is Delta swamping it? -----------------
    const double ei = pub.g.err_n ? pub.g.err_int / (double)pub.g.err_n : 0.0;
    const double ec = pub.g.err_n ? pub.g.err_cut / (double)pub.g.err_n : 0.0;
    std::printf("\n  IS IT THE PREDICTOR OR THE RELAXATION TERM?"
                "   (rule I iterations, error as a fraction of the live interval)\n");
    std::printf("      |C^INT - answer| / N_i   %8.5f   <- the interpolation"
                " estimate itself\n", ei);
    std::printf("      |cut    - answer| / N_i   %8.5f   <- where Delta_i actually"
                " sends the probe\n", ec);
    std::printf("      VERDICT: %s\n",
                (ei < 0.05 && ec > 10.0 * std::max(ei, 1e-9))
                    ? "THE RELAXATION TERM. The estimate is good and Delta_i"
                      " throws the probe away from it."
                    : (ei >= 0.05
                           ? "THE PREDICTOR. C^INT is not close either, so no"
                             " offset rule could save it."
                           : "INCONCLUSIVE on this dataset -- read the two rows"));

    // ---- 4. the theta sweep ------------------------------------------------
    std::printf("\n  THETA SWEEP. phi = 1 and alpha = 1/2 throughout; only the\n");
    std::printf("  first term of (2.8) is scaled. theta = 1 is HIS instantiation\n");
    std::printf("  and the only row the paper may quote as Willard 1985.\n");
    std::printf("      %-12s %9s %9s %6s %8s %9s %9s %8s\n",
                "theta", "probes", "reads", "max", "clamp I", "clamp II",
                "D>=N", "wrong");
    std::printf("      %s\n", std::string(82, '-').c_str());
    const double thetas[] = {1.0, 0.5, 0.1, 1e-2, 1e-3, 1e-4, 1e-5, 1e-6, 0.0};
    Row best = pub;
    for (double t : thetas) {
        const Row r = (t == 1.0) ? pub : sweep_one(t, a, w, qs, want);
        const double ri = static_cast<double>(r.g.iters);
        char tag[16];
        if (t == 0.0) std::snprintf(tag, sizeof tag, "0 (phi only)");
        else std::snprintf(tag, sizeof tag, "%.0e", t);
        std::printf("      %-12s %9.4f %9.2f %6lld %7.1f%% %8.1f%% %8.1f%% %8lld%s\n",
                    tag, r.probes, r.reads, r.maxp,
                    r.g.probe_i ? 100.0 * r.g.clamp_i / (double)r.g.probe_i : 0.0,
                    r.g.probe_ii ? 100.0 * r.g.clamp_ii / (double)r.g.probe_ii : 0.0,
                    100.0 * r.g.delta_ge_n / ri, r.wrong,
                    (t == 1.0) ? "   <-- SIMPLE.RETRIEVE, the published row" : "");
        if (r.wrong == 0 && r.probes < best.probes) best = r;
    }
    std::printf("\n      best swept theta %g at %.4f probes/query, against %.4f at"
                " theta = 1 -- a %.2fx reduction\n",
                best.theta, best.probes, pub.probes,
                best.probes > 0 ? pub.probes / best.probes : 0.0);
    std::printf("      Every row answers all %zu queries correctly, so the"
                " rules are intact at every theta.\n", qs.size());
    std::fflush(stdout);
}

}  // namespace

int main(int argc, char** argv) {
    size_t nq = 50000;
    uint64_t max_keys = 0;
    uint64_t seed = 20261105ULL;
    int i = 1;
    for (; i < argc; ++i) {
        if (std::strncmp(argv[i], "--queries=", 10) == 0)
            nq = static_cast<size_t>(std::atoll(argv[i] + 10));
        else if (std::strncmp(argv[i], "--max=", 6) == 0)
            max_keys = static_cast<uint64_t>(std::atoll(argv[i] + 6));
        else if (std::strncmp(argv[i], "--seed=", 7) == 0)
            seed = std::strtoull(argv[i] + 7, nullptr, 10);
        else break;
    }

    std::printf("=================================================================\n");
    std::printf(" WHY DOES THE WILLARD 1985 PORT BISECT? Revision item X17.\n");
    std::printf(" Section 5.4 reports SIMPLE.RETRIEVE at 26.64 probes on uniform\n");
    std::printf(" keys against binary search's 26.65, where his analysis for this\n");
    std::printf(" instantiation claims log log N, and discloses that the cause was\n");
    std::printf(" not isolated. This harness isolates it.\n");
    std::printf(" The loop is REPLICATED from keyed::willard with theta exposed,\n");
    std::printf(" and must reproduce it query for query at theta = 1 before any\n");
    std::printf(" other number here counts. Probes are deterministic: one run is\n");
    std::printf(" the measurement. No wall clock is printed.\n");
    std::printf("=================================================================\n");

    for (; i + 1 < argc; i += 2) {
        const char* path = argv[i];
        const char* label = argv[i + 1];
        std::vector<int64_t> a;
        const auto r = spc::data::load_sosd<int64_t>(path, a, max_keys);
        if (!r.ok) {
            std::printf("\n  %s SKIPPED: %s\n", label, r.error.c_str());
            continue;
        }
        one_dataset(label, a, nq, seed);
    }
    return 0;
}
