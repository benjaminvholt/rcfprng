#!/usr/bin/env bash

# Exit immediately if any command fails, an unset variable is used, or a pipe fails
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")"

CXX="${CXX:-g++}"
LYAP_CXXFLAGS=(-std=c++17 -O2 -fno-fast-math -ffp-contract=off -frounding-math)

# Verify required build and plotting tools are available
for cmd in "$CXX" Rscript; do
    if ! command -v "$cmd" >/dev/null 2>&1; then
        echo "[-] Error: Required command '$cmd' is not installed or not in PATH." >&2
        exit 1
    fi
done

# --- Pipeline 1: First-Order Map (lyap_rcf) ---

CPP_SRC="lyap_rcf.cpp"
EXECUTABLE="./lyap_rcf"
R_SCRIPT="lyap_rcf.R"
CSV_FILES=("data_fig1.csv" "data_fig2.csv" "data_fig3.csv" "data_fig4.csv")

echo "========================================================="
echo "[1/3] Compiling ${CPP_SRC}..."
echo "========================================================="
"${CXX}" "${LYAP_CXXFLAGS[@]}" -pthread "${CPP_SRC}" -o "${EXECUTABLE}"

echo ""
echo "========================================================="
echo "[2/3] Running Lyapunov exponent simulation (4 configs)..."
echo "========================================================="
"${EXECUTABLE}"

# Verify all 4 CSV files were generated before launching R
for csv in "${CSV_FILES[@]}"; do
    if [[ ! -f "$csv" ]]; then
        echo "[-] Error: Expected output file '${csv}' was not found." >&2
        exit 1
    fi
done

echo ""
echo "========================================================="
echo "[3/3] Generating 4 vector/raster figures via Rscript..."
echo "========================================================="
Rscript "${R_SCRIPT}"

echo ""
echo "========================================================="
echo "[+] Pipeline 1 complete! Generated fig1a, fig1b, fig1c, and fig9 (.eps, .pdf, .tiff)."
echo "========================================================="

# --- Pipeline 2: Second-Order Map (lyap_rcf_2) ---

CPP_SRC_2="lyap_rcf_2.cpp"
EXECUTABLE_2="./lyap_rcf_2"
R_SCRIPT_2="lyap_rcf_2.R"
CSV_FILE_2="lyapunov_results.csv"

echo ""
echo "========================================================="
echo "[1/3] Compiling ${CPP_SRC_2}..."
echo "========================================================="
"${CXX}" "${LYAP_CXXFLAGS[@]}" -pthread "${CPP_SRC_2}" -o "${EXECUTABLE_2}"

echo ""
echo "========================================================="
echo "[2/3] Running ${EXECUTABLE_2}..."
echo "========================================================="
"${EXECUTABLE_2}"

# Verify CSV output was generated before launching R
if [[ ! -f "${CSV_FILE_2}" ]]; then
    echo "[-] Error: Expected output file '${CSV_FILE_2}' was not found." >&2
    exit 1
fi

echo ""
echo "========================================================="
echo "[3/3] Generating figures via ${R_SCRIPT_2}..."
echo "========================================================="
Rscript "${R_SCRIPT_2}"

echo ""
echo "========================================================="
echo "[+] Pipeline 2 complete! Generated fig_lyapunov_map (.eps, .pdf, .tiff)." 
echo "========================================================="

