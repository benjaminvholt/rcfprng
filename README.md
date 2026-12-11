# RCFPRNG: On a Generalized Gauss Continued-Fraction Map as a Baseline for Pseudorandom Number Generation

[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)
[![C++17](https://img.shields.io/badge/C%2B%2B-17-blue.svg)](https://isocpp.org)
[![R](https://img.shields.io/badge/R-%3E%3D4.0-blue.svg)](https://r-project.org)

Official reference implementation, empirical validation suites, and reproducible figure generation pipelines for the preprint:

> **On a Generalized Gauss Continued-Fraction Map as a Baseline for Pseudorandom Number Generation**  
> Benjamin V. Holt

---

## Repository Architecture

To ensure path stability across manuscript revisions, directories are organized by functional role and mapped directly to the corresponding manuscript sections, tables, and figures:

| Directory | Functional Role | Manuscript Mapping |
| :--- | :--- | :--- |
| `src/` | Core header-only C++17 `RCFPRNG` (64-bit) and `RCFPRNG_0` (32-bit) generators | Sections 4 & 6, Listings 1–2 |
| `lyapunov_code/` | Extended-precision (`long double`) generalized Gauss map Lyapunov sweeps (`lyap_rcf.cpp`, `lyap_rcf_2.cpp`) | Sections 2.2, 3.2 & 7, Figs. 1, 3, 9 |
| `raw_map_dynamics/` | Return-map phase-space portrait (`lag_one.cpp`) and multi-threaded bit-level telemetry (`telemetry.cpp`) | Section 5.3, Table 3, Figs. 6–7 |
| `scaling_code/` | Finite-precision mantissa scaling and trajectory survival diagnostics | Sections 5.1 & 5.2, Tables 1–2, Figs. 4–5 |
| `sac_bic/` | Strict Avalanche Criterion (SAC) and Bit Independence Criterion (BIC) differential matrices | Section 5.4, Fig. 8 |
| `throughput_velocity/` | Google Benchmark comparative speed harness (`RCFPRNG`, `PCG64`, `Xoshiro256**`, `mt19937_64`, Logistic) | Section 6.2, Table 6 |

---

## Prerequisites & Quick Start

### Dependencies
* **Core C++ Builds (all subdirectories):** `g++` or `clang++` supporting `-std=c++17` (C++20 compatible) with POSIX threads (`-lpthread`).
* **Throughput Benchmark (`throughput_velocity/`):** Google Benchmark (`libbenchmark-dev`).
* **Figure Rendering:** `R` ($\ge 4.0$) with `ggplot2` and Cairo graphics support (`cairo_pdf`, `cairo_ps`).

### Reproducing All Datasets & Figures
The master script `./generate_figures.sh` supports both full end-to-end simulation reproduction and rapid figure rendering from precomputed datasets:

```bash
chmod +x generate_figures.sh

# Default: Compile and run all C++ simulations (~5-10 min), regenerating all CSVs and figures
./generate_figures.sh

# Fast mode: Skip C++ simulations and render all figures from committed CSVs (< 30 seconds)
./generate_figures.sh --from-csv
```

*(Note: Long-horizon statistical batteries such as BigCrush / PractRand in `reproduce_commands.sh` require weeks of wall-clock CPU time and are separated from the standard figure pipeline.)*

---

## Reproducibility & Numerical Precision

* **Deterministic Root Seeding:** All verification suites anchor on the deterministic 64-bit master seed `0x9215316bf4e01e82ULL` (overridable via `--seed` in `telemetry.cpp`).
* **Thread-Count-Independent Trajectory Seeding:**
  * In `telemetry.cpp`, a fixed default ensemble ($N = 2{,}000$, configurable via `--samples`) is partitioned evenly across worker threads (`--threads`), with independent per-thread streams derived via `splitmix64` and global output bit-lane rotation (`global_sample_idx & 63`).
  * In `lyap_rcf.cpp` and `lyap_rcf_2.cpp`, initial conditions are deterministically generated and serialized in sample index order, ensuring bit-for-bit identical CSV outputs regardless of CPU core count.
* **Extended-Precision Architecture Caveat (`x86_64` vs. `ARM64`):** `lyap_rcf.cpp` and `lyap_rcf_2.cpp` evaluate $G(u) = 1/u - \lfloor 1/u \rfloor$ via `std::fmod(1.0L, u) / u` in C++ `long double`. On `x86_64` Linux, `long double` maps to 80-bit IEEE extended precision (64-bit significand), whereas on `ARM64` (e.g., Apple Silicon), `long double` aliases 64-bit IEEE `double` (53-bit significand). Expect minor 1-ULP trajectory divergence in deep continued-fraction iterations across architectures, while ensemble statistics remain invariant.

---

## Citation

If you use this code or data in your research, please cite:

```bibtex
@misc{holt2026rcf,
  title         = {On a Generalized Gauss Continued-Fraction Map
                   as a Baseline for Pseudorandom Number Generation},
  author        = {Benjamin V. Holt},
  year          = {2026},
  eprint        = {2605.05378},
  archivePrefix = {arXiv},
  primaryClass  = {math.DS},
  url           = {https://arxiv.org/abs/2605.05378}
}
```

---

## Changelog

See [`CHANGELOG.md`](CHANGELOG.md) for revision history, algorithmic optimizations, and artifact updates.

