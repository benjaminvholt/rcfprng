#!/bin/bash

# =================================================================
# EXECUTION INSTRUCTIONS FOR REVIEWERS:
# 
# 1. Make the script executable:
#    chmod +x raw_map_dynamics.sh
# 
# 2. Run the script:
#    ./raw_map_dynamics.sh
# =================================================================

# Exit immediately if any command exits with a non-zero status
set -e

# Clear the terminal if running interactively
if [ -t 1 ]; then
    clear
fi

echo "================================================================="
echo "Section V C (Chaotic Dynamics) Pipeline"
echo "================================================================="
echo ""

# -----------------------------------------------------------------
# Block 1: Return Map
# -----------------------------------------------------------------
echo "[1/2] Processing return map data..."
echo "  -> Compiling lag_one.cpp with native hardware optimizations..."
g++ -O3 -std=c++17 -march=native -I../src lag_one.cpp -o lag_one

echo "  -> Running lag-1 simulation..."
./lag_one

echo "  -> Executing Rscript for return map visualization..."
Rscript lag_one.R
echo "Processing complete."
echo ""

# -----------------------------------------------------------------
# Block 2: Bit-Level Telemetry
# -----------------------------------------------------------------
echo "[2/2] Processing Bit-Level Telemetry..."
echo "  -> Compiling telemetry.cpp using C++17 and pthread flags..."
g++ -O3 -std=c++17 -I../src telemetry.cpp -o telemetry -lpthread

echo "  -> Running multi-threaded telemetry data collection..."
./telemetry

echo "  -> Executing Rscript for telemetry visualizations..."
Rscript telemetry.R
echo "Bit-level telemetry processing complete."
echo ""

echo "================================================================="
echo "Pipeline complete. Figures are generated."
echo "================================================================="

