/**
 * @file out-of-core.cpp
 * @brief The experiment the paper's primary claim rests on, and never had.
 * @date 2026-11-05
 *
 * WHY THIS IS THE MOST IMPORTANT MISSING MEASUREMENT
 * --------------------------------------------------
 * The paper's headline is that SPC fetches about half as many distinct blocks
 * as binary search, and argues this is the cost that dominates "whenever the
 * array is not resident in DRAM". results/block-accesses.txt measures the
 * block counts, n = 2e8 on books, 4 KiB pages:
 *
 *     binary          18.49 pages/query
 *     Santoro&Sidney  16.66
 *     AdaptiveSearch  15.65
 *     SPC (C=3)        9.01          -> 2.05x fewer than binary
 *
 * But every timing measurement in this project runs on an in-RAM array, where
 * results/keyed-crossover.txt shows binary search 1.33-2.80x FASTER, because
 * its access pattern is data-independent and prefetches while SPC's does not.
 *
 * So the primary claim is a PROXY, and the one time the real quantity was
 * measured, SPC lost. There is no experiment in this repository where the
 * array is genuinely not resident -- grep for mmap/fadvise/madvise across
 * src/ finds nothing. A referee will say exactly that.
 *
 * This file runs the missing experiment. If wall clock off-DRAM follows the
 * page count rather than the in-RAM timing, the block metric stops being a
 * proxy and becomes a prediction that is then confirmed, and the in-RAM loss
 * becomes a statement about where the crossover lies rather than a concession.
 * If it does not, we need to know that before a reviewer tells us.
 *
 * METHOD
 * ------
 *   - mmap the 1.6 GB SOSD file read-only. The file is uint64 little-endian
 *     after an 8-byte count header, and int64_t shares that representation on
 *     x86-64 for values below 2^63, so the key region is reinterpreted in
 *     place. Zero copy: the array genuinely lives on disk rather than in an
 *     allocation we filled.
 *
 *   - Before EVERY algorithm, evict the file from the page cache with
 *     posix_fadvise(POSIX_FADV_DONTNEED) and drop the mapping's PTEs with
 *     madvise(MADV_DONTNEED). Without this the first algorithm measured pays
 *     all the faults and the rest run warm -- the same class of error as
 *     measuring on a 10^6 prefix.
 *
 *   - madvise(MADV_RANDOM) to disable kernel readahead, applied identically to
 *     every algorithm. That is the honest model for the cost this paper is
 *     about: random-access storage, where a fetch costs a fetch. The
 *     default-readahead pass is reported alongside it, because readahead is
 *     what a real system does and the gap between the two passes is itself a
 *     result.
 *
 *   - Report wall clock and MAJOR page faults from getrusage(). A major fault
 *     is an actual read from the device; it is the quantity that "distinct
 *     blocks fetched" was always a stand-in for.
 *
 * Every answer is verified against a binary search over the same mapping,
 * computed before the timed section so its cost is charged to nobody.
 */

#include "../core/keyed-search.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <string>
#include <vector>

#include <fcntl.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <unistd.h>

