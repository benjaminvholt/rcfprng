# PRNG Throughput & Velocity Benchmarks

This directory contains the Google Benchmark suite and automated execution pipeline used to evaluate the single-core generation speed (in nanoseconds/operation and GB/s) of the proposed r-CF generators against standard and chaotic baselines.

---

## Directory Contents

* **`throughput_velocity.sh`**: Automated build, hardware-locking, benchmarking, and cleanup script.
* **`benchmark.cpp`**: Google Benchmark harness comparing seven generator configurations:
  * `BM_RCFPRNG_Throughput` (`RCFPRNG::rcfi64` — full 64-bit integer map, `uint64_t`)
  * `BM_RCFPRNG_RAW_Throughput` (`RCFPRNG::rcfi64_raw` — raw 64-bit integer core, `uint64_t`)
  * `BM_RCFPRNG_0_Throughput` (`RCFPRNG_0::rcfi32` — 32-bit floating-point reference map, `uint32_t`)
  * `BM_MT19937_64_Throughput` (`std::mt19937_64` — C++ standard library Mersenne Twister, `uint64_t`)
  * `BM_PCG64_Throughput` (`MinimalPCG64` — PCG64 DXSM 128/64 reference baseline, `uint64_t`)
  * `BM_Xoshiro256SS_Throughput` (`MinimalXoshiro256SS` — Xoshiro256** v1.0 reference baseline, `uint64_t`)
  * `BM_LogisticChaos_Throughput` (`ChaoticLogisticPRNG` — 1D double-precision logistic map, `uint64_t`)

---

## Prerequisites

* **Compiler:** `g++` with C++17 support
* **Library:** Google Benchmark (`libbenchmark-dev` on Debian/Ubuntu, or built from source)
* **Optional Linux Utilities (for hardware frequency locking):** `cpupower` (`linux-tools-common`) and `taskset` (`util-linux`)

---

## Execution Instructions

### Recommended (With Root Privileges for Hardware Frequency Locking)
Locks the CPU scaling governor to `performance`, disables Intel Turbo Boost (`no_turbo=1`), pins execution to physical Core 0 (`taskset -c 0`), runs 50 independent repetitions, saves results to `benchmark_results.csv`, and automatically restores original CPU power settings upon exit:

```bash
chmod +x throughput_velocity.sh
sudo ./throughput_velocity.sh
```

### Unprivileged Fallback (Without Root Access)
Runs compilation, Core 0 pinning, and all 50 benchmark repetitions using existing OS frequency scaling defaults:

```bash
chmod +x throughput_velocity.sh
./throughput_velocity.sh
```

---

## Reference Throughput Summary (Paper Baseline)

Aggregated single-core CPU time (mean ± standard deviation across 50 repetitions) and mean throughput reported in the manuscript:

| Generator Configuration | Output Data Type | Mean Latency (ns) | Mean Throughput (GB/s) |
| :--- | :--- | :---: | :---: |
| `PCG64` | 64-bit integer (`uint64_t`) | 2.91 ± 0.01 | 2.7475 |
| `Xoshiro256**` | 64-bit integer (`uint64_t`) | 4.14 ± 0.02 | 1.9346 |
| Chaotic Logistic Map (`ChaoticLogisticPRNG`) | 64-bit integer (`uint64_t`) | 4.81 ± 0.003 | 1.6636 |
| Mersenne Twister (`std::mt19937_64`) | 64-bit integer (`uint64_t`) | 6.36 ± 0.01 | 1.2580 |
| r-CF Floating-Point Reference (`RCFPRNG_0`) | 32-bit integer (`uint32_t`) | 69.93 ± 0.06 | 0.0572 |
| r-CF Integer Generator (`RCFPRNG`) | 64-bit integer (`uint64_t`) | 118.42 ± 0.12 | 0.0676 |
| r-CF Raw Integer Core (`RCFPRNG_RAW`) | 64-bit integer (`uint64_t`) | 123.18 ± 0.17 | 0.0649 |

---

## Reproducibility Notes

* **Deterministic Seeding:** All generators are initialized with the identical 64-bit seed `0x9215316bf4e01e82ULL`.
* **Dead-Code Prevention:** All generated words are passed to `benchmark::DoNotOptimize()` under `-O3` optimization.
* **Cross-Hardware Variance:** Absolute nanosecond latencies and GB/s figures will vary depending on CPU microarchitecture, base clock frequency, and integer divider latency, though relative performance ratios across generators remain consistent.

