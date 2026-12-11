#!/usr/bin/env bash

# Define formatting colors for publication pipeline feedback
GREEN='\033[0;32m'
RED='\033[0;31m'
BLUE='\033[0;34m'
NC='\033[0m' # No Color

echo -e "${BLUE}====================================================================${NC}"
echo -e "${BLUE}        DUAL CHARACTERIZATION PIPELINE RUNNER           ${NC}"
echo -e "${BLUE}====================================================================${NC}\n"

# ============================================================================
# PHASE 1: GLOBAL MACRO-DYNAMICS (SURVIVAL ANALYSIS)
# ============================================================================
echo -e "${BLUE}[PHASE 1] Analyzing Global Unperturbed Survival Lifetimes...${NC}"

echo "  -> Compiling scaling_survival.cpp..."
if g++ -O3 -std=c++17 scaling_survival.cpp -o scaling_survival -pthread; then
    echo -e "  [${GREEN}SUCCESS${NC}] Compilation complete."
else
    echo -e "  [${RED}ERROR${NC}] g++ compilation failed for scaling_survival.cpp."
    exit 1
fi

echo "  -> Running survival simulation (Up to 24-bit window)..."
if ./scaling_survival; then
    echo -e "  [${GREEN}SUCCESS${NC}] Survival binary finished executing."
else
    echo -e "  [${RED}ERROR${NC}] Survival execution crashed or encountered an unhandled exception."
    exit 1
fi

echo "  -> Generating Phase 1 visualization and terminal regression..."
if [ -f "survival_scaling_data.csv" ]; then
    if Rscript scaling_survival.R; then
        echo -e "  [${GREEN}SUCCESS${NC}] Phase 1 visualization pipeline complete.\n"
    else
        echo -e "  [${RED}ERROR${NC}] 'scaling_survival.R' failed during execution."
        exit 1
    fi
else
    echo -e "  [${RED}ERROR${NC}] 'survival_scaling_data.csv' was not found. Check the C++ output definitions."
    exit 1
fi

# ============================================================================
# PHASE 2: INTERNAL BACKBONE TOPOLOGY (FILTERED ORBIT ANALYSIS)
# ============================================================================
echo -e "${BLUE}[PHASE 2] Analyzing Filtered Periodic Backbones (RMT Scaling)...${NC}"

echo "  -> Compiling scaling_filtered.cpp..."
if g++ -O3 -std=c++17 scaling_filtered.cpp -o scaling_filtered -pthread; then
    echo -e "  [${GREEN}SUCCESS${NC}] Compilation complete."
else
    echo -e "  [${RED}ERROR${NC}] g++ compilation failed for scaling_filtered.cpp."
    exit 1
fi

echo "  -> Running filtered cycle simulation..."
if ./scaling_filtered; then
    echo -e "  [${GREEN}SUCCESS${NC}] Filtered orbit binary finished executing."
else
    echo -e "  [${RED}ERROR${NC}] Filtered binary crashed. Verify state comparison bounds."
    exit 1
fi

echo "  -> Generating Phase 2 visualization and terminal regression..."
if [ -f "filtered_scaling_data.csv" ]; then
    if Rscript scaling_filtered.R; then
        echo -e "  [${GREEN}SUCCESS${NC}] Phase 2 visualization pipeline complete.\n"
    else
        echo -e "  [${RED}ERROR${NC}] 'scaling_filtered.R' failed during execution."
        exit 1
    fi
else
    echo -e "  [${RED}ERROR${NC}] 'filtered_scaling_data.csv' not found. Check scaling_filtered.cpp configurations."
    exit 1
fi

echo -e "${BLUE}====================================================================${NC}"
echo -e "${GREEN}SUCCESS: Complete Dual-Characterization Pipeline Executed Safely.${NC}"
echo -e "${BLUE}====================================================================${NC}"

