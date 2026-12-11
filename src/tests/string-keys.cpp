/**
 * @file string-keys.cpp
 * @brief SPC vs Santoro & Sidney vs binary search on REAL string keys.
 * @date 2026-11-05
 *
 * WHY THIS IS THE DECIDING EXPERIMENT
 * -----------------------------------
 * results/keyed-crossover.txt established two things on 8-byte integers:
 *   - SPC performs 2.27x fewer expensive key comparisons than binary search;
 *   - but on in-RAM integers that does not reduce latency. Binary search is
 *     1.7x faster, because its access pattern is cache-insensitive and SPC's
 *     is not. SPC only overtakes binary once a single comparison costs about
 *     55 ns, measured with a synthetic delay.
 *
 * A referee's obvious objection is that 55 ns is hypothetical. This file
 * removes that objection by using real keys whose comparisons really are
 * expensive: filesystem paths under a single namespace.
 *
 * No other test in src/tests/ searches string keys; the two files that mention
 * std::vector<std::string> use it for dataset labels only.
 *
 * THE CORPUS (benchmarks/data/strkeys.txt)
 *   n           = ~472,000 real paths, sorted, deduplicated
 *   mean length = 66 chars
 *   mean shared prefix of ADJACENT keys = 54 chars
 *
 * That last number is the point: comparing two neighbouring keys has to walk
 * ~54 bytes before they diverge, and the string bodies are separately
 * allocated, so each comparison also costs a pointer chase into cold memory.
 * This is a genuinely expensive comparison, not a simulated one.
 *
 * THE TENSION THIS CORPUS EXPOSES, AND HOW IT IS RESOLVED
 * ------------------------------------------------------
 * Interpolation needs a cheap NUMERIC view of a key to predict with. The
 * natural choice -- the first 8 bytes read big-endian -- is worthless here,
 * because every key begins "/usr/share/". Expensive comparisons and
 * informative 8-byte prefixes are in direct conflict: comparisons are only
 * expensive when keys share long prefixes, and prefixes are only informative
 * when keys differ early.
 *
 * Resolution: skip the array's own common prefix, once.
 *
 *     G = LCP(arr[0], arr[n-1])          computed once, 2 key reads
 *     num(k) = bytes [G, G+8) of k, big-endian
 *
 * G bounds the common prefix of every key in a sorted array, because any
 * prefix shared by the whole array must be shared by its first and last
 * element. Measured on this corpus G = 11 ("/usr/share/"), and the 8 bytes
 * after it take 2,176 distinct values over 472,094 keys -- coarse, but enough
 * to predict with. Cost is O(key length) once at build time and ONE integer of
 * state, so the Theta(1)-space claim survives.
 *
 * Both SPC and Santoro & Sidney use the same num(), so neither is advantaged.
 * Binary search does not use it at all, which is correct: it never predicts.
 *
 * WHAT IS REPORTED
 *   cmps   expensive 3-way comparisons -- the metric the paper claims
 *   bytes  total bytes actually examined inside those comparisons, the real
 *          work a string comparison does and a number binary search cannot
 *          hide from
 *   ns     wall clock, batch-timed with warm-up and 7 repetitions
 *
 * Every answer is verified against std::lower_bound.
 */

#include "../core/keyed-search.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <random>
#include <string>
#include <vector>

volatile long long g_sink = 0;

namespace {

long long g_cmps_bytes = 0;    // bytes examined inside comparisons
bool g_count_bytes = false;    // only during the untimed pass
int  g_offset = 0;             // G = LCP(arr[0], arr[n-1])

/** A string key. Comparison is expensive; the numeric view is cheap. */
struct StrKey {
    const std::string* p = nullptr;
    StrKey() = default;
    explicit StrKey(const std::string& s) : p(&s) {}
};

}  // namespace

