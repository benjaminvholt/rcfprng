#!/bin/bash

# =================================================================
# EXECUTION INSTRUCTIONS FOR REVIEWERS:
# 
# 1. Make the script executable:
#    chmod +x sac_bic.sh
# 
# 2. Run the script:
#    ./sac_bic.sh
# =================================================================

# Exit immediately if any command exits with a non-zero status
set -e

# Clear the terminal if running interactively
if [ -t 1 ]; then
    clear
fi

echo "================================================================="
echo "Bit-Level Analyses Pipeline"
echo "================================================================="
echo ""

# -----------------------------------------------------------------
# Strict Avalanche & Bit Independence Criteria (SAC / BIC)
# -----------------------------------------------------------------
echo "Processing SAC and BIC Metrics..."

echo "  -> Compiling sac_bic.cpp for Raw Fixed-Precision Map..."
g++ -O3 -std=c++17 sac_bic.cpp -o sac_bic

echo "  -> Running data matrices loops..."
./sac_bic

echo "  -> Executing Rscript for dual heatmap visualizations..."
Rscript sac_bic.R
echo "SAC/BIC processing complete."
echo ""

echo "================================================================="
echo "SAC/BIC analysis figures are fully generated."
echo "================================================================="

