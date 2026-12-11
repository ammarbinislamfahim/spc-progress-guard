/**
 * @file guard-trace.cpp
 * @brief Per-probe traces of single SPC queries, for the guard-mechanism figure.
 * @date 2026-11-24
 *
 * WHY THIS FILE EXISTS
 * --------------------
 * results/guard-ablation.txt establishes that a wider window reduces probes:
 * on books the guard fires 22.60 times per query at C = 1 and 0.52 times at
 * C = 3, and probes fall accordingly. It does not show WHY, and the paper's
 * causal sentence -- "interpolation square-roots its error, so it reads as
 * poor progress for a step or two and then collapses the interval" -- is
 * asserted in Section 3.2 and Section 6.2 and nowhere demonstrated.
 *
 * A single query's interval-width trajectory demonstrates it directly. At
 * C = 1 the guard sees the plateau and bisects, destroying the predictor's
 * state; at C = 3 the same plateau survives two checkpoints and the third
 * probe collapses the interval. That is the whole contribution in one picture.
 *
 * THE TRACE IS A MEASUREMENT, NOT A DRAWING. It comes from keyed::spc() in
 * src/core/keyed-search.h, compiled with -DSPC_TRACE, which is the function
 * that produced every probe count in the paper. Nothing here reimplements the
 * loop. Chapter 3's pseudocode once described v1 and was wrong about reads; a
 * hand-drawn timeline, or a tracer that mirrored the loop, would be the same
 * defect in a form no reader could check.
 *
 * SELECTION IS A RULE, NOT A CHOICE. Picking the most dramatic query would
 * make the figure an anecdote. The rule, stated in the figure's caption:
 *
 *   Among a fixed seeded sample, restrict to queries whose guard fires at
 *   least once at C = 1 -- the subpopulation on which the window parameter
 *   can have any effect at all -- and take the query whose C = 1 probe count
 *   is the MEDIAN of that subpopulation. Ties go to the lowest query index.
 *
 * The subpopulation size and both medians are printed, so a reader can see
 * how typical the traced query is. Every query is verified against
 * std::lower_bound; a wrong answer voids the trace.
 *
 * This is not a timing harness and must never be used as one: -DSPC_TRACE
 * adds a push_back per probe. No timing target defines it, so every published
 * wall-clock binary compiles byte-identically to what it always did.
 */

#define SPC_TRACE 1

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

constexpr uint64_t SEED = 20261124;

struct QueryResult {
    long long probes = 0;
    long long fires = 0;
    bool wrong = false;
};

keyed::SpcParams params_for(int C) {
    keyed::SpcParams P;          // defaults: rho = 0.5, beta = 0.5, a = 4
    P.cycle_length = C;
    return P;
}

/** One query, no trace recorded. Used for the selection pass. */
QueryResult measure(const std::vector<int64_t>& a, int64_t q, int C,
                    int expected) {
    keyed::Stats s;
    const keyed::SpcParams P = params_for(C);
    const int got = keyed::spc(a, q, P, &s);
    QueryResult r;
    r.probes = s.probes;
    r.fires = s.guard_fires;
    r.wrong = (got != expected);
    return r;
}

/** One query, trace recorded into out. */
QueryResult trace_one(const std::vector<int64_t>& a, int64_t q, int C,
                      int expected, std::vector<keyed::TraceStep>& out) {
    out.clear();
    keyed::g_trace = &out;
    const QueryResult r = measure(a, q, C, expected);
    keyed::g_trace = nullptr;
    return r;
}

void emit_trace(const char* label, int C, const std::vector<keyed::TraceStep>& t) {
    std::printf("TRACE C=%d steps=%zu %s\n", C, t.size(), label);
    std::printf("  %5s %12s %12s %12s %12s %5s %12s %10s %9s %5s %3s %12s\n",
                "probe", "idx", "lo", "hi", "width", "cyc", "l_before",
                "checkpoint", "reduction", "fired", "hit", "next");
    for (const keyed::TraceStep& s : t) {
        std::printf("  %5d %12d %12d %12d %12d %5d %12d %10d %9.6f %5d %3d %12d\n",
                    s.probe, s.idx, s.lo, s.hi, s.width, s.cycle_count,
                    s.l_before, s.checkpoint, s.reduction, s.fired, s.hit,
                    s.next_idx);
    }
    std::printf("END TRACE C=%d %s\n\n", C, label);
}