template <>
struct keyed::KeyOps<StrKey> {
    /** Exact 3-way ordering. THE expensive operation: a real string compare. */
    static int cmp(const StrKey& a, const StrKey& b) {
        const std::string& x = *a.p;
        const std::string& y = *b.p;
        const size_t n = std::min(x.size(), y.size());
        if (g_count_bytes) {
            size_t i = 0;                        // how far it actually walked
            while (i < n && x[i] == y[i]) ++i;
            g_cmps_bytes += static_cast<long long>(i) + 1;
        }
        const int c = std::memcmp(x.data(), y.data(), n);
        if (c != 0) return c < 0 ? -1 : 1;
        if (x.size() == y.size()) return 0;
        return x.size() < y.size() ? -1 : 1;
    }

    /**
     * @brief 8 bytes at the array's common-prefix offset, big-endian.
     *
     * Monotone with respect to cmp(): for sorted keys, taking the same byte
     * window from each and reading it big-endian preserves order. Shorter keys
     * are zero-padded, which is correct because a prefix sorts before any
     * extension of itself.
     */
    static int64_t num(const StrKey& a) {
        const std::string& s = *a.p;
        uint64_t v = 0;
        for (int i = 0; i < 8; ++i) {
            const size_t idx = static_cast<size_t>(g_offset) + static_cast<size_t>(i);
            const unsigned char c =
                (idx < s.size()) ? static_cast<unsigned char>(s[idx]) : 0u;
            v = (v << 8) | c;
        }
        return static_cast<int64_t>(v >> 1);   // >>1 keeps it non-negative
    }
};

