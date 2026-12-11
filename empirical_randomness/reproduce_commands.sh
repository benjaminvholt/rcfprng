#!/usr/bin/env bash
# ==============================================================================
# WARNING: Do NOT execute this entire file sequentially (total CPU time > weeks).
# Compile the specific binary of interest, then copy-paste individual run lines.
# (For the discarded preliminary baseline runs, see run_prelim_analyses.sh.)
#
# NOTE ON FLOATING-POINT FLAGS (Stages 1 & 2):
#   -fno-associative-math, -fno-signed-zeros, and -ffp-contract=off are required
#   to prevent FMA contraction and algebraic reassociation from altering the
#   chaotic trajectory and empirical bit stream.
#
# (Adjust -I / -L flags on TestU01 compilation lines if installed in a custom path.)
# ==============================================================================

echo "This file is a copy-paste command catalog (88 runs). Open it and run individual lines rather than executing the entire file." && exit 0



# ==============================================================================
# 1. RAW FLOATING-POINT RCF MAP SCALED TO 32-BIT UNSIGNED INTS
# ==============================================================================

# --- TestU01 BigCrush (4 Seeds) ---
# Build:
g++ -std=c++17 -O3 -fno-associative-math -fno-signed-zeros -march=native -ffp-contract=off testu01_rcfi32_raw_decimal.cpp -o testu01_rcfi32_raw_decimal -I/usr/include/testu01 -ltestu01 -lm

# Forward-bit Runs
./testu01_rcfi32_raw_decimal -b 0x090424b268d5f9cb
./testu01_rcfi32_raw_decimal -b 0x9329472268a1588d

# Reverse-bit Runs
./testu01_rcfi32_raw_decimal -b -r 0x92bd5214745feb7e
./testu01_rcfi32_raw_decimal -b -r 0x4e5c25f375e1ae56


# --- PractRand (4 Seeds) ---
# Build:
g++ -std=c++17 -O3 -fno-associative-math -fno-signed-zeros -march=native -ffp-contract=off practrand_rcfi32_raw_decimal.cpp -o practrand_rcfi32_raw_decimal

# Forward-bit Runs (Note: Fails FPF/16:cross at 4 GB and 8 GB)
./practrand_rcfi32_raw_decimal 0x0a57843ec8d6a753 | ./RNG_test stdin32 -tlmax 2TB
./practrand_rcfi32_raw_decimal 0xa199fdbef431b39b | ./RNG_test stdin32 -tlmax 2TB

# Reverse-bit Runs (Passes to 2 TB)
./practrand_rcfi32_raw_decimal 0x59b62d1abd71a9f5 --reverse | ./RNG_test stdin32 -tlmax 2TB
./practrand_rcfi32_raw_decimal 0x4d88fc656505ed69 --reverse | ./RNG_test stdin32 -tlmax 2TB


# ==============================================================================
# 2. WEYL-PERTURBED FLOATING-POINT RCF MAP SCALED TO 32-BIT INTS
# ==============================================================================

# --- TestU01 BigCrush (4 Seeds) ---
# Build:
g++ -std=c++17 -O3 -fno-associative-math -fno-signed-zeros -march=native -ffp-contract=off testu01_rcfi32_weyl_decimal.cpp -o testu01_rcfi32_weyl_decimal -I/usr/include/testu01 -ltestu01 -lm

# Forward-bit Runs
./testu01_rcfi32_weyl_decimal -b 0xeb1751b1583652fc
./testu01_rcfi32_weyl_decimal -b 0x396e3c2d103025c1

# Reverse-bit Runs
./testu01_rcfi32_weyl_decimal -b -r 0x7f115d47eaa0590a
./testu01_rcfi32_weyl_decimal -b -r 0x4f120826c70edc96


# --- PractRand (4 Seeds) ---
# Build:
g++ -std=c++17 -O3 -fno-associative-math -fno-signed-zeros -march=native -ffp-contract=off practrand_rcfi32_weyl_decimal.cpp -o practrand_rcfi32_weyl_decimal

# Forward-bit Runs (Passes to 2 TB)
./practrand_rcfi32_weyl_decimal 0xd99c8227b7c82757 | ./RNG_test stdin32 -tlmax 2TB
./practrand_rcfi32_weyl_decimal 0x77df6a852d0a0597 | ./RNG_test stdin32 -tlmax 2TB

