/**
 * @file decoded-blocks.cpp
 * @brief REVISION ITEM T3. A real expensive-comparison workload: searching a
 *        COMPRESSED key column, where reaching a key costs a block decode.
 *
 * WHY THIS EXISTS
 * ---------------
 * The paper's claim is that SPC wins when a comparison is expensive, and its
 * only evidence is Section 6.5, where the cost is INJECTED: keyed-crossover.cpp
 * calls burn() inside the comparator and sweeps the iteration count. That
 * establishes a threshold on an artificial axis. It does not show one real
 * workload where SPC is faster end to end, and Section 7.3 -- strings, where
 * SPC LOSES by 3.25x -- currently reads as evidence that the regime is empty.
 *
 * So this harness measures a workload instead of charging one, and the cost
 * axis is a physical parameter of the data layout rather than a dial.
 *
 * THE WORKLOAD
 * ------------
 * A sorted uint64 key column stored the way a columnar engine stores one:
 * partitioned into fixed blocks of B keys, each block compressed as
 *
 *     [ 8-byte frame-of-reference base ][ LEB128 varint deltas, B-1 of them ]
 *
 * with a block-offset array for random access. Reaching logical key i means
 * locating block i/B and decoding it. That is the real cost, it is paid in
 * instructions rather than asserted, and it is IDENTICAL for every algorithm:
 * it depends on which keys you touch, not on who touched them. Fewer distinct
 * blocks touched is therefore less work, which is the paper's primary claim
 * (Figure 5) expressed in nanoseconds instead of counts.
 *
 * This is candidate (a) of the tracker's T3 list, chosen because it is the one
 * whose cost is CPU work rather than I/O: an NVMe variant (candidate b) would
 * measure the storage stack, and this machine's storage is not the paper's.
 *
 * WHAT IS DELIBERATELY GENEROUS TO THE BASELINES
 * ----------------------------------------------
 * The result is only worth printing if it survives the obvious objections, so
 * each is built in as a measured axis rather than a choice:
 *
 *  1. A DECODE CACHE, swept over {1, 64, 1024} blocks. Binary search re-probes
 *     the same top-of-tree blocks on every query -- that is the whole finding
 *     of the out-of-core result -- so a reader with no cache would flatter SPC
 *     enormously. The cache persists ACROSS queries, is direct-mapped on the
 *     block index, and at 1024 blocks holds every block binary search's first
 *     ten levels can reach. If SPC only wins at cache = 1, it has not won.
 *
 *  2. DECODE MODE, full block against up-to-offset. A SIMD block codec decodes
 *     whole blocks; a byte-aligned varint reader can stop at the key it wants.
 *     Stopping early halves the average decode, and it is not obvious which
 *     algorithm that favours, so both are measured. The partial reader RESUMES
 *     from its cursor on a later hit in the same block rather than restarting.
 *
 *  3. THE BRANCH-FREE BASELINE KEEPS ITS PREFETCHES. Khuong & Morin's
 *     binary_branchless() prefetches its next two candidate positions. Written
 *     literally as `__builtin_prefetch(&arr[i])` that would call this file's
 *     operator[] and perform TWO FULL BLOCK DECODES PER LEVEL -- uncounted,
 *     because a prefetch is not a probe -- and SPC would "win" on the
 *     baseline's own optimisation. keyed-search.h gained a Prefetcher<Arr>
 *     trait for T3 (verified a bit-for-bit no-op for plain containers by
 *     assembly diff) and the specialisation below points the hint at the
 *     COMPRESSED BYTES of the block, which is what a real reader prefetches.
 *
 *  4. A RAW CONTROL. The same algorithms, the same queries, on the plain
 *     in-memory array. This is where the paper already loses, and it is printed
 *     first so that any win below is read as what it is: a consequence of the
 *     layout, not of the search. It is also where the branch-free baseline is
 *     at its strongest, which answers "you handicapped it" with a number.
 *
 *  5. THE WHOLE TABLE 4 FAMILY, not binary search alone. Added under revision
 *     item X20 (2026-12-04) -- see below, because this one corrects a claim.
 *
 * REVISION ITEM X20: WHAT T3 ACTUALLY MEASURED, AND WHY IT WAS WIDENED
 * -------------------------------------------------------------------
 * As first written this file interleaved FOUR algorithms -- SPC, Santoro &
 * Sidney, binary (lower_bound), binary (branchless) -- and reported
 * `vs best = SPC ns / min(lower_bound, branchless) ns`. T3's headline, "SPC
 * wins 34 of 36 encoded configurations", is therefore a win over BINARY SEARCH
 * IN A COMPRESSED COLUMN and not over the field. The matched-bound leaders of
 * the paper's own Table 4 were never run here at all: IBS 2021, the stronger
 * rival on books and fb, and Adaptive Search 2015, the stronger rival on
 * wiki_ts. Until this file carried them, Section 7.4 could not say SPC beats
 * the alternatives in the encoded regime -- only that it beats the best binary
 * search -- and the tracker constrained it to exactly that wording.
 *
 * So every Table 4 method now runs here, on the same column, the same queries
 * and the same decode cache: IBS, Adaptive Search, Santoro & Sidney, Willard,
 * IOBS, ITP, both binaries, and the two unbounded methods TIP and SIP at
 * guard = 4, which is the configuration Table 4 indexes (family-comparison.txt
 * line 26: 9.68 probes / 33.83 reads on books).
 *
 * TWO RATIOS ARE PRINTED, NOT ONE. `vs binary` is kept unchanged so the T3
 * figures remain comparable run to run, and `vs family` is new: the fastest
 * NON-SPC method in that configuration, named. Where a rival beats SPC the
 * output says which one and in which configuration, because that is the
 * sentence Section 7.4 has to be able to write.
 *
 * CHARGING, which is the whole validity of the comparison. Decode cost cannot
 * be apportioned by fiat here: a block decode happens when an algorithm touches
 * a key in a block that is not resident, so cost follows the access pattern and
 * the harness only has to avoid giving anyone a discount. Every method reaches
 * the column through the same operator[], and the entry-bounds pair that SPC is
 * charged (arr[0] and arr[n-1], two block decodes at cache = 1) is charged
 * identically to every method that performs it -- Santoro & Sidney, Adaptive
 * Search, Willard, IOBS, IBS and ITP all read both endpoints too. The two
 * binaries read neither, and keep that advantage. TIP and SIP read their own
 * endpoints and are charged for those. Nobody is given min/max for free.
 *
 * WillardScale and SipSlope are built ONCE, outside the timed region, from the
 * raw key array rather than the column: both depend only on arr[0], arr[n-1]
 * and n, so the values are identical either way and building them off the
 * column would otherwise decode two blocks into the cache before timing began.
 * The cache is reset before every pass regardless.
 *
 * WHAT IS PESSIMISTIC TO SPC, AND LEFT THAT WAY
 * ---------------------------------------------
 * SPC and Santoro-Sidney read arr[0] and arr[n-1] on every query (the entry
 * bounds test); branch-free binary reads neither. Here those two reads are two
 * block decodes, and in a real columnar store they are not: a column's min and
 * max live in the footer metadata, free. The algorithm is not modified to
 * exploit that -- it would be a change to the measured algorithm for the sake
 * of the measurement -- so SPC is charged for them throughout. The effect is
 * visible by comparing the cache = 1 column against cache = 64, where blocks 0
 * and n-1 stay resident across queries and the charge disappears.
 *
 * NO OUTCOME IS ASSUMED. The `=> T3` verdict line is computed from the
 * measured ratio and prints LOSS when SPC is slower. If the regime is empty on
 * this workload too, that is the finding, and it goes in the paper as one --
 * this project has already shipped one retraction for a result that was wanted
 * rather than measured (the off-DRAM claim), and the correct response to the
 * second is not to tune the harness until the sign flips.
 *
 *
 * Usage: decoded-blocks <sosd_full.bin> <label> [n] [queries] [C] [block_keys]
 */

