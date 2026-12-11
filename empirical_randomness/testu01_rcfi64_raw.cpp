#include <random>
#include <string>
#include <cstdio>
#include <cstdint>
#include <cstddef>
#include <iostream>
#include <cstdlib>
#include "../src/rcf.h" 

/*****************************************************************
Compile as:
g++ -std=c++17 -Wall -O3 testu01_rcfi64_raw.cpp -o testu01_rcfi64_raw -I/usr/include/testu01 -ltestu01 -lm

To run BigCrush with an explicit seed:
./testu01_rcfi64_raw -b 0xccb09db8137ce32

Run with live hardware entropy fallback:
./testu01_rcfi64_raw -b
*****************************************************************/

extern "C" {
    #include <testu01/gdef.h>
    #include <testu01/unif01.h>
    #include <testu01/bbattery.h>
    #include <testu01/swrite.h>
    #include <testu01/scomp.h>
}

const char* gen_name = "RCFPRNG";
RCFPRNG prng;

// Consumes a 64-bit word from core engine
uint64_t gen64() {
    return prng.rcfi64_raw();
}

// Bit Twiddling Hack: Reverses a 32-bit unsigned integer in parallel
inline uint32_t rev32(uint32_t v) {
    v = ((v >> 1) & 0x55555555) | ((v & 0x55555555) << 1);
    v = ((v >> 2) & 0x33333333) | ((v & 0x33333333) << 2);
    v = ((v >> 4) & 0x0F0F0F0F) | ((v & 0x0F0F0F0F) << 4);
    v = ((v >> 8) & 0x00FF00FF) | ((v & 0x00FF00FF) << 8);
    v = ( v >> 16             ) | ( v               << 16);
    return v;
}

inline uint32_t high32(uint64_t v) { return static_cast<uint32_t>(v >> 32); }
inline uint32_t low32(uint64_t v)  { return static_cast<uint32_t>(v); }

// Isolated channel generation targets
uint32_t gen32_high()     { return high32(gen64()); }
uint32_t gen32_high_rev() { return rev32(high32(gen64())); }
uint32_t gen32_low()      { return low32(gen64()); }
uint32_t gen32_low_rev()  { return rev32(low32(gen64())); }

void print_usage(const char* progname) {
    printf("Usage: %s [-s | -m | -b | -l] [-h] [-r] [seed]\n", progname);
    printf("Options:\n");
    printf("  -s : Run SmallCrush\n");
    printf("  -m : Run Crush (Default)\n");
    printf("  -b : Run BigCrush\n");
    printf("  -l : Run Linear Complexity testing\n");
    printf("  -h : Isolate Higher 32-bit channel (Defaults to Lower)\n");
    printf("  -r : Apply bit-reversal mapping to the stream\n");
    exit(1);
}

int main (int argc, char** argv) {
    const char* progname = argv[0];
    uint64_t run_seed = 0;
    bool seed_provided = false;

    // Default configuration toggles
    bool reverseBits = false;
    bool highBits = false;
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
            case 'h': highBits = true; break;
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
        // Parse hex (0x...) or decimal strings safely
        run_seed = std::strtoull(argv[arg_index], nullptr, 0);
        seed_provided = true;
    } else {
        // Fallback to random device generation if executed manually without arguments
        std::random_device rd;
        run_seed = (static_cast<uint64_t>(rd()) << 32) | rd();
    }

    // Initialize the core fixed-point PRNG engine
    prng.seed_rcf(run_seed);

    // Build descriptive test metadata block
    std::string genName = gen_name;
    genName += highBits ? " [High Channel]" : " [Low Channel]";
    if (reverseBits) genName += " [Bit-Reversed]";

    // CRITICAL: Log parameters IMMEDIATELY at startup for trace identification
    printf("====================================================\n");
    printf("TestU01 Simulation Harness Target: %s\n", genName.c_str());
    printf("Initialization Seed Vector: 0x%016llx (%llu)\n", 
           (unsigned long long)run_seed, (unsigned long long)run_seed);
    printf("Seeding Source: %s\n", seed_provided ? "Command-Line Parameter" : "Live Hardware Entropy");
    printf("====================================================\n");
    fflush(stdout);

    // Bind matching channel pointers directly to TestU01's API
    unif01_Gen* gen = unif01_CreateExternGenBits(
        const_cast<char*>(genName.c_str()),
        reverseBits ? (highBits ? gen32_high_rev : gen32_low_rev)
                    : (highBits ? gen32_high     : gen32_low)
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
