/**
 * @file prefetch-variants.cpp
 * @brief Does speculative prefetching help SPC? Revision item X10.
 * @date 2026-12-05
 *
 * WHAT THIS SETTLES
 * -----------------
 * The prefetch claim is the paper's broadest and its least supported.
 * Section 7.1 and the Conclusion both
 * argue that SPC's advantage should grow where a fetch is expensive, and
 * prefetching is the cheapest test of whether SPC's own probe sequence can be
 * overlapped at all. Four configurations per cycle length:
 *
 *   none        the published algorithm, unchanged
 *   predicted   (a) hint the predicted index
 *   pred+mid    (b) hint the predicted index and the interval midpoint, which
 *                   is where the guard probes when it fires
 *   bracket     (c) hint two candidates either side of the current index at
 *                   the last observed step, plus the midpoint, all issued
 *                   BEFORE the probe's own load
 *
 * See keyed::SpcPrefetch for why the policy is a template parameter: `none`
 * has to be the same machine code the paper's tables were measured from, and
 * it is -- compiling family-comparison before and after the policy existed
 * gives a byte-identical binary.
 *
 * DECISION D4 (2026-12-05) pre-accepts a negative result as publishable, and
 * variant (a) is expected to be inert, so the ordering of the variants is what
 * makes the outcome readable: (a) names an address the next instruction wants
 * anyway, (b) names one the search may not visit, (c) is the only one with a
 * real window to hide latency in.
 *
 * THE INVARIANT THIS HARNESS CHECKS, AND WHY IT IS NOT OPTIONAL
 * -------------------------------------------------------------
 * A prefetch is a hint. It must not change an answer, a probe count or a read
 * count -- if it does, the variant is a different algorithm and its time is
 * not comparable to anything. Every variant is therefore checked against
 * `none` on all three counters, and a mismatch VOIDS the row rather than
 * being reported as a speed-up.
 *
 * PROTOCOL, matching the harnesses whose numbers this will sit beside:
 *   - Queries are drawn from keys PRESENT in the array, seed 20261105, the
 *     same protocol and the same default seed as family-comparison.cpp.
 *   - Timing is REP-MAJOR, for the reason family-comparison.cpp documents at
 *     length: algorithm-major timing makes position in the table correlate
 *     with accumulated heat, and on this host that bias was worth 1.4x.
 *   - A discarded warm-up pass precedes the timed repeats.
 *   - ns/burn-iter is printed from the same calibration loop as
 *     keyed-crossover.cpp (20 iterations, 2,000,000 calls) so the 3.09
 *     reference transfers, and so scripts/dispersion.py can gate a ten-run
 *     sweep on calibration spread. It is the PINNING TELL ONLY: 3.09 is
 *     necessary and not sufficient, and huge-page backing must be verified
 *     separately. See the provenance appendix of the paper.
 *
 * Every quoted figure from this harness must come from the ten-run median
 * (`make prefetch-variants-ten`), not from a single run of it.
 *
 */

#include "../core/keyed-search.h"
#include "../utils/sosd-loader.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>
#include <vector>

namespace {

uint64_t g_burn_state = 0x9E3779B97F4A7C15ULL;
volatile long long g_sink = 0;
int g_cost_iters = 0;

inline void burn() {
    const int c = g_cost_iters;
    if (c <= 0) return;
    uint64_t x = g_burn_state;
    for (int k = 0; k < c; ++k)
        x = x * 6364136223846793005ULL + 1442695040888963407ULL;
    g_burn_state = x;
}

/** Copied verbatim from keyed-crossover.cpp so 3.09 means the same thing. */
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

struct Res {
    double ns = 1e30;                       // best of the timed repeats
    long long probes = 0, reads = 0, wrong = 0;
};

/** One timed pass of every query under one prefetch policy. */
template <int PF>
void pass(const std::vector<int64_t>& a, const std::vector<int64_t>& qs,
          const std::vector<int>& want, const keyed::SpcParams& P,
          long long* wrong, long long* probes, long long* reads) {
    for (size_t i = 0; i < qs.size(); ++i) {
        keyed::Stats s;
        const int g = keyed::spc<PF>(a, qs[i], P, &s);
        if (g != want[i]) ++*wrong;
        *probes += s.probes;
        *reads  += s.reads;
        g_sink  += g;
    }
}

using Pass = void (*)(const std::vector<int64_t>&, const std::vector<int64_t>&,
                      const std::vector<int>&, const keyed::SpcParams&,
                      long long*, long long*, long long*);

struct Entry {
    const char* variant;
    int C;
    Pass fn;
    Res res;
};

}  // namespace

