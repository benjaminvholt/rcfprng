#!/usr/bin/env bash

# =================================================================
# EXECUTION INSTRUCTIONS FOR REVIEWERS:
# 
# 1. Make the script executable:
#    chmod +x throughput_velocity.sh
# 
# 2. Run the script:
#    - With root access (Recommended for automated hardware environment controls):
#      sudo ./throughput_velocity.sh
# 
#    - Without root access (Fallback for unprivileged environments):
#      ./throughput_velocity.sh
# =================================================================

# Exit immediately if any command exits with a non-zero status, unset var, or pipe fail
set -euo pipefail

TURBO_PATH="/sys/devices/system/cpu/intel_pstate/no_turbo"
GOV_PATH="/sys/devices/system/cpu/cpu0/cpufreq/scaling_governor"
ORIG_GOV=""
ORIG_TURBO=""
MODIFIED_HW=0

# Guaranteed cleanup handler: restores hardware settings even if compilation/benchmark fails or Ctrl+C is pressed
cleanup() {
    if [ "$EUID" -eq 0 ] && [ "$MODIFIED_HW" -eq 1 ]; then
        echo ""
        echo "[4/4] Restoring baseline system hardware configurations..."
        echo "-----------------------------------------------------------------"
        if [ -n "$ORIG_GOV" ] && command -v cpupower &> /dev/null; then
            cpupower frequency-set -g "$ORIG_GOV" > /dev/null || true
            echo "  -> CPU scaling governor restored to '$ORIG_GOV'."
        fi
        if [ -n "$ORIG_TURBO" ] && [ -f "$TURBO_PATH" ]; then
            echo "$ORIG_TURBO" > "$TURBO_PATH" || true
            echo "  -> Intel Turbo Boost restored to '$ORIG_TURBO'."
        fi
        echo "-----------------------------------------------------------------"
    fi

    # Return ownership of generated artifacts to the invoking non-root user if run via sudo
    if [ "$EUID" -eq 0 ] && [ -n "${SUDO_USER:-}" ]; then
        chown "$SUDO_USER":"$SUDO_USER" rcf_bench benchmark_results.csv 2>/dev/null || true
    fi
}
trap cleanup EXIT

# Clear the terminal if running interactively
if [ -t 1 ]; then
    clear
fi

echo "================================================================="
echo "Starting Speed of Output Benchmark Pipeline"
echo "================================================================="
echo ""

echo "[1/4] Checking and optimizing hardware environment..."
echo "-----------------------------------------------------------------"
if [ "$EUID" -eq 0 ]; then
    echo "[INFO] Root privileges detected. Configuring system for microbenchmarking..."
    MODIFIED_HW=1

    # Save and override CPU frequency scaling governor
    if command -v cpupower &> /dev/null; then
        if [ -f "$GOV_PATH" ]; then
            ORIG_GOV=$(cat "$GOV_PATH")
        else
            ORIG_GOV="powersave"
        fi
        cpupower frequency-set -g performance > /dev/null
        echo "  -> CPU scaling governor successfully locked to 'performance' (was '$ORIG_GOV')."
    else
        echo "  -> [WARNING] 'cpupower' utility not found. Skipping governor adjustment."
    fi

    # Save and disable Intel Turbo Boost if using the intel_pstate driver
    if [ -f "$TURBO_PATH" ]; then
        ORIG_TURBO=$(cat "$TURBO_PATH")
        echo "1" > "$TURBO_PATH"
        echo "  -> Intel Turbo Boost temporarily deactivated (no_turbo=1, was '$ORIG_TURBO')."
    fi
else
    echo "[INFO] Running without root privileges."
    echo "       Hardware frequency scaling and Turbo Boost controls left at system defaults."
    echo "       (Note: Absolute latencies/throughputs will vary with CPU architecture and"
    echo "       frequency scaling, though relative performance ratios remain consistent)."
fi
echo "-----------------------------------------------------------------"
echo ""

echo "[2/4] Compiling benchmark.cpp with maximum optimizations..."
g++ -O3 -std=c++17 -I../src benchmark.cpp -o rcf_bench -lbenchmark -lpthread
echo "Compilation successful."
echo ""

echo "[3/4] Executing microbenchmarks and piping metrics to CSV..."
echo "-----------------------------------------------------------------"
if command -v taskset &> /dev/null; then
    echo "Running 50 independent repetitions pinned to isolated Core 0..."
    taskset -c 0 ./rcf_bench --benchmark_repetitions=50 --benchmark_format=csv > benchmark_results.csv
else
    echo "Running 50 independent repetitions ('taskset' unavailable; skipping core pinning)..."
    ./rcf_bench --benchmark_repetitions=50 --benchmark_format=csv > benchmark_results.csv
fi

echo "Execution complete! Clean dataset saved to 'benchmark_results.csv'."
echo "-----------------------------------------------------------------"

echo ""
echo "================================================================="
echo "Benchmark Pipeline finished successfully."
echo "Open 'benchmark_results.csv' to directly compare the evaluated"
echo "throughput trends with the data tables presented in the paper."
echo "================================================================="

