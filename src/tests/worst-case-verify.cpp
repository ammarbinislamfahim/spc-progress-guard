/**
 * @file worst-case-verify.cpp
 * @brief Verify SPC never breaches its own worst-case bound, evaluated config.
 * @date 2026-11-05
 *
 * Produces the maxima quoted in THESIS_FINAL_WITH_FIGURES.md. The thesis
 * previously quoted "never exceeded 39% of the bound", which was measured under
 * the ORIGINAL constants (rho=0.20, bound 9.32*log2 n). Relabelling that
 * measurement with the tighter evaluated bound would have been a fabricated
 * result, so the maxima are re-measured here under the configuration actually
 * being claimed.
 *
 * The budget comes from keyed::SpcParams::probe_budget, which is
 *   C * ceil( log2 n / log2(1/max(1-rho, 1-beta)) ) + 1.
 * Until 2026-11-05 this file used bound_multiplier() * log2(n), omitting the
 * final probe on the last surviving element. That form is false at C = 1 and
 * understates the budget by one probe at every C.
 *
 * fb is included as of 2026-11-05. It was previously absent, which left the
 * worst case of the three datasets unmeasured and let the thesis quote books'
 * 78% as if it were the worst observed.
 *
 */
#include "../core/keyed-search.h"
#include "../utils/sosd-loader.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <random>
#include <string>
#include <vector>
// Swept over C rather than run at one C: the paper leads with C = 2, whose
// bound 2*ceil(log2 n) + 1 matches Adaptive Search's 2*ceil(log2 n), and
// reports C = 3 and C = 4 as the rest of the curve. A bound-utilisation figure
// is only meaningful next to the configuration it was measured at.
static void check(const std::string& name, const std::vector<int64_t>& a,
                  const std::vector<int64_t>& qs, int C) {
    keyed::SpcParams P;                       // alpha 0, no clamp, rho .5, beta .5
    P.cycle_length = C;
    // C * ceil(log2 n / log2(1/max(1-rho,1-beta))) + 1. The "+ 1" is the probe
    // on the last surviving element; omitting it made this check demand one
    // probe fewer than the algorithm can guarantee. See SpcParams::probe_budget.
    const double bound = static_cast<double>(P.probe_budget(a.size()));
    long long maxp = 0, sum = 0, wrong = 0, breach = 0;
    for (int64_t t : qs) {
        keyed::Stats s;
        const int got = keyed::spc(a, t, P, &s);
        auto it = std::lower_bound(a.begin(), a.end(), t);
        const int exp = (it == a.end() || *it != t) ? -1 : (int)(it - a.begin());
        if (got != exp) ++wrong;
        maxp = std::max(maxp, s.probes); sum += s.probes;
        if ((double)s.probes > bound) ++breach;
    }
    std::printf("  %-26s C=%d n=%-10zu bound=%7.1f  mean=%6.2f  MAX=%4lld (%.0f%% of bound)  breach=%lld wrong=%lld\n",
        name.c_str(), C, a.size(), bound, (double)sum/qs.size(), maxp,
        100.0*maxp/bound, breach, wrong);
}
static void check_all_C(const std::string& name, const std::vector<int64_t>& a,
                        const std::vector<int64_t>& qs) {
    for (int C : {2, 3, 4}) check(name, a, qs, C);
}
int main(int argc, char** argv) {
    const char* data_dir = (argc > 1) ? argv[1] : "benchmarks/data/";
    std::mt19937_64 rng(7);
    std::printf("Max probes, alpha=0, rho=0.5, beta=0.5, no clamp; swept over C\n");
    std::printf("bound = C*ceil(log2 n / log2(1/max(1-rho,1-beta))) + 1"
                "  -- the '+1' is the probe on the last surviving element\n\n");
    // adversarial synthetic
    { std::vector<int64_t> a(100000); for(size_t i=0;i<a.size();++i) a[i]=(int64_t)(i/100)*100;
      std::vector<int64_t> q; for(int k=0;k<20000;++k) q.push_back(a[rng()%a.size()]);
      check_all_C("plateau 100-runs", a, q); }
    { std::vector<int64_t> a(100000); for(size_t i=0;i<a.size();++i){int64_t s=(int64_t)i/8; a[i]=s*s*s;}
      std::vector<int64_t> q; for(int k=0;k<20000;++k) q.push_back(a[rng()%a.size()]);
      check_all_C("cubic", a, q); }
    { std::vector<int64_t> a(100000); for(size_t i=0;i+1<a.size();++i) a[i]=(int64_t)i;
      a[a.size()-1]=(int64_t)1<<61;
      std::vector<int64_t> q; for(int k=0;k<20000;++k) q.push_back(a[rng()%a.size()]);
      check_all_C("single huge outlier", a, q); }
    // real SOSD. fb MUST be here: it holds the worst case of the three, and
    // omitting it is how the thesis came to quote books' flattering 78% as if
    // it were the worst case. fb's last NINE keys of 200,000,000 are SOSD
    // padding, a linear ramp ending at the 2^64-1 sentinel this comment used
    // to notice in isolation; see spc::data::kFbRealKeys for what including
    // them costs. The last five also exceed INT64_MAX, so a full signed load
    // fails its sortedness check -- hence the retry at the real-key prefix.
    // The same loader argument, left at 0, is what silently cost
    // keyed-crossover.cpp its fb measurement entirely.
    for (auto d : {"books","wiki_ts","fb"}) {
        std::vector<int64_t> a;
        const std::string path = std::string(data_dir)+d+"_full_uint64.bin";
        auto r = spc::data::load_sosd<int64_t>(path, a, 0);
        if (!r.ok) r = spc::data::load_sosd<int64_t>(path, a, spc::data::kFbRealKeys);
        if (!r.ok) { std::printf("  %s: %s\n", d, r.error.c_str()); continue; }
        std::vector<int64_t> q; for(int k=0;k<50000;++k) q.push_back(a[rng()%a.size()]);
        check_all_C(std::string(d)+" FULL 200M", a, q);
    }
    return 0;
}
