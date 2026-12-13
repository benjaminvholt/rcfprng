# Changelog

All notable changes to this project will be documented in this file.

The format is based on Keep a Changelog, and this project adheres to Semantic Versioning where applicable.

## [Unreleased] - 2026-12-11

### Added
- **End-to-End Master Reproduction Pipeline (`generate_figures.sh`)**: Added automatic compilation and execution across all C++ simulation subdirectories by default (~5–10 min)—including both `lyap_rcf.cpp` and `lyap_rcf_2.cpp`—paired with `--from-csv` (`--fast`) for rapid figure rendering (< 30s) and elapsed-time reporting.
- **CLI Configuration Flags (`telemetry.cpp`)**: Added command-line argument parsing with validation for `--samples` (`-n`), `--threads` (`-t`), `--seed` (`-s`), `--report`, `--curve`, and `--help` (`-h`).
- **Dual-Space Divergence Tracking (`telemetry.cpp`)**: Exported separate 128-bit internal state (`MeanStateHamming`, `StdDevStateHamming`) and 64-bit output (`MeanOutputHamming`, `StdDevOutputHamming`) Hamming divergence curves in `hamming_divergence_curve.csv`.
- **Monobit 95% CI Pass-Rate Telemetry (`telemetry.cpp`)**: Added summary reporting for the percentage of trajectories passing $|Z| < 1.96$ alongside the theoretical expected value $E[|Z|] \approx 0.7979$.
- **Schema-Adaptive CSV Detection (R visualization script)**: Added automatic detection for both the updated (`MeanOutputHamming`) and legacy (`MeanHammingDistance`) column schemas in `hamming_divergence_curve.csv`.

### Changed
- **Refreshed Comparative Throughput Benchmarks (`throughput_velocity/benchmark_results.csv`)**: Re-ran the 50-repetition Google Benchmark suite under single-core pinning (`taskset -c 0`) and locked frequency scaling (`performance` governor, `no_turbo=1`) following the `MinimalXoshiro256SS` scrambler fix, updating reported mean latencies and throughputs (`PCG64`: `2.91 ns` / `2.7475 GB/s`, `Xoshiro256**`: `4.14 ns` / `1.9346 GB/s`, `ChaoticLogisticPRNG`: `4.81 ns` / `1.6636 GB/s`, `std::mt19937_64`: `6.36 ns` / `1.2580 GB/s`, `RCFPRNG_0`: `69.93 ns` / `0.0572 GB/s`, `RCFPRNG`: `118.42 ns` / `0.0676 GB/s`, `RCFPRNG_RAW`: `123.18 ns` / `0.0649 GB/s`).
- **Parallelized Generalized Gauss Lyapunov Sweeps (`lyapunov_code/lyap_rcf.cpp`, `lyapunov_code/lyap_rcf_2.cpp`)**: Added multi-threaded execution via `std::thread::hardware_concurrency()`, algebraic loop hoisting (`x * inv_r` fast path for $\alpha = 1$ and single $\ln x$ accumulation in `lyap_rcf.cpp`), and deterministic initial-condition seeding/indexing for thread-count-independent CSV outputs.
- **Bit-Packed GF(2) Berlekamp-Massey (`telemetry.cpp`)**: Replaced byte-wise `std::vector<uint8_t>` operations with a 64-bit word-packed implementation (`compute_linear_complexity_fast`) backed by a pre-allocated thread-local `BMWorkspace` (`+1` padding word for branchless shift-XOR loops).
- **All-Lane Linear Complexity Auditing (`telemetry.cpp`)**: Rotated the tested bit lane across all 64 output bits (`global_sample_idx & 63`) rather than testing bit `0` (LSB) exclusively.
- **State-Space Saturation Calibration (`telemetry.cpp`)**: Measured saturation across the 128-bit internal state using a statistically derived one-sided threshold (`58.5` bits over a 16-step rolling window, 1-indexed).
- **Full-Stream Output Hamming Window (`telemetry.cpp`)**: Expanded consecutive output Hamming delta averaging from `5,000` steps to all `10,000` steps.
- **Deterministic Sample Partitioning & Seeding (`telemetry.cpp`)**: Replaced `master_seed + i` with `splitmix64` per-thread seed derivation and partitioned a fixed default sample count (`N = 2000`) evenly across worker threads for hardware-independent statistics.
- **CSV Export Precision (`telemetry.cpp`)**: Increased floating-point serialization precision to `std::setprecision(9)` and added file-open error checks for CSV outputs.
- **Dynamic Histogram Annotation Placement (R visualization script)**: Scaled the linear complexity mean label y-position dynamically to `peak_bin_y * 0.88` instead of hardcoding `N_seeds * 0.35`.

### Removed
- **Discrete Lyapunov Surrogate Metric (`telemetry.cpp`, `telemetry.R`)**: Removed `DiscreteLyapunovNats` / $\ln(64) / T_{\text{sat}}$ from the telemetry CSV schema and console reports, reporting mean state saturation time ($T_{\text{sat}}$) directly.
- **Lower-Right Saturation Annotation (`telemetry.R`)**: Removed the redundant lower-right saturation text annotation from `avalanche_divergence_curve` so the plot displays strictly 64-bit output Hamming divergence.

### Fixed
- **Numerical Stability & Thread Safety (`lyapunov_code/lyap_rcf.cpp`, `lyapunov_code/lyap_rcf_2.cpp`)**: Replaced `1/u - floor(1/u)` with `std::fmod(1.0L, u) / u` to prevent catastrophic cancellation, added `std::mutex` synchronization for console progress output, guarded `std::hypot` norms against squaring overflow, and validated finiteness across both $\lambda_1$ and $\lambda_2$.
- **Mixed-Space Step-0 Curve Skew (`telemetry.cpp`)**: Separated 128-bit state divergence (`Step 0 = 1`) from 64-bit output divergence (`Step 0 = 0`) into distinct arrays (`state_hamming_curve` and `output_hamming_curve`).
- **Floating-Point Variance Cancellation (`telemetry.cpp`)**: Replaced single-pass $\sum x^2 - \mu^2$ variance computation with a two-pass sample variance calculation ($N - 1$ denominator).
- **Thread Synchronization & False Sharing (`telemetry.cpp`)**: Aligned `completed_samples` and `log_mutex` to 64-byte cache lines (`alignas(64)`) and loaded the atomic progress counter inside `log_mutex` to prevent out-of-order progress bar regressions.
- **Cross-Standard `popcount` Portability (`telemetry.cpp`)**: Added a `popcount64` wrapper supporting both C++20 (`std::popcount`) and C++17 (`__builtin_popcountll`) builds.
- **`Xoshiro256**` Output Scrambler Register (`throughput_velocity/benchmark.cpp`)**: Corrected `MinimalXoshiro256SS::next_u64()` to apply the `**` scrambler (`rotl(s[1] * 5, 7) * 9`) to state word `s[1]` rather than `s[0]`, aligning the baseline implementation with Blackman and Vigna's canonical v1.0 specification.
