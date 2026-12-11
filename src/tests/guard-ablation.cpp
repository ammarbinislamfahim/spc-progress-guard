/**
 * @file guard-ablation.cpp
 * @brief THE decisive measurement: SPC's windowed guard vs Adaptive Search.
 * @date 2026-11-05
 *
 * WHY THIS IS THE MOST IMPORTANT TEST IN THE PROJECT
 * --------------------------------------------------
 * After notes 18, 25 and 31, exactly one mechanistic claim is left to SPC.
 * Adaptive Search (Bonasera et al., J. Discrete Algorithms 30, 2015) already
 * publishes a conditional, progress-triggered guard whose corrective action is
 * a halving -- Lin (2024) states the rule as "the second probe is added only
 * when the first probe is ineffective in reducing the search range by more
 * than half". AS checks that condition EVERY iteration. SPC checks it over a
 * WINDOW of C cycles, with the worst-case bound explicit in C:
 *
 *     bound = C / log2(1 / max(1 - rho, 1 - beta))
 *
 * so AS sits at C = 1, rho = 0.5 (bound 1.00*log2 n) and SPC's shipped
 * recommendation is C = 3 (bound 3.00*log2 n). The contribution therefore
 * reduces to one question: DOES C > 1 EARN ITS 3x WORSE BOUND?
 *
 * A previous ablation answered yes on
 * books and wiki_ts and no on fb -- but it was run on an older
 * harness, before src/core/keyed-search.h fixed the comparison accounting.
 * Under that older model SPC executed 3.50 comparison operations per reported
 * probe against binary search's 1.04, so probe counts were not comparable
 * across algorithms at all. Those verdicts cannot be quoted. This file
 * re-runs the ablation with every algorithm charged the MINIMUM possible
 * comparisons by the same harness that produced every other current figure.
 *
 * WHAT IS COMPARED
 *   Binary search              the control and the thing to beat
 *   Adaptive Search 2015       SPC's guard at C = 1, bound 2*ceil(log2 n)
 *   Santoro & Sidney 1985      unconditional guard, the other ancestor
 *   SPC C = 1                  SPC's own code reduced to AS's trigger rate
 *   SPC C = 2, 3, 4, 6         the windowed configurations
 *
 * Including BOTH "Adaptive Search" and "SPC C=1" matters: they should behave
 * similarly, and any large divergence means the port or the C parameter does
 * not mean what this file claims it means. It is a self-check on the
 * experiment, not a redundant row.
 *
 * --unguarded: THE MISSING EXPERIMENT (revision item X3, added 2026-12-05)
 * ------------------------------------------------------------------------
 * Every argument in this paper for carrying a bound at all
 * rests on unguarded predictive methods degrading on adversarial input -- and
 * that degradation was never measured here against the methods that actually
 * claim the opposite. SIP and TIP (Van Sandt, Chronis & Patel, SIGMOD 2019)
 * argue interpolation beats binary search on modern hardware; their fallback
 * is a sequential scan, and their own paper reports SIP "more than 6000X
 * slower than Binary Search" on adversarial data. Quoting that sentence is not
 * the same as measuring it in this harness's accounting, on these shapes, at
 * this scale.
 *
 * With --unguarded, every shape additionally reports SIP and TIP at
 * guard = 4 / 32 / 128 and interpolation-with-sequential-correction, beside
 * the guarded methods, under the SAME charging model and the SAME queries. A
 * capped query is reported as a cap and never as a wrong answer, exactly as
 * the unguarded interpolation row already is -- conflating the two would hide
 * the degradation the rows exist to show, and the mean of a capped row is a
 * LOWER BOUND on its true cost.
 *
 * SIP's slope is built once per shape, outside every row, as section 4.1.2 of
 * its paper specifies; this harness is not timed, so that is an accounting
 * convenience rather than a fairness question.
 *
 * --plateau-n=N answers the second half of R8: the shapes above are n = 5,000
 * to 10,000 because they REPRODUCE window-ablation.cpp's generators verbatim,
 * seed and sizes included, so the superseded "Adaptive Search beats every SPC
 * configuration on quadratic and cubic" verdict can be re-tested against the
 * numbers that produced it. Scaling them would break that comparison. The
 * plateau is therefore generated separately at any n, so the adversarial case
 * can be run at the evaluated size without disturbing the record.
 *
 * Both are OFF by default, so `make guard-ablation` emits exactly the rows it
 * emitted before. The X3 experiment writes its own file
 * (`make adversarial-unguarded` -> results/adversarial-unguarded.txt).
 *
 * WHAT IS REPORTED
 *   probes    decisive 3-way comparisons -- the metric the paper claims
 *   cmps      total expensive comparisons including duplicate resolution
 *   reads     every arr[] subscript
 *   max       worst single query, against the configuration's own bound
 *   guards    how often the guard actually fired, per query. This is the
 *             number that explains the rest: a window that never fires is a
 *             window that costs nothing and buys nothing.
 *
 * Every answer is verified against std::lower_bound. A nonzero wrong count
 * voids the row.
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

// X3. Off by default so the published rows of this harness are unchanged.
bool g_unguarded = false;

struct Row {
    const char* name = "";
    double bound = 0;        // probes allowed per query, as a multiple of log2 n
    double probes = 0, cmps = 0, reads = 0, guards = 0;
    long long maxp = 0, wrong = 0, breaches = 0;
    long long capped = 0;     // unguarded interpolation: queries that gave up
    long long max_over = 0;   // worst overshoot past the stated bound
    long long budget = 0;     // ceil(bound * log2 n), in probes
    size_t nq = 0;            // queries run, for the breach fraction
};

// Each algorithm is checked against ITS OWN published budget, passed in
// explicitly rather than derived from the display multiplier. This matters:
// SPC's budget carries a "+ 1" for the final probe on the last surviving
// element (keyed::SpcParams::probe_budget), and the baselines' published forms
// do not. Deriving every budget as ceil(mult * log2 n) -- which this file did
// until 2026-11-05 -- understates SPC's budget by one probe and reported
// spurious breaches at C = 1.
template <typename F>
Row run(const char* name, double bound_mult, long long budget,
        const std::vector<int64_t>& a, const std::vector<int64_t>& qs,
        const std::vector<int>& want, F&& f) {
    Row r;
    r.name = name;
    r.bound = bound_mult;
    long long p = 0, c = 0, rd = 0, g = 0;
    for (size_t i = 0; i < qs.size(); ++i) {
        keyed::Stats s;
        const int got = f(a, qs[i], &s);
        // A capped query is not a wrong answer: unguarded interpolation
        // declined to finish rather than finishing incorrectly. Conflating the
        // two would VOID the interpolation row and hide the very degradation
        // the row exists to show.
        if (s.capped) ++r.capped;
        else if (got != want[i]) ++r.wrong;
        p += s.probes; c += s.cmps; rd += s.reads; g += s.guard_fires;
        if (s.probes > r.maxp) r.maxp = s.probes;
        // Duplicate resolution is outside every published bound, so the
        // breach test uses probes only, as worst-case-verify.cpp does.
        if (budget && s.probes > budget) {
            ++r.breaches;
            const long long over = s.probes - budget;
            if (over > r.max_over) r.max_over = over;
        }
        r.budget = budget;
    }
    const double q = static_cast<double>(qs.size());
    r.probes = p / q; r.cmps = c / q; r.reads = rd / q; r.guards = g / q;
    r.nq = qs.size();
    return r;
}

void header(const char* label, size_t n, double log2n, size_t nq) {
    std::printf("\n=========================================================\n");
    std::printf(" GUARD ABLATION -- %s\n", label);
    std::printf(" n = %zu   log2n = %.2f   %zu queries\n", n, log2n, nq);
    std::printf(" all algorithms charged minimum comparisons (keyed-search.h)\n");
    std::printf("=========================================================\n");
    std::printf("  %-24s %7s %8s %8s %8s %6s %8s %7s\n",
                "method", "bound", "probes", "cmps", "reads", "max",
                "guards/q", "wrong");
    std::printf("  %s\n", std::string(84, '-').c_str());
}

void emit(const Row& r) {
    char b[24];
    if (r.bound > 0) std::snprintf(b, sizeof b, "%.2f", r.bound);
    else             std::snprintf(b, sizeof b, "%s", "-");
    char warn[160] = "";
    if (r.wrong) std::snprintf(warn, sizeof warn, "  VOID");
    else if (r.capped)
        std::snprintf(warn, sizeof warn,
                      "  GAVE UP on %lld/%lld queries at the %lld-probe cap"
                      " -- this mean is a LOWER BOUND",
                      r.capped, static_cast<long long>(r.nq),
                      static_cast<long long>(keyed::PROBE_CAP));
    else if (r.breaches)
        std::snprintf(warn, sizeof warn,
                      "  BREACH: %lld/%lld queries, worst +%lld over budget %lld",
                      r.breaches, static_cast<long long>(r.nq), r.max_over,
                      r.budget);
    std::printf("  %-24s %7s %8.2f %8.2f %8.2f %6lld %8.2f %7lld%s\n",
                r.name, b, r.probes, r.cmps, r.reads, r.maxp, r.guards,
                r.wrong, warn);
}

void compare(const Row& as, const Row& spc) {
    if (as.probes <= 0 || spc.probes <= 0) return;
    const double ratio = as.probes / spc.probes;
    std::printf("\n  VERDICT  %s vs %s on probes: ", spc.name, as.name);
    if (ratio > 1.02)
        std::printf("window WINS %.2fx\n", ratio);
    else if (ratio < 0.98)
        std::printf("Adaptive Search WINS %.2fx\n", 1.0 / ratio);
    else
        std::printf("no meaningful difference (within 2%%)\n");
    std::printf("           maxima: %s %lld  vs  %s %lld\n",
                spc.name, spc.maxp, as.name, as.maxp);
    std::printf("           bounds: %s %.2f*log2n  vs  %s %.2f*log2n%s\n",
                spc.name, spc.bound, as.name, as.bound,
                spc.bound > as.bound ? "   (SPC's bound is WORSE)" : "");
}

void one_dataset(const char* label, const std::vector<int64_t>& a,
                 size_t nq, uint64_t seed, double miss_rate) {
    const size_t n = a.size();
    if (n < 2) return;
    const double log2n = std::log2(static_cast<double>(n));

    std::mt19937_64 rng(seed);
    std::uniform_int_distribution<size_t> pick(0, n - 1);
    std::uniform_real_distribution<double> coin(0.0, 1.0);
    std::vector<int64_t> qs(nq);
    for (auto& q : qs) {
        const int64_t k = a[pick(rng)];
        // A missing key is k+1 when that is genuinely absent, which exercises
        // the guard harder than a hit does: the search must bracket, not stop.
        q = (coin(rng) < miss_rate) ? k + 1 : k;
    }
    std::vector<int> want(nq);
    for (size_t i = 0; i < nq; ++i) {
        auto it = std::lower_bound(a.begin(), a.end(), qs[i]);
        want[i] = (it == a.end() || *it != qs[i])
                      ? -1 : static_cast<int>(it - a.begin());
    }

    header(label, n, log2n, nq);

    // Published budgets: binary ceil(log2 n), AS 2*ceil(log2 n),
    // Santoro & Sidney floor(log2 n) iterations at <= 3 probes each.
    const long long clog2n = static_cast<long long>(std::ceil(log2n));

    const Row bin = run("Binary (lower_bound)", 1.0, clog2n, a, qs, want,
        [](const std::vector<int64_t>& v, const int64_t& t, keyed::Stats* s) {
            return keyed::binary(v, t, s);
        });
    emit(bin);

    // Unguarded interpolation: no bound at all, hence bound_mult 0 (printed as
    // "-") and no breach test. It is here so that the paper's "never
    // catastrophic" claim is made WITHIN one accounting model rather than
    // across two.
    const Row ip = run("Interpolation (unguarded)", 0.0, 0, a, qs, want,
        [](const std::vector<int64_t>& v, const int64_t& t, keyed::Stats* s) {
            return keyed::interpolation(v, t, s);
        });
    emit(ip);

    const Row as = run("Adaptive Search 2015", 2.0, 2 * clog2n, a, qs, want,
        [](const std::vector<int64_t>& v, const int64_t& t, keyed::Stats* s) {
            return keyed::adaptive_search(v, t, s);
        });
    emit(as);

    const Row ss = run("Santoro-Sidney 1985", 3.0, 3 * clog2n, a, qs, want,
        [](const std::vector<int64_t>& v, const int64_t& t, keyed::Stats* s) {
            return keyed::santoro_sidney(v, t, s);
        });
    emit(ss);

    // ---- X3: the unguarded rivals, on the same shape and the same queries --
    // bound_mult 0 and budget 0, printed as "-": none of these carries a
    // bound, so there is nothing to breach and the breach test must not run.
    if (g_unguarded) {
        const auto slope = keyed::SipSlope::build(a);   // once per shape
        // Names outlive run(), which stores the pointer, so they are static
        // per guard size rather than a reused local buffer.
        for (int gs : {4, 32, 128}) {
            static char names_sip[3][32];
            const int k = (gs == 4) ? 0 : (gs == 32 ? 1 : 2);
            std::snprintf(names_sip[k], sizeof names_sip[k],
                          "SIP 2019 (guard=%d)", gs);
            emit(run(names_sip[k], 0.0, 0, a, qs, want,
                [&slope, gs](const std::vector<int64_t>& v, const int64_t& t,
                             keyed::Stats* s) {
                    return keyed::sip(v, t, slope, gs, s);
                }));
        }
        for (int gs : {4, 32, 128}) {
            static char names_tip[3][32];
            const int k = (gs == 4) ? 0 : (gs == 32 ? 1 : 2);
            std::snprintf(names_tip[k], sizeof names_tip[k],
                          "TIP 2019 (guard=%d)", gs);
            emit(run(names_tip[k], 0.0, 0, a, qs, want,
                [gs](const std::vector<int64_t>& v, const int64_t& t,
                     keyed::Stats* s) {
                    return keyed::tip(v, t, gs, s);
                }));
        }
        emit(run("Interp-Sequential", 0.0, 0, a, qs, want,
            [](const std::vector<int64_t>& v, const int64_t& t, keyed::Stats* s) {
                return keyed::interpolation_sequential(v, t, s);
            }));
    }

    // EXTENDED 2026-11-25. Was {1,2,3,4,6}. The paper claims returns saturate
    // by C = 4, and that claim rested entirely on the single 4 -> 6 interval
    // with nothing measured beyond 6. C = 5 closes the gap in the useful
    // range; C = 8 and C = 12 measure the far tail, where the bound grows
    // linearly (C*ceil(log2 n) + 1) and the mean has flattened, so a reader
    // can see the trade go bad rather than take it on assertion.
    // NOTE: index 2 must stay C = 3 -- compare() below uses spc_rows[2].
    static const int kCs[] = {1, 2, 3, 4, 5, 6, 8, 12, 16, 24, 32, 64, 128};
    Row spc_rows[13];
    static char names[13][24];
    int idx = 0;
    for (int C : kCs) {
        keyed::SpcParams P;            // alpha 0, clamp off, rho .5, beta .5
        P.cycle_length = C;
        std::snprintf(names[idx], sizeof names[idx], "SPC C=%d%s", C,
                      C == 1 ? " (=AS rate)" : (C == 3 ? " (shipped)" : ""));
        spc_rows[idx] = run(names[idx], P.bound_multiplier(),
                            P.probe_budget(n), a, qs, want,
            [P](const std::vector<int64_t>& v, const int64_t& t, keyed::Stats* s) {
                return keyed::spc(v, t, P, s);
            });
        emit(spc_rows[idx]);
        ++idx;
    }

    // Headline comparison: AS against the shipped C = 3.
    compare(as, spc_rows[2]);
    // Self-check: SPC at C = 1 should resemble AS. A large gap means the two
    // "C = 1" notions are not the same thing and the framing needs revisiting.
    std::printf("  SELF-CHECK  SPC C=1 %.2f probes vs Adaptive Search %.2f "
                "(ratio %.2fx) -- these should be CLOSE;\n"
                "              a large gap means 'AS = SPC at C=1' is not "
                "mechanically exact and the paper must not say so.\n",
                spc_rows[0].probes, as.probes,
                as.probes > 0 ? spc_rows[0].probes / as.probes : 0.0);
    std::fflush(stdout);
}


/**
 * @brief The six analytic datasets from src/tests/window-ablation.cpp, verbatim.
 *
 * WHY THEY ARE REPRODUCED EXACTLY. The superseded ablation reported that
 * Adaptive Search beats EVERY SPC configuration on quadratic and cubic data.
 * That concession is stated in the thesis corrections. Since the fb verdict
 * reversed once comparison charging was fixed, this one has to be re-tested
 * under the same harness rather than carried over on trust -- and it can only
 * be compared to the old numbers if the generators are identical. Seed 42 and
 * the sizes (n = 10000, 10000, 5000, 30, 10000, 10000) are copied unchanged.
 *
 * These are SMALL and highly structured, which is precisely why they are
 * interesting: SPC's 4-anchor Lagrange predictor over-extrapolates on smoothly
 * curving functions, and at n = 5000 there is no room for a windowed guard to
 * amortise a bad prediction.
 */
