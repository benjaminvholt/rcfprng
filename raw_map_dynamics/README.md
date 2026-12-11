# Raw Map Dynamics & Bit-Level Telemetry Suite

This directory contains the dynamical telemetry, linear complexity profiling, and publication plotting pipelines for the fixed-precision 64-bit integer r-CF map (`../src/rcf.h`).

## Build & Execution

Compile `telemetry.cpp` with C++17 (or C++20) and `pthread` support:

```bash
g++ -O3 -march=native -std=c++17 telemetry.cpp -o telemetry -lpthread
./telemetry
```

### Command-Line Options

| Flag | Short | Default | Description |
| :--- | :--- | :--- | :--- |
| `--samples N` | `-n N` | `2000` | Total number of independent seed trajectories ($N$) partitioned evenly across worker threads. |
| `--threads T` | `-t T` | Auto (`hardware_concurrency`) | Number of worker threads to deploy. |
| `--seed VAL` | `-s VAL` | `0x9215316bf4e01e82` | 64-bit master root seed (accepts hex `0x...` or decimal). Per-thread streams are derived via `splitmix64`. |
| `--report FILE` | — | `rcfprng_validation_report.csv` | Output path for the per-trajectory telemetry matrix. |
| `--curve FILE` | — | `hamming_divergence_curve.csv` | Output path for the step-by-step Hamming divergence curve (`Steps 0..20`). |
| `--help` | `-h` | — | Display CLI usage summary and exit. |

## Generated CSV Schemas

### 1. `rcfprng_validation_report.csv`
Each row represents one independent 10,000-step trajectory initialized from a deterministic `splitmix64`-derived seed:

* **`Seed`**: 64-bit unsigned integer seed used for the trajectory.
* **`StreamSaturationSteps`**: 1-indexed iteration count required for the 16-step rolling mean of the 128-bit internal state Hamming distance to reach `58.5` bits (`-1` if saturation does not occur within `5,000` steps).
* **`DiscreteLyapunovNats`**: Empirical finite-time discrete Lyapunov growth rate in nats/step, computed as $\ln(64) / T_{\text{sat}}$.
* **`LinearComplexity`**: Exact GF(2) linear complexity ($L$) over 10,000 consecutive outputs, evaluated via bit-packed Berlekamp–Massey across rotated bit lanes (`global_sample_idx & 63`).
* **`MeanHammingDistance`**: Mean Hamming distance between consecutive 64-bit outputs across all 10,000 steps (ideal: `32.0`).
* **`MonobitZScore`**: Standard normal $Z$-score ($Z \sim \mathcal{N}(0,1)$) measuring bit-balance across all $640,000$ observed bits per trajectory.
* **`ExecTimeMS`**: Wall-clock computation time per trajectory in milliseconds.

### 2. `hamming_divergence_curve.csv`
Aggregates ensemble mean and two-pass sample standard deviation across all $N$ trajectories for Steps `0` through `20` following a single-bit perturbation in the 128-bit internal state (`x0` or `x1`):

* **`Step`**: Map iteration step after perturbation (`0` = pre-step initial perturbation; `1..20` = post-step iterations).
* **`MeanStateHamming` / `StdDevStateHamming`**: Ensemble mean and sample standard deviation of Hamming distance in the 128-bit internal state space (`Step 0 = 1.0`, saturating near `64.0`).
* **`MeanOutputHamming` / `StdDevOutputHamming`**: Ensemble mean and sample standard deviation of Hamming distance in the 64-bit output space (`Step 0 = 0.0`, saturating near `32.0`).

## Figure Generation

Run the R visualization script after executing `./telemetry` to render publication-ready figures (`linear_complexity_dist.{eps,pdf,tiff}` and `avalanche_divergence_curve.{eps,pdf,tiff}`):

```bash
Rscript plot_telemetry.R
```
