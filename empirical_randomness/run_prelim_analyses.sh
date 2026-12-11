#!/usr/bin/env bash
set -euo pipefail

# ==============================================================================
# Preliminary PRNG Statistical Test Suite Automation
# Runs Dieharder (N=5, parallel fwd/rev), TestU01 SmallCrush (N=10),
# and PractRand (N=10) across fixed 64-bit seeds in both orientations.
#
# Usage:
#   chmod +x run_prelim_analyses.sh
#   ./run_prelim_analyses.sh
# ==============================================================================

# 1. Fixed 64-bit seeds (first 5 used for Dieharder; all 10 for SmallCrush & PractRand)
SEEDS=(
    "0xc799e9ee7954307f"
    "0x87755ce464a2ad7a"
    "0x6ec7ed9dde9f7598"
    "0xee35ba83f1add745"
    "0xd0ff51415d1df552"
    "0x43a6f0a688cf151b"
    "0x870233f0e991e0e9"
    "0x14644ba4d120a3bf"
    "0xa69980a65ff0a16c"
    "0x6947f4b6718a3973"
)

# 2. Compiler & Binary paths (adjust if located in a build/ or bin/ subdirectory)
CXX="${CXX:-g++}"
FP_FLAGS=(-std=c++17 -O3 -fno-associative-math -fno-signed-zeros -march=native -ffp-contract=off)
TESTU01_FLAGS=(-I/usr/include/testu01 -ltestu01 -lm)

DIEHARDER_BIN="./dieharder_pre"
TESTU01_BIN="./testu01_pre"
PRACTRAND_BIN="./practrand_pre"
RNG_TEST_BIN="./RNG_test"

# Unconditionally recompile preliminary drivers on every run
compile_driver() {
    local bin="$1"
    local src="$2"
    shift 2
    if [[ -f "${src}" ]]; then
        rm -f "${bin}"
        echo "Compiling ${bin} from ${src}..."
        if ! "${CXX}" "${FP_FLAGS[@]}" "${src}" -o "${bin}" "$@"; then
            echo "Warning: Failed to compile '${bin}'. Dependent tests will be skipped."
        fi
    else
        echo "Warning: Source file '${src}' not found."
    fi
}

compile_driver "${TESTU01_BIN}"   "testu01_pre.cpp"   "${TESTU01_FLAGS[@]}"
compile_driver "${PRACTRAND_BIN}" "practrand_pre.cpp"
compile_driver "${DIEHARDER_BIN}" "dieharder_pre.cpp"

# 3. Output directory (fixed name, cleaned before each fresh run)
# Note: Run this script before run_parameter_probe.sh, as clearing prelim_logs/
# removes any previously generated parameter_probe_dab_bytedistrib.txt file.
TIMESTAMP=$(date +"%Y-%m-%d %H:%M:%S")
LOG_DIR="prelim_logs"
rm -rf "${LOG_DIR}"
mkdir -p "${LOG_DIR}"/{dieharder,smallcrush,practrand}

echo "=========================================="
echo "Starting Preliminary PRNG Test Suite"
echo "Logs will be saved to: ${LOG_DIR}/"
echo "=========================================="

# Helper to verify binaries exist before starting
check_bin() {
    if [[ ! -x "$1" ]]; then
        echo "Warning: Executable '$1' not found or not executable. Skipping dependent tests."
        return 1
    fi
    return 0
}

# ------------------------------------------------------------------------------
# Suite 1: TestU01 SmallCrush (10 Forward, 10 Reverse)
# Passes -s to select SmallCrush instead of default Crush
# ------------------------------------------------------------------------------
if check_bin "${TESTU01_BIN}"; then
    echo -e "\n[1/3] Running TestU01 SmallCrush (10 Forward, 10 Reverse)..."
    for mode in "forward" "reverse"; do
        OUT_FILE="${LOG_DIR}/smallcrush/smallcrush_${mode}.txt"
        FLAG=""
        [[ "${mode}" == "reverse" ]] && FLAG="-r"

        for i in "${!SEEDS[@]}"; do
            SEED="${SEEDS[$i]}"
            echo "  -> SmallCrush [${mode}] ($((i+1))/10) Seed: ${SEED}"
            {
                echo "================================================================"
                echo "RUN $((i+1))/10 | MODE: ${mode} | SEED: ${SEED}"
                echo "================================================================"
                "${TESTU01_BIN}" -s ${FLAG} "${SEED}"
                echo -e "\n"
            } >> "${OUT_FILE}" 2>&1
        done
    done