std::vector<int64_t> analytic(const char* which, std::mt19937& rng) {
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
    if (std::strcmp(which, "exponential") == 0) {
        std::vector<int64_t> a; int64_t v = 1;
        while (v < 1000000000LL && a.size() < 30) { a.push_back(v); v *= 2; }
        return a;
    }
    if (std::strcmp(which, "plateau") == 0) {
        std::vector<int64_t> a(10000);
        for (int i = 0; i < 10000; ++i) a[i] = static_cast<int64_t>(i / 100) * 100;
        return a;
    }
    // uniform_random
    std::vector<int64_t> a(10000);
    a[0] = static_cast<int64_t>(rng() % 100);
    for (int i = 1; i < 10000; ++i)
        a[i] = a[i - 1] + static_cast<int64_t>(rng() % 10) + 1;
    return a;
}

/** Gamma-gap synthetic array, as in cv-sweep.cpp, to vary difficulty. */
std::vector<int64_t> synth(size_t n, double shape, double mu, uint64_t seed) {
    std::mt19937_64 rng(seed);
    std::gamma_distribution<double> gap(shape, mu / shape);
    std::vector<int64_t> a;
    a.reserve(n);
    int64_t x = 0;
    for (size_t i = 0; i < n; ++i) {
        a.push_back(x);
        double g = gap(rng);
        if (!(g >= 1.0)) g = 1.0;
        x += static_cast<int64_t>(g > 1e15 ? 1e15 : g);
    }
    return a;
}

}  // namespace