namespace {

/** A read-only view over memory we do not own. Binds where a vector cannot. */
template <typename K>
struct Span {
    const K* p = nullptr;
    size_t n = 0;
    size_t size() const { return n; }
    bool empty() const { return n == 0; }
    const K& operator[](size_t i) const { return p[i]; }
};

struct Mapping {
    int fd = -1;
    void* base = MAP_FAILED;
    size_t bytes = 0;
    const int64_t* keys = nullptr;
    size_t count = 0;
};

bool map_file(const std::string& path, size_t cap, Mapping* m) {
    m->fd = ::open(path.c_str(), O_RDONLY);
    if (m->fd < 0) return false;
    struct stat st{};
    if (::fstat(m->fd, &st) != 0) return false;
    m->bytes = static_cast<size_t>(st.st_size);
    m->base = ::mmap(nullptr, m->bytes, PROT_READ, MAP_SHARED, m->fd, 0);
    if (m->base == MAP_FAILED) return false;

    const uint64_t declared = *reinterpret_cast<const uint64_t*>(m->base);
    m->count = static_cast<size_t>(declared);
    if (cap && cap < m->count) m->count = cap;
    m->keys = reinterpret_cast<const int64_t*>(
        static_cast<const char*>(m->base) + 8);
    return true;
}

/** Evict the file's pages so the next touch is a real device read. */
void evict(const Mapping& m) {
    ::madvise(const_cast<void*>(m.base), m.bytes, MADV_DONTNEED);
    ::posix_fadvise(m.fd, 0, 0, POSIX_FADV_DONTNEED);
    ::sync();
    ::posix_fadvise(m.fd, 0, 0, POSIX_FADV_DONTNEED);
}

long long majflt() {
    struct rusage ru{};
    ::getrusage(RUSAGE_SELF, &ru);
    return ru.ru_majflt;
}
long long minflt() {
    struct rusage ru{};
    ::getrusage(RUSAGE_SELF, &ru);
    return ru.ru_minflt;
}

struct Row {
    const char* name = "";
    double ns_per_query = 0;
    double maj_per_query = 0;
    double min_per_query = 0;
    long long wrong = 0;
    double probes = 0;
};

volatile long long g_sink = 0;

template <typename F>
Row run(const char* name, const Mapping& m, Span<int64_t> a,
        const std::vector<int64_t>& qs, const std::vector<int>& want,
        bool random_advice, F&& f) {
    evict(m);
    ::madvise(const_cast<void*>(m.base), m.bytes,
              random_advice ? MADV_RANDOM : MADV_NORMAL);

    Row r; r.name = name;
    const long long maj0 = majflt(), min0 = minflt();
    const auto t0 = std::chrono::steady_clock::now();
    long long p = 0;
    for (size_t i = 0; i < qs.size(); ++i) {
        keyed::Stats s;
        const int got = f(a, qs[i], &s);
        if (got != want[i]) ++r.wrong;
        p += s.probes;
        g_sink += got;
    }
    const auto t1 = std::chrono::steady_clock::now();
    const long long maj1 = majflt(), min1 = minflt();

    const double q = static_cast<double>(qs.size());
    r.ns_per_query =
        std::chrono::duration_cast<std::chrono::nanoseconds>(t1 - t0).count() / q;
    r.maj_per_query = (maj1 - maj0) / q;
    r.min_per_query = (min1 - min0) / q;
    r.probes = p / q;
    return r;
}

void emit(const Row& r, double base_ns) {
    char spd[24] = "--";
    if (base_ns > 0 && r.ns_per_query > 0)
        std::snprintf(spd, sizeof spd, "%.2fx", base_ns / r.ns_per_query);
    std::printf("  %-26s %12.0f %10.2f %10.2f %9.2f %8s %6lld\n",
                r.name, r.ns_per_query, r.maj_per_query, r.min_per_query,
                r.probes, spd, r.wrong);
}

}  // namespace