namespace {

struct R {
    double ns = 0, cmps = 0, probes = 0, bytes = 0;
    long long wrong = 0;
};

template <typename F>
R bench(const std::vector<StrKey>& keys, const std::vector<StrKey>& qs,
        const std::vector<int>& want, F&& f) {
    constexpr int kReps = 7;
    R r;
    {   // untimed: correctness, comparison count, byte count
        long long c = 0, p = 0;
        g_cmps_bytes = 0; g_count_bytes = true;
        for (size_t i = 0; i < qs.size(); ++i) {
            keyed::Stats s;
            const int got = f(keys, qs[i], &s);
            if (got != want[i]) ++r.wrong;
            c += s.cmps; p += s.probes;
            g_sink += got;
        }
        g_count_bytes = false;
        const double q = static_cast<double>(qs.size());
        r.cmps = c / q; r.probes = p / q;
        r.bytes = g_cmps_bytes / q;
    }
    std::vector<double> t;
    for (int rep = 0; rep < kReps; ++rep) {
        long long sink = 0;
        const auto t0 = std::chrono::steady_clock::now();
        for (size_t i = 0; i < qs.size(); ++i) {
            keyed::Stats s;
            sink += f(keys, qs[i], &s);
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

int spc_f(const std::vector<StrKey>& a, const StrKey& t, keyed::Stats* s) {
    return keyed::spc(a, t, g_P, s);
}
int ss_f(const std::vector<StrKey>& a, const StrKey& t, keyed::Stats* s) {
    return keyed::santoro_sidney(a, t, s);
}
int bin_f(const std::vector<StrKey>& a, const StrKey& t, keyed::Stats* s) {
    return keyed::binary(a, t, s);
}

int lcp(const std::string& a, const std::string& b) {
    const size_t n = std::min(a.size(), b.size());
    size_t i = 0;
    while (i < n && a[i] == b[i]) ++i;
    return static_cast<int>(i);
}

void row(const char* name, const R& r, const R& ref) {
    std::printf("  %-24s %8.2f %8.2f %9.1f %9.0f %9.2fx %7lld%s\n",
                name, r.probes, r.cmps, r.bytes, r.ns,
                r.ns > 0 ? ref.ns / r.ns : 0.0, r.wrong,
                r.wrong ? "  VOID" : "");
}

}  // namespace

int main(int argc, char** argv) {
    const std::string path = (argc > 1) ? argv[1] : "benchmarks/data/strkeys.txt";

    std::vector<std::string> store;
    {
        std::ifstream in(path);
        if (!in) { std::fprintf(stderr, "cannot open %s\n", path.c_str()); return 1; }
        std::string line;
        while (std::getline(in, line)) if (!line.empty()) store.push_back(line);
    }
    if (store.size() < 2) { std::fprintf(stderr, "corpus too small\n"); return 1; }
    std::sort(store.begin(), store.end());
    store.erase(std::unique(store.begin(), store.end()), store.end());

    std::vector<StrKey> keys;
    keys.reserve(store.size());
    for (const auto& s : store) keys.emplace_back(s);
    const size_t n = keys.size();

    // G = LCP(first, last) bounds the common prefix of the whole sorted array.
    g_offset = lcp(store.front(), store.back());

    double meanlen = 0, adjp = 0;
    for (const auto& s : store) meanlen += static_cast<double>(s.size());
    meanlen /= static_cast<double>(n);
    {
        size_t cnt = 0;
        const size_t stride = std::max<size_t>(1, n / 20000);
        for (size_t i = 0; i + 1 < n; i += stride) {
            adjp += lcp(store[i], store[i + 1]); ++cnt;
        }
        adjp /= static_cast<double>(cnt);
    }

    std::printf("=========================================================\n");
    std::printf(" REAL STRING KEYS -- %s\n", path.c_str());
    std::printf(" n = %zu   log2n = %.2f   mean length %.1f chars\n",
                n, std::log2(static_cast<double>(n)), meanlen);
    std::printf(" mean shared prefix of adjacent keys: %.1f chars\n", adjp);
    std::printf(" numeric view: 8 bytes at offset G = %d (\"%s\")\n",
                g_offset, store.front().substr(0, static_cast<size_t>(g_offset)).c_str());
    std::printf(" comparisons are real memcmp on separately-allocated strings\n");
    std::printf("=========================================================\n");

    std::mt19937_64 rng(20261105);
    const size_t kQ = std::min<size_t>(200000, n);
    std::vector<StrKey> qs(kQ);
    {
        std::uniform_int_distribution<size_t> pick(0, n - 1);
        for (auto& q : qs) q = keys[pick(rng)];
    }
    std::vector<int> want(kQ);
    for (size_t i = 0; i < kQ; ++i) {
        auto it = std::lower_bound(store.begin(), store.end(), *qs[i].p);
        want[i] = (it == store.end() || *it != *qs[i].p)
                      ? -1 : static_cast<int>(it - store.begin());
    }

    const R b = bench(keys, qs, want, bin_f);
    const R t = bench(keys, qs, want, ss_f);
    const R s = bench(keys, qs, want, spc_f);

    std::printf("\n  %-24s %8s %8s %9s %9s %10s %7s\n",
                "algorithm", "probes", "cmps", "bytes", "ns", "speedup", "wrong");
    std::printf("  %s\n", std::string(82, '-').c_str());
    row("Binary (lower_bound)", b, b);
    row("Santoro-Sidney 1985", t, b);
    row("SPC v3 (C=3)", s, b);

    std::printf("\n  SPC vs binary : %.2fx fewer comparisons, %.2fx fewer bytes, %.2fx %s\n",
                b.cmps / s.cmps, b.bytes / s.bytes,
                s.ns < b.ns ? b.ns / s.ns : s.ns / b.ns,
                s.ns < b.ns ? "FASTER" : "slower");
    std::printf("  SPC vs S&S    : %.2fx fewer comparisons, %.2fx fewer bytes, %.2fx %s\n",
                t.cmps / s.cmps, t.bytes / s.bytes,
                s.ns < t.ns ? t.ns / s.ns : s.ns / t.ns,
                s.ns < t.ns ? "FASTER" : "slower");
    std::printf("\n  implied cost per comparison: binary %.1f ns, SPC %.1f ns\n",
                b.ns / b.cmps, s.ns / s.cmps);
    std::printf("(sink %lld)\n", g_sink);
    return 0;
}