#include "../core/keyed-search.h"
#include "../core/itp-baseline.h"   // X20: ITP is not in keyed-search.h
#include "../utils/sosd-loader.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <string>
#include <vector>

volatile long long g_sink = 0;

namespace {

/**
 * @brief A sorted key column stored as frame-of-reference + varint delta blocks.
 *
 * operator[] is the expensive operation: on a cache miss it decodes the block
 * containing the requested index. Returns a reference into the decode buffer so
 * that every algorithm in keyed-search.h compiles against it unchanged.
 */
class EncodedColumn {
public:
    EncodedColumn(const std::vector<int64_t>& keys, int block_keys,
                  int cache_blocks, bool full_block)
        : n_(static_cast<int>(keys.size())), b_(block_keys), full_(full_block) {
        // Both powers of two: the subscript is on the hot path of every probe
        // of every algorithm, so block and slot selection are shifts and masks.
        if (b_ <= 0 || (b_ & (b_ - 1)) != 0) std::abort();
        if (cache_blocks <= 0 || (cache_blocks & (cache_blocks - 1)) != 0) std::abort();
        shift_ = 0;
        while ((1 << shift_) < b_) ++shift_;
        mask_ = b_ - 1;
        slots_ = cache_blocks;
        slot_mask_ = cache_blocks - 1;

        const int nb = (n_ + b_ - 1) / b_;
        off_.resize(static_cast<size_t>(nb) + 1);
        bytes_.reserve(static_cast<size_t>(n_) * 2);
        for (int b = 0; b < nb; ++b) {
            off_[b] = bytes_.size();
            const int lo = b * b_;
            const int hi = std::min(n_, lo + b_);
            uint64_t base = static_cast<uint64_t>(keys[lo]);
            const uint8_t* p = reinterpret_cast<const uint8_t*>(&base);
            bytes_.insert(bytes_.end(), p, p + 8);
            for (int j = lo + 1; j < hi; ++j)
                put_varint(static_cast<uint64_t>(keys[j] - keys[j - 1]));
        }
        off_[nb] = bytes_.size();
        bytes_.shrink_to_fit();

        buf_.assign(static_cast<size_t>(slots_) * b_, 0);
        tag_.assign(slots_, -1);
        have_.assign(slots_, 0);
        cur_.assign(slots_, 0);
    }

    int size() const { return n_; }
    bool empty() const { return n_ == 0; }

    const int64_t& operator[](int i) const {
        const int b = i >> shift_;
        const int j = i & mask_;
        const int s = b & slot_mask_;
        if (tag_[s] != b) open(b, s);
        if (j >= have_[s]) extend(s, j + 1);
        return buf_[static_cast<size_t>(s) * b_ + j];
    }

    /** The prefetch a real columnar reader issues: the block's bytes. Free. */
    void prefetch(int i) const {
        const int b = i >> shift_;
        if (b >= 0 && static_cast<size_t>(b) + 1 < off_.size())
            __builtin_prefetch(&bytes_[off_[b]]);
    }

