/**
 * @file prediction-error-profile.cpp
 * @brief How tightly does the prediction concentrate? This decides whether a
 *        speculative prefetch fan-out can work.
 * @date 2026-11-05
 *
 * THE QUESTION, AND WHY IT WAS PREMATURELY CLOSED
 * ------------------------------------------------
 * SPC pays 146.5 ns per probe against optimised binary search's 16.2
 * (results/eytzinger-baseline.txt). The reason given was that binary search's
 * next probe depends on ONE BIT of the value just read -- two candidates,
 * both prefetchable before the load returns -- whereas interpolation's next
 * probe is a continuous function of the whole value, so there is no candidate
 * set to prefetch and every probe is a full serialised miss.
 *
 * That argument has a hole. The FIRST prediction depends only on the query
 * key and the anchors, both in registers before any load issues. So a fan-out
 * of k speculative probes placed by the predictor carries NO data dependency
 * and can all be in flight at once -- one memory round trip instead of k.
 *
 * Whether that wins depends entirely on a number nobody here has measured:
 * HOW TIGHTLY DOES THE PREDICTION ERROR CONCENTRATE? If the answer usually
 * sits within a page of the prediction, a fan-out is a handful of pages and
 * is cheap. If it is spread over megabytes, the k probes are k separate
 * misses and we have bought nothing -- which is exactly why Khuong's
 * quaternary search lost: its probes sit at n/4, n/2, 3n/4, maximally spread
 * by construction. A predictor-placed fan-out is a different experiment ONLY
 * if the predictor actually concentrates. Measure, do not assume.
 *
 * WHAT IS MEASURED. For every query, at each step of the real search:
 *   |predicted index - true answer index|, reported as a DISTRIBUTION
 *   (p50, p75, p90, p99, max), in three units:
 *     keys          raw index distance
 *     64 B lines    distance / 8
 *     4 KiB pages   distance / 512
 *
 * Read it like this. If step-1 p90 is under ~512 keys, one speculative page
 * fetch covers 90% of queries and the design is worth building. If step-1 p90
 * is in the millions, the fan-out spans gigabytes and the idea is dead on
 * arithmetic rather than on analogy.
 *
 * This file READS ONLY. It reproduces the predictor's arithmetic exactly as
 * keyed::spc performs it rather than modifying it, so no measured result moves.
 *
 */

#include "../core/keyed-search.h"
#include "../utils/sosd-loader.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>
#include <vector>

