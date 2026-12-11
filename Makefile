# Makefile for SPC Algorithm Testing
# Author: MD. Ammar Bin Islam Fahim
# Date: 2026-08-24

CXX = g++

# ---------------------------------------------------------------------------
#  ARCH. Revision item A2. EVERY PUBLISHED FIGURE IS THE `native` BUILD.
#
#  -march=native resolves against whatever part the compiler is run on, so a
#  reader on other silicon cannot reproduce OUR instruction-set assumptions
#  with it -- they get a differently-optimised binary and a comparison that is
#  not the comparison we made. ARCH=portable builds -march=x86-64-v3 instead:
#  the microarchitecture level this host satisfies (i5-1235U, Alder Lake --
#  AVX2/BMI2/FMA; no AVX-512, so v4 is unavailable here).
#
#    make <target>                 -> -march=native      (what the paper reports)
#    make ARCH=portable <target>   -> -march=x86-64-v3
#
#  Any other value passes straight through as -march=$(ARCH).
# ---------------------------------------------------------------------------
ARCH = native
ifeq ($(ARCH),portable)
  MARCH = x86-64-v3
else
  MARCH = $(ARCH)
endif

CXXFLAGS = -std=c++17 -Wall -Wextra -O3 -march=$(MARCH)
INCLUDES = -I./src

# Output directories
BUILD_DIR = build

#  A non-default toolchain gets its own bin directory. make compares SOURCE
#  TIMESTAMPS, not flags, so without this `make ARCH=portable <target>` would
#  silently link the native binary that is already present and report success.
#  It also removes the `make clean` dance X18's clang run would otherwise need.
#  The default build's path is unchanged: build/bin.
#  NOTE: results/ paths are not stamped -- a portable or clang run still writes
#  onto the published results/<target>.txt, so archive first.
BIN_SUFFIX =
ifneq ($(ARCH),native)
  BIN_SUFFIX := -$(MARCH)
endif
ifneq ($(CXX),g++)
  BIN_SUFFIX := $(BIN_SUFFIX)-$(notdir $(CXX))
endif
BIN_DIR = $(BUILD_DIR)/bin$(BIN_SUFFIX)
RESULTS_DIR = results

# Test executables

# Source files

# Corrected-baseline suite (2026-11-03). Supersedes the comparison numbers
# produced by comparative-benchmark.cpp and corrected-*-benchmark.cpp.


DATA_DIR = benchmarks/data

# ---------------------------------------------------------------------------
#  TIMING METHODOLOGY. Every wall-clock target runs through $(BENCH_PIN).
#
#  Two confounds on this class of machine, both measured, both real:
#
#   1. BOOST/THERMAL DRIFT. The i5-1235U is a 15 W part that boosts to 4.4 GHz
#      briefly and sustains far less. IDENTICAL CODE measured 279 ns fresh and
#      415 ns after hours of load. Fix, as root, before any timing run:
#        echo 1  > /sys/devices/system/cpu/intel_pstate/no_turbo
#        echo 45 > /sys/devices/system/cpu/intel_pstate/min_perf_pct
#        echo 45 > /sys/devices/system/cpu/intel_pstate/max_perf_pct
#        for g in /sys/devices/system/cpu/cpu*/cpufreq/scaling_governor; do \
#          echo performance > "$$g"; done
#      Verified to hold 1300 MHz under 10 s sustained load, with no cliff.
#
#   2. HYBRID CORES. cpu0-3 are P-cores (1300 MHz pinned), cpu4-11 are E-cores
#      (900 MHz) -- a 1.44x spread depending purely on where the scheduler puts
#      the thread. taskset removes it.
#
#  Override with BENCH_PIN= to disable, e.g. on a uniform desktop part.
# ---------------------------------------------------------------------------
BENCH_PIN = taskset -c 0

