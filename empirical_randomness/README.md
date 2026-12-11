# Empirical Randomness Testing (`empirical_randomness`)

This directory contains the C++ test drivers, exact compilation commands, automation scripts, seed matrices, and raw terminal logs for the empirical randomness evaluations across all generator development stages.

## Generator Stages

1. **Preliminary Baseline (`RCFPRNG_PRE`)** — Discarded first-order floating-point r-CF baseline (`*_pre.cpp`).
2. **Raw Floating-Point (32-bit)** — Unmodified floating-point r-CF map scaled to 32-bit unsigned integers (`*_rcfi32_raw_decimal.cpp`).
3. **Weyl Floating-Point (32-bit)** — Weyl-perturbed floating-point r-CF map scaled to 32-bit unsigned integers (`*_rcfi32_weyl_decimal.cpp`).
4. **Raw Fixed-Precision (64-bit)** — Unmodified 64-bit fixed-precision integer r-CF map (`*_rcfi64_raw.cpp`).
5. **Deployable r-CF Generator (64-bit + Weyl)** — Final 64-bit fixed-precision r-CF generator with Weyl perturbation (`*_rcfi64.cpp`).

## Directory Contents

* **`reproduce_commands.sh`** — Complete reference catalog of exact `g++` compilation commands and standalone CLI invocations for all **88 primary test runs** (`TestU01 BigCrush` and `PractRand` across Stages 2–5).
* **`reproduce_command_with_log.sh`** — Identical command reference with `2>&1 | tee <log_file>` redirection appended to each run so live terminal output is simultaneously saved to its corresponding path in `results_summary.csv`. *(Warning: Running a line from this file will overwrite the corresponding archived log in `bigcrush_logs/` or `practrand_logs/`.)*
* **`run_prelim_analyses.sh`** — Automated runner for the **Preliminary Baseline** (`RCFPRNG_PRE`), executing `TestU01 SmallCrush` (N=10), `PractRand` until failure (all runs terminating ≤ 512 MB; N=10), and `Dieharder` (N=5, parallel forward/reverse) across fixed 64-bit seeds in both orientations.
* **`run_parameter_probe.sh`** — Targeted `Dieharder` (`dab_bytedistrib`, `-d 205`) sensitivity probe comparing `r = sqrt(12345678)` vs. `r = sqrt(12345679)` across all 10 initial state seeds in both forward and bit-reversed orientations (40 runs total).
* **`results_summary.csv`** — Searchable index mapping every `run_id` and hex seed across the **88 primary runs** to its generator variant, test suite, stream orientation, horizon, statistical outcome (`PASS`, `OUTLIER`, `FAIL`, or `PENDING`), and relative `log_file` path inside `bigcrush_logs/` or `practrand_logs/`.
* **`*.cpp`** — Standalone C++17 drivers for each generator stage:
  * `dieharder_pre.cpp`, `testu01_pre.cpp`, & `practrand_pre.cpp` — Preliminary floating-point r-CF baseline (`RCFPRNG_PRE`; `dieharder_pre.cpp` also supports `--sqrt-r <N>` / `--r <val>` overrides).
  * `*_rcfi32_raw_decimal.cpp` — Raw 32-bit floating-point r-CF map.
  * `*_rcfi32_weyl_decimal.cpp` — Weyl-perturbed 32-bit floating-point r-CF map.
  * `*_rcfi64_raw.cpp` — Raw 64-bit fixed-precision integer r-CF map.
  * `testu01_rcfi64.cpp` & `practrand_rcfi64.cpp` — Deployable 64-bit fixed-precision r-CF generator with Weyl perturbation.
* **`prelim_logs/`** — Archived outputs from `TestU01 SmallCrush`, `PractRand` (≤ 512 MB), and `Dieharder` for the preliminary baseline (`smallcrush/`, `practrand/`, `dieharder/`—including `parameter_probe_dab_bytedistrib.txt`—and extracted `summary.txt`).
* **`bigcrush_logs/`** — Archived terminal outputs from `TestU01 BigCrush` across Stages 2–5. *(Note: Captured shell prompts in older archived logs reflect the prior working directory name `5C_statistical_randomness`.)*
* **`practrand_logs/`** — Archived terminal outputs from `PractRand` (`v0.96`) across Stages 2–5. *(Note: Captured shell prompts in older archived logs reflect the prior working directory name `5C_statistical_randomness`.)*

## Prerequisites

* **Compiler:** `g++` with C++17 support (`-std=c++17`).
* **TestU01:** Installed headers and shared library (`-I/usr/include/testu01 -ltestu01 -lm`). Adjust the `-I` and `-L` flags in `reproduce_commands.sh` if TestU01 is installed in a custom prefix.
* **PractRand (`v0.96`):** The `RNG_test` binary must be present in the current directory (`./RNG_test`) or symlinked here.
* **Dieharder (`v3.31.1`, optional):** Required only if re-running the preliminary `dieharder_pre` checks via `run_prelim_analyses.sh` or `run_parameter_probe.sh`.

## Quick Verification (~15 Seconds)

> **Warning:** Do **not** execute `reproduce_commands.sh` or `reproduce_command_with_log.sh` end-to-end; running all 88 `BigCrush` and multi-terabyte `PractRand` streams sequentially requires weeks of CPU time, and `reproduce_command_with_log.sh` will overwrite existing archived logs. Instead, compile a single driver of interest and copy-paste individual run lines (or redirect `tee` to a temporary filename when verifying).

To verify compilation and streaming with a quick smoke test on the deployable generator:

```bash
g++ -std=c++17 -Wall -O3 practrand_rcfi64.cpp -o practrand_rcfi64
./practrand_rcfi64 0xfe2f18af412be0fb | ./RNG_test stdin64 -tlmax 256MB
```

## Notes on Reproducibility

* **Preliminary Baseline Indexing:** `results_summary.csv` indexes only the **88 primary runs** (`BigCrush` and `PractRand` across Stages 2–5) to keep the structure and summary statistics uniform; preliminary baseline runs (`SmallCrush`, `PractRand` ≤ 512 MB, and `Dieharder`) are indexed separately in `prelim_logs/summary.txt` (alongside the standalone `prelim_logs/dieharder/parameter_probe_dab_bytedistrib.txt` log).
* **Strict IEEE-754 Floating-Point Flags (Floating-Point Stages):** All floating-point drivers (`*_pre.cpp` and `*_rcfi32_*.cpp`) must be compiled with `-fno-associative-math -fno-signed-zeros -ffp-contract=off` (as listed in `reproduce_commands.sh`) to prevent fused multiply-add (FMA) contraction and algebraic reassociation from altering chaotic trajectories across platforms.
* **Consolidated 64-Bit PractRand Driver (Deployable 64-Bit Stage):** Archived logs in `practrand_logs/` were recorded using separate forward and bit-reversed binaries (`practrand_stream` and `practrand_rev_stream`), which have been unified into `practrand_rcfi64.cpp` (pass `--reverse` for bit-reversed streams).
* **32 TB Depth Runs (Deployable 64-Bit Stage):** Runs 69 and 79 (`0xfe2f18af412be0fb` and `0x94a5f08f1d639eed`) have completed their extended `32 TB` (`2^45`-byte) evaluations with zero anomalies (`PASS`) and are archived in `practrand_logs/rcfi64/32TB_forward_bits_1.txt` and `practrand_logs/rcfi64/32TB_reverse_bits_1.txt`.

