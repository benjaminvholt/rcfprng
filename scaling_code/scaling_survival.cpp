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

struct TrackingResult {
    double absorbed_mean;
    double absorbed_std_dev;
    double all_mean;
    int absorbed_count;
    int cycle_trapped_count;
};

inline void step_b_bit_map(RCFPRNG& prng, uint64_t bit_mask) {
    prng.rcfi64_raw();
    prng.x0 &= bit_mask;
    prng.x1 &= bit_mask;
}

TrackingResult estimate_survival_metrics(int bits, int num_samples, uint64_t base_seed) {
    uint64_t bit_mask = (bits == 64) ? 0xFFFFFFFFFFFFFFFFULL : ((1ULL << bits) - 1);
    uint64_t max_steps = (bits >= 24) ? 50000000ULL : (1ULL << (2 * bits));

    std::vector<double> absorbed_steps;
    std::vector<double> all_steps(num_samples, 0.0);
    std::vector<uint8_t> was_absorbed(num_samples, 0);
    std::atomic<int> next_sample{0};

    unsigned int num_threads = std::max(1u, std::thread::hardware_concurrency());
    std::vector<std::thread> workers;

    for (unsigned int t = 0; t < num_threads; ++t) {
        workers.emplace_back([&]() {
            while (true) {
                int s = next_sample.fetch_add(1, std::memory_order_relaxed);
                if (s >= num_samples) break;

                // Seed deterministically using the exact sample index `s`
                std::mt19937_64 sample_rng(base_seed + static_cast<uint64_t>(s) * 0x9e3779b97f4a7c15ULL);

                RCFPRNG prng;
                do {
                    prng.seed_rcf(sample_rng());
                    prng.x0 &= bit_mask;
                    prng.x1 &= bit_mask;
                } while (prng.x0 == 0 || prng.x1 == 0);

                // Brent's cycle detection + absorbing zero-state check
                uint64_t power = 1, lam = 1;
                uint64_t tort_x0 = prng.x0, tort_x1 = prng.x1;
                uint64_t steps = 0;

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
                        break; // Entered non-zero periodic orbit
                    }
                }

                if (prng.x0 == 0 || prng.x1 == 0) {
                    was_absorbed[s] = 1;
                }
                all_steps[s] = static_cast<double>(steps);
            }
        });
    }

    for (auto& w : workers) w.join();

    double sum_all = 0.0, sum_abs = 0.0;
    int absorbed_count = 0;
    for (int i = 0; i < num_samples; ++i) {
        sum_all += all_steps[i];
        if (was_absorbed[i]) {
            absorbed_steps.push_back(all_steps[i]);
            sum_abs += all_steps[i];
            absorbed_count++;
        }
    }

    int cycle_trapped_count = num_samples - absorbed_count;
    double all_mean = sum_all / static_cast<double>(num_samples);
    double abs_mean = (absorbed_count > 0) ? (sum_abs / static_cast<double>(absorbed_count)) : 0.0;

    double var_sum = 0.0;
    for (double val : absorbed_steps) {
        var_sum += (val - abs_mean) * (val - abs_mean);
    }
    double abs_std = (absorbed_count > 1) ? std::sqrt(var_sum / static_cast<double>(absorbed_count - 1)) : 0.0;

    return {abs_mean, abs_std, all_mean, absorbed_count, cycle_trapped_count};
}

int main() {
    uint64_t master_seed = 0x9215316bf4e01e82ULL;

    std::ofstream csv_file("survival_scaling_data.csv");
    if (!csv_file.is_open()) return 1;

    csv_file << "BitWidth,AbsorbedMeanSteps,AbsorbedStdDev,AllMeanSteps,AbsorbedCount,CycleTrappedCount,SampleSize\n";
    std::cout << "Starting Deterministic Multi-Threaded Finite-Precision Survival Analysis...\n";

    std::vector<int> bit_widths = {6, 8, 10, 12, 14, 16, 18, 20, 22, 24};
    int samples_per_width = 1000;

    for (int bits : bit_widths) {
        TrackingResult res = estimate_survival_metrics(bits, samples_per_width, master_seed + bits);

        csv_file << bits << "," << res.absorbed_mean << "," << res.absorbed_std_dev << ","
                 << res.all_mean << "," << res.absorbed_count << ","
                 << res.cycle_trapped_count << "," << samples_per_width << "\n";

        std::cout << "Bit-width: " << bits
                  << " | Absorbed Mean: " << res.absorbed_mean
                  << " | StdDev: " << res.absorbed_std_dev
                  << " | Absorbed: " << res.absorbed_count << "/" << samples_per_width
                  << " | Cycle-Trapped: " << res.cycle_trapped_count << "\n";
    }

    csv_file.close();
    return 0;
}