void run_dataset(const char* label, const std::vector<int64_t>& a, size_t nq,
                 const std::vector<int>& traced_C) {
    const size_t n = a.size();
    const double log2n = std::log2(static_cast<double>(n));

    // Queries drawn from the array itself under a fixed seed, so every query
    // is present -- the same convention as every other probe harness here.
    std::mt19937_64 rng(SEED);
    std::uniform_int_distribution<size_t> pick(0, n - 1);
    std::vector<int64_t> qs(nq);
    std::vector<int> want(nq);
    for (size_t i = 0; i < nq; ++i) {
        const size_t idx = pick(rng);
        qs[i] = a[idx];
        want[i] = static_cast<int>(
            std::lower_bound(a.begin(), a.end(), qs[i]) - a.begin());
    }

    std::printf("=========================================================\n");
    std::printf(" SPC GUARD TRACE -- %s\n", label);
    std::printf(" n = %zu   log2n = %.2f   sample = %zu queries   seed = %llu\n",
                n, log2n, nq, static_cast<unsigned long long>(SEED));
    std::printf(" rho = 0.50   beta = 0.50   anchors = 4   alpha = 0.00\n");
    std::printf("=========================================================\n");

    // --- selection pass: C = 1, the subpopulation the window can affect ----
    std::vector<std::pair<long long, size_t>> firing;   // (probes, query idx)
    long long wrong = 0;
    for (size_t i = 0; i < nq; ++i) {
        const QueryResult r = measure(a, qs[i], 1, want[i]);
        if (r.wrong) { ++wrong; continue; }
        if (r.fires > 0) firing.emplace_back(r.probes, i);
    }
    if (wrong) {
        std::printf("VOID: %lld wrong answers at C=1\n\n", wrong);
        return;
    }
    if (firing.empty()) {
        std::printf("NO SELECTION: the guard never fired at C=1 in this sample\n\n");
        return;
    }
    std::sort(firing.begin(), firing.end());
    const size_t mid = firing.size() / 2;
    const size_t chosen = firing[mid].second;
    const long long median_c1 = firing[mid].first;

    std::printf("SELECTION: among queries whose guard fires at least once at\n");
    std::printf("C=1, the one whose C=1 probe count is the median.\n");
    std::printf("  subpopulation = %zu / %zu queries\n", firing.size(), nq);
    std::printf("  median C=1 probes = %lld\n", median_c1);
    std::printf("  selected query index = %zu   key = %lld   answer = %d\n",
                chosen, static_cast<long long>(qs[chosen]), want[chosen]);

    // --- the selected query at each traced C -------------------------------
    for (int C : traced_C) {
        std::vector<keyed::TraceStep> t;
        const QueryResult r = trace_one(a, qs[chosen], C, want[chosen], t);
        if (r.wrong) {
            std::printf("VOID: wrong answer tracing C=%d\n", C);
            return;
        }
        std::printf("  C=%d: probes = %lld   fires = %lld   bound = %lld\n",
                    C, r.probes, r.fires, params_for(C).probe_budget(n));
    }
    std::printf("\n");

    for (int C : traced_C) {
        std::vector<keyed::TraceStep> t;
        trace_one(a, qs[chosen], C, want[chosen], t);
        emit_trace(label, C, t);
    }
}

}  // namespace

int main(int argc, char** argv) {
    size_t nq = 2000;
    uint64_t max_keys = 0;
    int i = 1;
    for (; i < argc; ++i) {
        if (std::strncmp(argv[i], "--queries=", 10) == 0)
            nq = static_cast<size_t>(std::atoll(argv[i] + 10));
        // fb's last NINE keys are SOSD padding -- a linear ramp to UINT64_MAX
        // (see spc::data::kFbRealKeys) -- and the last five of them also
        // exceed INT64_MAX, so a full signed load rightly fails its
        // sortedness check. kFbRealKeys is the real-key prefix.
        else if (std::strncmp(argv[i], "--max=", 6) == 0)
            max_keys = static_cast<uint64_t>(std::atoll(argv[i] + 6));
        else break;
    }

    std::printf("=========================================================\n");
    std::printf(" WHAT THE WINDOW ACTUALLY DOES, ONE QUERY AT A TIME\n");
    std::printf(" Per-probe interval widths from keyed::spc() itself,\n");
    std::printf(" compiled with -DSPC_TRACE. Source of the guard-mechanism\n");
    std::printf(" figure. NOT a timing harness: the trace costs a push_back\n");
    std::printf(" per probe and no timing target defines SPC_TRACE.\n");
    std::printf("=========================================================\n\n");

    // C = 1 is the degenerate case the figure exists to expose; C = 2 is the
    // paper's HEADLINE configuration (bound 57, matching IBS) and must appear
    // in the one figure that shows the mechanism; C = 3 is the shipped
    // default. More than three trajectories is unreadable on a log axis, and
    // the full sweep is Figure 5's job, not this figure's.
    const std::vector<int> traced_C = {1, 2, 3, 4, 5, 6, 8, 12, 16, 24, 32, 64, 128};

    bool any = false;
    for (; i + 1 < argc; i += 2) {
        const std::string path = argv[i];
        const std::string label = argv[i + 1];
        std::vector<int64_t> a;
        const spc::data::LoadResult lr =
            spc::data::load_sosd<int64_t>(path, a, max_keys);
        if (!lr.ok) {
            std::printf("SKIP %s: %s\n\n", label.c_str(), lr.error.c_str());
            continue;
        }
        run_dataset(label.c_str(), a, nq, traced_C);
        any = true;
    }

    if (!any) {
        std::printf("No dataset loaded. Pass <path> <label> pairs.\n");
        return 1;
    }
    return 0;
}