    /** X20: equalise PAGE-TABLE warmth across algorithms, without warming the
     *  decode cache. Measured, not precautionary -- see run() for the number.
     *
     *  Strides one byte per 4 KiB page of the compressed buffer and the block
     *  offsets. It deliberately does not go through operator[], so no block is
     *  decoded, no slot is filled and the decode counters do not move: every
     *  algorithm still begins its timed pass with a COLD software cache and a
     *  WARM page table, which is the only state the harness can make common to
     *  all of them. */
    void warm_pages() const {
        uint64_t s = 0;
        for (size_t i = 0; i < bytes_.size(); i += 4096) s += bytes_[i];
        for (size_t i = 0; i < off_.size(); i += 512)    s += off_[i];
        g_sink += static_cast<long long>(s);
    }

    /** Invalidate every slot. Called before each timed pass so that a pass is
     *  reproducible and no pass inherits the previous one's warm cache. */
    void reset_cache() const {
        std::fill(tag_.begin(), tag_.end(), -1);
        std::fill(have_.begin(), have_.end(), 0);
        decodes_ = 0; keys_dec_ = 0; bytes_dec_ = 0;
    }

    long long decodes() const { return decodes_; }
    long long keys_decoded() const { return keys_dec_; }
    long long bytes_decoded() const { return bytes_dec_; }
    size_t encoded_bytes() const { return bytes_.size() + off_.size() * 8; }
    int block_keys() const { return b_; }
    int cache_blocks() const { return slots_; }
    bool full_block() const { return full_; }

private:
    void put_varint(uint64_t v) {
        while (v >= 0x80) { bytes_.push_back(static_cast<uint8_t>(v) | 0x80); v >>= 7; }
        bytes_.push_back(static_cast<uint8_t>(v));
    }

    /** Open block b into slot s: read the frame-of-reference base only. */
    void open(int b, int s) const {
        ++decodes_;
        uint64_t base;
        std::memcpy(&base, &bytes_[off_[b]], 8);
        buf_[static_cast<size_t>(s) * b_] = static_cast<int64_t>(base);
        tag_[s] = b;
        have_[s] = 1;
        cur_[s] = off_[b] + 8;
        ++keys_dec_;
        bytes_dec_ += 8;
        if (full_) extend(s, std::min(b_, n_ - b * b_));
    }

    /** Decode varints forward until `upto` keys of this slot are materialised. */
    void extend(int s, int upto) const {
        const size_t row = static_cast<size_t>(s) * b_;
        uint64_t c = cur_[s];
        int h = have_[s];
        int64_t prev = buf_[row + h - 1];
        while (h < upto) {
            uint64_t v = 0;
            int sh = 0;
            uint8_t byte;
            do {
                byte = bytes_[c++];
                v |= static_cast<uint64_t>(byte & 0x7F) << sh;
                sh += 7;
            } while (byte & 0x80);
            bytes_dec_ += sh / 7;
            prev += static_cast<int64_t>(v);
            buf_[row + h] = prev;
            ++h;
        }
        keys_dec_ += h - have_[s];
        have_[s] = h;
        cur_[s] = c;
    }

    int n_, b_, shift_, mask_, slots_, slot_mask_;
    bool full_;
    std::vector<uint8_t> bytes_;
    std::vector<uint64_t> off_;
    mutable std::vector<int64_t> buf_;
    mutable std::vector<int> tag_, have_;
    mutable std::vector<uint64_t> cur_;
    mutable long long decodes_ = 0, keys_dec_ = 0, bytes_dec_ = 0;
};

}  // namespace

// Point the branch-free baseline's prefetch hints at the compressed bytes. See
// item 3 of the header: without this the hint decodes blocks and the baseline
// pays for its own optimisation.
template <>
struct keyed::Prefetcher<EncodedColumn> {
    static void at(const EncodedColumn& a, int i) { a.prefetch(i); }
};

