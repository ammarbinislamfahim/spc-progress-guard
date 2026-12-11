/**
 * @file model-family-sweep.cpp
 * @brief Does knowing the dataset's equation help? The ceiling, measured.
 * @date 2026-11-10
 *
 * WHY THIS EXISTS
 * ---------------
 * Ammar's question, 2026-11-10: "if we know the equation of a dataset we will
 * use that equation to make the graph and predict the first prediction."
 * He had seen a 6-anchor QUADRATIC fit do well on quadratic synthetic data
 * where the shipped 4-anchor cubic Lagrange interpolant does well on linear
 * data, and asked whether matching the model to the data is the mechanism.
 *
 * THE DIRECTION MATTERS, AND IT IS EASY TO GET BACKWARDS. Interpolation
 * search predicts INDEX FROM KEY. The function it needs is therefore the
 * INVERSE of the key-generating law -- the CDF -- not the law itself. If
 * A[i] = i^2 then i = sqrt(A), so the model that matches quadratic data is a
 * SQUARE ROOT. A quadratic model fitted to quadratic data is fitting the
 * wrong-shaped curve and succeeding only to the extent that a parabola
 * happens to approximate a square root over that range. That is why this
 * sweep carries sqrt, log and a free-exponent power law alongside the
 * polynomials: those are families the shipped predictor CANNOT express at any
 * anchor count, because its basis is polynomial by construction.
 *
 * WHAT IS MEASURED, AND WHY IT IS AN UPPER BOUND
 * ----------------------------------------------
 * Each family is fitted by least squares over the WHOLE array, offline and
 * untimed, then handed to spc() through SpcParams::first_probe_model, which
 * replaces the anchor fit for the first probe only. The guard, the refinement
 * and the bound are untouched.
 *
 * This is deliberately better than any real algorithm could be. A deployable
 * version would have to estimate these coefficients from a few probed points
 * at query time, and would land strictly worse. So the numbers here are a
 * CEILING: whatever a perfectly fitted model of family F cannot do, no
 * query-time predictor of family F can do either.
 *
 * Two reference rows bracket the table:
 *   shipped    -- the 4-anchor cubic Lagrange interpolant, i.e. today.
 *   exact rank -- the true lower_bound index handed in as the prediction.
 *                 The absolute floor. If this is not ~1 probe, something in
 *                 the harness is wrong.
 *
 * The first-probe error columns are directly comparable to
 * results/prediction-error-profile.txt, which reports a median miss of
 * 1,678,683 positions for step 1 on books.
 *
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

// ---------------------------------------------------------------------------
//  The model: y = sum_j c[j] * basis_j(u),  u = (key - k0) / kspan in [0,1],
//  y = index / (n-1). Normalising both ends keeps the normal equations
//  conditioned -- fb spans 8.2e18 and a raw-key Vandermonde is hopeless.
// ---------------------------------------------------------------------------
enum Kind { POLY, SQRT, LOG, POWER, EXACT };

constexpr double kLogEps = 1e-12;

struct Model {
    Kind   kind  = POLY;
    int    deg   = 1;      // POLY only
    double p     = 0.5;    // POWER only
    double k0    = 0.0;
    double kspan = 1.0;
    double c[5]  = {0, 0, 0, 0, 0};
    double nm1   = 1.0;
    const std::vector<int64_t>* arr = nullptr;  // EXACT only

    int terms() const { return (kind == POLY) ? deg + 1 : 2; }

    void basis(double u, double* b) const {
        switch (kind) {
            case POLY: {
                double t = 1.0;
                for (int j = 0; j <= deg; ++j) { b[j] = t; t *= u; }
                break;
            }
            case SQRT:  b[0] = 1.0; b[1] = std::sqrt(u);          break;
            case LOG:   b[0] = 1.0; b[1] = std::log(u + kLogEps); break;
            case POWER: b[0] = 1.0; b[1] = std::pow(u, p);        break;
            case EXACT: break;
        }
    }

    double predict(int64_t key) const {
        if (kind == EXACT) {
            auto it = std::lower_bound(arr->begin(), arr->end(), key);
            return static_cast<double>(it - arr->begin());
        }
        double u = (static_cast<double>(key) - k0) / kspan;
        u = std::clamp(u, 0.0, 1.0);
        double b[5];
        basis(u, b);
        double y = 0.0;
        for (int j = 0; j < terms(); ++j) y += c[j] * b[j];
        return y * nm1;
    }
};

double model_thunk(int64_t key, void* ctx) {
    return static_cast<const Model*>(ctx)->predict(key);
}

// Gauss-Jordan with partial pivoting, m <= 5. False if singular.
bool solve(long double A[5][6], int m, double* out) {
    for (int col = 0; col < m; ++col) {
        int piv = col;
        for (int r = col + 1; r < m; ++r)
            if (std::fabsl(A[r][col]) > std::fabsl(A[piv][col])) piv = r;
        if (std::fabsl(A[piv][col]) < 1e-18L) return false;
        if (piv != col) for (int j = 0; j <= m; ++j) std::swap(A[piv][j], A[col][j]);
        for (int r = 0; r < m; ++r) {
            if (r == col) continue;
            const long double f = A[r][col] / A[col][col];
            for (int j = col; j <= m; ++j) A[r][j] -= f * A[col][j];
        }
    }
    for (int r = 0; r < m; ++r) out[r] = static_cast<double>(A[r][m] / A[r][r]);
    return true;
}

// Least squares over the whole array, strided so the fit stays quick at
// n = 2e8. Offline and untimed -- this is the part a real algorithm could not
// afford, which is exactly why the result is a ceiling and not a proposal.
bool fit(Model& M, const std::vector<int64_t>& a) {
    const size_t n = a.size();
    M.nm1   = static_cast<double>(n - 1);
    M.k0    = static_cast<double>(a.front());
    M.kspan = static_cast<double>(a.back()) - M.k0;
    if (M.kspan <= 0.0) return false;

    const size_t stride = std::max<size_t>(1, n / 2000000);
    const int m = M.terms();
    long double A[5][6] = {};
    double b[5];

    for (size_t i = 0; i < n; i += stride) {
        double u = (static_cast<double>(a[i]) - M.k0) / M.kspan;
        u = std::clamp(u, 0.0, 1.0);
        M.basis(u, b);
        const long double y = static_cast<long double>(i) / M.nm1;
        for (int r = 0; r < m; ++r) {
            for (int cc = 0; cc < m; ++cc) A[r][cc] += (long double)b[r] * b[cc];
            A[r][m] += (long double)b[r] * y;
        }
    }
    return solve(A, m, M.c);
}

// Fit a power law by scanning the exponent; the inner fit is linear once p is
// fixed. sqrt and log are the p = 0.5 and p -> 0 landmarks, kept separate so
// the table names them.
bool fit_power(Model& M, const std::vector<int64_t>& a) {
    double best_sse = 1e300, best_p = 0.5, best_c[5] = {0, 0, 0, 0, 0};
    double bk0 = 0, bspan = 1, bnm1 = 1;
    bool any = false;
    for (int step = 1; step <= 60; ++step) {
        Model T;
        T.kind = POWER;
        T.p = step * 0.05;
        if (!fit(T, a)) continue;
        const size_t n = a.size();
        const size_t stride = std::max<size_t>(1, n / 200000);
        long double sse = 0.0L;
        for (size_t i = 0; i < n; i += stride) {
            const double d = T.predict(a[i]) - static_cast<double>(i);
            sse += (long double)d * d;
        }
        if (static_cast<double>(sse) < best_sse) {
            best_sse = static_cast<double>(sse);
            best_p = T.p;
            for (int j = 0; j < 5; ++j) best_c[j] = T.c[j];
            bk0 = T.k0; bspan = T.kspan; bnm1 = T.nm1;
            any = true;
        }
    }
    if (!any) return false;
    M.kind = POWER;
    M.p = best_p;
    M.k0 = bk0; M.kspan = bspan; M.nm1 = bnm1;
    for (int j = 0; j < 5; ++j) M.c[j] = best_c[j];
    return true;
}

// The shipped predictor, replicated here so its first-probe error is measured
// on exactly the same queries. A equally spaced anchors, Lagrange, degree A-1.
double shipped_predict(const std::vector<int64_t>& a, int64_t tv, int A) {
    const size_t n = a.size();
    int64_t xs[8];
    int ys[8];
    int sz = 0;
    const auto push = [&](int64_t v, int idx) {
        if (sz == 0 || v != xs[sz - 1]) { xs[sz] = v; ys[sz] = idx; ++sz; }
    };
    push(a[0], 0);
    for (int t = 1; t <= A - 2; ++t) {
        const int idx = static_cast<int>((static_cast<long long>(n) * t) / (A - 1));
        if (idx > 0 && idx < static_cast<int>(n) - 1) push(a[idx], idx);
    }
    push(a[n - 1], static_cast<int>(n - 1));
    if (sz == 1) return ys[0];
    double pred = 0.0;
    for (int i = 0; i < sz; ++i) {
        double term = ys[i];
        for (int j = 0; j < sz; ++j) {
            if (i == j) continue;
            term *= static_cast<double>(tv - xs[j]) /
                    static_cast<double>(xs[i] - xs[j]);
        }
        pred += term;
    }
    return pred;
}

struct Row {
    const char* name = "";
    double err50 = -1, err90 = -1;
    double probes[2] = {-1, -1};
    double reads = 0;
    long long wrong = 0;
    bool ok = false;
    double p_exp = 0;
};

const int kCs[2] = {2, 3};

void measure(Row& R, const std::vector<int64_t>& a,
             const std::vector<int64_t>& qs, const std::vector<int>& want,
             const std::vector<double>& truth, const Model* M) {
    std::vector<double> e(qs.size());
    for (size_t i = 0; i < qs.size(); ++i)
        e[i] = std::fabs(M->predict(qs[i]) - truth[i]);
    std::sort(e.begin(), e.end());
    R.err50 = e[e.size() / 2];
    R.err90 = e[static_cast<size_t>(e.size() * 0.9)];

    for (int j = 0; j < 2; ++j) {
        keyed::SpcParams P;
        P.cycle_length = kCs[j];
        P.first_probe_model = &model_thunk;
        P.first_probe_ctx = const_cast<Model*>(M);
        long long p = 0, rd = 0;
        for (size_t i = 0; i < qs.size(); ++i) {
            keyed::Stats s;
            const int got = keyed::spc(a, qs[i], P, &s);
            if (got != want[i]) ++R.wrong;
            p += s.probes; rd += s.reads;
        }
        R.probes[j] = static_cast<double>(p) / qs.size();
        if (j == 0) R.reads = static_cast<double>(rd) / qs.size();
    }
    R.ok = true;
}

void measure_shipped(Row& R, const std::vector<int64_t>& a,
                     const std::vector<int64_t>& qs,
                     const std::vector<int>& want,
                     const std::vector<double>& truth) {
    std::vector<double> e(qs.size());
    for (size_t i = 0; i < qs.size(); ++i)
        e[i] = std::fabs(shipped_predict(a, qs[i], 4) - truth[i]);
    std::sort(e.begin(), e.end());
    R.err50 = e[e.size() / 2];
    R.err90 = e[static_cast<size_t>(e.size() * 0.9)];

    for (int j = 0; j < 2; ++j) {
        keyed::SpcParams P;          // first_probe_model stays null = shipped
        P.cycle_length = kCs[j];
        long long p = 0, rd = 0;
        for (size_t i = 0; i < qs.size(); ++i) {
            keyed::Stats s;
            const int got = keyed::spc(a, qs[i], P, &s);
            if (got != want[i]) ++R.wrong;
            p += s.probes; rd += s.reads;
        }
        R.probes[j] = static_cast<double>(p) / qs.size();
        if (j == 0) R.reads = static_cast<double>(rd) / qs.size();
    }
    R.ok = true;
}

void sweep(const char* label, const std::vector<int64_t>& a, size_t nq,
           double miss, uint64_t seed) {
    const size_t n = a.size();
    if (n < 16) return;

    std::mt19937_64 rng(seed);
    std::uniform_int_distribution<size_t> pick(0, n - 1);
    std::uniform_real_distribution<double> coin(0.0, 1.0);
    std::vector<int64_t> qs(nq);
    for (auto& q : qs) {
        const int64_t k = a[pick(rng)];
        q = (coin(rng) < miss) ? k + 1 : k;
    }
    std::vector<int> want(nq);
    std::vector<double> truth(nq);
    for (size_t i = 0; i < nq; ++i) {
        auto it = std::lower_bound(a.begin(), a.end(), qs[i]);
        truth[i] = static_cast<double>(it - a.begin());
        want[i] = (it == a.end() || *it != qs[i])
                      ? -1 : static_cast<int>(it - a.begin());
    }

    // How much of the key RANGE the keys actually occupy. When this collapses
    // -- fb puts 99.9% of its keys below u = 4.2e-9 because its top key is
    // ~2^64 -- then u^2, u^3, u^4 underflow into each other and the
    // polynomial normal equations are singular for real reasons, not because
    // the solver is weak. The table says "degenerate" there.
    double u50 = 0, u99 = 0, umax = 0;
    {
        const size_t stride = std::max<size_t>(1, n / 200000);
        std::vector<double> us;
        us.reserve(n / stride + 1);
        const double z0 = static_cast<double>(a.front());
        const double zs = static_cast<double>(a.back()) - z0;
        if (zs > 0)
            for (size_t i = 0; i < n; i += stride)
                us.push_back((static_cast<double>(a[i]) - z0) / zs);
        if (!us.empty()) {
            std::sort(us.begin(), us.end());
            u50  = us[us.size() / 2];
            u99  = us[static_cast<size_t>(us.size() * 0.99)];
            umax = us.back();
        }
    }

    std::printf("\n=========================================================\n");
    std::printf(" MODEL FAMILY SWEEP -- %s\n", label);
    std::printf(" n = %zu   %zu queries, %.0f%% absent   rho=beta=0.5, alpha=0\n",
                n, nq, miss * 100.0);
    std::printf(" every model fitted by least squares over the WHOLE array,\n");
    std::printf(" offline and untimed -- these are CEILINGS, not algorithms\n");
    std::printf(" normalised key u = (k-k0)/span:  p50 %.3g   p99 %.3g   max %.3g\n",
                u50, u99, umax);
    std::printf("=========================================================\n");
    std::printf("  %-16s %13s %13s %11s %11s %8s\n",
                "first-probe model", "|err| p50", "|err| p90",
                "C=2 probes", "C=3 probes", "reads");
    std::printf("  %s\n", std::string(76, '-').c_str());

    std::vector<Row> rows;
    std::vector<Model> models;
    models.reserve(16);

    Row sh; sh.name = "shipped (cubic)";
    measure_shipped(sh, a, qs, want, truth);
    rows.push_back(sh);

    struct Spec { const char* name; Kind k; int deg; };
    const Spec specs[] = {
        {"linear",      POLY,  1},
        {"quadratic",   POLY,  2},
        {"cubic",       POLY,  3},
        {"quartic",     POLY,  4},
        {"sqrt",        SQRT,  0},
        {"log",         LOG,   0},
        {"power u^p",   POWER, 0},
    };

    for (const Spec& sp : specs) {
        models.push_back(Model{});
        Model& M = models.back();
        M.kind = sp.k; M.deg = sp.deg;
        const bool okfit = (sp.k == POWER) ? fit_power(M, a) : fit(M, a);
        Row R; R.name = sp.name;
        if (!okfit) { rows.push_back(R); continue; }
        measure(R, a, qs, want, truth, &M);
        R.p_exp = (sp.k == POWER) ? M.p : 0.0;
        rows.push_back(R);
    }

    models.push_back(Model{});
    Model& EX = models.back();
    EX.kind = EXACT; EX.arr = &a;
    Row ex; ex.name = "exact rank";
    measure(ex, a, qs, want, truth, &EX);
    rows.push_back(ex);

    for (const Row& R : rows) {
        if (!R.ok)   { std::printf("  %-16s %13s   (normal equations singular:"
                                   " u^k underflows at this key spread)\n",
                                   R.name, "degenerate"); continue; }
        if (R.wrong) { std::printf("  %-16s %13s  (%lld wrong)\n",
                                   R.name, "VOID", R.wrong); continue; }
        std::printf("  %-16s %13.0f %13.0f %11.2f %11.2f %8.2f",
                    R.name, R.err50, R.err90, R.probes[0], R.probes[1], R.reads);
        if (R.p_exp > 0) std::printf("   p=%.2f", R.p_exp);
        std::printf("\n");
    }

    // The two numbers the question actually turns on.
    const Row& base = rows.front();
    const Row& floor_row = rows.back();
    double best = 1e18; const char* best_name = "-";
    for (size_t i = 1; i + 1 < rows.size(); ++i)
        if (rows[i].ok && !rows[i].wrong && rows[i].probes[0] < best) {
            best = rows[i].probes[0]; best_name = rows[i].name;
        }
    std::printf("\n");
    if (base.ok && best < 1e17) {
        const double gain = base.probes[0] / best;
        std::printf("  C=2: shipped %.2f  ->  best fitted model %.2f (%s)  =  %.3fx\n",
                    base.probes[0], best, best_name, gain);
        std::printf("  C=2: floor (exact rank handed in) %.2f probes\n",
                    floor_row.probes[0]);
        std::printf("       [exact rank predicts lower_bound, which for an ABSENT\n");
        std::printf("        query is the insertion point, so it is not a strict\n");
        std::printf("        floor -- an exact model can land one probe better]\n");
        std::printf("  %s\n", gain < 1.05
                        ? "A PERFECTLY FITTED MODEL BUYS ESSENTIALLY NOTHING HERE."
                        : "a matched family helps -- worth following up");
    }
    std::fflush(stdout);
}

std::vector<int64_t> analytic(const char* which) {
    if (std::strcmp(which, "linear") == 0) {
        std::vector<int64_t> a(10000);
        for (int i = 0; i < 10000; ++i) a[i] = static_cast<int64_t>(i) * 10;
        return a;
    }
    if (std::strcmp(which, "quadratic") == 0) {
        std::vector<int64_t> a(5000);
        for (int i = 0; i < 5000; ++i) a[i] = static_cast<int64_t>(i) * i;
        return a;
    }
    if (std::strcmp(which, "cubic") == 0) {
        std::vector<int64_t> a(10000);
        for (int i = 0; i < 10000; ++i) { const int64_t v = i / 8; a[i] = v * v * v; }
        return a;
    }
    if (std::strcmp(which, "exponential") == 0) {
        std::vector<int64_t> a(10000);
        for (int i = 0; i < 10000; ++i)
            a[i] = static_cast<int64_t>(std::exp(i / 700.0) * 1000.0);
        std::sort(a.begin(), a.end());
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
    std::printf(" IF WE KNEW THE DATASET'S EQUATION, WOULD IT HELP?\n");
    std::printf("\n");
    std::printf(" Interpolation search predicts INDEX FROM KEY, so the form\n");
    std::printf(" that matters is the INVERSE of the key-generating law. For\n");
    std::printf(" A[i] = i^2 the right model is a SQUARE ROOT, not a\n");
    std::printf(" quadratic. sqrt, log and a free-exponent power law are in\n");
    std::printf(" this table precisely because the shipped polynomial basis\n");
    std::printf(" cannot express them at ANY anchor count.\n");
    std::printf("\n");
    std::printf(" Every model is fitted over the whole array, offline and\n");
    std::printf(" free. A deployable predictor must estimate its coefficients\n");
    std::printf(" from a few probed points and lands strictly worse, so each\n");
    std::printf(" row is an UPPER BOUND on its family.\n");
    std::printf("=========================================================\n");

    for (const char* nm : {"linear", "quadratic", "cubic", "exponential",
                           "uniform_random"})
        sweep(nm, analytic(nm), 1000, miss, 42);

    for (const char* d : {"books", "wiki_ts", "fb"}) {
        std::vector<int64_t> a;
        const std::string path = std::string(data_dir) + d + "_full_uint64.bin";
        auto r = spc::data::load_sosd<int64_t>(path, a, 0);
        if (!r.ok) r = spc::data::load_sosd<int64_t>(path, a, spc::data::kFbRealKeys);
        if (!r.ok) { std::printf("\n  %s: %s\n", d, r.error.c_str()); continue; }
        sweep((std::string(d) + "_FULL_200M").c_str(), a, nq, miss, 20261110ULL);
    }
    return 0;
}
