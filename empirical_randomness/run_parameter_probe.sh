#!/usr/bin/env bash
set -euo pipefail

# ==============================================================================
# Targeted Parameter Sensitivity Probe (Dieharder dab_bytedistrib, -d 205)
# Compares r = sqrt(12345678) vs. r = sqrt(12345679) across all 10 fixed x0 seeds
# in both forward and bit-reversed orientations (40 runs total).
#
# Usage:
#   chmod +x run_parameter_probe.sh
#   ./run_parameter_probe.sh
# ==============================================================================

CXX="${CXX:-g++}"
FP_FLAGS=(-std=c++17 -O3 -fno-associative-math -fno-signed-zeros -march=native -ffp-contract=off)
DIEHARDER_BIN="./dieharder_pre"
OUT_DIR="prelim_logs/dieharder"
OUT_FILE="${OUT_DIR}/parameter_probe_dab_bytedistrib.txt"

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

# Unconditionally recompile dieharder_pre on every run
rm -f "${DIEHARDER_BIN}"
echo "Compiling ${DIEHARDER_BIN} from dieharder_pre.cpp..."
"${CXX}" "${FP_FLAGS[@]}" dieharder_pre.cpp -o "${DIEHARDER_BIN}"

mkdir -p "${OUT_DIR}"
: > "${OUT_FILE}"  # Truncate existing probe log cleanly

{
    echo "TARGETED PARAMETER PROBE: dab_bytedistrib (-d 205) [N=10 Seeds]"
    echo "Generated: $(date +"%Y-%m-%d %H:%M:%S")"
    echo "================================================================"

    for mode in "forward" "reverse"; do
        FLAG=""
        [[ "${mode}" == "reverse" ]] && FLAG="--reverse"

        for r_val in 12345678 12345679; do
            for i in "${!SEEDS[@]}"; do
                SEED="${SEEDS[$i]}"
                echo "================================================================"
                echo "PROBE ($((i+1))/10) | MODE: ${mode} | r = sqrt(${r_val}) | SEED: ${SEED}"
                echo "================================================================"
                "${DIEHARDER_BIN}" "${SEED}" ${FLAG} --sqrt-r "${r_val}" | dieharder -d 205 -g 200
                echo ""
            done
        done
    done
} 2>&1 | tee "${OUT_FILE}"

echo "Saved all 40 probe results to ${OUT_FILE}."

