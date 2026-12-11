#include "../src/rcf_decimal.h"
#include <iostream>
#include <iomanip>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <random>

// Include system headers to manage binary stream configuration
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

/*****************************************************************
Compile as:
g++ -std=c++17 -O3 -fno-associative-math -fno-signed-zeros -march=native -ffp-contract=off practrand_rcfi32_raw_decimal.cpp -o practrand_rcfi32_raw_decimal

Run normal output with an explicit 64-bit seed:
./practrand_rcfi32_raw_decimal 0x0a57843ec8d6a753 | ./RNG_test stdin32

Run bit-reversed output with an explicit 64-bit seed:
./practrand_rcfi32_raw_decimal 0x59b62d1abd71a9f5 --reverse | ./RNG_test stdin32

Run normal output with hardware entropy fallback:
./practrand_rcfi32_raw_decimal | ./RNG_test stdin32

Run bit-reversed output with hardware entropy fallback:
./practrand_rcfi32_raw_decimal --reverse | ./RNG_test stdin32
*****************************************************************/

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
    // Decouple C++ streams from C stdio for faster throughput
    std::ios::sync_with_stdio(false);

    // Enforce strict binary output mode across standard terminal streams
    // This blocks Windows OS from converting 0x0A into 0x0D 0x0A
    #ifdef _WIN32
    _setmode(_fileno(stdout), _O_BINARY);
    #endif

    RCFPRNG_0 prng;
    uint64_t seed = 0;
    bool has_seed = false;
    bool reverse_bits = false;

    // Parse arguments in any order (seed and/or --reverse / -r)
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--reverse" || arg == "-r") {
            reverse_bits = true;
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

    // 16 KB output buffer to maximize pipe throughput
    constexpr size_t BUFFER_WORDS = 4096;
    uint32_t buffer[BUFFER_WORDS];

    // High-performance streaming loop (exits cleanly when RNG_test closes pipe)
    while (std::cout.good())
    {
        if (reverse_bits) {
            for (size_t i = 0; i < BUFFER_WORDS; ++i) {
                buffer[i] = reverse_bits32(prng.rcfi32_raw());
            }
        } else {
            for (size_t i = 0; i < BUFFER_WORDS; ++i) {
                buffer[i] = prng.rcfi32_raw();
            }
        }
        std::cout.write(reinterpret_cast<const char*>(buffer), sizeof(buffer));
    }

    return 0;
}