# Colors for output
GREEN = \033[32m
BLUE = \033[34m
RESET = \033[0m

.PHONY: adaptive-k willard-fidelity fb-padding-probe pin-check family-comparison-ten family-comparison-x18-ten family-comparison-x18-compare family-comparison-x18-hostdrift keyed-crossover-ten decoded-blocks guard-trace scaling-probes scaling-verify completeness-correctness family-comparison-median family-comparison-seeds adversarial-unguarded prefetch-variants prefetch-variants-ten family-comparison-x16 family-comparison-ten-x16 gap-dispersion-x16 synthetic eytzinger-baseline-x16 figures flowchart flowchart-check gap-dispersion cv-sweep alpha-sweep anchor-sweep model-family-sweep model-robustness-sweep prediction-error-profile hybrid-prefix family-comparison out-of-core eytzinger-baseline guard-ablation checkpoint-ablation all clean correctness complexity edge-cases comparative random amortized real-data fetch-data bangladesh regression dirs help fair-equiv fair-comparative fair-bangladesh fetch-data-full sosd-full verify-sosd sweep itp adaptive ablation santoro-verify keyed-crossover keyed-crossover-branchless keyed-crossover-convergence block-accesses string-keys worst-case-verify strkeys blocks test


# ---- all / test ------------------------------------------------------------
#  The artifact carries ONE algorithm, src/core/keyed-search.h. `all` builds the
#  correctness and baseline-fidelity binaries; `make help` lists every
#  measurement target. The fidelity binaries check that each rival is
#  implemented as its own authors specify, which is what makes the comparisons
#  in the paper answerable.
all: dirs $(BIN_DIR)/completeness-correctness $(BIN_DIR)/santoro-sidney-verify \
     $(BIN_DIR)/willard-fidelity $(ITP_VERIFY) $(AS_VERIFY)
	@echo "$(GREEN)Build complete!$(RESET)"

test: completeness-correctness santoro-verify willard-fidelity itp adaptive

dirs:
	@mkdir -p $(BIN_DIR)
	@mkdir -p $(RESULTS_DIR)
	@mkdir -p $(RESULTS_DIR)/superseded

















# Download bounded prefixes of the real-world SOSD datasets (~45 MB each at
# the default 1M keys). Override with KEYS=<n>.
fetch-data:
	@echo "$(BLUE)Fetching real-world datasets...$(RESET)"
	@./benchmarks/data/fetch-real-datasets.sh

# Requires fetch-data to have been run. KEYS must match the fetched files.

# Requires benchmarks/data/bangladesh_datasets/processed/*.csv (run
# `python3 benchmarks/data/bangladesh_datasets/generate_datasets.py` first
# if they are missing; fixed seed 42, no network access needed).




# Equivalence must pass before any spc64 measurement is trusted.




ITP_VERIFY = $(BIN_DIR)/itp-verify

$(ITP_VERIFY): src/tests/itp-verify.cpp src/core/itp-baseline.h src/core/fair-baselines.h
	@echo "$(BLUE)Compiling ITP verification...$(RESET)"
	$(CXX) $(CXXFLAGS) $(INCLUDES) src/tests/itp-verify.cpp -o $(ITP_VERIFY)

# ITP's defining guarantee is a bracketing budget of ceil(log2 n)+1. If this
# target fails, no ITP number elsewhere can be trusted.
itp: dirs $(ITP_VERIFY)
	@./$(ITP_VERIFY) | tee $(RESULTS_DIR)/itp-verify-results.txt

AS_VERIFY = $(BIN_DIR)/adaptive-verify

$(AS_VERIFY): src/tests/adaptive-verify.cpp src/core/adaptive-search-baseline.h src/core/fair-baselines.h
	@echo "$(BLUE)Compiling Adaptive Search verification...$(RESET)"
	$(CXX) $(CXXFLAGS) $(INCLUDES) src/tests/adaptive-verify.cpp -o $(AS_VERIFY)


# Adaptive Search's stated worst case is 2*ceil(log2 n) accesses. If this
# target fails, no AS number elsewhere can be trusted.
adaptive: dirs $(AS_VERIFY)
	@./$(AS_VERIFY) | tee $(RESULTS_DIR)/adaptive-verify-results.txt

# Does SPC's windowed progress check (C>1) buy anything over Adaptive
# Search's per-iteration check (C=1)? This is the experiment that decides
# whether the window is a defensible contribution.



# Stage 1 sweeps 150 configurations on synthetic data; stage 2 re-runs a
# shortlist on the full SOSD datasets. Asserts equivalence with the reference
# implementation at the shipped defaults before sweeping anything.


# ~0.94 GB download, ~4.8 GB written. See benchmarks/data/fetch-sosd-full.sh.
fetch-data-full:
	@bash $(DATA_DIR)/fetch-sosd-full.sh

# Integrity audit of the downloaded datasets, independent of the converter
# that wrote them. fb is expected to FAIL: its final key is 2^64-1.
verify-sosd:
	@python3 $(DATA_DIR)/verify-sosd.py $(DATA_DIR)/*_full_uint64.bin || true

# Prefix vs full, so the prefix bias is measured rather than assumed.
# Runs one dataset at a time: each full file is 1.6 GB resident.
#
# fb is evaluated over its 199,999,991 REAL keys. The file declares
# 200,000,000, but the last NINE entries are SOSD padding: a linear ramp of
# constant gap 2^64/9 ending exactly at UINT64_MAX. The real Facebook user IDs
# stop at index 199,999,990 with the value 2^50. Including the padding sets
# every interpolating predictor's global slope from a synthetic span four
# orders of magnitude too wide; measured, it costs SPC 24.36 probes against
# 20.75 at C=2 while binary search does not move (`make fb-padding-probe`).
# See spc::data::kFbRealKeys in src/utils/sosd-loader.h for the full note.
#
# Earlier runs used 199,999,995, which was where the keys stop fitting int64_t
# rather than where the data stops -- it kept four padding keys by accident.
# Those four cost only +0.02 probes, so no published figure was materially
# wrong, but the cut point is now principled instead of incidental.
#
# NOTE ON LABELS: the result labels keep the `FULL` tag (`fb FULL 200M`)
# because generate_figures.py's real_sets() and worst_case() both select
# full-scale runs by matching `FULL` in the label. There it means "the
# full-scale run, not the 1M prefix" -- it is not a key count. The authoritative
# size is the `n = ...` line each harness prints.
FB_KEYS = 199999991





clean:
	@echo "Cleaning build artifacts..."
	@rm -rf $(BUILD_DIR)
	@echo "$(GREEN)Clean complete!$(RESET)"

help:
	@echo "SPC Algorithm Test Suite"
	@echo ""
	@echo "Targets:"
	@echo "  make all         - Build all test executables"
	@echo "  make correctness - Build and run correctness tests"
	@echo "  make complexity  - Build and run complexity validation"
	@echo "  make fetch-data  - Download real-world dataset prefixes (KEYS=n)"
	@echo "  make real-data   - Run benchmark on real datasets (needs fetch-data)"
	@echo "  make bangladesh  - Run benchmark on Bangladesh synthetic datasets"
	@echo "  make regression  - Build and run the initial-prediction clamp regression test"
	@echo "  make test        - Build and run all tests"
	@echo "  make results     - Run tests and save results to files"
	@echo "  make clean       - Remove build artifacts"
	@echo "  make help        - Show this help message"

# ===========================================================================
#  2026-11 evaluation suite
# ---------------------------------------------------------------------------
#  These targets produce every figure quoted in journal.md, and the raw files
#  that results/README.md classifies as authoritative. They were previously
#  built by hand, which left them out of the build system and unreproducible.
#
#  Dependency note: the keyed:: suite (keyed-crossover, block-accesses,
#  string-keys, worst-case-verify) implements SPC, Santoro & Sidney and binary
#  search so that each charges the MINIMUM possible key comparisons. Figures
#  from the older spc_v2:: suite are superseded by it.
# ===========================================================================

KEYED_H   = src/core/keyed-search.h
FAIR_H    = src/core/fair-baselines.h
LOADER_H  = src/utils/sosd-loader.h
SOSD_SETS = books wiki_ts fb

define build_test
	@echo "$(BLUE)Compiling $(notdir $1)...$(RESET)"
	@mkdir -p $(BIN_DIR)
	$(CXX) $(CXXFLAGS) $(INCLUDES) $1 -o $(BIN_DIR)/$(basename $(notdir $1))
endef

# ---- correctness ----------------------------------------------------------
$(BIN_DIR)/santoro-sidney-verify: src/tests/santoro-sidney-verify.cpp $(FAIR_H)
	$(call build_test,$<)
santoro-verify: dirs $(BIN_DIR)/santoro-sidney-verify
	@./$(BIN_DIR)/santoro-sidney-verify | tee $(RESULTS_DIR)/santoro-sidney-verify.txt

$(BIN_DIR)/worst-case-verify: src/tests/worst-case-verify.cpp $(KEYED_H) $(LOADER_H)
	$(call build_test,$<)
worst-case-verify: dirs $(BIN_DIR)/worst-case-verify
	@./$(BIN_DIR)/worst-case-verify $(DATA_DIR)/ | tee $(RESULTS_DIR)/worst-case-verify.txt


# ---- dataset statistics: what governs linear prediction -------------------
#  Reads the datasets only; implements no search algorithm. Measures the
#  key-gap coefficient of variation and Ferragina et al.'s kappa = mu^2/sigma^2
#  (ICML 2020, Thm 1-2), which should predict SPC's per-dataset probe counts.
#  Run at two window sizes: 4096 keys (a deep search interval) and 512 keys
#  (one 4 KiB page), because SPC predicts locally, not over the whole array.
$(BIN_DIR)/gap-dispersion: src/tests/gap-dispersion.cpp $(LOADER_H)
	$(call build_test,$<)
gap-dispersion: dirs $(BIN_DIR)/gap-dispersion
	@{ for w in 4096 512; do \
	     args=""; \
	     for d in $(SOSD_SETS); do \
	       if [ -s $(DATA_DIR)/$${d}_full_uint64.bin ]; then \
	         args="$$args $(DATA_DIR)/$${d}_full_uint64.bin $${d}_FULL_200M"; \
	       fi; \
	     done; \
	     if [ -n "$$args" ]; then ./$(BIN_DIR)/gap-dispersion --window=$$w $$args; \
	     else echo "  datasets missing; run 'make fetch-data-full'"; fi; \
	   done; } | tee $(RESULTS_DIR)/gap-dispersion.txt

# ---- PRIMARY RESULT: distinct block accesses ------------------------------
$(BIN_DIR)/block-accesses: src/tests/block-accesses.cpp $(KEYED_H) $(LOADER_H)
	$(call build_test,$<)
block-accesses: dirs $(BIN_DIR)/block-accesses
	@for d in $(SOSD_SETS); do \
	  if [ -s $(DATA_DIR)/$${d}_full_uint64.bin ]; then \
	    n=200000000; [ "$${d}" = "fb" ] && n=$(FB_KEYS); \
	    ./$(BIN_DIR)/block-accesses $(DATA_DIR)/$${d}_full_uint64.bin "$${d} FULL 200M" $$n 20000; \
	  else echo "  $${d}: dataset missing; run 'make fetch-data-full'"; fi; \
	done | tee $(RESULTS_DIR)/block-accesses.txt

# robustness: absent keys, varied n (contiguous random windows), query skew
blocks: dirs $(BIN_DIR)/block-accesses
	@{ echo "=== absent keys ==="; \
	   for m in 0.0 0.5 1.0; do ./$(BIN_DIR)/block-accesses $(DATA_DIR)/books_full_uint64.bin "books miss=$$m" 200000000 20000 $$m; done; \
	   echo "=== varied n (random windows) ==="; \
	   for nn in 1000000 10000000 50000000 200000000; do ./$(BIN_DIR)/block-accesses $(DATA_DIR)/books_full_uint64.bin "books n=$$nn" $$nn 20000 0.3; done; \
	 } | tee $(RESULTS_DIR)/block-robustness.txt
	@{ echo "=== query skew: 95% into a hot set of H keys ==="; \
	   for hn in 100 1000 10000 100000; do ./$(BIN_DIR)/block-accesses $(DATA_DIR)/books_full_uint64.bin "books hot=$$hn" 200000000 20000 0.3 0.95 $$hn; done; \
	 } | tee $(RESULTS_DIR)/block-skew.txt

# ---- minimum-comparison accounting + cost crossover ----------------------
$(BIN_DIR)/keyed-crossover: src/tests/keyed-crossover.cpp $(KEYED_H) $(LOADER_H)
	$(call build_test,$<)
# Run at BOTH C = 2 and C = 3. C = 2 is the headline configuration, because its
# bound 2*ceil(log2 n) + 1 = 57 matches Adaptive Search's 2*ceil(log2 n) = 56,
# so the comparison needs no concession about the worst case. C = 3 is the next
# point on the curve. Both go in one file so the figures and the paper cannot
# drift onto different configurations the way they drifted onto different
# harnesses.
keyed-crossover: dirs $(BIN_DIR)/keyed-crossover
	@{ for C in 2 3; do \
	     for d in books wiki_ts; do \
	       $(BENCH_PIN) ./$(BIN_DIR)/keyed-crossover $(DATA_DIR)/$${d}_full_uint64.bin \
	         "$${d} FULL 200M C=$${C}" 200000000 200000 $${C}; \
	     done; \
	     if [ -s $(DATA_DIR)/fb_full_uint64.bin ]; then \
	       $(BENCH_PIN) ./$(BIN_DIR)/keyed-crossover $(DATA_DIR)/fb_full_uint64.bin \
	         "fb FULL 200M C=$${C}" $(FB_KEYS) 200000 $${C}; \
	     fi; \
	   done; } | tee $(RESULTS_DIR)/keyed-crossover.txt

# Revision item X4. Same binary, separate output file, so the 2026-11-05 run in
# results/keyed-crossover.txt survives as the provenance record for the 93/139 ns
# figures the manuscript quoted before the reframing. DO NOT re-run the target
# above to "refresh" it -- it would overwrite that record with a four-algorithm
# table and the old threshold would no longer be reproducible from disk.
#
# C = 2 runs FIRST for all three datasets, because C = 2 is the headline and W8
# is blocked on it; C = 3 is the rest of the curve and can arrive later.
keyed-crossover-branchless: dirs $(BIN_DIR)/keyed-crossover
	@{ for C in 2 3; do \
	     for d in books wiki_ts; do \
	       $(BENCH_PIN) ./$(BIN_DIR)/keyed-crossover $(DATA_DIR)/$${d}_full_uint64.bin \
	         "$${d} FULL 200M C=$${C}" 200000000 200000 $${C}; \
	     done; \
	     if [ -s $(DATA_DIR)/fb_full_uint64.bin ]; then \
	       $(BENCH_PIN) ./$(BIN_DIR)/keyed-crossover $(DATA_DIR)/fb_full_uint64.bin \
	         "fb FULL 200M C=$${C}" $(FB_KEYS) 200000 $${C}; \
	     fi; \
	   done; } | tee $(RESULTS_DIR)/keyed-crossover-branchless.txt

# Revision item X4, supplementary. Same binary, HIGH cost grid (argv[6]=1), so
# the timing ratio reaches the comparison-dominated regime where it must
# approach the reciprocal of the comparison ratio. Separate file because it is a
# different question from the threshold: thresholds come from
# keyed-crossover-branchless.txt, convergence from here. C = 2 only -- the
# headline configuration -- since this is a check on the accounting, not a sweep.
keyed-crossover-convergence: dirs $(BIN_DIR)/keyed-crossover
	@{ for d in books wiki_ts; do \
	     $(BENCH_PIN) ./$(BIN_DIR)/keyed-crossover $(DATA_DIR)/$${d}_full_uint64.bin \
	       "$${d} FULL 200M C=2" 200000000 200000 2 1; \
	   done; \
	   if [ -s $(DATA_DIR)/fb_full_uint64.bin ]; then \
	     $(BENCH_PIN) ./$(BIN_DIR)/keyed-crossover $(DATA_DIR)/fb_full_uint64.bin \
	       "fb FULL 200M C=2" $(FB_KEYS) 200000 2 1; \
	   fi; } | tee $(RESULTS_DIR)/keyed-crossover-convergence.txt

$(BIN_DIR)/string-keys: src/tests/string-keys.cpp $(KEYED_H)
	$(call build_test,$<)
string-keys: dirs $(BIN_DIR)/string-keys strkeys
	@./$(BIN_DIR)/string-keys $(DATA_DIR)/strkeys.txt | tee $(RESULTS_DIR)/string-keys.txt

# Machine-specific corpus, regenerated rather than committed.
strkeys:
	@if [ ! -s $(DATA_DIR)/strkeys.txt ]; then \
	  echo "$(BLUE)Building string-key corpus from /usr/share paths...$(RESET)"; \
	  find /usr/share -xdev -type f 2>/dev/null | sort -u > $(DATA_DIR)/strkeys.txt; \
	  echo "  $$(wc -l < $(DATA_DIR)/strkeys.txt) keys"; \
	fi

# ---- superseded spc_v2:: suite, retained for the audit trail -------------






# Everything behind the current claims, in dependency order.

# ---- controlled test: does gap dispersion CAUSE the probe count? ----------
#  gap-dispersion.txt found a perfect rank match on three datasets, which can
#  happen by chance one time in six. This makes gap CV a controlled variable
#  (Gamma gaps, CV = 1/sqrt(shape)) and uses binary search as the control.
$(BIN_DIR)/cv-sweep: src/tests/cv-sweep.cpp $(KEYED_H)
	$(call build_test,$<)
cv-sweep: dirs $(BIN_DIR)/cv-sweep
	@./$(BIN_DIR)/cv-sweep 10000000 20000 | tee $(RESULTS_DIR)/cv-sweep.txt

# ---- THE experiment the primary claim rests on: off-DRAM wall clock -------
#  Every other timing run in this project uses an in-RAM array, where binary
#  search is 1.33-2.80x FASTER. The block-access headline argues that distinct
#  blocks are what matters "when the array is not resident in DRAM" -- and
#  until now nothing here ever tested that. This mmaps the 1.6 GB file, evicts
#  the page cache before EACH algorithm, and reports wall clock and MAJOR page
#  faults, which is the quantity the block count was standing in for.
$(BIN_DIR)/out-of-core: src/tests/out-of-core.cpp $(KEYED_H)
	$(call build_test,$<)
out-of-core: dirs $(BIN_DIR)/out-of-core
	@{ for d in books wiki_ts; do \
	     $(BENCH_PIN) ./$(BIN_DIR)/out-of-core $(DATA_DIR)/$${d}_full_uint64.bin "$${d}" 0 2000 2; \
	   done; \
	   if [ -s $(DATA_DIR)/fb_full_uint64.bin ]; then \
	     $(BENCH_PIN) ./$(BIN_DIR)/out-of-core $(DATA_DIR)/fb_full_uint64.bin fb $(FB_KEYS) 2000 2; \
	   fi; } | tee $(RESULTS_DIR)/out-of-core.txt

# ---- THE FAMILY COMPARISON: every Theta(1)-space predictive search -------
#  Includes SIP and TIP (Van Sandt et al., SIGMOD 2019) and ITP (Oliveira &
#  Takahashi, JCSS 2026) for the first time. Without them, any claim to be
#  "fastest in the predictive family" is unsupported. guard_size is swept for
#  SIP and TIP and their best reported; SIP's slope is precomputed outside the
#  timed region and it uses fixed-point arithmetic, both per the paper -- doing
#  otherwise would rig the comparison in our favour.
# ---- completeness members: correctness and worst-case bound --------------
#  The bound half matters more than the correctness half. IBS is quoted in the
#  family table at 2*ceil(log2 n)+1 = 57, the SAME bound as SPC at C=2, which
#  puts it inside the matched-bound comparison the headline claim rests on. A
#  bound asserted and never tested is what a referee instruments first.
#  Synthetic only, no dataset needed, and not timed -- so no pinning required.
$(BIN_DIR)/completeness-correctness: src/tests/completeness-correctness.cpp $(KEYED_H)
	$(call build_test,$<)
completeness-correctness: dirs $(BIN_DIR)/completeness-correctness
	@./$(BIN_DIR)/completeness-correctness | tee $(RESULTS_DIR)/completeness-correctness.txt

$(BIN_DIR)/family-comparison: src/tests/family-comparison.cpp $(KEYED_H) $(LOADER_H) src/core/itp-baseline.h
	$(call build_test,$<)

# ---- REVISION ITEM X16: THREE MORE DATASETS -----------------------------
#  The headline tables need >=6 datasets to carry their comparisons. osm_cellids is
#  the set the learned-index literature treats as hard, and uniform and
#  lognormal are what IBS, IOBS, Adaptive Search and SIP were originally
#  evaluated on, so their absence means the comparisons against those methods
#  run only on inputs their authors did not use.
#
#  WHY THESE ARE SEPARATE TARGETS WRITING SEPARATE FILES, decided 2026-12-05.
#  Extending `family-comparison` and `family-comparison-ten` would rewrite the
#  files every current table is sourced from, in the same run that adds three
#  datasets -- so an ADDITION would become inseparable from a re-measurement
#  of every number the paper already quotes, and each one would have to be
#  re-verified against a file that changed for two reasons at once. These
#  targets leave the three published files byte-stable and give the new sets
#  their own provenance row, which is what results/README.md's one-source-
#  per-table rule wants. The manuscript gets a companion table beside each
#  headline table rather than a six-column table from two sources.
#
#  Run them in the SAME sweep as the three-dataset targets on the same booted
#  host; that is what lets the companion table say "same harness, same
#  protocol, same host, different datasets" and mean it.
X16_SETS = osm_cellids uniform lognormal

#  osm_cellids NEEDS A PREFIX CAP, and not for the reason decision D1
#  anticipated. Measured 2026-12-05 on the downloaded file: the set spans
#  min 33,246,697,004,540,789 to max 13,748,550,930,623,082,253, so 18.93% of
#  its keys exceed INT64_MAX and its key SPAN exceeds what a signed 64-bit
#  difference can hold. That is the same constraint that produced fb's
#  exclusion (X15/E11), surfacing on a second dataset -- and the arithmetic in
#  keyed-search.h is where it bites, not the loader alone.
#
#  The exact boundary is 162,149,393 keys: the longest prefix whose span fits.
#  The cap is set at a round 160,000,000 inside it, so the figure is one a
#  reader can check with a single searchsorted rather than a number they have
#  to take on trust.
#
#  WHY A PREFIX AND NOT WIDER ARITHMETIC. Making the predictor compute
#  differences in 128 bits would admit all 2e8 keys, but it changes the
#  evaluated algorithm on its hot path -- so every wall-clock figure in the
#  paper would be measured with code the earlier figures were not, for one
#  dataset's sake. A prefix of a sorted array preserves local gap structure
#  exactly, which is the property this algorithm is sensitive to, and
#  log2(1.6e8) = 27.25 against log2(2e8) = 27.58, so every bound and probe
#  count stays directly comparable. DISCLOSE BOTH: the cap and its reason.
OSM_KEYS = 160000000

#  Probes and reads only -- deterministic for a fixed query set -- so this one
#  needs no pinning and its ns column is not quotable, exactly as
#  family-comparison.txt's is not.
family-comparison-x16: dirs $(BIN_DIR)/family-comparison
	@{ for d in $(X16_SETS); do \
	     cap=0; [ "$$d" = osm_cellids ] && cap=$(OSM_KEYS); \
	     if [ -s $(DATA_DIR)/$${d}_full_uint64.bin ]; then \
	       $(BENCH_PIN) ./$(BIN_DIR)/family-comparison \
	         $(DATA_DIR)/$${d}_full_uint64.bin "$$d" $$cap 50000 3; \
	     else echo "  $$d missing; run 'make fetch-data-full' and 'make synthetic'"; fi; \
	   done; } | tee $(RESULTS_DIR)/family-comparison-x16.txt

#  The quotable wall clock for the new sets: ten runs, median + IQR, host
#  state printed into the file at both ends. Same protocol as
#  family-comparison-ten, which is the point.
family-comparison-ten-x16: dirs $(BIN_DIR)/family-comparison
	@echo "$(BLUE)Host state before the sweep:$(RESET)"
	@$(MAKE) --no-print-directory pin-check
	@sync; sleep 5
	@for r in 1 2 3 4 5 6 7 8 9 10; do \
	   { for d in $(X16_SETS); do \
	       cap=0; [ "$$d" = osm_cellids ] && cap=$(OSM_KEYS); \
	       if [ -s $(DATA_DIR)/$${d}_full_uint64.bin ]; then \
	         $(BENCH_PIN) ./$(BIN_DIR)/family-comparison \
	           $(DATA_DIR)/$${d}_full_uint64.bin "$$d" $$cap 50000 3; \
	       fi; \
	     done; } > $(RESULTS_DIR)/family-comparison-x16-run$$r.txt; \
	   echo "$(GREEN)run $$r of 10 done$(RESET)"; \
	 done
	@{ echo "HOST STATE AT THE END OF THE SWEEP"; \
	   $(MAKE) --no-print-directory pin-check; \
	   python3 scripts/dispersion.py --harness family \
	     $(RESULTS_DIR)/family-comparison-x16-run1.txt \
	     $(RESULTS_DIR)/family-comparison-x16-run2.txt \
	     $(RESULTS_DIR)/family-comparison-x16-run3.txt \
	     $(RESULTS_DIR)/family-comparison-x16-run4.txt \
	     $(RESULTS_DIR)/family-comparison-x16-run5.txt \
	     $(RESULTS_DIR)/family-comparison-x16-run6.txt \
	     $(RESULTS_DIR)/family-comparison-x16-run7.txt \
	     $(RESULTS_DIR)/family-comparison-x16-run8.txt \
	     $(RESULTS_DIR)/family-comparison-x16-run9.txt \
	     $(RESULTS_DIR)/family-comparison-x16-run10.txt; } \
	 | tee $(RESULTS_DIR)/family-comparison-x16-dispersion.txt

#  The difficulty axis for the new sets. Both windows, as the published
#  target runs them -- the window length is part of every figure taken from
#  this file, and W = 512 and W = 4096 differ by 1.9x in kappa on fb.
#  osm is run in its own invocation because --max applies to every file in
#  one: its statistic must come from the SAME 1.6e8 keys the search tables
#  used, and the other two are whole 2e8 sets. The labels carry the key count
#  for the same reason.
gap-dispersion-x16: dirs $(BIN_DIR)/gap-dispersion
	@{ for w in 4096 512; do \
	     if [ -s $(DATA_DIR)/osm_cellids_full_uint64.bin ]; then \
	       ./$(BIN_DIR)/gap-dispersion --window=$$w --max=$(OSM_KEYS) \
	         $(DATA_DIR)/osm_cellids_full_uint64.bin osm_cellids_PREFIX_160M; \
	     fi; \
	     args=""; \
	     for d in uniform lognormal; do \
	       if [ -s $(DATA_DIR)/$${d}_full_uint64.bin ]; then \
	         args="$$args $(DATA_DIR)/$${d}_full_uint64.bin $${d}_FULL_200M"; \
	       fi; \
	     done; \
	     if [ -n "$$args" ]; then ./$(BIN_DIR)/gap-dispersion --window=$$w $$args; \
	     else echo "  synthetics missing; run 'make synthetic'"; fi; \
	   done; } | tee $(RESULTS_DIR)/gap-dispersion-x16.txt

#  The best-binary comparison for the new sets. Without this the new datasets
#  would appear only in the probe tables and the slowdown ratio would still
#  rest on three sets -- which a referee who asked for six would read as the
#  weaker claim being quietly kept narrow. Three runs, as the published
#  target does, and it needs the pinned host.
eytzinger-baseline-x16: dirs $(BIN_DIR)/eytzinger-baseline
	@for r in 1 2 3; do \
	   { for d in $(X16_SETS); do \
	       cap=0; [ "$$d" = osm_cellids ] && cap=$(OSM_KEYS); \
	       if [ -s $(DATA_DIR)/$${d}_full_uint64.bin ]; then \
	         $(BENCH_PIN) ./$(BIN_DIR)/eytzinger-baseline \
	           $(DATA_DIR)/$${d}_full_uint64.bin "$$d" $$cap 200000 2; \
	       fi; \
	     done; } | tee $(RESULTS_DIR)/eytzinger-baseline-x16-run$$r.txt; \
	 done

#  Generate the two synthetics. Seeds are fixed in the script and printed.
synthetic:
	@python3 benchmarks/data/make-synthetic.py

# ---- REVISION ITEM X3: THE MISSING EXPERIMENT ---------------------------
#  The paper's case for carrying a bound rests on
#  unguarded predictive methods degrading on adversarial input; SIP and TIP
#  argue the opposite and had never been run on these shapes in this
#  harness's accounting. This target adds them -- SIP and TIP at
#  guard = 4/32/128 and interpolation-with-sequential-correction -- beside
#  the guarded methods on the same shapes and the same queries, and runs the
#  plateau at the EVALUATED size as well as at the size the record uses.
#
#  It writes its OWN file. results/guard-ablation.txt is the source for the
#  C sweep and the guard-mechanism row, and both flags below default off, so
#  `make guard-ablation` emits exactly the rows it emitted before.
#
#  Probe counts only -- deterministic for a fixed query set -- so NO pinning
#  is required and this target prints no quotable nanosecond.
adversarial-unguarded: dirs $(BIN_DIR)/guard-ablation
	@{ $(BENCH_PIN) ./$(BIN_DIR)/guard-ablation --unguarded \
	     --plateau-n=200000000 \
	     $(DATA_DIR)/books_full_uint64.bin books \
	     $(DATA_DIR)/wiki_ts_full_uint64.bin wiki_ts; \
	   if [ -s $(DATA_DIR)/fb_full_uint64.bin ]; then \
	     $(BENCH_PIN) ./$(BIN_DIR)/guard-ablation --unguarded --no-synth \
	       --max=$(FB_KEYS) $(DATA_DIR)/fb_full_uint64.bin fb; \
	   fi; } | tee $(RESULTS_DIR)/adversarial-unguarded.txt

# ---- REVISION ITEM X10: SPECULATIVE PREFETCH ----------------------------
#  The prefetch claim is the paper's broadest and its least supported, which is
#  why it is instrumented here. Four policies per cycle length,
#  with the counters checked against the unmodified algorithm so a hint that
#  changed the search would void the row instead of reading as a speed-up.
#
#  `prefetch-variants` is the SMOKE TEST. It prints ns, but a single run of it
#  is not quotable -- the dispersion rule applies to every nanosecond in this
#  paper. Quote `prefetch-variants-ten`, which is the ten-run median with IQR
#  and is gated on calibration spread.
$(BIN_DIR)/prefetch-variants: src/tests/prefetch-variants.cpp $(KEYED_H) $(LOADER_H)
	$(call build_test,$<)
prefetch-variants: dirs $(BIN_DIR)/prefetch-variants
	@{ $(BENCH_PIN) ./$(BIN_DIR)/prefetch-variants $(DATA_DIR)/books_full_uint64.bin books 0 50000 3; \
	   $(BENCH_PIN) ./$(BIN_DIR)/prefetch-variants $(DATA_DIR)/wiki_ts_full_uint64.bin wiki_ts 0 50000 3; \
	   if [ -s $(DATA_DIR)/fb_full_uint64.bin ]; then \
	     $(BENCH_PIN) ./$(BIN_DIR)/prefetch-variants $(DATA_DIR)/fb_full_uint64.bin fb $(FB_KEYS) 50000 3; \
	   fi; } | tee $(RESULTS_DIR)/prefetch-variants.txt

#  The quotable target. Same shape as family-comparison-ten: host state is
#  printed into the file at both ends, ten runs with no compile in between,
#  then median + IQR from scripts/dispersion.py. Needs the pinned host and
#  verified huge-page backing -- see the artifact appendix.
prefetch-variants-ten: dirs $(BIN_DIR)/prefetch-variants
	@echo "$(BLUE)Host state before the sweep:$(RESET)"
	@$(MAKE) --no-print-directory pin-check
	@echo "$(BLUE)Built. Settling before run 1 (compile perturbs the page cache)...$(RESET)"
	@sync; sleep 5
	@for r in 1 2 3 4 5 6 7 8 9 10; do \
	   { $(BENCH_PIN) ./$(BIN_DIR)/prefetch-variants $(DATA_DIR)/books_full_uint64.bin books 0 50000 3; \
	     $(BENCH_PIN) ./$(BIN_DIR)/prefetch-variants $(DATA_DIR)/wiki_ts_full_uint64.bin wiki_ts 0 50000 3; \
	     if [ -s $(DATA_DIR)/fb_full_uint64.bin ]; then \
	       $(BENCH_PIN) ./$(BIN_DIR)/prefetch-variants $(DATA_DIR)/fb_full_uint64.bin fb $(FB_KEYS) 50000 3; \
	     fi; } > $(RESULTS_DIR)/prefetch-variants-run$$r.txt; \
	   echo "$(GREEN)run $$r of 10 done$(RESET)"; \
	 done
	@{ echo "HOST STATE AT THE END OF THE SWEEP"; \
	   $(MAKE) --no-print-directory pin-check; \
	   python3 scripts/dispersion.py --harness prefetch \
	     $(RESULTS_DIR)/prefetch-variants-run1.txt \
	     $(RESULTS_DIR)/prefetch-variants-run2.txt \
	     $(RESULTS_DIR)/prefetch-variants-run3.txt \
	     $(RESULTS_DIR)/prefetch-variants-run4.txt \
	     $(RESULTS_DIR)/prefetch-variants-run5.txt \
	     $(RESULTS_DIR)/prefetch-variants-run6.txt \
	     $(RESULTS_DIR)/prefetch-variants-run7.txt \
	     $(RESULTS_DIR)/prefetch-variants-run8.txt \
	     $(RESULTS_DIR)/prefetch-variants-run9.txt \
	     $(RESULTS_DIR)/prefetch-variants-run10.txt; } \
	 | tee $(RESULTS_DIR)/prefetch-variants-dispersion.txt
# Probe scaling under the EVALUATED configuration. It replaces an earlier sweep
# that was produced by a superseded implementation and is not distributed.
# This target reuses the family-comparison binary and its
# `cap` argument, so the n = 2e8 rows reproduce family-comparison.txt exactly.
# Probe columns are deterministic, so reps = 1 and no CPU pinning is needed;
# the ns columns this emits are not quotable (see results/README.md).
scaling-probes: dirs $(BIN_DIR)/family-comparison
	@{ for d in books wiki_ts fb; do \
	     for n in 1000000 5000000 10000000 50000000 100000000 200000000; do \
	       echo "###RUN $$d $$n"; \
	       $(BENCH_PIN) ./$(BIN_DIR)/family-comparison \
	         $(DATA_DIR)/$${d}_full_uint64.bin "$$d" $$n 50000 1; \
	     done; \
	   done; } > $(RESULTS_DIR)/scaling-probes-raw.txt
	@python3 scripts/parse_scaling_probes.py

family-comparison: dirs $(BIN_DIR)/family-comparison
	@{ $(BENCH_PIN) ./$(BIN_DIR)/family-comparison $(DATA_DIR)/books_full_uint64.bin books 0 50000 3; \
	   $(BENCH_PIN) ./$(BIN_DIR)/family-comparison $(DATA_DIR)/wiki_ts_full_uint64.bin wiki_ts 0 50000 3; \
	   if [ -s $(DATA_DIR)/fb_full_uint64.bin ]; then \
	     $(BENCH_PIN) ./$(BIN_DIR)/family-comparison $(DATA_DIR)/fb_full_uint64.bin fb $(FB_KEYS) 50000 3; \
	   fi; } | tee $(RESULTS_DIR)/family-comparison.txt

# ---- REVISION ITEM X6: THE PROBE TAIL, AND THE SEED IT DEPENDS ON -------
#  Section 6.2 argues the mean conceals the tail while
#  Table 4 is a table of means, and the headline probe ratio carries no
#  interval. This target supplies both halves -- per-query mean/p50/p99/max,
#  and five query seeds so the ratio can be quoted with a spread.
#
#  NOT A TIMING TARGET, and it must not be read as one. Every column it is
#  quoted for is a PROBE count, which results/README.md records as
#  deterministic for a fixed query set; the only variation here is the seed.
#  So no pinning is required and the ns columns it prints are not quotable,
#  exactly as in family-comparison.txt. reps = 1 for the same reason: the
#  distribution comes from one capture pass however many times it is timed.
#
#  It writes its OWN file. family-comparison.txt is not touched, so this
#  target needs no archive step before it runs.
#
#  The first seed is the one family-comparison.cpp used to hardcode, so its
#  probe columns must reproduce family-comparison.txt row for row. That is
#  the regression check on the capture refactor; check it before reading
#  anything else out of this file.
FC_SEEDS ?= 20261105 20261106 20261107 20261108 20261109
family-comparison-seeds: dirs $(BIN_DIR)/family-comparison
	@{ for s in $(FC_SEEDS); do \
	     echo "###SEED $$s"; \
	     $(BENCH_PIN) ./$(BIN_DIR)/family-comparison $(DATA_DIR)/books_full_uint64.bin books 0 50000 1 $$s 1; \
	     $(BENCH_PIN) ./$(BIN_DIR)/family-comparison $(DATA_DIR)/wiki_ts_full_uint64.bin wiki_ts 0 50000 1 $$s 1; \
	     if [ -s $(DATA_DIR)/fb_full_uint64.bin ]; then \
	       $(BENCH_PIN) ./$(BIN_DIR)/family-comparison $(DATA_DIR)/fb_full_uint64.bin fb $(FB_KEYS) 50000 1 $$s 1; \
	     fi; \
	   done; } | tee $(RESULTS_DIR)/family-comparison-seeds.txt

#  The second half of X6: the interval, not the runs. Reads the file above and
#  prints a Student-t CI on the matched-bound probe headline plus the across-
#  seed spread of SPC's mean/p50/p99/max. Pure analysis -- no binary, no host
#  requirement, re-runnable at zero cost. Its own validation is that seed
#  20261105 must reproduce results/README.md's 1.52x / 1.32x / 1.29x with IBS
#  as the comparator on books and fb and Adaptive Search on wiki_ts.
family-comparison-seeds-ci: dirs
	@python3 scripts/seed-ci.py $(RESULTS_DIR)/family-comparison-seeds.txt \
	   | tee $(RESULTS_DIR)/family-comparison-seeds-ci.txt

# ---- THE ns COLUMN NEEDS THREE RUNS, NOT ONE ----------------------------
#  Measured 2026-11-05: three IDENTICALLY PINNED runs of the same binary
#  disagreed by up to 10.9% -- but only on `books`, and only for the
#  algorithms whose advantage is cache REUSE:
#
#      binary search 10.9%   branchless 9.0%   Santoro & Sidney 8.6%
#      vs 0.1-4.2% for every predictive method
#
#  `books` is the FIRST dataset in a run, and the bad run was the one `make
#  family-comparison` had COMPILED immediately beforehand. Binary search
#  re-probes the same top-of-tree pages every query, so perturbing them costs
#  it disproportionately; SPC's probes are cold either way. This is the
#  out-of-core finding (reuse beats access) showing up as a measurement
#  artefact -- and it lands on binary search, which is the normalisation
#  BASELINE for the whole group-C frontier.
#
#  This target therefore builds FIRST, settles, then runs three times with no
#  compile in between, and reports the median. Use it for any quoted ns.
#  Plain `family-comparison` is now a smoke test.
family-comparison-median: dirs $(BIN_DIR)/family-comparison
	@echo "$(BLUE)Built. Settling before run 1 (compile perturbs the page cache)...$(RESET)"
	@sync; sleep 5
	@for r in 1 2 3; do \
	   { $(BENCH_PIN) ./$(BIN_DIR)/family-comparison $(DATA_DIR)/books_full_uint64.bin books 0 50000 3; \
	     $(BENCH_PIN) ./$(BIN_DIR)/family-comparison $(DATA_DIR)/wiki_ts_full_uint64.bin wiki_ts 0 50000 3; \
	     if [ -s $(DATA_DIR)/fb_full_uint64.bin ]; then \
	       $(BENCH_PIN) ./$(BIN_DIR)/family-comparison $(DATA_DIR)/fb_full_uint64.bin fb $(FB_KEYS) 50000 3; \
	     fi; } > $(RESULTS_DIR)/family-comparison-run$$r.txt; \
	   echo "$(GREEN)run $$r done$(RESET)"; \
	 done
	@cp $(RESULTS_DIR)/family-comparison-run1.txt $(RESULTS_DIR)/family-comparison.txt
	@python3 scripts/family-median.py $(RESULTS_DIR)/family-comparison-run1.txt \
	         $(RESULTS_DIR)/family-comparison-run2.txt \
	         $(RESULTS_DIR)/family-comparison-run3.txt \
	   | tee $(RESULTS_DIR)/family-comparison-median.txt

# ---- REVISION ITEM X5: TEN runs, median + IQR ----------------------------
#  A median of three with a (max - min) spread is not a
#  dispersion. One perturbed run moves a 3-sample range by its whole width,
#  which is the failure family-median.py's own header documents (binary search
#  10.9% on books). Ten runs and an interquartile range need a quarter of the
#  sample to move.
#
#  THIS TARGET DOES NOT TOUCH family-comparison.txt OR family-comparison-run{1,2,3}.txt.
#  Those are the provenance record behind the published median of three and
#  behind Table 4's authoritative probe counts. The ten runs land on their own
#  filenames and the summary on its own file, so the old and new figures can be
#  compared rather than one silently replacing the other.
#
#  pin-check is run into the output file, before and after. A wall-clock run
#  whose host state is not recorded alongside it has shipped twice in this
#  project; see results/superseded/README.md.
family-comparison-ten: dirs $(BIN_DIR)/family-comparison
	@echo "$(BLUE)Host state before the sweep:$(RESET)"
	@$(MAKE) --no-print-directory pin-check
	@echo "$(BLUE)Built. Settling before run 1 (compile perturbs the page cache)...$(RESET)"
	@sync; sleep 5
	@for r in 1 2 3 4 5 6 7 8 9 10; do \
	   { $(BENCH_PIN) ./$(BIN_DIR)/family-comparison $(DATA_DIR)/books_full_uint64.bin books 0 50000 3; \
	     $(BENCH_PIN) ./$(BIN_DIR)/family-comparison $(DATA_DIR)/wiki_ts_full_uint64.bin wiki_ts 0 50000 3; \
	     if [ -s $(DATA_DIR)/fb_full_uint64.bin ]; then \
	       $(BENCH_PIN) ./$(BIN_DIR)/family-comparison $(DATA_DIR)/fb_full_uint64.bin fb $(FB_KEYS) 50000 3; \
	     fi; } > $(RESULTS_DIR)/family-comparison-x5-run$$r.txt; \
	   echo "$(GREEN)run $$r of 10 done$(RESET)"; \
	 done
	@{ echo "HOST STATE AT THE END OF THE SWEEP"; \
	   $(MAKE) --no-print-directory pin-check; \
	   python3 scripts/dispersion.py --harness family \
	     $(RESULTS_DIR)/family-comparison-x5-run1.txt \
	     $(RESULTS_DIR)/family-comparison-x5-run2.txt \
	     $(RESULTS_DIR)/family-comparison-x5-run3.txt \
	     $(RESULTS_DIR)/family-comparison-x5-run4.txt \
	     $(RESULTS_DIR)/family-comparison-x5-run5.txt \
	     $(RESULTS_DIR)/family-comparison-x5-run6.txt \
	     $(RESULTS_DIR)/family-comparison-x5-run7.txt \
	     $(RESULTS_DIR)/family-comparison-x5-run8.txt \
	     $(RESULTS_DIR)/family-comparison-x5-run9.txt \
	     $(RESULTS_DIR)/family-comparison-x5-run10.txt; } \
	 | tee $(RESULTS_DIR)/family-comparison-dispersion.txt

# ---- REVISION ITEM X18(a): THE WALL CLOCK UNDER A SECOND TOOLCHAIN ------
#  X18's other half. The deterministic half (results/family-comparison-clang.txt)
#  shows probes, reads, cap hits and wrong answers are identical under clang;
#  it says nothing about SPEED, because that run was unpinned and no ns in it is
#  quotable. This is the speed half, and it needs the host: pinned, and read
#  through pin-check before and after, huge-page backing included.
#
#  ONE TARGET, TAGGED BY TOOLCHAIN, RUN TWICE:
#
#      make CXX=clang++ family-comparison-x18-ten   -> ...-clang-x18-run{1..10}
#      make             family-comparison-x18-ten   -> ...-gcc-x18-run{1..10}
#      make             family-comparison-x18-compare
#
#  ⚠ THE SECOND RUN IS NOT OPTIONAL, AND MEASURING IT WAS WHY. The first clang
#  sweep (2026-12-11) came back with EVERY algorithm 10-25% slower than the
#  published g++ dispersion and four rows 2.0-2.8x slower -- and its closing
#  pin-check read huge pages at 46% where the published sweep's read 100%. The
#  uniform component is the size of the huge-page effect (13-16%, measured
#  2026-12-03) and the four outliers are far outside anything host state has
#  produced here, but a sweep cannot separate the two on its own. So the
#  reference is a g++ sweep ON THE SAME BOOT, under its own tag, and the
#  published x5 files are never the comparator for a toolchain claim.
#
#  ⚠ NO ABSOLUTE NANOSECOND FROM EITHER SWEEP IS QUOTABLE. Both are tagged
#  x18 precisely so they cannot be mistaken for table A. The comparable
#  quantity is each algorithm against binary branchless MEASURED IN ITS OWN
#  SWEEP, and the check is a script, not an assertion:
#  scripts/compare-wallclock-ratios.py, which recomputes medians and IQRs from
#  the run files through dispersion.py's own parser and exits non-zero on a
#  dropped row, a row-set difference, an order flip among the pairs the
#  reference resolves, or a ratio drift past --tol.
#
#  Own filenames throughout. family-comparison.txt, the x5 runs and the
#  published dispersion file are never written by these targets.
X18_TAG := $(notdir $(CXX))
ifeq ($(X18_TAG),g++)
  X18_TAG := gcc
endif
ifeq ($(X18_TAG),clang++)
  X18_TAG := clang
endif
#  $(call X18_SET,<tag>) -> that toolchain's ten run files, in order.
X18_SET = $(foreach r,1 2 3 4 5 6 7 8 9 10,$(RESULTS_DIR)/family-comparison-$(1)-x18-run$(r).txt)

family-comparison-x18-ten: dirs $(BIN_DIR)/family-comparison
	@echo "$(BLUE)Toolchain: $$($(CXX) --version | head -1)   tag: $(X18_TAG)$(RESET)"
	@echo "$(BLUE)Binary:    $(BIN_DIR)/family-comparison$(RESET)"
	@echo "$(BLUE)Writing:   $(RESULTS_DIR)/family-comparison-$(X18_TAG)-x18-run{1..10}.txt$(RESET)"
	@echo "$(BLUE)Host state before the sweep:$(RESET)"
	@$(MAKE) --no-print-directory pin-check
	@echo "$(BLUE)Built. Settling before run 1 (compile perturbs the page cache)...$(RESET)"
	@sync; sleep 5
	@for r in 1 2 3 4 5 6 7 8 9 10; do \
	   { $(BENCH_PIN) ./$(BIN_DIR)/family-comparison $(DATA_DIR)/books_full_uint64.bin books 0 50000 3; \
	     $(BENCH_PIN) ./$(BIN_DIR)/family-comparison $(DATA_DIR)/wiki_ts_full_uint64.bin wiki_ts 0 50000 3; \
	     if [ -s $(DATA_DIR)/fb_full_uint64.bin ]; then \
	       $(BENCH_PIN) ./$(BIN_DIR)/family-comparison $(DATA_DIR)/fb_full_uint64.bin fb $(FB_KEYS) 50000 3; \
	     fi; } > $(RESULTS_DIR)/family-comparison-$(X18_TAG)-x18-run$$r.txt; \
	   echo "$(GREEN)$(X18_TAG) run $$r of 10 done$(RESET)"; \
	 done
	@{ echo "TOOLCHAIN WALL-CLOCK SWEEP -- revision item X18(a), $(X18_TAG) half."; \
	   echo "Compiler: $$($(CXX) --version | head -1)"; \
	   echo "Flags:    $(CXXFLAGS)   Binary: $(BIN_DIR)/family-comparison"; \
	   echo "*** NO ABSOLUTE ns IN THIS FILE IS QUOTABLE. It exists to be"; \
	   echo "*** compared with the other toolchain's sweep from the SAME boot,"; \
	   echo "*** as ratios: results/family-comparison-x18-ratio-check.txt."; \
	   echo "HOST STATE AT THE END OF THE SWEEP"; \
	   $(MAKE) --no-print-directory pin-check; \
	   python3 scripts/dispersion.py --harness family $(call X18_SET,$(X18_TAG)); } \
	 | tee $(RESULTS_DIR)/family-comparison-$(X18_TAG)-x18-dispersion.txt

#  The comparison. Reference is the g++ sweep from the SAME boot; candidate is
#  clang. Pure analysis -- no binary, no host requirement, re-runnable free.
family-comparison-x18-compare:
	@python3 scripts/compare-wallclock-ratios.py \
	   --ref-name "g++ (same boot)" --cand-name "clang" \
	   --ref  $(call X18_SET,gcc) --cand $(call X18_SET,clang) \
	   | tee $(RESULTS_DIR)/family-comparison-x18-ratio-check.txt

#  How much of a difference is the HOST and not the compiler? Published g++
#  (table A, 2026-12-03, 100% huge-page backing) against this boot's g++ sweep,
#  same compiler and same flags, so every drift it reports is host state.
family-comparison-x18-hostdrift:
	@python3 scripts/compare-wallclock-ratios.py \
	   --ref-name "g++ published (table A)" --cand-name "g++ this boot" \
	   --ref  $(foreach r,1 2 3 4 5 6 7 8 9 10,$(RESULTS_DIR)/family-comparison-x5-run$(r).txt) \
	   --cand $(call X18_SET,gcc) \
	   | tee $(RESULTS_DIR)/family-comparison-x18-hostdrift.txt

# ---- REVISION ITEM X12: Figure 6's left panel gets the same treatment ----
#  X12's premise changed under W8: both of Figure 6's panels now read
#  keyed-crossover-branchless.txt, and the open half is that its timings are a
#  SINGLE pinned run. The tracker's option (c) is to fold it into X5, which is
#  this target: ten runs of the ZERO-COST row alone (argv[6] = 2), which is the
#  only row the left panel plots. The full threshold grid ten times over is
#  hours of host time for one row.
#
#  The crossover brackets in the right panel still come from the full-grid run
#  in keyed-crossover-branchless.txt. That file is not overwritten here.
keyed-crossover-ten: dirs $(BIN_DIR)/keyed-crossover
	@echo "$(BLUE)Host state before the sweep:$(RESET)"
	@$(MAKE) --no-print-directory pin-check
	@sync; sleep 5
	@for r in 1 2 3 4 5 6 7 8 9 10; do \
	   { for C in 2 3; do \
	       for d in books wiki_ts; do \
	         $(BENCH_PIN) ./$(BIN_DIR)/keyed-crossover $(DATA_DIR)/$${d}_full_uint64.bin \
	           "$${d} FULL 200M C=$${C}" 200000000 200000 $${C} 2; \
	       done; \
	       if [ -s $(DATA_DIR)/fb_full_uint64.bin ]; then \
	         $(BENCH_PIN) ./$(BIN_DIR)/keyed-crossover $(DATA_DIR)/fb_full_uint64.bin \
	           "fb FULL 200M C=$${C}" $(FB_KEYS) 200000 $${C} 2; \
	       fi; \
	     done; } > $(RESULTS_DIR)/keyed-crossover-x12-run$$r.txt; \
	   echo "$(GREEN)run $$r of 10 done$(RESET)"; \
	 done
	@{ echo "HOST STATE AT THE END OF THE SWEEP"; \
	   $(MAKE) --no-print-directory pin-check; \
	   python3 scripts/dispersion.py --harness crossover \
	     $(RESULTS_DIR)/keyed-crossover-x12-run1.txt \
	     $(RESULTS_DIR)/keyed-crossover-x12-run2.txt \
	     $(RESULTS_DIR)/keyed-crossover-x12-run3.txt \
	     $(RESULTS_DIR)/keyed-crossover-x12-run4.txt \
	     $(RESULTS_DIR)/keyed-crossover-x12-run5.txt \
	     $(RESULTS_DIR)/keyed-crossover-x12-run6.txt \
	     $(RESULTS_DIR)/keyed-crossover-x12-run7.txt \
	     $(RESULTS_DIR)/keyed-crossover-x12-run8.txt \
	     $(RESULTS_DIR)/keyed-crossover-x12-run9.txt \
	     $(RESULTS_DIR)/keyed-crossover-x12-run10.txt; } \
	 | tee $(RESULTS_DIR)/keyed-crossover-dispersion.txt

# ---- REVISION ITEM X24, half (2): does the BRACKET move across runs? -----
#  tab:crossover's brackets rest on ONE full-grid invocation, whose zero-cost
#  branch-free base read 882 ns against keyed-crossover-ten's ten-run median of
#  836 -- 5.5% high and outside the ten runs' whole span, so every bracket is
#  biased low by about a grid step. That is a KNOWN and already-disclosed
#  defect (section 6.5 and Figure 6's caption say so). This target settles it by
#  measurement instead: X24_REPS full-grid sweeps, each into its own file.
#
#  Repeat-major, not configuration-major, and that is load-bearing. On
#  2026-12-08 a sweep ran 17% slow with pin-check and the huge-page probe green
#  at BOTH ends, because the probe allocates its 1.6 GB only after the last
#  benchmark has exited and is structurally blind to the middle of a sweep. If
#  that happens here, repeat-major leaves the early repeats as COMPLETE sweeps
#  and the median can be taken over the clean subset; configuration-major would
#  give every block a clean head and a dirty tail instead, with nothing whole.
#
#  Two zero-cost-only invocations (argv[6]=2, the mode keyed-crossover-ten
#  uses) bracket the sweep. They cost about two minutes and test the 2026-12-10
#  hypothesis that the 882 is a HARNESS-MODE offset rather than host drift: if
#  the full-grid zero-cost base reads high while the zero-cost-only mode reads
#  at the published 836 on the SAME boot, the difference is the mode, and the
#  bracket -- a within-run crossing, keyed-crossover.cpp:424 -- does not inherit
#  it. Placed on both sides so mid-sweep drift cannot be mistaken for the offset.
#
#  Every file here is this target's own. keyed-crossover-branchless.txt, which
#  owns the published brackets, is not touched -- same reasoning as X4's note
#  above: a re-measurement must not overwrite the record it is checked against.
X24_REPS = 5
X24_RUNS = $(shell seq 1 $(X24_REPS))
X24_FILES = $(foreach r,$(X24_RUNS),$(RESULTS_DIR)/keyed-crossover-x24-run$(r).txt)
keyed-crossover-x24: dirs $(BIN_DIR)/keyed-crossover
	@echo "$(BLUE)X24 half (2): $(X24_REPS) full-grid sweeps, 6 configurations each$(RESET)"
	@echo "$(BLUE)Host state before the sweep:$(RESET)"
	@$(MAKE) --no-print-directory pin-check
	@sync; sleep 5
	@echo "$(BLUE)zero-cost-only control, BEFORE the sweep$(RESET)"
	@$(BENCH_PIN) ./$(BIN_DIR)/keyed-crossover $(DATA_DIR)/books_full_uint64.bin \
	   "books FULL 200M C=2 ZEROCOST-ONLY-BEFORE" 200000000 200000 2 2 \
	   > $(RESULTS_DIR)/keyed-crossover-x24-zerocost-before.txt
	@for r in $(X24_RUNS); do \
	   { for C in 2 3; do \
	       for d in books wiki_ts; do \
	         $(BENCH_PIN) ./$(BIN_DIR)/keyed-crossover $(DATA_DIR)/$${d}_full_uint64.bin \
	           "$${d} FULL 200M C=$${C}" 200000000 200000 $${C}; \
	       done; \
	       if [ -s $(DATA_DIR)/fb_full_uint64.bin ]; then \
	         $(BENCH_PIN) ./$(BIN_DIR)/keyed-crossover $(DATA_DIR)/fb_full_uint64.bin \
	           "fb FULL 200M C=$${C}" $(FB_KEYS) 200000 $${C}; \
	       fi; \
	     done; } > $(RESULTS_DIR)/keyed-crossover-x24-run$$r.txt; \
	   echo "$(GREEN)run $$r of $(X24_REPS) done$(RESET)"; \
	 done
	@echo "$(BLUE)zero-cost-only control, AFTER the sweep$(RESET)"
	@$(BENCH_PIN) ./$(BIN_DIR)/keyed-crossover $(DATA_DIR)/books_full_uint64.bin \
	   "books FULL 200M C=2 ZEROCOST-ONLY-AFTER" 200000000 200000 2 2 \
	   > $(RESULTS_DIR)/keyed-crossover-x24-zerocost-after.txt
	@{ echo "HOST STATE AT THE END OF THE SWEEP"; \
	   $(MAKE) --no-print-directory pin-check; \
	   echo; python3 scripts/crossover-brackets.py $(X24_FILES); \
	   echo; echo "ZERO-COST ROW ACROSS THE SAME RUNS (Figure 6 left panel):"; \
	   python3 scripts/dispersion.py --harness crossover $(X24_FILES); } \
	 | tee $(RESULTS_DIR)/keyed-crossover-x24-brackets.txt

# ---- REVISION ITEM T3: the real expensive-comparison workload ------------
#  Searching a COMPRESSED key column, where reaching a key costs a block
#  decode. Section 6.5's cost is injected with burn(); this one is measured.
#  The harness sweeps the decode cache (1/64/1024 blocks) and the decode mode
#  (full block / up to offset) itself, so every objection to the layout is a
#  column in the output rather than a choice made here. It prints LOSS when SPC
#  is slower: no outcome is assumed.
$(BIN_DIR)/decoded-blocks: src/tests/decoded-blocks.cpp $(KEYED_H) $(LOADER_H)
	$(call build_test,$<)
#  SNAPSHOT BEFORE TRUNCATING. Added 2026-12-04, after this target destroyed
#  the 2026-12-03 clean-host file that backed the published "34 of 36": `tee`
#  truncates on open, and the file had never been committed, so a re-run wiped
#  its own provenance before printing a single measurement. 113 of the
#  results/*.txt are untracked and every tee-based target here has the same
#  shape. The snapshot is cheap insurance; it keeps ONE generation, which is all
#  that was needed to avoid the loss. Curated archives still go in
#  results/superseded/<reason>-<date>/ by hand -- this is a safety net, not a
#  record, and .prev/ is not a source for anything.
decoded-blocks: dirs $(BIN_DIR)/decoded-blocks
	@if [ -s $(RESULTS_DIR)/decoded-blocks.txt ]; then \
	   mkdir -p $(RESULTS_DIR)/.prev; \
	   cp $(RESULTS_DIR)/decoded-blocks.txt $(RESULTS_DIR)/.prev/decoded-blocks.txt; \
	   echo "  snapshot: previous decoded-blocks.txt -> results/.prev/"; \
	 fi
	@$(MAKE) --no-print-directory pin-check
	@sync; sleep 5
	@{ $(MAKE) --no-print-directory pin-check; \
	   for C in 2 3; do \
	     for d in books wiki_ts; do \
	       $(BENCH_PIN) ./$(BIN_DIR)/decoded-blocks $(DATA_DIR)/$${d}_full_uint64.bin \
	         "$${d} FULL 200M C=$${C}" 200000000 100000 $${C}; \
	     done; \
	     if [ -s $(DATA_DIR)/fb_full_uint64.bin ]; then \
	       $(BENCH_PIN) ./$(BIN_DIR)/decoded-blocks $(DATA_DIR)/fb_full_uint64.bin \
	         "fb FULL 200M C=$${C}" $(FB_KEYS) 100000 $${C}; \
	     fi; \
	   done; \
	   echo; \
	   echo "---- pin-check, AFTER the sweep (X20 requires head AND tail) ----"; \
	   $(MAKE) --no-print-directory pin-check; \
	 } | tee $(RESULTS_DIR)/decoded-blocks.txt

# ---- the pinning readback, as data ---------------------------------------
#  Prints the four sysfs values the timing methodology above requires, so that
#  a result file can carry its own host state instead of an assertion that the
#  host was pinned. Required: no_turbo 1, min_perf_pct 45, max_perf_pct 45,
#  governor performance on every CPU, cpu0 near 1300 MHz.
#
#  The MHz line is sampled under a one-second busy loop ON CORE 0, because an
#  idle core reads its hardware minimum (400 MHz here) however well the host is
#  pinned -- so the idle reading stamped "want ~1300" failures into result files
#  of correctly pinned runs. Consequence: do not run `make pin-check` by hand
#  while a sweep is in flight. It competes with the harness for the benchmark
#  core. The sweep targets call it only before the first run and after the last.
pin-check:
	@printf '  no_turbo      %s (want 1)\n'  "$$(cat /sys/devices/system/cpu/intel_pstate/no_turbo 2>/dev/null || echo n/a)"
	@printf '  min_perf_pct  %s (want 45)\n' "$$(cat /sys/devices/system/cpu/intel_pstate/min_perf_pct 2>/dev/null || echo n/a)"
	@printf '  max_perf_pct  %s (want 45)\n' "$$(cat /sys/devices/system/cpu/intel_pstate/max_perf_pct 2>/dev/null || echo n/a)"
	@printf '  governors     %s (want performance)\n' "$$(cat /sys/devices/system/cpu/cpu*/cpufreq/scaling_governor 2>/dev/null | sort -u | tr '\n' ' ')"
	@printf '  cpu0 MHz      %s (want ~1300, sampled under load)\n' "$$(taskset -c 0 sh -c 'while :; do :; done' >/dev/null 2>&1 & P=$$!; sleep 1; awk '/MHz/{print $$4; exit}' /proc/cpuinfo; kill $$P >/dev/null 2>&1)"
	@printf '  taskset       %s\n' "$(BENCH_PIN)"
#  Huge-page backing. Added 2026-12-03 after a run passed EVERY check above --
#  calibration 3.088-3.102 ns/burn-iter across six blocks, uncore at 4.0 GHz,
#  pstate 1/45/45, zero thermal events -- and was still 13-16% slow on every
#  algorithm, because only 76% of the 1.6 GB array could be backed by huge
#  pages. The burn loop does no memory traffic, so ns/burn-iter cannot see this.
#  defrag is `madvise` here, so the kernel will not compact for an ordinary
#  allocation; the remedy is a reboot, not a setting. Want ~100%.
	@printf '  huge pages    %s (want ~100%%, 1.6 GB probe; <95%% means REBOOT before quoting ns)\n' \
	  "$$(python3 -c "import re;f=lambda:int(re.search(r'AnonHugePages: *([0-9]+)',open('/proc/meminfo').read()).group(1));b=f();x=bytearray(1600*1024*1024);[x.__setitem__(i,1) for i in range(0,len(x),4096)];print('%.0f%%'%(100*((f()-b)/1024)/1600))" 2>/dev/null || echo n/a)"

# ---- THE HARDWARE INVERSION: binary prefix, then interpolate -------------
#  Every predictive algorithm opens with interpolation. Two measurements say
#  that is backwards: binary's first ~15 levels are cached and nearly free
#  (out-of-core-querysweep.txt), and interpolation's first ~3 probes are off
#  by over a million keys (prediction-error-profile.txt). So descend while
#  descending is free, then interpolate the probed bracket.
#  Result: the hybrid is the fastest predictive configuration measured here.
#  Table A of results/README.md (family-comparison-dispersion.txt, median of
#  ten pinned runs, 2026-12-03) puts the best-(k, C) hybrid at 1049 / 952 /
#  1504 ns on books / wiki_ts / fb, below every predictive rival in that table
#  on all three datasets, and its bound is tighter than pure SPC's. It pays for
#  the time in probes: on books at C = 3 the hybrid reads 17.57 probes against
#  pure SPC's 9.16 (family-comparison.txt). Branch-free binary is 564 ns in the
#  same table and still wins outright; say so.
#  This target's own per-dataset verdicts are in results/hybrid-prefix.txt,
#  one best-of-5 run. The summary this line used to carry, "1.7-2.8x faster
#  than every related algorithm", is retired 2026-12-11 and must not be
#  restored: that file's own verdicts span 1.57-2.33x, they compare three
#  rivals rather than the family, and on fb the hybrid loses to keyed binary
#  at 0.84x. Quote table A, not this comment.
$(BIN_DIR)/hybrid-prefix: src/tests/hybrid-prefix.cpp $(KEYED_H) $(LOADER_H)
	$(call build_test,$<)
hybrid-prefix: dirs $(BIN_DIR)/hybrid-prefix
	@{ $(BENCH_PIN) ./$(BIN_DIR)/hybrid-prefix $(DATA_DIR)/books_full_uint64.bin books 0 100000 5; \
	   $(BENCH_PIN) ./$(BIN_DIR)/hybrid-prefix $(DATA_DIR)/wiki_ts_full_uint64.bin wiki_ts 0 100000 5; \
	   if [ -s $(DATA_DIR)/fb_full_uint64.bin ]; then \
	     $(BENCH_PIN) ./$(BIN_DIR)/hybrid-prefix $(DATA_DIR)/fb_full_uint64.bin fb $(FB_KEYS) 100000 5; \
	   fi; } | tee $(RESULTS_DIR)/hybrid-prefix.txt

# ---- does the prediction concentrate enough to prefetch? -----------------
#  SPC pays 146.5 ns/probe against optimised binary's 16.2 because its probes
#  are cold and unprefetchable. The one escape is a speculative fan-out placed
#  by the predictor, which carries no data dependency. Answer, 2026-11-05: NO.
#  Median initial error on books is 1.68M keys = 3279 pages; an 8-probe fan-out
#  over the p90 window spans 28,715 pages.
$(BIN_DIR)/prediction-error-profile: src/tests/prediction-error-profile.cpp $(KEYED_H) $(LOADER_H)
	$(call build_test,$<)
prediction-error-profile: dirs $(BIN_DIR)/prediction-error-profile
	@./$(BIN_DIR)/prediction-error-profile $(DATA_DIR)/ 20000 4 | tee $(RESULTS_DIR)/prediction-error-profile.txt

# ---- why four anchors? the one constant never swept ----------------------
#  Chosen as "not too little and not too much", with no sweep behind it.
#  Answer, 2026-11-05: 4 is a genuine local optimum on books and fb, but
#  wiki_ts prefers 3 by 1.18x. No single count wins everywhere.
$(BIN_DIR)/anchor-sweep: src/tests/anchor-sweep.cpp $(KEYED_H) $(LOADER_H)
	$(call build_test,$<)
anchor-sweep: dirs $(BIN_DIR)/anchor-sweep
	@./$(BIN_DIR)/anchor-sweep $(DATA_DIR)/ 5000 0.3 | tee $(RESULTS_DIR)/anchor-sweep.txt

# ---- WOULD KNOWING THE DATASET'S EQUATION HELP? -------------------------
#  Ammar's question, 2026-11-10. anchor-sweep varies the INTERPOLATING DEGREE
#  (degree = anchors-1) but never leaves the polynomial basis. This fits
#  sqrt, log and a free-exponent power law as well -- families the shipped
#  predictor cannot express at ANY anchor count -- over the WHOLE array,
#  offline and free, and uses each as the first probe. Every row is therefore
#  a CEILING on its family, not a proposed algorithm. Probe counts only, so
#  no CPU pinning is required.
$(BIN_DIR)/model-family-sweep: src/tests/model-family-sweep.cpp $(KEYED_H) $(LOADER_H)
	$(call build_test,$<)
model-family-sweep: dirs $(BIN_DIR)/model-family-sweep
	@./$(BIN_DIR)/model-family-sweep $(DATA_DIR)/ 5000 0.3 | tee $(RESULTS_DIR)/model-family-sweep.txt

# ---- HOW MUCH MISMATCH DOES A SUPPLIED EQUATION SURVIVE? ----------------
#  model-family-sweep only ever supplied EXACT models, which nobody has.
#  Supplying f^-1 for keys generated by f and finding ~1 probe is a
#  tautology; the WIDTH of the band around f^-1 that still pays is not, and
#  it is what decides whether the dial is worth switching on for a real
#  sensor log. Also closes the scale objection: the analytic shapes in
#  model-family-sweep ran at n = 1e4 against the real datasets' 2e8.
#  Generates its own keys, so no SOSD download is needed.
$(BIN_DIR)/model-robustness-sweep: src/tests/model-robustness-sweep.cpp $(KEYED_H)
	$(call build_test,$<)
model-robustness-sweep: dirs $(BIN_DIR)/model-robustness-sweep
	@./$(BIN_DIR)/model-robustness-sweep 20000000 5000 0.3 | tee $(RESULTS_DIR)/model-robustness-sweep.txt

# ---- THE ADVERSARIAL-PLATEAU SCALING TABLE ------------------------------
#  This table was the last result carried over from an earlier implementation,
#  which ran a different configuration and a bound about 3x looser. A table
#  produced by one algorithm cannot sit in a paper whose method section
#  describes another, so this target regenerates it under the evaluated
#  configuration, which is the only one the artifact ships.
$(BIN_DIR)/scaling-verify: src/tests/scaling-verify.cpp $(KEYED_H)
	$(call build_test,$<)
scaling-verify: dirs $(BIN_DIR)/scaling-verify
	@./$(BIN_DIR)/scaling-verify | tee $(RESULTS_DIR)/scaling-verify.txt

#  Diagnostic, not a published figure: what the nine synthetic tail keys of
#  `fb` cost. Raised while scoping X15 -- see the harness's own header.
$(BIN_DIR)/fb-padding-probe: src/tests/fb-padding-probe.cpp $(KEYED_H) src/utils/sosd-loader.h
	$(call build_test,$<)
fb-padding-probe: dirs $(BIN_DIR)/fb-padding-probe
	@taskset -c 0 ./$(BIN_DIR)/fb-padding-probe | tee $(RESULTS_DIR)/fb-padding-probe.txt

# ---- IS OUR BINARY BASELINE NAIVE? (Khuong & Morin, ACM JEA 2017) --------
#  Every wall-clock number in this project compared against std::lower_bound.
#  That is exactly the baseline their paper exists to replace. This builds
#  branchless binary (on the UNCHANGED array) and Eytzinger+prefetch and
#  measures the real gap. Answer: SPC (C = 2) is 3.70x / 4.38x / 5.64x slower
#  than the best optimised binary on books / wiki_ts / fb, which is
#  Eytzinger+prefetch on all three. Source: eytzinger-baseline-run{1,2,3}.txt,
#  median of three, freshly booted pinned host with huge-page backing verified,
#  2026-12-03; the table lives in results/README.md. Against branchless binary
#  on the unmodified array the gap is 3.29x / 3.93x / 5.02x. Do not pair one
#  row's ratios with the other row's nanoseconds.
#  Three figures are retired and must not be restored: 1.3-2.8x, measured
#  against a naive std::lower_bound, which is the baseline this target exists
#  to replace; the 3.9-5.4x this line carried from 2026-11-05; and the later
#  3.26x / 3.94x / 5.17x. The last two predate the huge-page check, and
#  re-running on a clean host made the gap wider, not narrower, because the
#  TLB-bound Eytzinger baseline gained 21% while SPC moved 2.5%.
$(BIN_DIR)/eytzinger-baseline: src/tests/eytzinger-baseline.cpp $(KEYED_H) $(LOADER_H)
	$(call build_test,$<)
eytzinger-baseline: dirs $(BIN_DIR)/eytzinger-baseline
	@{ $(BENCH_PIN) ./$(BIN_DIR)/eytzinger-baseline $(DATA_DIR)/books_full_uint64.bin books 0 200000 2; \
	   $(BENCH_PIN) ./$(BIN_DIR)/eytzinger-baseline $(DATA_DIR)/wiki_ts_full_uint64.bin wiki_ts 0 200000 2; \
	   if [ -s $(DATA_DIR)/fb_full_uint64.bin ]; then \
	     $(BENCH_PIN) ./$(BIN_DIR)/eytzinger-baseline $(DATA_DIR)/fb_full_uint64.bin fb $(FB_KEYS) 200000 2; \
	   fi; } | tee $(RESULTS_DIR)/eytzinger-baseline.txt

# ---- is the global/local slope blend inert? settle alpha ------------------
#  Found by auditing our own citations: the thesis cited "a sweep of 324
#  configurations" for alpha = 0, but that sweep PINS alpha
#  at 0 and never varies it, and the only sweep that did vary alpha ran with
#  the slope clamp ON -- the same defect that made C = 2 look optimal. This
#  settles alpha under the harness the paper actually uses.
$(BIN_DIR)/alpha-sweep: src/tests/alpha-sweep.cpp $(KEYED_H) $(LOADER_H)
	$(call build_test,$<)
alpha-sweep: dirs $(BIN_DIR)/alpha-sweep
	@./$(BIN_DIR)/alpha-sweep $(DATA_DIR)/ 5000 0.3 | tee $(RESULTS_DIR)/alpha-sweep.txt

# ---- THE decisive measurement: does the windowed guard earn its bound? ----
#  Adaptive Search (Bonasera et al. 2015) is SPC's guard at C=1. This ablation
#  is the one the paper's contribution rests on. Supersedes window-ablation,
#  which ran on the older harness with incomparable comparison accounting.
$(BIN_DIR)/guard-ablation: src/tests/guard-ablation.cpp $(KEYED_H) $(LOADER_H)
	$(call build_test,$<)
guard-ablation: dirs $(BIN_DIR)/guard-ablation
	@args=""; \
	for d in books wiki_ts; do \
	  if [ -s $(DATA_DIR)/$${d}_full_uint64.bin ]; then \
	    args="$$args $(DATA_DIR)/$${d}_full_uint64.bin $${d}_FULL_200M"; \
	  fi; \
	done; \
	{ ./$(BIN_DIR)/guard-ablation --queries=20000 --miss=0.3 $$args; \
	  if [ -s $(DATA_DIR)/fb_full_uint64.bin ]; then \
	    ./$(BIN_DIR)/guard-ablation --queries=20000 --miss=0.3 --no-synth \
	      --max=$(FB_KEYS) $(DATA_DIR)/fb_full_uint64.bin fb_FULL_200M; \
	  fi; } | tee $(RESULTS_DIR)/guard-ablation.txt

# ---- X8 + X9: are eq. (7) and the preserved secant pair load-bearing? ----
#  Two steps of keyed::spc() that the paper states as history rather than as
#  measurements. Both are now switchable at compile time (keyed::SpcAblation),
#  and this harness runs four instantiations per C: published, each ablation,
#  and both. It writes its OWN file -- guard-ablation.txt is the source for
#  Table 6.2 and must not be rewritten by an ablation run.
#
#  NO PINNING AND NO BENCH_PIN, deliberately: every column is a probe, read,
#  comparison or firing count, all deterministic in (array, query, params), so
#  one run is the whole measurement. The control column uses guard-ablation's
#  queries verbatim (seed 999, 20,000 queries, 30% absent), so it must
#  reproduce guard-ablation.txt row for row -- that is the self-check.
$(BIN_DIR)/checkpoint-ablation: src/tests/checkpoint-ablation.cpp $(KEYED_H) $(LOADER_H)
	$(call build_test,$<)
checkpoint-ablation: dirs $(BIN_DIR)/checkpoint-ablation
	@args=""; \
	for d in books wiki_ts; do \
	  if [ -s $(DATA_DIR)/$${d}_full_uint64.bin ]; then \
	    args="$$args $(DATA_DIR)/$${d}_full_uint64.bin $${d}_FULL_200M"; \
	  fi; \
	done; \
	{ ./$(BIN_DIR)/checkpoint-ablation --queries=20000 --miss=0.3 $$args; \
	  if [ -s $(DATA_DIR)/fb_full_uint64.bin ]; then \
	    ./$(BIN_DIR)/checkpoint-ablation --queries=20000 --miss=0.3 \
	      --max=$(FB_KEYS) $(DATA_DIR)/fb_full_uint64.bin fb_FULL_200M; \
	  fi; } | tee $(RESULTS_DIR)/checkpoint-ablation.txt

# ---- can k be derived from gap dispersion? (item F2) ----------------------
#  results/adaptive-k.txt has been cited by section 7.5 since 2026-11-05 and
#  had NO TARGET AT ALL until F2 looked for one on 2026-12-10, which
#  contradicted section 5.1's "every quantitative claim is regenerated by a
#  named target". The source was always there; only the recipe was missing.
#
#  ⚠ ITS COLUMNS ARE NANOSECONDS, and the published file was taken before the
#  huge-page calibration of 2026-12-03. Only the WITHIN-RUN argmin (the
#  `best k` column) is quotable from it, which is all section 7.5 uses --
#  a ratio-like quantity that survives a uniformly slow host. Pin the host
#  before regenerating it, and do not quote the absolute nanoseconds.
$(BIN_DIR)/adaptive-k: src/tests/adaptive-k.cpp $(KEYED_H)
	$(call build_test,$<)
adaptive-k: dirs $(BIN_DIR)/adaptive-k
	@$(BENCH_PIN) ./$(BIN_DIR)/adaptive-k 20000000 5000 3 \
	  | tee $(RESULTS_DIR)/adaptive-k.txt

# ---- why the Willard 1985 port bisects (item X17) -------------------------
#  Section 5.4's baseline-fidelity check cleared every predictive port against
#  its own paper's number except SIMPLE.RETRIEVE, which reads 26.64 probes on
#  uniform keys against binary's 26.65. This isolates the cause. The loop is
#  replicated from keyed::willard with theta exposed and must reproduce it
#  query for query at theta = 1 first; the uniform set comes FIRST because it
#  is the only one his analysis commits a number to.
#
#  NO PINNING, for the same reason as checkpoint-ablation: probes and reads
#  only, deterministic in (array, query set), no wall clock printed.
$(BIN_DIR)/willard-fidelity: src/tests/willard-fidelity.cpp $(KEYED_H) $(LOADER_H)
	$(call build_test,$<)
willard-fidelity: dirs $(BIN_DIR)/willard-fidelity
	@args=""; \
	for d in uniform books wiki_ts; do \
	  if [ -s $(DATA_DIR)/$${d}_full_uint64.bin ]; then \
	    args="$$args $(DATA_DIR)/$${d}_full_uint64.bin $${d}"; \
	  fi; \
	done; \
	{ ./$(BIN_DIR)/willard-fidelity --queries=50000 $$args; \
	  if [ -s $(DATA_DIR)/fb_full_uint64.bin ]; then \
	    ./$(BIN_DIR)/willard-fidelity --queries=50000 \
	      --max=$(FB_KEYS) $(DATA_DIR)/fb_full_uint64.bin fb; \
	  fi; } | tee $(RESULTS_DIR)/willard-fidelity.txt

# ---- the guard mechanism, one query at a time ----------------------------
#  guard-ablation shows that a wider window reduces probes. This shows WHY:
#  per-probe interval widths from keyed::spc() itself, built with -DSPC_TRACE.
#  Source of the guard-mechanism figure. NOT a timing target -- the trace
#  costs a push_back per probe, and nothing that reports wall clock defines
#  SPC_TRACE, so every timed binary compiles byte-identically to before.
$(BIN_DIR)/guard-trace: src/tests/guard-trace.cpp $(KEYED_H) $(LOADER_H)
	$(call build_test,$<)
guard-trace: dirs $(BIN_DIR)/guard-trace
	@args=""; \
	for d in books wiki_ts; do \
	  if [ -s $(DATA_DIR)/$${d}_full_uint64.bin ]; then \
	    args="$$args $(DATA_DIR)/$${d}_full_uint64.bin $${d}_FULL_200M"; \
	  fi; \
	done; \
	{ ./$(BIN_DIR)/guard-trace --queries=2000 $$args; \
	  if [ -s $(DATA_DIR)/fb_full_uint64.bin ]; then \
	    ./$(BIN_DIR)/guard-trace --queries=2000 \
	      --max=$(FB_KEYS) $(DATA_DIR)/fb_full_uint64.bin fb_FULL_200M; \
	  fi; } | tee $(RESULTS_DIR)/guard-trace.txt

# ---- figures: checked against results/, never trusted on their own -------
#  The ORIGINAL generator hardcoded every number and silently went stale: all
#  five data figures were wrong, two drew retracted conclusions, and one used
#  1M-prefix data while claiming 200M. generate_figures.py answered that by
#  parsing results/*.txt at draw time, so a figure there CANNOT disagree with
#  its harness.
#
#  The v2 design (spc_figures_final.py, 2026-12-11) gives that up: it came back
#  from an external renderer with its data as module-level constants. Rather
#  than re-point it at the parsers and redraw eight figures, the guarantee is
#  restored from outside -- scripts/verify-figure-data.py re-parses every
#  result file through generate_figures.py's OWN parsers and asserts each
#  constant equals what the harness wrote. A mismatch exits non-zero.
#
#  So: the drawing is v2's, the numbers are still results/'s, and the check is
#  part of the build rather than something to remember. generate_figures.py
#  stays -- it owns the parsers, and it is the v1 design's record.
figures: dirs
	@echo "$(BLUE)Regenerating figures (design v2)...$(RESET)"
	@python3 spc_figures_final.py figures
	@echo "$(BLUE)Checking every figure constant against results/...$(RESET)"
	@python3 scripts/verify-figure-data.py
	@echo "$(BLUE)Checking figure widths and edge clipping...$(RESET)"
	@python3 scripts/check-figure-edges.py

#  ---- flowchart: Figure 3, and an artifact sheet from the same source ----
#
#  The drawing is figures/supplement/spc-flowchart.tex and this renders it
#  twice: full size to pdf, svg and png beside it, and scaled to the figure
#  set's 5.45 in as figures/figure3_flowchart.{pdf,png}, which is the
#  manuscript's Figure 3, in Section 3.8 right after Algorithm 1.
#  check-figure-edges.py checks the scaled one with the other eight, so it is
#  held to the same width and edge rules.
#  Unlike the data figures it has no result file to check against: what it has
#  to agree with is the code, so every constant it prints is checked against
#  src/core/keyed-search.h first and nothing is rendered if one has moved. Run
#  it after any change to SpcParams' defaults or to the guard.
#  Needs pdflatex and pdftocairo.
flowchart:
	@echo "$(BLUE)Checking the SPC flowchart against src/core/keyed-search.h...$(RESET)"
	@python3 scripts/make-flowchart.py

#  Assertions only, no render and no LaTeX needed. For CI and for anyone
#  who just wants to know whether the diagram still matches the algorithm.
flowchart-check:
	@python3 scripts/make-flowchart.py --check

#  The v1 figure set. Kept runnable because it owns the result-file parsers
#  that verify-figure-data.py checks v2 against. Its stems are the
#  pre-2026-12-12 numbering, one below the live set's from sosd_probes on, so
#  it writes to figures/v1-scratch/ and not figures/. `--into figures`
#  overrides that and means you are reverting to the v1 design.
figures-v1: dirs
	@echo "$(BLUE)Regenerating v1 figures from results/...$(RESET)"
	@python3 generate_figures.py