int main(int argc, char** argv) {
    const std::string path = (argc > 1) ? argv[1]
                                        : "benchmarks/data/books_full_uint64.bin";
    const std::string label = (argc > 2) ? argv[2] : "books";
    const size_t cap  = (argc > 3) ? std::strtoull(argv[3], nullptr, 10) : 0;
    const size_t nq   = (argc > 4) ? std::strtoull(argv[4], nullptr, 10) : 2000;
    const int    C    = (argc > 5) ? std::atoi(argv[5]) : 2;

    Mapping m;
    if (!map_file(path, cap, &m)) {
        std::fprintf(stderr, "cannot map %s\n", path.c_str());
        return 1;
    }
    Span<int64_t> a{m.keys, m.count};

    // Sortedness spot-check on the mapping itself. If the reinterpret is wrong
    // every number below is meaningless, so this is not optional.
    for (size_t i = 1; i < 2000 && i < m.count; ++i) {
        if (a[i - 1] > a[i]) {
            std::fprintf(stderr, "mapping not sorted at %zu -- aborting\n", i);
            return 1;
        }
    }

    std::mt19937_64 rng(20261105ULL);
    std::uniform_int_distribution<size_t> pick(0, m.count - 1);
    std::vector<int64_t> qs(nq);
    std::vector<int> want(nq);
    for (size_t i = 0; i < nq; ++i) qs[i] = a[pick(rng)];
    // Expected answers computed BEFORE the timed section, over the same
    // mapping, so the lookup cost is charged to no algorithm.
    for (size_t i = 0; i < nq; ++i) {
        size_t lo = 0, hi = m.count;
        while (lo < hi) {
            const size_t mid = lo + (hi - lo) / 2;
            if (a[mid] < qs[i]) lo = mid + 1; else hi = mid;
        }
        want[i] = (lo < m.count && a[lo] == qs[i]) ? static_cast<int>(lo) : -1;
    }

    keyed::SpcParams P; P.cycle_length = C;

    for (int pass = 0; pass < 2; ++pass) {
        const bool rnd = (pass == 0);
        std::printf("\n=========================================================\n");
        std::printf(" OUT OF CORE -- %s   n = %zu   %zu queries\n",
                    label.c_str(), m.count, nq);
        std::printf(" mmap'd from disk, page cache evicted before EACH row\n");
        std::printf(" readahead: %s\n",
                    rnd ? "DISABLED (MADV_RANDOM) -- random-access storage model"
                        : "kernel default (MADV_NORMAL)");
        std::printf("=========================================================\n");
        std::printf("  %-26s %12s %10s %10s %9s %8s %6s\n",
                    "algorithm", "ns/query", "majflt/q", "minflt/q", "probes",
                    "speedup", "wrong");
        std::printf("  %s\n", std::string(88, '-').c_str());

        const Row bin = run("Binary (lower_bound)", m, a, qs, want, rnd,
            [](Span<int64_t> v, const int64_t& t, keyed::Stats* s) {
                return keyed::binary(v, t, s);
            });
        emit(bin, bin.ns_per_query);

        const Row ss = run("Santoro-Sidney 1985", m, a, qs, want, rnd,
            [](Span<int64_t> v, const int64_t& t, keyed::Stats* s) {
                return keyed::santoro_sidney(v, t, s);
            });
        emit(ss, bin.ns_per_query);

        const Row as = run("Adaptive Search 2015", m, a, qs, want, rnd,
            [](Span<int64_t> v, const int64_t& t, keyed::Stats* s) {
                return keyed::adaptive_search(v, t, s);
            });
        emit(as, bin.ns_per_query);

        char nm[32];
        std::snprintf(nm, sizeof nm, "SPC (C=%d)", C);
        const Row spc = run(nm, m, a, qs, want, rnd,
            [P](Span<int64_t> v, const int64_t& t, keyed::Stats* s) {
                return keyed::spc(v, t, P, s);
            });
        emit(spc, bin.ns_per_query);

        std::printf("\n  VERDICT  SPC vs binary off-DRAM: ");
        if (spc.ns_per_query > 0 && bin.ns_per_query > 0) {
            const double r = bin.ns_per_query / spc.ns_per_query;
            std::printf("%s %.2fx  (major faults %.2f vs %.2f, %.2fx fewer)\n",
                        r >= 1.0 ? "SPC WINS by" : "SPC LOSES, binary faster by",
                        r >= 1.0 ? r : 1.0 / r,
                        spc.maj_per_query, bin.maj_per_query,
                        spc.maj_per_query > 0
                            ? bin.maj_per_query / spc.maj_per_query : 0.0);
        }
        std::fflush(stdout);
    }

    ::munmap(m.base, m.bytes);
    ::close(m.fd);
    return 0;
}
