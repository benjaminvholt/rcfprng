#include "../src/rcf_prelim.h"
#include <iostream>
#include <iomanip>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <csignal>
#include <string>
#include <random>

// Include system headers to manage binary stream configuration
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

/*****************************************************************
Compile as:
g++ -std=c++17 -O3 -fno-associative-math -fno-signed-zeros -march=native -ffp-contract=off dieharder_pre.cpp -o dieharder_pre

Run all Dieharder tests:
./dieharder_pre | dieharder -a -g 200
./dieharder_pre 0x0a57843ec8d6a753 | dieharder -a -g 200
./dieharder_pre --reverse | dieharder -a -g 200

Run dab_bytedistrib test:
./dieharder_pre | dieharder -d 205 -g 200
./dieharder_pre --reverse | dieharder -d 205 -g 200

Run targeted parameter sensitivity probe (dab_bytedistrib):
./dieharder_pre 0x0a57843ec8d6a753 --sqrt-r 12345678 | dieharder -d 205 -g 200
./dieharder_pre 0x0a57843ec8d6a753 --sqrt-r 12345679 | dieharder -d 205 -g 200

Run marsaglia_tsang_gcd test:
./dieharder_pre | dieharder -d 17 -g 200
./dieharder_pre --reverse | dieharder -d 17 -g 200

Options:
  [seed]          Optional 64-bit seed (decimal or 0x hex; defaults to std::random_device)
  -r, --reverse   Bit-reverse each generated word before output
  --sqrt-r <N>    Override parameter r with sqrt(N) after seeding x0
  --r <val>       Override parameter r directly with <val> after seeding x0
*****************************************************************/

volatile std::sig_atomic_t keep_running = 1;

void handle_sigpipe(int) {
    keep_running = 0;
}

// Fast 32-bit bit reversal (MSB <-> LSB)
inline uint32_t reverse_bits32(uint32_t x) {
#if defined(__clang__) && __has_builtin(__builtin_bitreverse32)
    return __builtin_bitreverse32(x);
#else
    x = ((x & 0x55555555U) << 1) | ((x >> 1) & 0x55555555U);
    x = ((x & 0x33333333U) << 2) | ((x >> 2) & 0x33333333U);
    x = ((x & 0x0F0F0F0FU) << 4) | ((x >> 4) & 0x0F0F0F0FU);
    x = ((x & 0x00FF00FFU) << 8) | ((x >> 8) & 0x00FF00FFU);
    return (x << 16) | (x >> 16);
#endif
}

int main(int argc, char** argv)
{
    // Handle SIGPIPE gracefully when Dieharder finishes a test and closes stdin
    #ifndef _WIN32
    std::signal(SIGPIPE, handle_sigpipe);
    #endif

    // Decouple C++ streams from C stdio for faster throughput
    std::ios::sync_with_stdio(false);

    // Enforce strict binary output mode across standard terminal streams
    // This blocks Windows OS from converting 0x0A into 0x0D 0x0A
    #ifdef _WIN32
    _setmode(_fileno(stdout), _O_BINARY);
    #endif

    RCFPRNG_PRE prng;
    using RealType = decltype(prng.r);

    uint64_t seed = 0;
    bool has_seed = false;
    bool reverse_bits = false;
    bool has_custom_r = false;
    RealType custom_r = 0;
    std::string r_label;

    // Parse arguments in any order (seed, --reverse/-r, --sqrt-r <N>, --r <val>)
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--reverse" || arg == "-r") {
            reverse_bits = true;
        } else if (arg == "--sqrt-r" && i + 1 < argc) {
            long double val = std::strtold(argv[++i], nullptr);
            custom_r = std::sqrt(static_cast<RealType>(val));
            has_custom_r = true;
            r_label = "sqrt(" + std::string(argv[i]) + ")";
        } else if (arg == "--r" && i + 1 < argc) {
            custom_r = static_cast<RealType>(std::strtold(argv[++i], nullptr));
            has_custom_r = true;
            r_label = argv[i];
        } else {
            seed = static_cast<uint64_t>(std::strtoull(arg.c_str(), nullptr, 0));
            has_seed = true;
        }
    }

    // Default to a fallback 64-bit hardware seed if no seed was supplied
    if (!has_seed) {
        std::random_device rd;
        seed = (static_cast<uint64_t>(rd()) << 32) | static_cast<uint64_t>(rd());
        std::cerr << "Testing seed: 0x" << std::hex << std::setw(16) << std::setfill('0')
                  << seed << std::dec << " (" << seed << ")\n";
    }

    if (reverse_bits) {
        std::cerr << "Mode: Bit-reversed (LSB <-> MSB)\n";
    }

    // Initialize the generator engine with the 64-bit seed
    prng.seed_rcf(seed);

    // Apply optional parameter override for targeted sensitivity probes
    if (has_custom_r) {
        prng.r = custom_r;
        std::cerr << "Parameter override: r = " << r_label << " = "
                  << std::setprecision(17) << prng.r << "\n";
    }

    // 16 KB output buffer to maximize pipe throughput
    constexpr size_t BUFFER_WORDS = 4096;
    uint32_t buffer[BUFFER_WORDS];

    // High-performance streaming loop (exits cleanly when dieharder closes pipe)
    while (keep_running && std::cout.good())
    {
        if (reverse_bits) {
            for (size_t i = 0; i < BUFFER_WORDS; ++i) {
                buffer[i] = reverse_bits32(prng.rcf32());
            }
        } else {
            for (size_t i = 0; i < BUFFER_WORDS; ++i) {
                buffer[i] = prng.rcf32();
            }
        }
        std::cout.write(reinterpret_cast<const char*>(buffer), sizeof(buffer));
    }

    return 0;
}
