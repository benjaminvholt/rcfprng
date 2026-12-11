#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")"

# ==============================================================================
# Master Reproduction & Figure Generation Script
# By default, compiles and executes all C++ numerical simulations (~30-40 min)
# to regenerate every CSV dataset from scratch before rendering all publication
# graphics (.eps, .pdf, .tiff).
#
# Usage:
#   chmod +x generate_figures.sh
#   ./generate_figures.sh            # Full end-to-end simulation + figures (~30-40 min)
#   ./generate_figures.sh --from-csv # Fast mode: render figures from committed CSVs (<30s)
# ==============================================================================

FROM_CSV=0
for arg in "$@"; do
    case "$arg" in
        --from-csv|--fast)
            FROM_CSV=1
            ;;
        --help|-h)
            echo "Usage: $0 [--from-csv]"
            echo "  (default)   Compile and run all C++ simulations, then render all figures."
            echo "  --from-csv  Skip C++ simulations and render figures from existing CSVs."
            exit 0
            ;;
        *)
            echo "Error: Unknown option '$arg'. Use --help for usage." >&2
            exit 1
            ;;
    esac
done

CXX="${CXX:-g++}"
CXXFLAGS=(-std=c++17 -O3 -march=native -I../src)
LYAP_CXXFLAGS=(-std=c++17 -O2 -fno-fast-math -ffp-contract=off -frounding-math)
START_TIME=$SECONDS

if ! command -v Rscript >/dev/null 2>&1; then
    echo "Error: 'Rscript' is not installed or not in PATH." >&2
    exit 1
fi

run_cpp_dir() {
    local sh_script
    sh_script=$(find . -maxdepth 1 -name "*.sh" -type f | head -n 1)
    if [[ -n "$sh_script" ]]; then
        echo "  -> Executing $(basename "$sh_script")..."
        bash "$sh_script"
    else
        for cpp in *.cpp; do
            [[ -e "$cpp" ]] || continue
            local bin="./${cpp%.cpp}"
            echo "  -> Compiling and running $cpp..."
            rm -f "$bin"
            "${CXX}" "${CXXFLAGS[@]}" "$cpp" -o "$bin" -lpthread
            "$bin"
        done
    fi
}

echo "=================================================================="
if [[ "$FROM_CSV" -eq 1 ]]; then
    echo "Reproducing All Manuscript Figures from Committed CSV Datasets"
else
    echo "Running Full End-to-End Simulation & Figure Pipeline (~30-40 min)"
    echo "(Tip: Pass --from-csv to render plots from existing CSVs in <30s)"
fi
echo "=================================================================="

# 1. Lyapunov Exponent & Divergence Plots (lyapunov_code/)
echo -e "\n[1/4] Processing Lyapunov & divergence pipeline (lyapunov_code/)..."
(
    cd lyapunov_code
    if [[ "$FROM_CSV" -eq 0 ]]; then
        echo "  -> Compiling and running lyap_rcf.cpp..."
        rm -f ./lyap_rcf
        "${CXX}" "${LYAP_CXXFLAGS[@]}" lyap_rcf.cpp -o lyap_rcf -lpthread
        ./lyap_rcf

        echo "  -> Compiling and running lyap_rcf_2.cpp..."
        rm -f ./lyap_rcf_2
        "${CXX}" "${LYAP_CXXFLAGS[@]}" lyap_rcf_2.cpp -o lyap_rcf_2 -lpthread
        ./lyap_rcf_2
    fi
    Rscript lyap_rcf.R
    Rscript lyap_rcf_2.R
)

# 2. Raw Map Dynamics, Return Map, & Telemetry Plots (raw_map_dynamics/)
echo -e "\n[2/4] Processing raw-map dynamics & telemetry pipeline (raw_map_dynamics/)..."
(
    cd raw_map_dynamics
    if [[ "$FROM_CSV" -eq 0 ]] || [[ ! -f "stream_outputs.txt" ]]; then
        echo "  -> Compiling and running lag_one.cpp..."
        rm -f ./lag_one
        "${CXX}" "${CXXFLAGS[@]}" lag_one.cpp -o lag_one
        ./lag_one
    fi
    if [[ "$FROM_CSV" -eq 0 ]]; then
        echo "  -> Compiling and running telemetry.cpp..."
        rm -f ./telemetry
        "${CXX}" "${CXXFLAGS[@]}" telemetry.cpp -o telemetry -lpthread
        ./telemetry
    fi
    Rscript lag_one.R
    Rscript telemetry.R
)

# 3. Finite-Precision Scaling & Survival Plots (scaling_code/)
echo -e "\n[3/4] Processing scaling & survival pipeline (scaling_code/)..."
(
    cd scaling_code
    if [[ "$FROM_CSV" -eq 0 ]]; then
        run_cpp_dir
    fi
    Rscript scaling_filtered.R
    Rscript scaling_survival.R
)

# 4. Strict Avalanche & Bit Independence Heatmaps (sac_bic/)
echo -e "\n[4/4] Processing SAC & BIC pipeline (sac_bic/)..."
(
    cd sac_bic
    if [[ "$FROM_CSV" -eq 0 ]]; then
        run_cpp_dir
    fi
    Rscript sac_bic.R
)

ELAPSED=$(( SECONDS - START_TIME ))
echo -e "\n=================================================================="
echo "Done! All manuscript figures regenerated in $((ELAPSED / 60))m $((ELAPSED % 60))s."
echo "=================================================================="

