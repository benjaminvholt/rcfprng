#include <random>
#include <string>
#include <cstdio>
#include <cstdint>
#include <cinttypes>
#include <cstddef>
#include <iostream>
#include <cstdlib>
#include "../src/rcf_decimal.h"

/*****************************************************************
Compile as:
g++ -std=c++17 -Wall -O3 -fno-associative-math -fno-signed-zeros -march=native -ffp-contract=off testu01_rcfi32_raw_decimal.cpp -o testu01_rcfi32_raw_decimal -I/usr/include/testu01 -ltestu01 -lm

To run BigCrush (forward-bit) with an explicit 64-bit seed:
./testu01_rcfi32_raw_decimal -b 0x090424b268d5f9cb

To run BigCrush (reverse-bit) with an explicit 64-bit seed:
./testu01_rcfi32_raw_decimal -b -r 0x92bd5214745feb7e

Run BigCrush (forward-bit) with live hardware entropy fallback:
./testu01_rcfi32_raw_decimal -b

Run BigCrush (reverse-bit) with live hardware entropy fallback:
./testu01_rcfi32_raw_decimal -b -r
*****************************************************************/

extern "C" {
    #include <testu01/gdef.h>
    #include <testu01/unif01.h>
    #include <testu01/bbattery.h>
    #include <testu01/swrite.h>
    #include <testu01/scomp.h>
}

const char* gen_name = "RCFPRNG_0";
RCFPRNG_0 prng;

// Bit Twiddling Hack: Reverses a 32-bit unsigned integer in parallel
inline uint32_t rev32(uint32_t v) {
    v = ((v >> 1) & 0x55555555U) | ((v & 0x55555555U) << 1);
    v = ((v >> 2) & 0x33333333U) | ((v & 0x33333333U) << 2);
    v = ((v >> 4) & 0x0F0F0F0FU) | ((v & 0x0F0F0F0FU) << 4);
    v = ((v >> 8) & 0x00FF00FFU) | ((v & 0x00FF00FFU) << 8);
    v = ( v >> 16              ) | ( v               << 16);
    return v;
}

// Native 32-bit generation targets
uint32_t gen32()     { return prng.rcfi32_raw(); }
uint32_t gen32_rev() { return rev32(prng.rcfi32_raw()); }

void print_usage(const char* progname) {
    printf("Usage: %s [-s | -m | -b | -l] [-v] [-r] [seed]\n", progname);
    printf("Options:\n");
    printf("  -s : Run SmallCrush\n");
    printf("  -m : Run Crush (Default)\n");
    printf("  -b : Run BigCrush\n");
    printf("  -l : Run Linear Complexity testing\n");
    printf("  -v : Enable verbose TestU01 output (swrite_Basic = TRUE)\n");
    printf("  -r : Apply bit-reversal mapping to the stream\n");
    exit(1);
}

int main(int argc, char** argv) {
    const char* progname = argv[0];
    uint64_t run_seed = 0;
    bool seed_provided = false;

    // Default configuration toggles
    bool reverseBits = false;
    bool testSmallCrush = false;
    bool testCrush = false;
    bool testBigCrush = false;
    bool testLinComp = false;

    // Parse flag options
    int arg_index = 1;
    while (arg_index < argc && argv[arg_index][0] == '-') {
        std::string flag = argv[arg_index];
        if (flag.length() != 2) print_usage(progname);

        switch (flag[1]) {
            case 'r': reverseBits = true; break;
            case 's': testSmallCrush = true; break;
            case 'm': testCrush = true; break;
            case 'b': testBigCrush = true; break;
            case 'l': testLinComp = true; break;
            case 'v': swrite_Basic = TRUE; break;
            default:  print_usage(progname);
        }
        arg_index++;
    }

    // Enforce default test battery if none specified
    if (!(testSmallCrush || testCrush || testBigCrush || testLinComp)) {
        testCrush = true;
    }

    // Seeding Strategy: Check if a seed argument was passed by user/script
    if (arg_index < argc) {
        // Parse hex (0x...) or decimal strings safely into a 64-bit unsigned int
        run_seed = static_cast<uint64_t>(std::strtoull(argv[arg_index], nullptr, 0));
        seed_provided = true;
    } else {
        // Fallback to random device generation if executed manually without arguments
        std::random_device rd;
        run_seed = (static_cast<uint64_t>(rd()) << 32) | static_cast<uint64_t>(rd());
    }

    // Initialize the core PRNG engine with the 64-bit seed
    prng.seed_rcf(run_seed);

    // Build descriptive test metadata block
    std::string genName = gen_name;
    genName += " [32-bit]";
    if (reverseBits) genName += " [Bit-Reversed]";

    // CRITICAL: Log parameters IMMEDIATELY at startup for trace identification
    printf("====================================================\n");
    printf("TestU01 Simulation Harness Target: %s\n", genName.c_str());
    printf("Initialization Seed Vector: 0x%016" PRIx64 " (%" PRIu64 ")\n", run_seed, run_seed);
    printf("Seeding Source: %s\n", seed_provided ? "Command-Line Parameter" : "Live Hardware Entropy");
    printf("====================================================\n");
    fflush(stdout);

    // Bind matching function pointer directly to TestU01's API
    unif01_Gen* gen = unif01_CreateExternGenBits(
        const_cast<char*>(genName.c_str()),
        reverseBits ? gen32_rev : gen32
    );

    // Execute targeted battery blocks
    if (testSmallCrush) { bbattery_SmallCrush(gen); fflush(stdout); }
    if (testCrush)      { bbattery_Crush(gen);      fflush(stdout); }
    if (testBigCrush)   { bbattery_BigCrush(gen);   fflush(stdout); }

    if (testLinComp) {
        scomp_Res* res = scomp_CreateRes();
        swrite_Basic = TRUE;
        for (int size : {250, 500, 1000, 5000, 25000, 50000, 75000}) {
            scomp_LinearComp(gen, res, 1, size, 0, 1);
        }
        scomp_DeleteRes(res);
        fflush(stdout);
    }

    // Clean up interface hooks cleanly
    unif01_DeleteExternGenBits(gen);
    printf("\n[Simulation Run Executed Successfully]\n");
    return 0;
}