namespace {

std::vector<int64_t> subsample(const std::vector<int64_t>& full, size_t n) {
    std::vector<int64_t> out;
    out.reserve(n);
    const double stride = static_cast<double>(full.size()) / static_cast<double>(n);
    for (size_t i = 0; i < n; ++i) {
        size_t idx = static_cast<size_t>(static_cast<double>(i) * stride);
        if (idx >= full.size()) idx = full.size() - 1;
        out.push_back(full[idx]);
    }
    return out;
}

keyed::SpcParams g_P;

struct R {
    double ns = 0, probes = 0, reads = 0, cmps = 0;
    double dec = 0, keys = 0, bytes = 0;
    long long wrong = 0;
    long long capped = 0;   // X20: SIP and TIP give up; see run()
};

// ---- X20: the scales the two 1985/2019 baselines need, built once ---------
//  Both read only arr[0], arr[n-1] and n, so the raw array and the encoded
//  column give identical values. Built off the raw array deliberately, so that
//  building them cannot warm the column's decode cache. See the file header.
keyed::SipSlope    g_slope;
keyed::WillardScale g_wscale;

//  TIP and SIP are swept over guard sizes {4..128} in family-comparison.cpp;
//  Table 4 indexes guard = 4 (family-comparison.txt:26, books 9.68 / 33.83).
//  One guard, the published one, so the encoded row is comparable to Table 4.
constexpr int kGuard = 4;

void reset_cache(const std::vector<int64_t>&) {}
void reset_cache(const EncodedColumn& c) { c.reset_cache(); }
/** X20: the raw control's equivalent -- one touch per 4 KiB of the key array. */
void warm_pages(const std::vector<int64_t>& v) {
    uint64_t s = 0;
    for (size_t i = 0; i < v.size(); i += 512) s += static_cast<uint64_t>(v[i]);
    g_sink += static_cast<long long>(s);
}
void warm_pages(const EncodedColumn& c) { c.warm_pages(); }
long long decodes_of(const std::vector<int64_t>&) { return 0; }
long long decodes_of(const EncodedColumn& c) { return c.decodes(); }
long long keys_of(const std::vector<int64_t>&) { return 0; }
long long keys_of(const EncodedColumn& c) { return c.keys_decoded(); }
long long bytes_of(const std::vector<int64_t>&) { return 0; }
long long bytes_of(const EncodedColumn& c) { return c.bytes_decoded(); }

/**
 * @brief One untimed counting pass, then kReps timed passes; minimum reported.
 *
 * The minimum, not the mean, for the same reason every other harness here
 * takes it: the contaminating events (scheduler, interrupt, frequency) only add
 * time. Between-run dispersion is revision item X5 and is taken over whole runs.
 */
template <typename Arr, typename F>
R run(const Arr& a, const std::vector<int64_t>& qs, const std::vector<int>& want,
      F&& f) {
    constexpr int kReps = 7;
    R r;
    {
        reset_cache(a);
        long long p = 0, rd = 0, c = 0;
        for (size_t i = 0; i < qs.size(); ++i) {
            keyed::Stats s;
            const int got = f(a, qs[i], &s);
            // X20: SIP and TIP hit fair::PROBE_CAP and return early rather than
            // answer. A capped query is not a wrong answer -- it is a refusal,
            // and family-comparison.cpp separates the two the same way. Folding
            // it into `wrong` would void their rows and read as a correctness
            // bug in someone else's algorithm, which it is not: it is the
            // absent worst-case bound, which is the paper's actual point.
            if (s.capped) ++r.capped;
            else if (got != want[i]) ++r.wrong;
            p += s.probes; rd += s.reads; c += s.cmps;
            g_sink += got;
        }
        const double q = static_cast<double>(qs.size());
        r.probes = p / q; r.reads = rd / q; r.cmps = c / q;
        r.dec = decodes_of(a) / q; r.keys = keys_of(a) / q; r.bytes = bytes_of(a) / q;
    }
    // X20, ON TIMING A METHOD THAT REFUSED QUERIES. fair::PROBE_CAP stops SIP
    // and TIP at 1000 probes, and on fb at guard = 4 SIP caps 100.0% of
    // queries at 1000 probes / 2000.49 reads each (family-comparison.txt:128).
    // An earlier version of this harness skipped the timed reps for such a row
    // on the reasoning that 2000 reads meant 2000 block decodes. That reasoning
    // was WRONG and this file's own output is what refuted it: decode cost
    // tracks DISTINCT BLOCKS touched, not reads, and a capped SIP spends its
    // reads on a SEQUENTIAL SCAN -- consecutive indices inside one block, which
    // the partial reader resumes from its cursor. Measured at cache = 1024 on
    // the books smoke, SIP's decodes/q was 1.92, the lowest of all eleven
    // methods and below SPC's 2.51. So a capped row is affordable to time, and
    // its wall clock is worth having: "unbounded and 187x slower than binary on
    // fb" is the paper's own argument about methods with no worst case.
    //
    // It is still excluded from every verdict (see family_best and
    // bounded_best) -- a method that refused queries has not earned a win on
    // time -- so the number informs the reader without reaching a ratio.

    // X20: WHY EVERY TIMED PASS IS PRECEDED BY A UNIFORM PAGE WARM.
    //
    // Widening this harness from four algorithms to eleven moved the binaries
    // from positions 3-4 in the sequence to 8-9, and that alone changed their
    // measured time. Measured on the pinned clean host, books C = 3, cache 64,
    // full block: `binary (branchless)` ran 13376 ns as the last of four and
    // 12860 ns as the ninth of eleven -- 3.9% faster for no reason but its
    // position -- while SPC, first in both, moved 0.5% (6455 -> 6424) and the
    // 4-algorithm control reproduced the 2026-12-03 file to within 0.4%.
    //
    // reset_cache() clears the harness's software decode cache; it cannot clear
    // the TLB or the page tables for a 228 MB compressed buffer. Seven
    // predecessors walking the column leave those warm, and `binary
    // (branchless)` is the one baseline whose advantage is PREFETCHING, so it
    // benefits most. The effect is enough to flip any cell within ~4% of 1.00x,
    // and the SPC/best-binary count moved 34 -> 30 of 36 because of it.
    //
    // So each pass now starts from the same page-table state for every
    // algorithm: warm pages, cold decode cache. This does not make the harness
    // exact -- a 228 MB buffer does not fit the TLB and no warm-up can make it
    // -- so cells within a few per cent of unity remain unresolved and must be
    // reported as such, not quoted as wins.
    warm_pages(a);

    std::vector<double> t;
    for (int rep = 0; rep < kReps; ++rep) {
        warm_pages(a);
        reset_cache(a);
        long long sink = 0;
        const auto t0 = std::chrono::steady_clock::now();
        for (size_t i = 0; i < qs.size(); ++i) {
            keyed::Stats s;
            sink += f(a, qs[i], &s);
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

template <typename Arr>
int spc_f(const Arr& a, const int64_t& t, keyed::Stats* s) {
    return keyed::spc(a, t, g_P, s);
}
template <typename Arr>
int ss_f(const Arr& a, const int64_t& t, keyed::Stats* s) {
    return keyed::santoro_sidney(a, t, s);
}
template <typename Arr>
int bin_f(const Arr& a, const int64_t& t, keyed::Stats* s) {
    return keyed::binary(a, t, s);
}
template <typename Arr>
int binbl_f(const Arr& a, const int64_t& t, keyed::Stats* s) {
    return keyed::binary_branchless(a, t, s);
}

// ---- X20: the rest of Table 4 -------------------------------------------
template <typename Arr>
int ibs_f(const Arr& a, const int64_t& t, keyed::Stats* s) {
    return keyed::ibs(a, t, s);
}
template <typename Arr>
int as_f(const Arr& a, const int64_t& t, keyed::Stats* s) {
    return keyed::adaptive_search(a, t, s);
}
template <typename Arr>
int wil_f(const Arr& a, const int64_t& t, keyed::Stats* s) {
    return keyed::willard(a, t, g_wscale, s);
}
template <typename Arr>
int iobs_f(const Arr& a, const int64_t& t, keyed::Stats* s) {
    return keyed::iobs(a, t, s);
}
template <typename Arr>
int tip_f(const Arr& a, const int64_t& t, keyed::Stats* s) {
    return keyed::tip(a, t, kGuard, s);
}
template <typename Arr>
int sip_f(const Arr& a, const int64_t& t, keyed::Stats* s) {
    return keyed::sip(a, t, g_slope, kGuard, s);
}

/** ITP keeps its own Stats type, so it is bridged rather than called directly.
 *
 *  reads := probes, which is what family-comparison.cpp:297 charges and why
 *  Table 4's ITP cells read "21.71 / 21.71". ITP's own `reads` counter adds two
 *  endpoint reads per iteration on fair::interpolation's charging basis, but
 *  those values are carried from the previous probe and NO array access occurs,
 *  so charging them here would invent memory traffic that the decode counter
 *  would then contradict. decodes/q is the measured truth either way. */
template <typename Arr>
int itp_f(const Arr& a, const int64_t& t, keyed::Stats* s) {
    itp::Stats is;
    const int got = itp::search(a, t, &is);
    s->probes = is.probes;
    s->reads  = is.probes;
    s->cmps   = is.probes;
    return got;
}

// ---- X20: one table, so every section below iterates instead of unrolling --
//  Order follows results/README.md's Table 4 so the output can be read beside
//  it. `bound` is the published worst case, printed so the result file is
//  self-describing: a reader comparing ns must see that TIP and SIP have none.
enum { kSPC = 0, kIBS, kAS, kSS, kWIL, kIOBS, kITP, kBinLB, kBinBL, kTIP, kSIP,
       kNA };

const char* const kAlg[kNA] = {
    "SPC",                  "IBS 2021",           "Adaptive Search 2015",
    "Santoro-Sidney 1985",  "Willard 1985",       "IOBS 2024",
    "ITP 2026",             "binary (lower_bound)", "binary (branchless)",
    "TIP 2019 (guard=4)",   "SIP 2019 (guard=4)",
};

const char* const kBound[kNA] = {
    "C-dependent", "57", "56", "84", "84", "29", "29", "28", "28",
    "none", "none",
};

/** Dispatch table, instantiated once per container type. */
template <typename Arr>
struct Family {
    using Fn = int (*)(const Arr&, const int64_t&, keyed::Stats*);
    static const Fn* fns() {
        static const Fn f[kNA] = {
            spc_f<Arr>,  ibs_f<Arr>,  as_f<Arr>,    ss_f<Arr>,  wil_f<Arr>,
            iobs_f<Arr>, itp_f<Arr>,  bin_f<Arr>,   binbl_f<Arr>,
            tip_f<Arr>,  sip_f<Arr>,
        };
        return f;
    }
};

/** Nanosecond cell, or "n/a" for a capped row that run() declined to time. */
const char* ns_cell(double v, char* b, size_t cap) {
    if (std::isnan(v)) std::snprintf(b, cap, "n/a");
    else                std::snprintf(b, cap, "%.0f", v);
    return b;
}
/** Ratio cell, same convention. */
const char* ratio_cell(double v, char* b, size_t cap) {
    if (std::isnan(v)) std::snprintf(b, cap, "n/a");
    else                std::snprintf(b, cap, "%.2fx", v);
    return b;
}

/** The fastest non-SPC method in a configuration: index and ns.
 *
 *  This is the X20 question. `min(lower_bound, branchless)` answers "does SPC
 *  beat binary search here", which T3 already answered; this answers "does
 *  anything beat SPC here", which is what Section 7.4 needs. Capped rows are
 *  EXCLUDED from the minimum: a method that refused some queries has not
 *  earned a win on time, and including it would let a refusal set the bar. */
int family_best(const R* r, double* out_ns) {
    int best = -1;
    for (int i = 0; i < kNA; ++i) {
        if (i == kSPC || r[i].wrong || r[i].capped) continue;
        if (best < 0 || r[i].ns < r[best].ns) best = i;
    }
    *out_ns = (best < 0) ? 0.0 / 0.0 : r[best].ns;
    return best;
}

/** The fastest non-SPC method THAT HAS A WORST-CASE BOUND.
 *
 *  Added after the X20 smoke run, which made the need obvious rather than
 *  theoretical: TIP and SIP beat SPC in all six encoded configurations, so
 *  family_best() alone reports "SPC faster in 0 of 6" -- literally true and
 *  thoroughly misleading, because those two have NO bound and the entire
 *  thesis of this paper is that the bound costs something. Section 6.3 is
 *  where they break. Reporting only the unguarded winner would bury the
 *  result that SPC is the fastest BOUNDED method in the encoded column, and
 *  reporting only the bounded winner would hide that something is faster.
 *
 *  So all three are printed and none is called "the" comparison. A reader can
 *  object to any weighting of bounded against unbounded; they cannot object to
 *  being shown both. */
int bounded_best(const R* r, double* out_ns) {
    int best = -1;
    for (int i = 0; i < kNA; ++i) {
        if (i == kSPC || r[i].wrong || r[i].capped) continue;
        if (std::string(kBound[i]) == "none") continue;
        if (best < 0 || r[i].ns < r[best].ns) best = i;
    }
    *out_ns = (best < 0) ? 0.0 / 0.0 : r[best].ns;
    return best;
}

/** The codec's own correctness gate: the column must read back exactly.
 *
 *  Called twice from main(): exhaustively over every index of a 300,000-key
 *  prefix, which is where a frame-of-reference codec's block-edge bugs live,
 *  and then sampled over the full column that is actually measured. Split that
 *  way because encoding 200M keys takes real time and the exhaustive check does
 *  not get stronger with more blocks of the same shape. */
bool codec_gate(const std::vector<int64_t>& keys, int b,
                std::initializer_list<int> caches) {
    const int n = static_cast<int>(keys.size());
    for (int cache : caches) {
        for (bool full : {true, false}) {
            EncodedColumn col(keys, b, cache, full);
            if (col.size() != n) { std::printf("  FAIL size\n"); return false; }
            // Every index for a small column; otherwise the block edges, which
            // is where a frame-of-reference codec breaks, plus random indices.
            std::vector<int> idx;
            if (n <= 300000) {
                for (int i = 0; i < n; ++i) idx.push_back(i);
            } else {
                for (int i = 0; i < n; i += std::max(1, n / 20000)) {
                    for (int d = -1; d <= 1; ++d) {
                        const int k = i + d;
                        if (k >= 0 && k < n) idx.push_back(k);
                    }
                }
                std::mt19937_64 rng(777);
                std::uniform_int_distribution<int> pick(0, n - 1);
                for (int i = 0; i < 20000; ++i) idx.push_back(pick(rng));
                idx.push_back(0); idx.push_back(n - 1);
            }
            long long bad = 0;
            for (int i : idx) if (col[i] != keys[i]) ++bad;
            // Ascending reads, descending reads, then the same indices again
            // from a cold cache: a partial reader that mismanages its cursor
            // passes the first and fails one of the others.
            std::vector<int> rev(idx.rbegin(), idx.rend());
            for (int i : rev) if (col[i] != keys[i]) ++bad;
            col.reset_cache();
            for (int i : idx) if (col[i] != keys[i]) ++bad;
            if (bad) {
                std::printf("  FAIL codec: %lld mismatches (B=%d cache=%d %s)\n",
                            bad, b, cache, full ? "full" : "partial");
                return false;
            }
            std::printf("  ok  B=%d cache=%-4d %-7s  %zu indices x3 orders, "
                        "0 mismatches, %.2f bytes/key\n",
                        b, cache, full ? "full" : "partial", idx.size(),
                        static_cast<double>(col.encoded_bytes()) / n);
        }
    }
    return true;
}

const char* verdict(double ratio) {
    return ratio < 1.0 ? "SPC WINS" : "SPC LOSES";
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 3) {
        std::fprintf(stderr,
                     "usage: %s <sosd_full.bin> <label> [n] [queries] [C] "
                     "[block_keys]\n", argv[0]);
        return 1;
    }
    const std::string path = argv[1], label = argv[2];
    const size_t n_want = (argc > 3) ? std::strtoull(argv[3], nullptr, 10) : 200000000;
    // 100,000 present-key queries. Not lower: keyed-crossover.cpp documents a
    // measured cache-hot artifact below ~50,000 on this class of machine, where
    // the touched working set fits in cache and SPC appears to beat binary for
    // that reason alone.
    const size_t kQ = (argc > 4) ? std::strtoull(argv[4], nullptr, 10) : 100000;
    if (argc > 5) g_P.cycle_length = std::atoi(argv[5]);
    // 128 keys = 1 KiB raw, the block a SIMD integer codec and a Parquet-style
    // page both use. Swept by the caller, not by this file.
    const int B = (argc > 6) ? std::atoi(argv[6]) : 128;

    // X20 VALIDATION KNOB. argv[7] == "rev" measures the eleven algorithms in
    // reverse order. It exists to TEST the page-warm equalisation rather than
    // to produce a published number: if the warm-up works, each algorithm's ns
    // is the same whichever position it occupies, and the forward and reverse
    // runs agree per algorithm. If they disagree, the harness is still ordering
    // -sensitive and no near-unity cell from it is quotable. Default forward, so
    // every published run is unaffected by the knob's existence.
    const bool rev = (argc > 7) && std::string(argv[7]) == "rev";
    int ord[kNA];
    for (int i = 0; i < kNA; ++i) ord[i] = rev ? (kNA - 1 - i) : i;
    std::printf("  algorithm order: %s\n", rev ? "REVERSED (validation run)"
                                               : "forward (Table 4 order)");

    std::printf("=========================================================\n");
    std::printf(" DECODED BLOCK COLUMN -- %s\n", label.c_str());
    std::printf(" T3: comparison cost MEASURED, not charged. Every key reached\n");
    std::printf(" through a frame-of-reference + varint block decode.\n");
    std::printf(" block = %d keys, C = %d, %zu present-key queries\n",
                B, g_P.cycle_length, kQ);
    std::printf("=========================================================\n");

    std::vector<int64_t> keys;
    {
        std::vector<int64_t> full;
        // Cap at LOAD time: fb's last 5 of 200M keys exceed INT64_MAX and break
        // sortedness, so loading everything and trimming afterwards fails.
        auto res = spc::data::load_sosd<int64_t>(path, full, n_want);
        if (!res.ok) res = spc::data::load_sosd<int64_t>(path, full, spc::data::kFbRealKeys);
        if (!res.ok) {
            std::fprintf(stderr, "load failed: %s\n", res.error.c_str());
            return 1;
        }
        keys = (n_want >= full.size()) ? full : subsample(full, n_want);
    }
    const int n = static_cast<int>(keys.size());
    if (!std::is_sorted(keys.begin(), keys.end())) {
        std::fprintf(stderr, "keys are not sorted; measurement would be void\n");
        return 1;
    }

    std::printf("\n[1] CODEC CORRECTNESS\n");
    {
        const size_t pn = std::min<size_t>(keys.size(), 300000);
        const std::vector<int64_t> pre(keys.begin(), keys.begin() + pn);
        if (!codec_gate(pre, B, {1, 4})) return 1;
        if (keys.size() > pn && !codec_gate(keys, B, {64})) return 1;
    }

    std::vector<int64_t> qs(kQ);
    {
        std::mt19937_64 rng(20261128);
        std::uniform_int_distribution<int> pick(0, n - 1);
        for (auto& t : qs) t = keys[pick(rng)];
    }
    std::vector<int> want(kQ);
    for (size_t i = 0; i < kQ; ++i) {
        keyed::Stats s;
        want[i] = keyed::binary(keys, qs[i], &s);
    }

    // X20: built here, from the raw array, before anything is timed.
    g_slope  = keyed::SipSlope::build(keys);
    g_wscale = keyed::WillardScale::build(keys);
    if (!g_slope.ok)
        std::printf("  NOTE: SipSlope unavailable on this column "
                    "(slope >= 1); SIP rows will read as capped.\n");

    // ---- [2] RAW CONTROL --------------------------------------------------
    std::printf("\n[2] RAW CONTROL -- plain in-memory array, n = %d\n", n);
    std::printf("    where the paper already loses, and where the branch-free\n"
                "    baseline is at its strongest (its prefetches are real here)\n");
    R raw[kNA];
    {
        const auto* fns = Family<std::vector<int64_t>>::fns();
        for (int k = 0; k < kNA; ++k)
            raw[ord[k]] = run(keys, qs, want, fns[ord[k]]);
    }
    std::printf("  %-22s %12s %9s %9s %9s %9s %7s %7s\n",
                "algorithm", "bound", "probes", "reads", "cmps", "ns",
                "capped", "wrong");
    std::printf("  %s\n", std::string(92, '-').c_str());
    for (int i = 0; i < kNA; ++i) {
        char nb[24];
        std::printf("  %-22s %12s %9.2f %9.2f %9.2f %9s %7lld %7lld\n",
                    kAlg[i], kBound[i], raw[i].probes, raw[i].reads,
                    raw[i].cmps, ns_cell(raw[i].ns, nb, sizeof nb),
                    raw[i].capped, raw[i].wrong);
    }
    const double raw_best = std::min(raw[kBinLB].ns, raw[kBinBL].ns);
    std::printf("  SPC / best binary on the raw array: %.2fx  (%s)\n",
                raw[kSPC].ns / raw_best, verdict(raw[kSPC].ns / raw_best));
    {
        double fb_ns = 0, bb_ns = 0;
        const int fb = family_best(raw, &fb_ns);
        const int bb = bounded_best(raw, &bb_ns);
        if (bb >= 0)
            std::printf("  SPC / best BOUNDED rival on the raw array: %.2fx  "
                        "(%s)  (%s)\n",
                        raw[kSPC].ns / bb_ns, kAlg[bb],
                        verdict(raw[kSPC].ns / bb_ns));
        if (fb >= 0)
            std::printf("  SPC / best of the family on the raw array: %.2fx  "
                        "(fastest rival: %s)  (%s)\n",
                        raw[kSPC].ns / fb_ns, kAlg[fb],
                        verdict(raw[kSPC].ns / fb_ns));
    }

    // ---- [3] THE ENCODED COLUMN ------------------------------------------
    std::printf("\n[3] ENCODED COLUMN -- decode cache and decode mode swept\n");
    std::printf("    decodes/q = block decodes per query (cache misses)\n");
    std::printf("    keys/q    = keys materialised per query\n");
    std::printf("    vs best   = SPC ns / min(lower_bound, branchless) ns\n");

    struct Row {
        int cache; bool full; double ratio; double spc_ns, best_ns;
        double fam_ratio; int fam_best;      // X20: fastest rival of any kind
        double bnd_ratio; int bnd_best;      // X20: fastest rival with a bound
    };
    std::vector<Row> summary;
    for (int cache : {1, 64, 1024}) {
        for (bool full : {true, false}) {
            EncodedColumn col(keys, B, cache, full);
            R e[kNA];
            {
                const auto* fns = Family<EncodedColumn>::fns();
                for (int k = 0; k < kNA; ++k)
                    e[ord[k]] = run(col, qs, want, fns[ord[k]]);
            }
            const double best = std::min(e[kBinLB].ns, e[kBinBL].ns);
            const double ratio = e[kSPC].ns / best;
            double fam_ns = 0, bnd_ns = 0;
            const int fam = family_best(e, &fam_ns);
            const int bnd = bounded_best(e, &bnd_ns);
            const double fam_ratio = e[kSPC].ns / fam_ns;
            const double bnd_ratio = e[kSPC].ns / bnd_ns;

            std::printf("\n  [config] cache = %d blocks (%.2f MiB), decode = %s, "
                        "B = %d keys, %.2f bytes/key\n",
                        cache,
                        static_cast<double>(cache) * B * 8 / (1024 * 1024),
                        full ? "full block" : "up to offset", B,
                        static_cast<double>(col.encoded_bytes()) / n);
            std::printf("  %-22s %12s %9s %9s %10s %9s %9s %9s %7s %7s\n",
                        "algorithm", "bound", "probes", "reads", "decodes/q",
                        "keys/q", "ns", "vs binary", "capped", "wrong");
            std::printf("  %s\n", std::string(116, '-').c_str());
            for (int i = 0; i < kNA; ++i) {
                char nb[24], rb[24];
                std::printf("  %-22s %12s %9.2f %9.2f %10.2f %9.1f %9s "
                            "%9s %7lld %7lld\n",
                            kAlg[i], kBound[i], e[i].probes, e[i].reads,
                            e[i].dec, e[i].keys,
                            ns_cell(e[i].ns, nb, sizeof nb),
                            ratio_cell(e[i].ns / best, rb, sizeof rb),
                            e[i].capped, e[i].wrong);
            }
            long long wrong = 0;
            for (int i = 0; i < kNA; ++i) wrong += e[i].wrong;
            std::printf("  => cache %4d %-14s SPC/best binary %.2fx  %s%s\n",
                        cache, full ? "full block" : "up to offset", ratio,
                        verdict(ratio), wrong ? "   VOID: WRONG ANSWERS" : "");
            // X20: the line Section 7.4 has to be able to write.
            if (bnd >= 0)
                std::printf("  => cache %4d %-14s SPC/best BOUNDED rival %.2fx  "
                            "%s   (%s, bound %s)\n",
                            cache, full ? "full block" : "up to offset",
                            bnd_ratio, verdict(bnd_ratio), kAlg[bnd],
                            kBound[bnd]);
            if (fam >= 0)
                std::printf("  => cache %4d %-14s SPC/best of family %.2fx  "
                            "%s   (fastest rival: %s, bound %s)\n",
                            cache, full ? "full block" : "up to offset",
                            fam_ratio, verdict(fam_ratio), kAlg[fam],
                            kBound[fam]);
            std::fflush(stdout);
            summary.push_back({cache, full, wrong ? 0.0 / 0.0 : ratio,
                               e[kSPC].ns, best,
                               wrong ? 0.0 / 0.0 : fam_ratio, fam,
                               wrong ? 0.0 / 0.0 : bnd_ratio, bnd});
        }
    }

    // ---- [4] VERDICT ------------------------------------------------------
    std::printf("\n[4] T3 VERDICT -- %s\n", label.c_str());
    std::printf("  raw array:      SPC/best binary %.2fx  (%s)\n",
                raw[0].ns / raw_best, verdict(raw[0].ns / raw_best));
    int wins = 0, fam_wins = 0, bnd_wins = 0;
    for (const Row& r : summary) {
        std::printf("  cache %4d %-14s %.2fx  (SPC %.0f ns, best binary %.0f ns)  %s\n",
                    r.cache, r.full ? "full block" : "up to offset", r.ratio,
                    r.spc_ns, r.best_ns, verdict(r.ratio));
        if (r.ratio < 1.0) ++wins;
        if (r.fam_ratio < 1.0) ++fam_wins;
        if (r.bnd_ratio < 1.0) ++bnd_wins;
    }
    std::printf("  => SPC faster than the best BINARY SEARCH in %d of %zu "
                "encoded configurations\n", wins, summary.size());

    // ---- [5] X20 VERDICT: against the family, not against binary ----------
    std::printf("\n[5] X20 VERDICT -- the whole Table 4 family, %s\n",
                label.c_str());
    std::printf("    [4] above answers \"does SPC beat binary search in a\n"
                "    compressed column\". This answers \"does anything beat\n"
                "    SPC there\", which is what Section 7.4 claims.\n");
    std::printf("\n  (a) against every method that HAS a worst-case bound:\n");
    for (const Row& r : summary)
        std::printf("  cache %4d %-14s %.2fx vs %-22s %s\n",
                    r.cache, r.full ? "full block" : "up to offset",
                    r.bnd_ratio,
                    r.bnd_best >= 0 ? kAlg[r.bnd_best] : "(none eligible)",
                    verdict(r.bnd_ratio));
    std::printf("  => SPC faster than every BOUNDED rival in %d of %zu "
                "encoded configurations\n", bnd_wins, summary.size());

    std::printf("\n  (b) against every method, bounded or not:\n");
    for (const Row& r : summary)
        std::printf("  cache %4d %-14s %.2fx vs %-22s %s\n",
                    r.cache, r.full ? "full block" : "up to offset",
                    r.fam_ratio,
                    r.fam_best >= 0 ? kAlg[r.fam_best] : "(none eligible)",
                    verdict(r.fam_ratio));
    std::printf("  => SPC faster than EVERY other method in %d of %zu "
                "encoded configurations\n", fam_wins, summary.size());

    const int nc = static_cast<int>(summary.size());
    std::printf("\n  WHAT SECTION 7.4 MAY SAY:\n");
    if (bnd_wins == nc && fam_wins == nc)
        std::printf("    Unrestricted on this workload -- SPC is fastest\n"
                    "    against the whole Table 4 family, bounds or none.\n");
    else if (bnd_wins == nc)
        std::printf("    \"the fastest method with a worst-case bound\" -- NOT\n"
                    "    \"faster than the alternatives\". SPC leads every\n"
                    "    bounded rival in all %d configurations, and an\n"
                    "    UNBOUNDED method is faster in %d of them. Name it,\n"
                    "    and cite 6.3 for where the unbounded methods break:\n"
                    "    that is the trade the paper is actually selling.\n",
                    nc, nc - fam_wins);
    else if (bnd_wins == 0)
        std::printf("    MUST NOT widen beyond \"the best binary search\". A\n"
                    "    bounded rival is faster in every configuration.\n");
    else
        std::printf("    CONDITIONAL even among bounded rivals: SPC leads in\n"
                    "    %d of %d. Name the rival and the configuration; the\n"
                    "    cache size is part of the claim, not a footnote.\n",
                    bnd_wins, nc);
    if (wins == 0)
        std::printf("  => NEGATIVE RESULT on this workload. Report it as one.\n");

    std::printf("\n(sink %lld)\n", g_sink);
    return 0;
}
