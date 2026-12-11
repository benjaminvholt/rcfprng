#include <benchmark/benchmark.h>
#include <random>
#include <cstdint>
#include <cstring>
#include "../src/rcf.h" 
#include "../src/rcf_decimal.h"

// ============================================================================
// 1. INLINE BASELINE: PCG64 (DXSM 128/64 Variant)
// ============================================================================
class MinimalPCG64 {
private:
    unsigned __int128 state;
    unsigned __int128 inc;
public:
    void seed(uint64_t initial_seed) {
        state = 0;
        inc = ((unsigned __int128)1442695040888963407ULL << 64) | 6364136223846793005ULL; 
        next_u64();
        state += initial_seed;
        next_u64();
    }

    uint64_t next_u64() {
        const uint64_t mul = 15750249268501108917ULL;
        unsigned __int128 old_state = state;
        state = old_state * mul + inc;
        
        uint64_t hi = (uint64_t)(old_state >> 64);
        uint64_t lo = (uint64_t)(old_state | 1);
        hi ^= hi >> 32;
        hi *= mul;
        hi ^= hi >> 48;
        hi *= lo;
        return hi;
    }
};

// ============================================================================
// 2. INLINE BASELINE: Xoshiro256** (v1.0 Reference Spec)
// ============================================================================
class MinimalXoshiro256SS {
private:
    uint64_t s[4]; 
    static inline uint64_t rotl(const uint64_t x, int k) {
        return (x << k) | (x >> (64 - k));
    }
public:
    void seed(uint64_t val) {
        uint64_t z = val;
        for (int i = 0; i < 4; ++i) {
            z += 0x9e3779b97f4a7c15ULL;
            uint64_t tmp = z;
            tmp = (tmp ^ (tmp >> 30)) * 0xbf58476d1ce4e5b9ULL;
            tmp = (tmp ^ (tmp >> 27)) * 0x94d049bb133111ebULL;
            s[i] = tmp ^ (tmp >> 31);
        }
    }

    uint64_t next_u64() {
        const uint64_t result = rotl(s[1] * 5, 7) * 9;
        const uint64_t t = s[1] << 17;
        s[2] ^= s[0];
        s[3] ^= s[1];
        s[1] ^= s[2];
        s[0] ^= s[3];
        s[2] ^= t;
        s[3] = rotl(s[3], 45);
        return result;
    }
};

// ============================================================================
// 3. INLINE BASELINE: 1D Logistic Chaotic Map (Safe from UB)
// ============================================================================
class ChaoticLogisticPRNG {
private:
    double x;
    const double r = 3.99999999999999; 
public:
    void seed(uint64_t val) {
        x = 0.1 + (static_cast<double>(val) / static_cast<double>(UINT64_MAX)) * 0.8;
    }

    uint64_t next_u64() {
        x = r * x * (1.0 - x);
        uint64_t result;
        std::memcpy(&result, &x, sizeof(result)); // Safe type punning
        return result;
    }
};

// ============================================================================
// 4. GOOGLE BENCHMARK EXECUTORS (Optimized Throughput Tracking)
// ============================================================================

static void BM_RCFPRNG_Throughput(benchmark::State& state) {
    RCFPRNG engine;
    engine.seed_rcf(0x9215316BF4E01E82ULL); 
    for (auto _ : state) {
        uint64_t output = engine.rcfi64();
        benchmark::DoNotOptimize(output);
    }
    state.SetBytesProcessed(state.iterations() * sizeof(uint64_t));
}
BENCHMARK(BM_RCFPRNG_Throughput);

static void BM_RCFPRNG_RAW_Throughput(benchmark::State& state) {
    RCFPRNG engine;
    engine.seed_rcf(0x9215316BF4E01E82ULL); 
    for (auto _ : state) {
        uint64_t output = engine.rcfi64_raw();
        benchmark::DoNotOptimize(output);
    }
    state.SetBytesProcessed(state.iterations() * sizeof(uint64_t));
}
BENCHMARK(BM_RCFPRNG_RAW_Throughput);

static void BM_RCFPRNG_0_Throughput(benchmark::State& state) {
    RCFPRNG_0 engine;
    engine.seed_rcf(0x9215316BF4E01E82ULL); 
    for (auto _ : state) {
        uint32_t output = engine.rcfi32();
        benchmark::DoNotOptimize(output);
    }
    state.SetBytesProcessed(state.iterations() * sizeof(uint32_t));
}
BENCHMARK(BM_RCFPRNG_0_Throughput);

static void BM_MT19937_64_Throughput(benchmark::State& state) {
    std::mt19937_64 engine;
    engine.seed(0x9215316BF4E01E82ULL);
    for (auto _ : state) {
        uint64_t output = engine();
        benchmark::DoNotOptimize(output);
    }
    state.SetBytesProcessed(state.iterations() * sizeof(uint64_t));
}
BENCHMARK(BM_MT19937_64_Throughput);

static void BM_PCG64_Throughput(benchmark::State& state) {
    MinimalPCG64 engine;
    engine.seed(0x9215316BF4E01E82ULL);
    for (auto _ : state) {
        uint64_t output = engine.next_u64();
        benchmark::DoNotOptimize(output);
    }
    state.SetBytesProcessed(state.iterations() * sizeof(uint64_t));
}
BENCHMARK(BM_PCG64_Throughput);

static void BM_Xoshiro256SS_Throughput(benchmark::State& state) {
    MinimalXoshiro256SS engine;
    engine.seed(0x9215316BF4E01E82ULL);
    for (auto _ : state) {
        uint64_t output = engine.next_u64();
        benchmark::DoNotOptimize(output);
    }
    state.SetBytesProcessed(state.iterations() * sizeof(uint64_t));
}
BENCHMARK(BM_Xoshiro256SS_Throughput);

static void BM_LogisticChaos_Throughput(benchmark::State& state) {
    ChaoticLogisticPRNG engine;
    engine.seed(0x9215316BF4E01E82ULL);
    for (auto _ : state) {
        uint64_t output = engine.next_u64();
        benchmark::DoNotOptimize(output);
    }
    state.SetBytesProcessed(state.iterations() * sizeof(uint64_t));
}
BENCHMARK(BM_LogisticChaos_Throughput);

BENCHMARK_MAIN();
