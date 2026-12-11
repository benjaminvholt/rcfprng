#include <iostream>
#include <vector>
#include <fstream>
#include <cmath>
#include <random>
#include <cstdint>
#include <thread>
#include <atomic>
#include <algorithm>
#include "../src/rcf.h"

struct CycleResult {
    double average;
    double std_dev;
    int valid_cycles;
    int total_attempts;
};

inline void step_b_bit_map(RCFPRNG& prng, uint64_t bit_mask) {
    prng.rcfi64_raw();
    prng.x0 &= bit_mask;
    prng.x1 &= bit_mask;
}

// Evaluates a single attempt deterministically using a per-attempt mt19937_64
double evaluate_attempt(uint64_t base_seed, int attempt_idx, uint64_t bit_mask, uint64_t max_steps) {
    std::mt19937_64 attempt_rng(base_seed + static_cast<uint64_t>(attempt_idx) * 0x9e3779b97f4a7c15ULL);
    RCFPRNG prng;

    do {
        prng.seed_rcf(attempt_rng());
        prng.x0 &= bit_mask;
        prng.x1 &= bit_mask;
    } while (prng.x0 == 0 || prng.x1 == 0);

    // Brent's cycle detection
    uint64_t power = 1, lam = 1;
    uint64_t tort_x0 = prng.x0, tort_x1 = prng.x1;
    uint64_t steps = 0;
    bool cycle_detected = false;

    while (prng.x0 != 0 && prng.x1 != 0 && steps < max_steps) {
        if (power == lam) {
            tort_x0 = prng.x0;
            tort_x1 = prng.x1;
            power *= 2;
            lam = 0;
        }
        step_b_bit_map(prng, bit_mask);
        steps++;
        lam++;

        if (prng.x0 == tort_x0 && prng.x1 == tort_x1) {
            cycle_detected = true;
            break;
        }
    }

    // Return cycle length if valid, or -1.0 if absorbed/timed out
    if (cycle_detected && prng.x0 != 0 && prng.x1 != 0) {
        return static_cast<double>(lam);
    }
    return -1.0;
}

CycleResult estimate_orbit_metrics(int bits, int target_cycles, uint64_t base_seed) {
    uint64_t bit_mask = (bits == 64) ? 0xFFFFFFFFFFFFFFFFULL : ((1ULL << bits) - 1);
    uint64_t max_steps = (bits >= 24) ? 50000000ULL : (1ULL << (2 * bits));
    int max_attempts = target_cycles * 100;

    std::vector<double> valid_lengths;
    valid_lengths.reserve(target_cycles);

    unsigned int num_threads = std::max(1u, std::thread::hardware_concurrency());
    int current_attempt = 0;

    // Process attempts in parallel batches, then harvest results in strict sequential order
    while (static_cast<int>(valid_lengths.size()) < target_cycles && current_attempt < max_attempts) {
        int remaining_cycles = target_cycles - static_cast<int>(valid_lengths.size());
        int batch_size = std::min(max_attempts - current_attempt, std::max(remaining_cycles, static_cast<int>(num_threads * 4)));

        std::vector<double> batch_results(batch_size, -1.0);
        std::atomic<int> batch_cursor{0};
        std::vector<std::thread> workers;

        for (unsigned int t = 0; t < num_threads; ++t) {
            workers.emplace_back([&]() {
                while (true) {
                    int i = batch_cursor.fetch_add(1, std::memory_order_relaxed);
                    if (i >= batch_size) break;
                    batch_results[i] = evaluate_attempt(base_seed, current_attempt + i, bit_mask, max_steps);
                }
            });
        }

        for (auto& w : workers) w.join();

        // Collect valid cycles in exact attempt order until target_cycles is reached
        for (int i = 0; i < batch_size; ++i) {
            current_attempt++;
            if (batch_results[i] > 0.0) {
                valid_lengths.push_back(batch_results[i]);
                if (static_cast<int>(valid_lengths.size()) == target_cycles) {
                    break;
                }
            }
        }
    }

    int n_valid = static_cast<int>(valid_lengths.size());
    if (n_valid == 0) {
        return {0.0, 0.0, 0, current_attempt};
    }

    double sum = 0.0;
    for (double val : valid_lengths) sum += val;
    double mean = sum / static_cast<double>(n_valid);

    double variance_sum = 0.0;
    for (double val : valid_lengths) variance_sum += (val - mean) * (val - mean);
    double std_dev = (n_valid > 1) ? std::sqrt(variance_sum / static_cast<double>(n_valid - 1)) : 0.0;

    return {mean, std_dev, n_valid, current_attempt};
}

int main() {
    uint64_t master_seed = 0x9215316bf4e01e82ULL;

    std::ofstream csv_file("filtered_scaling_data.csv");
    if (!csv_file.is_open()) return 1;

    csv_file << "BitWidth,AvgCycleLength,StdDev,ValidCycles,TotalAttempts\n";
    std::cout << "Starting Deterministic Multi-Threaded True Finite-Precision Cycle-Length Analysis...\n";

    std::vector<int> bit_widths = {6, 8, 10, 12, 14, 16, 18, 20, 22, 24};
    int target_cycles_per_width = 250;

    for (int bits : bit_widths) {
        CycleResult res = estimate_orbit_metrics(bits, target_cycles_per_width, master_seed + bits * 1000ULL);

        csv_file << bits << "," << res.average << "," << res.std_dev << ","
                 << res.valid_cycles << "," << res.total_attempts << "\n";

        std::cout << "Bit-width: " << bits
                  << " | Avg Cycle: " << res.average
                  << " | StdDev: " << res.std_dev
                  << " | Valid: " << res.valid_cycles << "/" << res.total_attempts << " attempts\n";
    }

    csv_file.close();
    return 0;
}