namespace {

struct Dist {
    std::vector<long long> v;
    void add(long long x) { v.push_back(x); }
    long long pct(double p) {
        if (v.empty()) return -1;
        std::sort(v.begin(), v.end());
        const size_t i = static_cast<size_t>(p * (v.size() - 1));
        return v[i];
    }
    size_t n() const { return v.size(); }
};

/** Exactly keyed::spc's initial Lagrange prediction, read-only. */
int initial_prediction(const std::vector<int64_t>& a, int64_t tv, int A) {
    const int n = static_cast<int>(a.size());
    std::array<int64_t, 8> xs{};
    std::array<int, 8> ys{};
    int sz = 0;
    const auto push = [&](int64_t v, int idx) {
        if (sz == 0 || v != xs[sz - 1]) { xs[sz] = v; ys[sz] = idx; ++sz; }
    };
    push(a[0], 0);
    for (int t = 1; t <= A - 2; ++t) {
        const int idx = static_cast<int>((static_cast<long long>(n) * t) / (A - 1));
        if (idx > 0 && idx < n - 1) push(a[idx], idx);
    }
    push(a[n - 1], n - 1);

    double pred = 0.0;
    if (sz == 1) {
        pred = static_cast<double>(ys[0]);
    } else {
        for (int i = 0; i < sz; ++i) {
            double term = ys[i];
            for (int j = 0; j < sz; ++j) {
                if (i == j) continue;
                term *= static_cast<double>(tv - xs[j]) /
                        static_cast<double>(xs[i] - xs[j]);
            }
            pred += term;
        }
    }
    if (!std::isfinite(pred)) return n / 2;
    return static_cast<int>(std::clamp(std::round(pred), 0.0,
                                       static_cast<double>(n - 1)));
}

void report(const char* what, Dist& d, size_t nq) {
    if (d.n() == 0) { std::printf("  %-22s (no samples)\n", what); return; }
    std::printf("  %-22s %10lld %10lld %10lld %12lld %12lld   %5.1f%%\n",
                what, d.pct(0.50), d.pct(0.75), d.pct(0.90), d.pct(0.99),
                d.pct(1.0), 100.0 * d.n() / nq);
}

void profile(const char* label, const std::vector<int64_t>& a, size_t nq,
             uint64_t seed, int A) {
    const int n = static_cast<int>(a.size());
    std::mt19937_64 rng(seed);
    std::uniform_int_distribution<size_t> pick(0, a.size() - 1);

    std::vector<int64_t> qs(nq);
    std::vector<int> want(nq);
    for (size_t i = 0; i < nq; ++i) {
        qs[i] = a[pick(rng)];
        want[i] = static_cast<int>(
            std::lower_bound(a.begin(), a.end(), qs[i]) - a.begin());
    }

    std::printf("\n=========================================================\n");
    std::printf(" PREDICTION ERROR PROFILE -- %s\n", label);
    std::printf(" n = %d   %zu queries   %d anchors\n", n, nq, A);
    std::printf(" |predicted index - true index|, in KEYS\n");
    std::printf("=========================================================\n");
    std::printf("  %-22s %10s %10s %10s %12s %12s   %6s\n",
                "step", "p50", "p75", "p90", "p99", "max", "cover");
    std::printf("  %s\n", std::string(88, '-').c_str());

    Dist step1, step2, step3;
    for (size_t i = 0; i < nq; ++i) {
        const int64_t tv = qs[i];
        const int p1 = initial_prediction(a, tv, A);
        step1.add(std::llabs(static_cast<long long>(p1) - want[i]));

        // Steps 2 and 3: the slope step keyed::spc takes from the probe just
        // made, using the free probed bounds exactly as it does.
        int lo = 0, hi = n - 1, cur = p1;
        int64_t cv = a[cur];
        int i_lo = 0, i_hi = n - 1;
        int64_t v_lo = a[0], v_hi = a[n - 1];
        int prev_i = -1; int64_t prev_v = 0; bool have_local = false;
        if (cv < tv) { lo = cur + 1; i_lo = cur; v_lo = cv; }
        else         { hi = cur - 1; i_hi = cur; v_hi = cv; }

        for (int step = 2; step <= 3 && lo <= hi; ++step) {
            double m_local = 0.0;
            if (have_local && cv != prev_v)
                m_local = static_cast<double>(std::abs(cur - prev_i)) /
                          static_cast<double>(std::llabs(cv - prev_v));
            const double m_global = (v_hi == v_lo) ? 0.0
                : static_cast<double>(i_hi - i_lo) /
                  static_cast<double>(v_hi - v_lo);
            if (!have_local) m_local = m_global;
            double d = m_local * static_cast<double>(std::llabs(tv - cv));
            d = std::clamp(d, 0.0, static_cast<double>(hi - lo));
            int nxt = (tv > cv) ? cur + static_cast<int>(d)
                                : cur - static_cast<int>(d);
            nxt = std::clamp(nxt, lo, hi);

            const long long err = std::llabs(static_cast<long long>(nxt) - want[i]);
            if (step == 2) step2.add(err); else step3.add(err);

            prev_i = cur; prev_v = cv; have_local = true;
            cur = nxt; cv = a[cur];
            if (cv < tv) { lo = cur + 1; i_lo = cur; v_lo = cv; }
            else         { hi = cur - 1; i_hi = cur; v_hi = cv; }
        }
    }

    report("step 1 (Lagrange)", step1, nq);
    report("step 2 (slope)", step2, nq);
    report("step 3 (slope)", step3, nq);

    std::printf("\n  SPECULATIVE FAN-OUT FEASIBILITY\n");
    for (auto* pr : {&step1, &step2, &step3}) {
        const char* nm = (pr == &step1) ? "step 1"
                       : (pr == &step2) ? "step 2" : "step 3";
        if (pr->n() == 0) continue;
        const long long p50 = pr->pct(0.50), p90 = pr->pct(0.90);
        std::printf("    %-7s p50 %10lld keys = %8.1f lines = %9.2f pages | "
                    "p90 %10lld keys = %9.2f pages\n",
                    nm, p50, p50 / 8.0, p50 / 512.0, p90, p90 / 512.0);
    }
    std::printf("    An 8-probe fan-out spanning the step-1 p90 window covers "
                "%.1f pages.\n", (2.0 * step1.pct(0.90)) / 512.0);
    std::printf("    Worth building only if that is a SMALL number of pages; "
                "otherwise the k\n    probes are k separate misses and nothing "
                "is saved.\n");
    std::fflush(stdout);
}

}  // namespace

int main(int argc, char** argv) {
    const char* data_dir = (argc > 1) ? argv[1] : "benchmarks/data/";
    const size_t nq = (argc > 2) ? std::strtoull(argv[2], nullptr, 10) : 20000;
    const int A = (argc > 3) ? std::atoi(argv[3]) : 4;

    std::printf("=========================================================\n");
    std::printf(" DOES THE PREDICTION CONCENTRATE ENOUGH TO PREFETCH?\n");
    std::printf(" SPC pays 146.5 ns/probe against optimised binary's 16.2\n");
    std::printf(" because its probes are cold and unprefetchable. The one\n");
    std::printf(" escape is a speculative fan-out placed by the predictor,\n");
    std::printf(" which carries no data dependency. That is only cheap if\n");
    std::printf(" the prediction error is narrow. This measures it.\n");
    std::printf("=========================================================\n");

    for (const char* d : {"books", "wiki_ts", "fb"}) {
        std::vector<int64_t> a;
        const std::string path = std::string(data_dir) + d + "_full_uint64.bin";
        auto r = spc::data::load_sosd<int64_t>(path, a, 0);
        if (!r.ok) r = spc::data::load_sosd<int64_t>(path, a, spc::data::kFbRealKeys);
        if (!r.ok) { std::printf("\n  %s: %s\n", d, r.error.c_str()); continue; }
        profile((std::string(d) + "_FULL_200M").c_str(), a, nq, 20261105ULL, A);
    }
    return 0;
}