int main(int argc, char** argv) {
    const std::string path = (argc > 1) ? argv[1]
                                        : "benchmarks/data/books_full_uint64.bin";
    const std::string label = (argc > 2) ? argv[2] : "books";
    const size_t cap  = (argc > 3) ? std::strtoull(argv[3], nullptr, 10) : 0;
    const size_t nq   = (argc > 4) ? std::strtoull(argv[4], nullptr, 10) : 50000;
    const int    reps = (argc > 5) ? std::atoi(argv[5]) : 3;
    const unsigned long long seed =
        (argc > 6) ? std::strtoull(argv[6], nullptr, 10) : 20261105ULL;

    std::vector<int64_t> a;
    auto res = spc::data::load_sosd<int64_t>(path, a, cap);
    if (!res.ok) res = spc::data::load_sosd<int64_t>(path, a, spc::data::kFbRealKeys);
    if (!res.ok) { std::fprintf(stderr, "load failed: %s\n", res.error.c_str()); return 1; }
    const size_t an = a.size();

    std::mt19937_64 rng(seed);
    std::uniform_int_distribution<size_t> pick(0, an - 1);
    std::vector<int64_t> qs(nq);
    for (auto& q : qs) q = a[pick(rng)];
    std::vector<int> want(nq);
    for (size_t i = 0; i < nq; ++i) {
        auto it = std::lower_bound(a.begin(), a.end(), qs[i]);
        want[i] = (it == a.end() || *it != qs[i]) ? -1
                                                  : static_cast<int>(it - a.begin());
    }

    const double ns_it = calibrate();

    std::vector<Entry> es;
    for (int C : {2, 3}) {
        es.push_back(Entry{"none",      C, &pass<keyed::kPfNone>,         Res{}});
        es.push_back(Entry{"predicted", C, &pass<keyed::kPfPredicted>,    Res{}});
        es.push_back(Entry{"pred+mid",  C, &pass<keyed::kPfPredictedMid>, Res{}});
        es.push_back(Entry{"bracket",   C, &pass<keyed::kPfBracket>,      Res{}});
    }

    std::vector<keyed::SpcParams> params(es.size());
    for (size_t k = 0; k < es.size(); ++k) params[k].cycle_length = es[k].C;

    {   // warm-up, discarded
        for (size_t k = 0; k < es.size(); ++k) {
            long long w = 0, p = 0, r = 0;
            es[k].fn(a, qs, want, params[k], &w, &p, &r);
        }
    }
    for (int r = 0; r < reps; ++r) {
        for (size_t k = 0; k < es.size(); ++k) {
            long long w = 0, p = 0, rd = 0;
            const auto t0 = std::chrono::steady_clock::now();
            es[k].fn(a, qs, want, params[k], &w, &p, &rd);
            const auto t1 = std::chrono::steady_clock::now();
            const double ns =
                std::chrono::duration<double, std::nano>(t1 - t0).count()
                / static_cast<double>(nq);
            if (ns < es[k].res.ns) es[k].res.ns = ns;
            es[k].res.wrong = w;
            es[k].res.probes = p;
            es[k].res.reads = rd;
        }
    }

    std::printf("\n=================================================================\n");
    std::printf(" SPECULATIVE PREFETCH VARIANTS -- %s   n = %zu   %zu queries\n",
                label.c_str(), an, nq);
    std::printf(" best of %d repeats, rep-major; query seed %llu\n", reps, seed);
    std::printf(" %.3f ns/burn-iter   (pinning tell only -- verify huge pages separately)\n",
                ns_it);
    std::printf(" A prefetch is a hint: probes, reads and answers MUST match `none`.\n");
    std::printf("=================================================================\n");
    std::printf("  %-10s %3s %10s %9s %12s %12s %7s %7s\n",
                "variant", "C", "ns/query", "vs none", "probes", "reads",
                "wrong", "same");
    std::printf("  %s\n", std::string(80, '-').c_str());

    int violations = 0;
    for (int C : {2, 3}) {
        const Entry* base = nullptr;
        for (const auto& e : es) if (e.C == C && std::string(e.variant) == "none") base = &e;
        for (const auto& e : es) {
            if (e.C != C) continue;
            const bool same = base && e.res.probes == base->res.probes &&
                              e.res.reads == base->res.reads &&
                              e.res.wrong == base->res.wrong;
            if (!same || e.res.wrong != 0) ++violations;
            char rel[16] = "--";
            if (base && base->res.ns > 0)
                std::snprintf(rel, sizeof rel, "%.3fx", e.res.ns / base->res.ns);
            std::printf("  %-10s %3d %10.1f %9s %12lld %12lld %7lld %7s\n",
                        e.variant, e.C, e.res.ns, rel, e.res.probes, e.res.reads,
                        e.res.wrong, same ? "yes" : "NO");
            // One machine-readable row per variant, for scripts/dispersion.py
            // --harness prefetch. Deliberately not the table above: a
            // positional parse of a human table is the defect X12 was opened
            // for.
            std::printf("PFROW %s %s %d %.4f %lld %lld %lld %s\n",
                        label.c_str(), e.variant, e.C, e.res.ns,
                        e.res.probes, e.res.reads, e.res.wrong,
                        same ? "same" : "DIFFERENT");
        }
    }

    if (violations) {
        std::printf("\n  !! %d row(s) differ from `none` in probes, reads or answers.\n"
                    "     A prefetch cannot do that, so this is a defect in the\n"
                    "     variant, not a result. EVERY TIME ABOVE IS VOID.\n",
                    violations);
    } else {
        std::printf("\n  Counters identical across all four variants at both C: the\n"
                    "  only difference measured is the prefetch hints themselves.\n");
    }
    std::fflush(stdout);
    return violations ? 2 : 0;
}