# Reverse-bit Runs (Passes to 2 TB)
./practrand_rcfi32_weyl_decimal 0xaa31be2a98c7f149 --reverse | ./RNG_test stdin32 -tlmax 2TB
./practrand_rcfi32_weyl_decimal 0x0c4346c4a20c854b --reverse | ./RNG_test stdin32 -tlmax 2TB


# ==============================================================================
# 3. RAW 64-BIT FIXED-PRECISION RCF MAP
# ==============================================================================

# --- PractRand (4 Seeds) ---
# Build:
g++ -std=c++17 -Wall -O3 practrand_rcfi64_raw.cpp -o practrand_rcfi64_raw

# Forward-bit Runs (Passes to 2 TB)
./practrand_rcfi64_raw 0x7e3e2395de0cf4e9 | ./RNG_test stdin64 -tlmax 2TB
./practrand_rcfi64_raw 0xfacb7525f6a807d1 | ./RNG_test stdin64 -tlmax 2TB

# Reverse-bit Runs (Passes to 2 TB)
./practrand_rcfi64_raw 0xdc69cc10a8cff800 --reverse | ./RNG_test stdin64 -tlmax 2TB
./practrand_rcfi64_raw 0xc57d8f3791509ee2 --reverse | ./RNG_test stdin64 -tlmax 2TB


# --- TestU01 BigCrush (8 Seeds) ---
# Build:
g++ -std=c++17 -Wall -O3 testu01_rcfi64_raw.cpp -o testu01_rcfi64_raw -I/usr/include/testu01 -ltestu01 -lm

# Low Forward 32-bit Runs
./testu01_rcfi64_raw -b 0x9a50073191becb79
./testu01_rcfi64_raw -b 0x416491b6d6491d58

# Low Reverse 32-bit Runs
./testu01_rcfi64_raw -b -r 0x4841c3d010e9f8f8
./testu01_rcfi64_raw -b -r 0x95f61e6c34f4b498

# High Forward 32-bit Runs
./testu01_rcfi64_raw -b -h 0xa8b1f0770aa06206
./testu01_rcfi64_raw -b -h 0x2b635bedbf356404

# High Reverse 32-bit Runs
./testu01_rcfi64_raw -b -r -h 0xd8068565db26d86c
./testu01_rcfi64_raw -b -r -h 0xed4d5959b1e8f2e8


# ==============================================================================
# 4. DEPLOYABLE RCF GENERATOR WITH WEYL PERTURBATION
# ==============================================================================

# --- TestU01 BigCrush Evaluation Matrix (40 Seeds) ---
# Build:
g++ -std=c++17 -Wall -O3 testu01_rcfi64.cpp -o testu01_rcfi64 -I/usr/include/testu01 -ltestu01 -lm

# Lower 32-bit Sub-Stream Runs (1-10)
./testu01_rcfi64 -b 0xccb09db8137ce32
./testu01_rcfi64 -b 0x4f648bbff324ab82
./testu01_rcfi64 -b 0x10f2c6c706232bc0
./testu01_rcfi64 -b 0x55703239909605c0
./testu01_rcfi64 -b 0x7b78470397769cf0
./testu01_rcfi64 -b 0x7ca8adfb8bb102c4
./testu01_rcfi64 -b 0x74fbae4bd4eac56d
./testu01_rcfi64 -b 0xfcc525e2d357f219
./testu01_rcfi64 -b 0x1aef599c148f7f74
./testu01_rcfi64 -b 0xc7dc56544953a9f0

# Upper 32-bit Sub-Stream Runs (1-10)
./testu01_rcfi64 -b -h 0xb836088e950be24b
./testu01_rcfi64 -b -h 0x221e18caac8970f6
./testu01_rcfi64 -b -h 0xf927ed4c2e86c8ef
./testu01_rcfi64 -b -h 0xec552dc6f5633759
./testu01_rcfi64 -b -h 0x5dfc369cd2b013
./testu01_rcfi64 -b -h 0xf348dffa55f9e36e
./testu01_rcfi64 -b -h 0xe9e78e41f8fd92a7
./testu01_rcfi64 -b -h 0x862d1028da3da95f
./testu01_rcfi64 -b -h 0x5fb58663affc135
./testu01_rcfi64 -b -h 0xd68448bba08afde1

