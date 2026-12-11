#include "../src/rcf.h"
#include <iostream>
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
g++ -O3 practrand_rcfi64_raw.cpp -o practrand_rcfi64_raw

Run normal output with an explicit seed:
./practrand_rcfi64_raw 0xfe2f18af412be0fb | ./RNG_test stdin64

Run bit-reversed output with an explicit seed:
./practrand_rcfi64_raw 0xfe2f18af412be0fb --reverse | ./RNG_test stdin64

Run normal output with live hardware entropy fallback:
./practrand_rcfi64_raw | ./RNG_test stdin64

Run bit-reversed output with live hardware entropy fallback:
./practrand_rcfi64_raw --reverse | ./RNG_test stdin64
*****************************************************************/

// Fast 64-bit bit reversal (MSB <-> LSB)
inline uint64_t reverse_bits64(uint64_t x) {
#if defined(__clang__) && __has_builtin(__builtin_bitreverse64)
    return __builtin_bitreverse64(x);
#else
    x = ((x & 0x5555555555555555ULL) << 1)  | ((x >> 1)  & 0x5555555555555555ULL);
    x = ((x & 0x3333333333333333ULL) << 2)  | ((x >> 2)  & 0x3333333333333333ULL);
    x = ((x & 0x0F0F0F0F0F0F0F0FULL) << 4)  | ((x >> 4)  & 0x0F0F0F0F0F0F0F0FULL);
    x = ((x & 0x00FF00FF00FF00FFULL) << 8)  | ((x >> 8)  & 0x00FF00FF00FF00FFULL);
    x = ((x & 0x0000FFFF0000FFFFULL) << 16) | ((x >> 16) & 0x0000FFFF0000FFFFULL);
    return (x << 32) | (x >> 32);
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

    RCFPRNG prng;
    uint64_t seed = 0;
    bool has_seed = false;
    bool reverse_bits = false;

    // Parse arguments in any order (seed and/or --reverse / -r)
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--reverse" || arg == "-r") {
            reverse_bits = true;
        } else {
            seed = std::strtoull(arg.c_str(), nullptr, 0);
            has_seed = true;
        }
    }

    // Default to a fallback hardware seed if no seed was supplied
    if (!has_seed) {
        std::random_device rd;
        seed = (static_cast<uint64_t>(rd()) << 32) | rd();
        std::cerr << "Testing seed: 0x" << std::hex << seed << std::dec << "\n";
    }

    if (reverse_bits) {
        std::cerr << "Mode: Bit-reversed 64-bit (LSB <-> MSB)\n";
    }

    // Initialize the generator engine
    prng.seed_rcf(seed);

    // 32 KB output buffer (4096 x 64-bit words) to maximize pipe throughput
    constexpr size_t BUFFER_WORDS = 4096;
    uint64_t buffer[BUFFER_WORDS];

    // High-performance streaming loop (exits cleanly when RNG_test closes pipe)
    while (std::cout.good())
    {
        if (reverse_bits) {
            for (size_t i = 0; i < BUFFER_WORDS; ++i) {
                buffer[i] = reverse_bits64(prng.rcfi64_raw());
            }
        } else {
            for (size_t i = 0; i < BUFFER_WORDS; ++i) {
                buffer[i] = prng.rcfi64_raw();
            }
        }
        std::cout.write(reinterpret_cast<const char*>(buffer), sizeof(buffer));
    }

    return 0;
}
