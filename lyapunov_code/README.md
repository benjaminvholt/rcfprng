# Lyapunov Exponent Estimation & Trajectory Divergence (`lyapunov_code/`)

This directory contains the extended-precision C++17 simulation programs and R plotting scripts used to estimate Lyapunov exponents and verify exponential trajectory divergence for the generalized Gauss continued-fraction map and its second-order affine-scaled variant.

## Contents & Entry Points

| File | Role | Output Artifact(s) | Manuscript Mapping |
| :--- | :--- | :--- | :--- |
| `lyap.sh` | Entry-point automation script (compiles, runs, and renders plots) | All CSVs & figures below | — |
| `lyap_rcf.cpp` | Multi-threaded 1D generalized Gauss map Lyapunov sweep ($G(x^\alpha / r)$) | `data_fig1.csv` – `data_fig4.csv` | Sec. 2.2 (Fig. 1), Sec. 7 (Fig. 9) |
| `lyap_rcf_2.cpp` | Multi-threaded 2D Benettin tangent-space Lyapunov spectrum estimator ($\lambda_1, \lambda_2$) | `lyapunov_results.csv` | Sec. 3.2 (Fig. 3) |
| `lyap_rcf.R` | Renders 1D Lyapunov scaling curves from `data_fig*.csv` | `fig1a`, `fig1b`, `fig1c`, `fig9` (`.eps`, `.pdf`, `.tiff`) | Fig. 1, Fig. 9 |
| `lyap_rcf_2.R` | Renders 2D Lyapunov spectrum map from `lyapunov_results.csv` | `fig_lyapunov_map` (`.eps`, `.pdf`, `.tiff`) | Fig. 3 |

## Quick Start

Run the self-contained directory script:

```bash
bash lyap.sh
```

Or compile and run the C++17 simulations manually with strict IEEE-754 reproducibility flags:

```bash
# 1. 1D Generalized Gauss Map Sweep (multi-threaded)
g++ -std=c++17 -O2 -fno-fast-math -ffp-contract=off -frounding-math -pthread lyap_rcf.cpp -o lyap_rcf
./lyap_rcf
Rscript lyap_rcf.R

# 2. 2D Second-Order Lyapunov Spectrum Estimator (multi-threaded)
g++ -std=c++17 -O2 -fno-fast-math -ffp-contract=off -frounding-math -pthread lyap_rcf_2.cpp -o lyap_rcf_2
./lyap_rcf_2
Rscript lyap_rcf_2.R
```

## Numerical Precision & Reproducibility Notes

* **Strict IEEE-754 Compiler Flags:** Both C++ programs are compiled with `-O2 -fno-fast-math -ffp-contract=off -frounding-math -pthread` to prevent floating-point reassociation and Fused Multiply-Add (FMA) contractions, avoiding CPU-dependent 1-ULP trajectory divergence.
* **Catastrophic Cancellation Prevention:** The Gauss map $G(u) = \{1/u\}$ is evaluated via `std::fmod(1.0L, u) / u` in `long double` rather than `1.0L / u - std::floor(1.0L / u)` to preserve significand bits when $u \ll 1$ (large $r$ or $\alpha$).
* **Deterministic Seeding:** All ensembles anchor on the fixed 64-bit seed `0x9215316bf4e01e82ULL`. In `lyap_rcf.cpp`, per-trajectory seeds are derived deterministically from `(fig, alpha_idx, pt)`; in `lyap_rcf_2.cpp`, initial condition pairs $(x_0, x_1)$ are pre-generated sequentially. Both serialize rows in sample index order so CSV outputs are bit-for-bit identical regardless of thread count.
* **Cross-Architecture `long double` Differences:** On `x86_64` Linux, `long double` uses 80-bit extended precision (64-bit significand), whereas on `ARM64` (e.g., Apple Silicon) and Windows (MSVC), `long double` aliases 64-bit IEEE `double` (53-bit significand). Deep continued-fraction trajectories may diverge at the 1-ULP level across architectures while yielding invariant ensemble statistics.