int main(int argc, char** argv) {
    size_t nq = 20000;
    double miss = 0.3;
    uint64_t max_keys = 0;      // 0 = load all
    bool do_synth = true;
    size_t plateau_n = 0;       // X3: 0 = do not run the scaled plateau
    int i = 1;
    for (; i < argc; ++i) {
        if (std::strncmp(argv[i], "--queries=", 10) == 0)
            nq = static_cast<size_t>(std::atoll(argv[i] + 10));
        else if (std::strncmp(argv[i], "--miss=", 7) == 0)
            miss = std::atof(argv[i] + 7);
        // fb's last NINE keys are SOSD padding -- a linear ramp to UINT64_MAX
        // (see spc::data::kFbRealKeys) -- and the last five of them also
        // exceed INT64_MAX, so a full signed load rightly fails its
        // sortedness check. kFbRealKeys is the real-key prefix.
        else if (std::strncmp(argv[i], "--max=", 6) == 0)
            max_keys = static_cast<uint64_t>(std::atoll(argv[i] + 6));
        else if (std::strcmp(argv[i], "--no-synth") == 0)
            do_synth = false;
        // X3. Both default off: with neither flag this binary emits exactly
        // the rows results/guard-ablation.txt was published from.
        else if (std::strcmp(argv[i], "--unguarded") == 0)
            g_unguarded = true;
        else if (std::strncmp(argv[i], "--plateau-n=", 12) == 0)
            plateau_n = static_cast<size_t>(std::atoll(argv[i] + 12));
        else break;
    }

    std::printf("=========================================================\n");
    std::printf(" DOES SPC'S WINDOWED GUARD EARN ITS WORSE BOUND?\n");
    std::printf(" Adaptive Search (Bonasera et al. 2015) is SPC's guard at\n");
    std::printf(" C = 1: it adds a halving probe whenever an interpolation\n");
    std::printf(" probe fails to halve the interval. SPC checks the same\n");
    std::printf(" condition over a window of C cycles, at a bound of\n");
    std::printf(" C/log2(1/max(1-rho,1-beta)) instead of AS's 2*ceil(log2 n).\n");
    std::printf(" %.0f%% of queries are for absent keys.\n", 100.0 * miss);
    std::printf("=========================================================\n");

    // Synthetic rows first: cheap, and they span the difficulty range that
    // results/cv-sweep.txt established as the controlling variable.
    struct { const char* label; double shape; } synths[] = {
        {"synthetic gap CV=0.5 (easy)",  4.0},
        {"synthetic gap CV=1.0",         1.0},
        {"synthetic gap CV=3.0 (hard)",  0.111111},
    };
    if (do_synth) {
        // Analytic sets first: these are the rows the old ablation used to
        // state the "Adaptive Search beats every SPC configuration on
        // quadratic and cubic" concession. Queries are drawn from the array
        // itself with no absent keys, exactly as window-ablation.cpp did, so
        // the comparison is like-for-like apart from the charging model.
        {
            std::mt19937 rng(42);
            static const char* kAnalytic[] = {"linear", "cubic", "quadratic",
                                              "exponential", "plateau",
                                              "uniform_random"};
            for (const char* nm : kAnalytic) {
                const std::vector<int64_t> a = analytic(nm, rng);
                char label[64];
                std::snprintf(label, sizeof label, "analytic: %s (n=%zu)",
                              nm, a.size());
                one_dataset(label, a, std::min<size_t>(nq, 1000), 42u, 0.0);
            }
        }
        for (const auto& sy : synths) {
            const std::vector<int64_t> a = synth(10000000, sy.shape, 100.0, 20261105u);
            one_dataset(sy.label, a, nq, 777u, miss);
        }
    }

    // X3: the adversarial shape at the EVALUATED size. Same rule as the
    // analytic "plateau" above -- runs of 100 equal keys, a[i] = (i/100)*100 --
    // so the two are the same shape at two scales and the small one stays
    // comparable with the record it was copied from. 100 is kept rather than
    // scaled with n: a plateau whose runs grew with n would be a different
    // shape at every size, and the quantity under test is what a FIXED
    // duplicate run does as the array around it grows.
    if (plateau_n > 0) {
        std::vector<int64_t> a(plateau_n);
        for (size_t j = 0; j < plateau_n; ++j)
            a[j] = static_cast<int64_t>(j / 100) * 100;
        char label[64];
        std::snprintf(label, sizeof label, "analytic: plateau (n=%zu)",
                      plateau_n);
        one_dataset(label, a, nq, 42u, miss);
    }

    // Then the real datasets, which are what the paper reports.
    for (; i + 1 < argc; i += 2) {
        const char* path = argv[i];
        const char* label = argv[i + 1];
        std::vector<int64_t> a;
        const auto r = spc::data::load_sosd<int64_t>(path, a, max_keys);
        if (!r.ok) {
            std::printf("\n  %s SKIPPED: %s\n", label, r.error.c_str());
            continue;
        }
        one_dataset(label, a, nq, 999u, miss);
    }
    return 0;
}
