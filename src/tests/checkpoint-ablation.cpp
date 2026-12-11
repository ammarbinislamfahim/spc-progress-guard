/**
 * @file checkpoint-ablation.cpp
 * @brief REVISION ITEMS X8 AND X9. The two historical behaviours, measured.
 * @date 2026-12-10
 *
 * WHY THIS FILE EXISTS
 * --------------------
 * Two steps of keyed::spc() are stated in the paper as history rather than as
 * measured choices. This file measures both of them:
 *
 *   X8  eq. (7). When the guard fires, the checkpoint is advanced to the width
 *       the corrective probe GUARANTEES, not the width it ACHIEVES. Section 3.5
 *       names this equation as the cause of the C = 1 degeneracy -- the next
 *       cycle measures its progress against an already-halved baseline, reads
 *       reduction = 0 and fires again. If the degeneracy is an artefact of
 *       crediting the guarantee, then Contribution 3, Section 4.5, Section 6.2
 *       and Figure 2 all need revising, because all four rest on it.
 *
 *   X9  The secant pair (i', v') is not updated when the guard fires, so the
 *       next secant spans the corrective probe and the probe taken BEFORE the
 *       one that triggered the guard. Section 3.5 calls this "inherited from
 *       the earliest version and preserved deliberately", which is a provenance
 *       claim and not a reason. After this run it can cite a number.
 *
 * WHAT IS MEASURED. Both behaviours are now switchable at compile time through
 * keyed::SpcAblation (see keyed-search.h for why a template parameter and not a
 * runtime field), so this harness runs four instantiations per configuration:
 *
 *   control   kAbNone                                 the published algorithm
 *   X8        kAbAchievedCheckpoint                   achieved, not guaranteed
 *   X9        kAbSecantUpdate                         secant follows the trigger
 *   X8+X9     both                                    the cross term
 *
 * The cross term is not decoration. If either ablation is inert alone, the pair
 * is what shows whether they were compensating for one another.
 *
 * THE CONTROL IS A SELF-CHECK, AND IT IS THE POINT OF REUSING THE QUERIES.
 * Queries are generated exactly as guard-ablation.cpp generates them for the
 * real datasets -- n = 20,000, 30% absent keys, seed 999, absent keys as k + 1
 * -- so the control column must REPRODUCE results/guard-ablation.txt row for
 * row (books 24.58 / 11.68 / 9.26 probes at C = 1 / 2 / 3, with 22.60 / 1.82 /
 * 0.52 fires). If it does not, this file's numbers are not commensurable with
 * Table 6.2 and nothing here may be quoted beside it.
 *
 * C = 4 is run as a NULL CONTROL, not as a data point. The guard fires 0.19 /
 * 0.22 / 0.62 times per query there, so both ablations touch almost nothing and
 * all four columns must come out nearly identical. A visible difference at
 * C = 4 would mean a variant is changing behaviour on paths that never fire,
 * i.e. an implementation defect rather than a finding.
 *
 * NOT A TIMING HARNESS. Every number here is a probe, read, comparison or
 * firing count, and all of them are deterministic functions of (array, query,
 * parameters) -- so one run is the whole measurement and a pinned host buys
 * nothing. No wall clock is printed, because wall clock from this binary would
 * invite exactly the cross-harness division the project rules forbid.
 *
 * Run: make checkpoint-ablation   ->  results/checkpoint-ablation.txt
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

struct Row {
    const char* name = "";
    double probes = 0, cmps = 0, reads = 0, guards = 0;
    long long maxp = 0, wrong = 0, breaches = 0, budget = 0;
    size_t nq = 0;
    // Fires per probe: the quantity Section 3.5's degeneracy claim is stated
    // in ("the predictor's output is discarded on 92% to 94% of them").
    double discard = 0;
};

template <typename F>
Row run(const char* name, long long budget, const std::vector<int64_t>& a,
        const std::vector<int64_t>& qs, const std::vector<int>& want, F&& f) {
    Row r;
    r.name = name;
    r.budget = budget;
    long long p = 0, c = 0, rd = 0, g = 0;
    for (size_t i = 0; i < qs.size(); ++i) {
        keyed::Stats s;
        const int got = f(a, qs[i], &s);
        if (got != want[i]) ++r.wrong;
        p += s.probes; c += s.cmps; rd += s.reads; g += s.guard_fires;
        if (s.probes > r.maxp) r.maxp = s.probes;
        if (budget && s.probes > budget) ++r.breaches;
    }
    const double q = static_cast<double>(qs.size());
    r.probes = p / q; r.cmps = c / q; r.reads = rd / q; r.guards = g / q;
    r.discard = (p > 0) ? static_cast<double>(g) / static_cast<double>(p) : 0.0;
    r.nq = qs.size();
    return r;
}

void emit(const Row& r, const Row& ctl, bool is_ctl) {
    char delta[48] = "       -";
    if (!is_ctl) {
        const double d = r.probes - ctl.probes;
        const double pct = (ctl.probes > 0) ? 100.0 * d / ctl.probes : 0.0;
        if (d == 0.0) std::snprintf(delta, sizeof delta, "  IDENTICAL");
        else std::snprintf(delta, sizeof delta, "  %+.4f (%+.2f%%)", d, pct);
    }
    char warn[96] = "";
    if (r.wrong)
        std::snprintf(warn, sizeof warn, "  VOID: %lld wrong answers", r.wrong);
    else if (r.breaches)
        std::snprintf(warn, sizeof warn, "  BREACH: %lld/%lld over budget %lld",
                      r.breaches, static_cast<long long>(r.nq), r.budget);
    std::printf("  %-22s %8.4f %8.2f %8.2f %6lld %9.4f %7.1f%%%s%s\n",
                r.name, r.probes, r.cmps, r.reads, r.maxp, r.guards,
                100.0 * r.discard, delta, warn);
}

void one_config(const std::vector<int64_t>& a, const std::vector<int64_t>& qs,
                const std::vector<int>& want, int C, bool null_control) {
    keyed::SpcParams P;                 // alpha 0, clamp off, rho .5, beta .5
    P.cycle_length = C;
    const long long budget = P.probe_budget(a.size());

    std::printf("\n  C = %d   bound %lld probes%s\n", C, budget,
                null_control ? "   [NULL CONTROL: the guard barely fires here,"
                               " so all four columns must agree]" : "");
    std::printf("  %-22s %8s %8s %8s %6s %9s %8s %s\n",
                "variant", "probes", "cmps", "reads", "max", "fires/q",
                "discard", "delta vs control");
    std::printf("  %s\n", std::string(104, '-').c_str());

    const Row ctl = run("control (published)", budget, a, qs, want,
        [P](const std::vector<int64_t>& v, const int64_t& t, keyed::Stats* s) {
            return keyed::spc<keyed::kPfNone, keyed::kAbNone>(v, t, P, s);
        });
    emit(ctl, ctl, true);

    const Row x8 = run("X8 achieved ckpt", budget, a, qs, want,
        [P](const std::vector<int64_t>& v, const int64_t& t, keyed::Stats* s) {
            return keyed::spc<keyed::kPfNone,
                              keyed::kAbAchievedCheckpoint>(v, t, P, s);
        });
    emit(x8, ctl, false);

    const Row x9 = run("X9 secant follows", budget, a, qs, want,
        [P](const std::vector<int64_t>& v, const int64_t& t, keyed::Stats* s) {
            return keyed::spc<keyed::kPfNone,
                              keyed::kAbSecantUpdate>(v, t, P, s);
        });
    emit(x9, ctl, false);

    const Row both = run("X8+X9 together", budget, a, qs, want,
        [P](const std::vector<int64_t>& v, const int64_t& t, keyed::Stats* s) {
            return keyed::spc<keyed::kPfNone,
                              keyed::kAbAchievedCheckpoint |
                              keyed::kAbSecantUpdate>(v, t, P, s);
        });
    emit(both, ctl, false);

    if (C == 1) {
        // The degeneracy is a claim about the DISCARD RATE, not about probes,
        // so it is tested on that rate and the verdict is printed in the words
        // Section 3.5 uses. A variant only revises the four dependent claims if
        // it pulls the rate materially off the published 92-94% band.
        std::printf("\n  DEGENERACY TEST at C = 1 -- the predictor's output is"
                    " discarded on:\n");
        const Row* rows[4] = {&ctl, &x8, &x9, &both};
        for (const Row* r : rows)
            std::printf("      %-22s %5.1f%% of probes   (%.4f probes/query)\n",
                        r->name, 100.0 * r->discard, r->probes);
        const double worst = std::max(std::max(x8.discard, x9.discard),
                                      both.discard);
        const double best = std::min(std::min(x8.discard, x9.discard),
                                     both.discard);
        std::printf("      VERDICT: the degeneracy %s -- no ablation moves the"
                    " discard rate below 50%%\n",
                    best > 0.5 ? "SURVIVES both ablations" :
                                 "IS SENSITIVE to an ablation: READ THE ROWS");
        std::printf("               (span across variants %.1f%% to %.1f%%;"
                    " the published 92-94%% band is at n = 2e8 and this rate"
                    " falls with n)\n",
                    100.0 * best, 100.0 * worst);
    }
    std::fflush(stdout);
}

void one_dataset(const char* label, const std::vector<int64_t>& a, size_t nq,
                 uint64_t seed, double miss_rate) {
    const size_t n = a.size();
    if (n < 2) return;

    // Verbatim from guard-ablation.cpp's one_dataset, so that the control
    // column is comparable with results/guard-ablation.txt row for row.
    std::mt19937_64 rng(seed);
    std::uniform_int_distribution<size_t> pick(0, n - 1);
    std::uniform_real_distribution<double> coin(0.0, 1.0);
    std::vector<int64_t> qs(nq);
    for (auto& q : qs) {
        const int64_t k = a[pick(rng)];
        q = (coin(rng) < miss_rate) ? k + 1 : k;
    }
    std::vector<int> want(nq);
    for (size_t i = 0; i < nq; ++i) {
        auto it = std::lower_bound(a.begin(), a.end(), qs[i]);
        want[i] = (it == a.end() || *it != qs[i])
                      ? -1 : static_cast<int>(it - a.begin());
    }

    std::printf("\n=========================================================\n");
    std::printf(" CHECKPOINT AND SECANT ABLATION -- %s\n", label);
    std::printf(" n = %zu   log2n = %.2f   %zu queries   seed = %llu\n",
                n, std::log2(static_cast<double>(n)), nq,
                static_cast<unsigned long long>(seed));
    std::printf(" rho = 0.50   beta = 0.50   alpha = 0.00   anchors = 4\n");
    std::printf("=========================================================\n");

    for (int C : {1, 2, 3}) one_config(a, qs, want, C, false);
    one_config(a, qs, want, 4, true);
}

}  // namespace

int main(int argc, char** argv) {
    size_t nq = 20000;
    double miss = 0.3;
    uint64_t max_keys = 0;
    int i = 1;
    for (; i < argc; ++i) {
        if (std::strncmp(argv[i], "--queries=", 10) == 0)
            nq = static_cast<size_t>(std::atoll(argv[i] + 10));
        else if (std::strncmp(argv[i], "--miss=", 7) == 0)
            miss = std::atof(argv[i] + 7);
        else if (std::strncmp(argv[i], "--max=", 6) == 0)
            max_keys = static_cast<uint64_t>(std::atoll(argv[i] + 6));
        else break;
    }

    std::printf("=========================================================\n");
    std::printf(" ARE eq. (7) AND THE PRESERVED SECANT PAIR LOAD-BEARING?\n");
    std::printf(" Revision items X8 and X9. Four instantiations of the SAME\n");
    std::printf(" function per C: the published one, each historical step\n");
    std::printf(" replaced by the alternative, and both at once.\n");
    std::printf(" Probe counts are deterministic, so one run IS the\n");
    std::printf(" measurement; no wall clock is reported from this binary.\n");
    std::printf(" Queries match guard-ablation.cpp exactly (seed 999,\n");
    std::printf(" %zu queries, %.0f%% absent), so the control column must\n",
                nq, 100.0 * miss);
    std::printf(" reproduce results/guard-ablation.txt.\n");
    std::printf("=========================================================\n");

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