# Lower-Reversed 32-bit Sub-Stream Runs (1-10)
./testu01_rcfi64 -b -r 0x6ce1481d69ccb823
./testu01_rcfi64 -b -r 0x9d85da0360cc5296
./testu01_rcfi64 -b -r 0xf3169075d9e35942
./testu01_rcfi64 -b -r 0xbd2de48ca773fc26
./testu01_rcfi64 -b -r 0xe58f86796d446cda
./testu01_rcfi64 -b -r 0x5352bd177d8ad6e2
./testu01_rcfi64 -b -r 0x3e34772da7da9825
./testu01_rcfi64 -b -r 0x9a1728e51ad4676e
./testu01_rcfi64 -b -r 0x74f8e71241885e3d
./testu01_rcfi64 -b -r 0xa0d45041dfb26c0

# Upper-Reversed 32-bit Sub-Stream Runs (1-10)
./testu01_rcfi64 -b -h -r 0x213f98161a88ea5f
./testu01_rcfi64 -b -h -r 0xfbd86b3524d9838d
./testu01_rcfi64 -b -h -r 0x6c31e88b4268faf6
./testu01_rcfi64 -b -h -r 0x57dd3b0a46be360
./testu01_rcfi64 -b -h -r 0x65ea90107b281373
./testu01_rcfi64 -b -h -r 0x63f6f6241ff18096
./testu01_rcfi64 -b -h -r 0xdbbe74f2c21c030b
./testu01_rcfi64 -b -h -r 0xdb39502158f12878
./testu01_rcfi64 -b -h -r 0xbaa8c453c9bec90f
./testu01_rcfi64 -b -h -r 0x8b4d059b93a9c7a2


# --- PractRand Breadth & Depth Matrix (20 Seeds) ---
# Build:
g++ -std=c++17 -Wall -O3 practrand_rcfi64.cpp -o practrand_rcfi64

# Forward Stream: 32 TB Depth Baseline (Continuity Run)
./practrand_rcfi64 0xfe2f18af412be0fb | ./RNG_test stdin64 -tlmax 32TB

# Forward Stream: 2 TB Breadth Runs (Runs 2-10)
./practrand_rcfi64 0x4344d00146684552 | ./RNG_test stdin64 -tlmax 2TB
./practrand_rcfi64 0xcab513713230ed5  | ./RNG_test stdin64 -tlmax 2TB
./practrand_rcfi64 0x61584d78888aad24 | ./RNG_test stdin64 -tlmax 2TB
./practrand_rcfi64 0x3b068b886a1f9bf3 | ./RNG_test stdin64 -tlmax 2TB
./practrand_rcfi64 0x887ab76b700dde02 | ./RNG_test stdin64 -tlmax 2TB
./practrand_rcfi64 0x92094dcececc1079 | ./RNG_test stdin64 -tlmax 2TB
./practrand_rcfi64 0xb5b10419bf131688 | ./RNG_test stdin64 -tlmax 2TB
./practrand_rcfi64 0xf13e10fa6c0350cf | ./RNG_test stdin64 -tlmax 2TB
./practrand_rcfi64 0x9a4c148ade62e26e | ./RNG_test stdin64 -tlmax 2TB

# Reverse Stream: 32 TB Depth Baseline (Continuity Run)
./practrand_rcfi64 0x94a5f08f1d639eed --reverse | ./RNG_test stdin64 -tlmax 32TB

# Reverse Stream: 2 TB Breadth Runs (Runs 2-10)
./practrand_rcfi64 0xd20498eda0bea750 --reverse | ./RNG_test stdin64 -tlmax 2TB
./practrand_rcfi64 0x28f4b1582a2f913d --reverse | ./RNG_test stdin64 -tlmax 2TB
./practrand_rcfi64 0xe1bad7ee5073ca92 --reverse | ./RNG_test stdin64 -tlmax 2TB
./practrand_rcfi64 0xf7f6fd70ba5c1d38 --reverse | ./RNG_test stdin64 -tlmax 2TB
./practrand_rcfi64 0x8273d45edc0182e6 --reverse | ./RNG_test stdin64 -tlmax 2TB
./practrand_rcfi64 0xc4da9335ec5c1db4 --reverse | ./RNG_test stdin64 -tlmax 2TB
./practrand_rcfi64 0x3914a1e417bfb497 --reverse | ./RNG_test stdin64 -tlmax 2TB
./practrand_rcfi64 0x83d15fc2aa39d7f6 --reverse | ./RNG_test stdin64 -tlmax 2TB
./practrand_rcfi64 0x8850b21cb2ee5aaa --reverse | ./RNG_test stdin64 -tlmax 2TB