fi

# ------------------------------------------------------------------------------
# Suite 2: PractRand until failure, capped at 1 TB (10 Forward, 10 Reverse)
# ------------------------------------------------------------------------------
if check_bin "${PRACTRAND_BIN}" && check_bin "${RNG_TEST_BIN}"; then
    echo -e "\n[2/3] Running PractRand until failure (max 1TB; 10 Forward, 10 Reverse)..."
    for mode in "forward" "reverse"; do
        OUT_FILE="${LOG_DIR}/practrand/practrand_${mode}.txt"
        FLAG=""
        [[ "${mode}" == "reverse" ]] && FLAG="--reverse"

        for i in "${!SEEDS[@]}"; do
            SEED="${SEEDS[$i]}"
            echo "  -> PractRand [${mode}] ($((i+1))/10) Seed: ${SEED}"
            {
                echo "================================================================"
                echo "RUN $((i+1))/10 | MODE: ${mode} | SEED: ${SEED}"
                echo "================================================================"
                "${PRACTRAND_BIN}" "${SEED}" ${FLAG} | "${RNG_TEST_BIN}" stdin32 -tlmax 1TB
                echo -e "\n"
            } >> "${OUT_FILE}" 2>&1 || true  # Prevent early exit when generator fails
        done
    done
fi

# ------------------------------------------------------------------------------
# Suite 3: Dieharder (First 5 Seeds: 5 Forward & 5 Reverse in parallel)
# Includes standard -a suite plus explicit -d 17 (marsaglia_tsang_gcd)
# ------------------------------------------------------------------------------
if check_bin "${DIEHARDER_BIN}"; then
    echo -e "\n[3/3] Running Dieharder in parallel (5 Forward || 5 Reverse)..."
    for mode in "forward" "reverse"; do
        (
            OUT_FILE="${LOG_DIR}/dieharder/dieharder_${mode}.txt"
            FLAG=""
            [[ "${mode}" == "reverse" ]] && FLAG="--reverse"

            for i in {0..4}; do
                SEED="${SEEDS[$i]}"
                echo "  -> Dieharder [${mode}] ($((i+1))/5) Seed: ${SEED}"
                {
                    echo "================================================================"
                    echo "RUN $((i+1))/5 | MODE: ${mode} | SEED: ${SEED}"
                    echo "================================================================"
                    "${DIEHARDER_BIN}" "${SEED}" ${FLAG} | dieharder -a -g 200
                    echo "--- Explicit Test -d 17 (marsaglia_tsang_gcd) ---"
                    "${DIEHARDER_BIN}" "${SEED}" ${FLAG} | dieharder -d 17 -g 200
                    echo -e "\n"
                } >> "${OUT_FILE}" 2>&1
            done
        ) &
    done
    wait  # Wait for both forward and reverse background jobs to finish
fi

# ------------------------------------------------------------------------------
# Generate Quick Summary Report
# ------------------------------------------------------------------------------
SUMMARY_FILE="${LOG_DIR}/summary.txt"
echo -e "\nGenerating summary report at ${SUMMARY_FILE}..."
{
    echo "PRELIMINARY PRNG TEST SUMMARY (${TIMESTAMP})"
    echo "=========================================="
    
    if [[ -d "${LOG_DIR}/smallcrush" ]]; then
        echo -e "\n--- SmallCrush Summary (Failed/Suspicious p-values) ---"
        grep -E "(RUN |===|eps|1 - eps|[0-9]\.[0-9]+e-[0-9]+)" "${LOG_DIR}/smallcrush/"*.txt || echo "No failures logged."
    fi

    if [[ -d "${LOG_DIR}/practrand" ]]; then
        echo -e "\n--- PractRand Summary (Failure Thresholds) ---"
        grep -E "(RUN |===|length=|FAIL|very suspicious)" "${LOG_DIR}/practrand/"*.txt || echo "No failures logged."
    fi

    if [[ -d "${LOG_DIR}/dieharder" ]]; then
        echo -e "\n--- Dieharder Summary (FAILED & WEAK counts) ---"
        grep -E "(RUN |===|FAILED|WEAK)" "${LOG_DIR}/dieharder/"*.txt || echo "No failures logged."
    fi
} > "${SUMMARY_FILE}"

echo "Done! Review ${SUMMARY_FILE} for quick metrics or inspect ${LOG_DIR}/ for full logs."

