#include <iostream>
#include <vector>
#include <array>
#include <cstdint>
#include <cstddef>
#include <random>
#include <chrono>
#include <iomanip>
#include <thread>
#include <mutex>
#include <atomic>
#include <fstream>
#include <cmath>
#include <algorithm>
#include <string>
#include <cstdlib>
#include "../src/rcf.h"

#if __has_include(<bit>) && (__cplusplus >= 202002L)
#include <bit>
inline int popcount64(uint64_t val) noexcept {
    return std::popcount(val);
}
#else
inline int popcount64(uint64_t val) noexcept {
#if defined(__GNUC__) || defined(__clang__)
    return __builtin_popcountll(val);
#else
    val -= (val >> 1) & 0x5555555555555555ULL;
    val = (val & 0x3333333333333333ULL) + ((val >> 2) & 0x3333333333333333ULL);
    val = (val + (val >> 4)) & 0x0F0F0F0F0F0F0F0FULL;
    return static_cast<int>((val * 0x0101010101010101ULL) >> 56);
#endif
}
#endif

/*
Compilation command (C++17 or C++20):
g++ -O3 -march=native -std=c++17 telemetry.cpp -o telemetry -lpthread
*/

constexpr size_t CURVE_STEPS = 21;          // Step 0 (initial perturbation) through Step 20
constexpr size_t BM_SEQUENCE_LENGTH = 10000;
constexpr size_t BM_WORDS = (BM_SEQUENCE_LENGTH + 63) / 64;

struct ComprehensiveTelemetry {
    uint64_t seed;
    size_t linear_complexity;
    double steps_to_saturation;             // 1-indexed step count for 128-bit state to saturate (64-bit Hamming)
    double discrete_lyapunov_nats_per_step; // Empirical state-space growth rate: ln(64) / steps
    double mean_hamming_distance;           // Consecutive output Hamming delta (Ideal: 32.0 for 64-bit outputs)
    double monobit_z_score;                 // Standard normal Z ~ N(0,1); |Z| < 1.96 at 95% confidence
    double execution_time_ms;
    std::array<int, CURVE_STEPS> state_hamming_curve;  // 128-bit internal state divergence (Steps 0..20)
    std::array<int, CURVE_STEPS> output_hamming_curve; // 64-bit output divergence (Steps 0..20)
};

// Reusable per-thread workspace with +1 padding word for branchless shift-XOR loops
struct BMWorkspace {
    std::array<uint64_t, BM_WORDS + 1> C{};
    std::array<uint64_t, BM_WORDS + 1> B{};
    std::array<uint64_t, BM_WORDS + 1> T{};
};

// Separate cache lines to prevent false sharing across worker threads
alignas(64) std::atomic<size_t> completed_samples{0};
alignas(64) std::mutex log_mutex;
size_t total_expected_samples = 0;

/**
 * SplitMix64 hash used to derive statistically independent seeds per trajectory/thread.
 */
inline uint64_t splitmix64(uint64_t& x) noexcept {
    uint64_t z = (x += 0x9e3779b97f4a7c15ULL);
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
    return z ^ (z >> 31);
}

/**
 * Bit-packed GF(2) Berlekamp-Massey algorithm using 64-bit word operations.
 * Expects `reversed_bits` packed LSB-first such that bit `k` corresponds to stream[n - 1 - k].
 * Uses +1 word padding in BMWorkspace to eliminate inner-loop branches.
 */
size_t compute_linear_complexity_fast(const std::array<uint64_t, BM_WORDS>& reversed_bits,
                                      size_t n,
                                      BMWorkspace& ws) {
    if (n == 0) {
        return 0;
    }

    const size_t max_words = (n + 63) / 64;

    ws.C.fill(0);
    ws.B.fill(0);
    ws.C[0] = 1ULL;
    ws.B[0] = 1ULL;

    size_t L = 0;
    size_t m = 0;
    bool m_initialized = false;

    for (size_t i = 0; i < n; ++i) {
        const size_t rev_start = n - 1 - i;
        const size_t word_offset = rev_start >> 6;
        const unsigned int bit_offset = static_cast<unsigned int>(rev_start & 63U);

        const size_t active_words = std::min((L >> 6) + 1, max_words - word_offset);
        uint64_t parity_accum = 0;

        if (bit_offset == 0) {
            for (size_t w = 0; w < active_words; ++w) {
                parity_accum ^= (ws.C[w] & reversed_bits[word_offset + w]);
            }
        } else {
            const unsigned int inv_bit_offset = 64U - bit_offset;
            const size_t safe_pairs = (word_offset + active_words < max_words)
                ? active_words
                : (active_words - 1);

            for (size_t w = 0; w < safe_pairs; ++w) {
                const uint64_t s_word = (reversed_bits[word_offset + w] >> bit_offset) |
                                        (reversed_bits[word_offset + w + 1] << inv_bit_offset);
                parity_accum ^= (ws.C[w] & s_word);
            }
            if (safe_pairs < active_words) {
                const uint64_t s_word = reversed_bits[word_offset + safe_pairs] >> bit_offset;
                parity_accum ^= (ws.C[safe_pairs] & s_word);
            }
        }

        const uint8_t d = static_cast<uint8_t>(popcount64(parity_accum) & 1);

        if (d == 1) {
            const size_t c_words = (L >> 6) + 1;
            std::copy_n(ws.C.begin(), c_words, ws.T.begin());

            const size_t shift = m_initialized ? (i - m) : (i + 1);
            const size_t word_shift = shift >> 6;
            const unsigned int bit_shift = static_cast<unsigned int>(shift & 63U);

            const size_t b_max_bit = m_initialized ? (m + 1) : 1;
            const size_t b_words = (b_max_bit >> 6) + 1;

            if (word_shift < max_words) {
                const size_t limit = std::min(b_words, max_words - word_shift);
                if (bit_shift == 0) {
                    for (size_t w = 0; w < limit; ++w) {
                        ws.C[w + word_shift] ^= ws.B[w];
                    }
                } else {
                    const unsigned int inv_bit_shift = 64U - bit_shift;
                    // +1 padding word in ws.C guarantees (w + word_shift + 1) is always in bounds
                    for (size_t w = 0; w < limit; ++w) {
                        const uint64_t val = ws.B[w];
                        ws.C[w + word_shift] ^= (val << bit_shift);
                        ws.C[w + word_shift + 1] ^= (val >> inv_bit_shift);
                    }
                }
            }

            if (2 * L <= i) {
                L = i + 1 - L;
                m = i;
                m_initialized = true;
                std::copy_n(ws.T.begin(), c_words, ws.B.begin());
            }
        }
    }
    return L;
}

void draw_progress_bar(size_t current, size_t total) {
    const int BAR_WIDTH = 40;
    double progress = static_cast<double>(current) / static_cast<double>(total);
    int pos = static_cast<int>(BAR_WIDTH * progress);

    std::cout << "\r[";
    for (int i = 0; i < BAR_WIDTH; ++i) {
        if (i < pos) std::cout << "=";
        else if (i == pos) std::cout << ">";
        else std::cout << " ";
    }
    std::cout << "] " << static_cast<int>(progress * 100.0) << " % (" << current << "/" << total << ") " << std::flush;
}

struct CliConfig {
    size_t total_samples = 2000;
    unsigned int num_threads = 0;
    uint64_t master_seed = 0x9215316bf4e01e82ULL;
    std::string report_csv = "rcfprng_validation_report.csv";
    std::string curve_csv = "hamming_divergence_curve.csv";
};

CliConfig parse_args(int argc, char* argv[]) {
    CliConfig cfg;
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if ((arg == "--samples" || arg == "-n") && i + 1 < argc) {
            cfg.total_samples = std::max<size_t>(1, std::strtoull(argv[++i], nullptr, 10));
        } else if ((arg == "--threads" || arg == "-t") && i + 1 < argc) {
            cfg.num_threads = static_cast<unsigned int>(std::strtoul(argv[++i], nullptr, 10));
        } else if ((arg == "--seed" || arg == "-s") && i + 1 < argc) {
            cfg.master_seed = std::strtoull(argv[++i], nullptr, 0);
        } else if ((arg == "--report") && i + 1 < argc) {
            cfg.report_csv = argv[++i];
        } else if ((arg == "--curve") && i + 1 < argc) {
            cfg.curve_csv = argv[++i];
        } else if (arg == "--help" || arg == "-h") {
            std::cout << "Usage: telemetry [--samples N] [--threads T] [--seed HEX_OR_DEC] "
                      << "[--report FILE.csv] [--curve FILE.csv]\n";
            std::exit(0);
        } else {
            std::cerr << "[!] Error: Unknown or incomplete argument '" << arg << "'. Use --help for usage.\n";
            std::exit(1);
        }
    }
    if (cfg.num_threads == 0) {
        cfg.num_threads = std::thread::hardware_concurrency();
        if (cfg.num_threads == 0) cfg.num_threads = 4;
    }
    if (cfg.num_threads > cfg.total_samples) {
        cfg.num_threads = static_cast<unsigned int>(cfg.total_samples);
    }
    return cfg;
}

int main(int argc, char* argv[]) {
    CliConfig cfg = parse_args(argc, argv);
    total_expected_samples = cfg.total_samples;
    completed_samples.store(0, std::memory_order_relaxed);

    std::cout << "====================================================================\n";
    std::cout << "  RCFPRNG ADVANCED TELEMETRY & CHAOS VALIDATION SUITE\n";
    std::cout << "====================================================================\n\n";
    std::cout << "[*] Architecture: Second-Order Map (Direct State Perturbation)\n";
    std::cout << "[*] Compute Threads Deployed: " << cfg.num_threads << "\n";
    std::cout << "[*] Total Sample Trajectories (N): " << total_expected_samples << "\n";
    std::cout << "[*] Master Seed: 0x" << std::hex << cfg.master_seed << std::dec << "\n";
    std::cout << "[*] Analyzing... Dynamic progress tracked below.\n\n";

    draw_progress_bar(0, total_expected_samples);

    std::vector<ComprehensiveTelemetry> results;
    results.reserve(total_expected_samples);
    std::vector<std::thread> threads;

    auto worker_wrapper = [&](uint64_t thread_seed,
                              size_t start_sample_idx,
                              size_t num_samples,
                              std::vector<ComprehensiveTelemetry>& res) {
        std::vector<ComprehensiveTelemetry> local_res;
        local_res.reserve(num_samples);

        BMWorkspace bm_ws;
        std::array<uint64_t, BM_WORDS> reversed_lsb_bits{};

        const size_t WARMUP_STEPS = 100;
        const size_t MAX_SAMPLED_DIVERGENCE_STEPS = 5000;
        const size_t SATURATION_WINDOW = 16;

        // Derived for Binomial(128, 0.5) over a 16-step rolling window:
        // Mean mu = 64.0, per-step variance = 128 * 0.25 = 32.0, window SE = sqrt(32 / 16) = 1.4142.
        // Threshold = mu - 3.89 * SE = 64.0 - 5.5 = 58.5 bits (avoids step-1 false delays).
        const double STATE_SATURATION_THRESHOLD = 58.5;

        std::mt19937_64 master_rng(thread_seed);

        for (size_t s = 0; s < num_samples; ++s) {
            const size_t global_sample_idx = start_sample_idx + s;
            const uint64_t current_seed = master_rng();
            const auto start_time = std::chrono::steady_clock::now();

            // --- METRIC 1: MID-STREAM 128-BIT INTERNAL STATE PERTURBATION ---
            RCFPRNG base_stream;
            base_stream.seed_rcf(current_seed);
            for (size_t w = 0; w < WARMUP_STEPS; ++w) {
                (void)base_stream.rcfi64_raw();
            }

            // Clone internal state (x0, x1, weyl) and flip 1 bit in x0 or x1
            RCFPRNG perturbed_stream = base_stream;
            const uint64_t rand_choice = master_rng();
            const uint64_t bit_mask = 1ULL << (rand_choice & 63ULL);
            if ((rand_choice >> 6) & 1ULL) {
                perturbed_stream.x0 ^= bit_mask;
            } else {
                perturbed_stream.x1 ^= bit_mask;
            }

            std::array<int, CURVE_STEPS> state_curve{};
            std::array<int, CURVE_STEPS> output_curve{};

            // Step 0 measures pre-step divergence in both spaces cleanly (no mixed spaces):
            // state_curve[0] = 1 bit; output_curve[0] = 0 bits (prior to calling rcfi64_raw())
            state_curve[0] = popcount64(base_stream.x0 ^ perturbed_stream.x0) +
                             popcount64(base_stream.x1 ^ perturbed_stream.x1);
            output_curve[0] = 0;

            double steps_to_entropy_saturation = -1.0;
            std::array<int, SATURATION_WINDOW> state_hamming_history{};
            int state_window_sum = 0;

            for (size_t step = 0; step < MAX_SAMPLED_DIVERGENCE_STEPS; ++step) {
                const uint64_t out_base = base_stream.rcfi64_raw();
                const uint64_t out_pert = perturbed_stream.rcfi64_raw();

                const int output_hamming = popcount64(out_base ^ out_pert);
                const int state_hamming = popcount64(base_stream.x0 ^ perturbed_stream.x0) +
                                          popcount64(base_stream.x1 ^ perturbed_stream.x1);

                // Record steps 1..20 into separate state and output growth curves
                if (step + 1 < CURVE_STEPS) {
                    state_curve[step + 1] = state_hamming;
                    output_curve[step + 1] = output_hamming;
                }

                const size_t idx = step % SATURATION_WINDOW;
                state_window_sum -= state_hamming_history[idx];
                state_hamming_history[idx] = state_hamming;
                state_window_sum += state_hamming;

                // One-sided threshold on 128-bit state space; window start is 1-indexed (step + 2 - SATURATION_WINDOW)
                if (steps_to_entropy_saturation < 0.0 && (step + 1) >= SATURATION_WINDOW) {
                    const double rolling_state_mean = static_cast<double>(state_window_sum) / SATURATION_WINDOW;
                    if (rolling_state_mean >= STATE_SATURATION_THRESHOLD) {
                        steps_to_entropy_saturation = static_cast<double>(step + 2 - SATURATION_WINDOW);
                    }
                }

                // Exit loop once both the 20-step curves and saturation window are captured
                if ((step + 1) >= CURVE_STEPS && steps_to_entropy_saturation >= 0.0) {
                    break;
                }
            }

            // Finite-time discrete Lyapunov exponent in 128-bit state space: ln(64 / 1) / T_sat
            double lyapunov_estimate = 0.0;
            if (steps_to_entropy_saturation >= 1.0) {
                lyapunov_estimate = std::log(64.0) / steps_to_entropy_saturation;
            }

            // --- METRIC 2 & 3: ROLLING BIT-ENTROPY & DYNAMICAL UNIFORMITY DIAGNOSTICS ---
            RCFPRNG stats_gen;
            stats_gen.seed_rcf(current_seed);

            reversed_lsb_bits.fill(0);
            uint64_t total_ones = 0;
            uint64_t total_hamming_deltas = 0;
            uint64_t prev_val = stats_gen.rcfi64_raw();

            // Rotate tested bit lane across global trajectories (global_sample_idx & 63)
            const unsigned int bit_lane = static_cast<unsigned int>(global_sample_idx & 63ULL);

            total_ones += static_cast<uint64_t>(popcount64(prev_val));
            if ((prev_val >> bit_lane) & 1ULL) {
                const size_t rev_idx = BM_SEQUENCE_LENGTH - 1;
                reversed_lsb_bits[rev_idx >> 6] |= (1ULL << (rev_idx & 63U));
            }

            for (size_t i = 1; i < BM_SEQUENCE_LENGTH; ++i) {
                const uint64_t cur_val = stats_gen.rcfi64_raw();
                total_ones += static_cast<uint64_t>(popcount64(cur_val));
                total_hamming_deltas += static_cast<uint64_t>(popcount64(cur_val ^ prev_val));

                if ((cur_val >> bit_lane) & 1ULL) {
                    const size_t rev_idx = BM_SEQUENCE_LENGTH - 1 - i;
                    reversed_lsb_bits[rev_idx >> 6] |= (1ULL << (rev_idx & 63U));
                }
                prev_val = cur_val;
            }

            const double mean_hamming = static_cast<double>(total_hamming_deltas) / (BM_SEQUENCE_LENGTH - 1);
            const double total_bits_observed = static_cast<double>(BM_SEQUENCE_LENGTH) * 64.0;
            const double expected_ones = total_bits_observed * 0.5;
            const double monobit_z = (static_cast<double>(total_ones) - expected_ones) /
                                     std::sqrt(total_bits_observed * 0.25);

            // --- METRIC 4: BIT-PACKED LINEAR COMPLEXITY PROFILING ---
            const size_t lin_complexity = compute_linear_complexity_fast(reversed_lsb_bits, BM_SEQUENCE_LENGTH, bm_ws);

            const auto end_time = std::chrono::steady_clock::now();
            const std::chrono::duration<double, std::milli> ms = end_time - start_time;

            local_res.push_back({
                current_seed,
                lin_complexity,
                steps_to_entropy_saturation,
                lyapunov_estimate,
                mean_hamming,
                monobit_z,
                ms.count(),
                state_curve,
                output_curve
            });

            const size_t current_completed = completed_samples.fetch_add(1, std::memory_order_relaxed) + 1;
            if (current_completed % 10 == 0 || current_completed == total_expected_samples) {
                std::lock_guard<std::mutex> lock(log_mutex);
                draw_progress_bar(completed_samples.load(std::memory_order_relaxed), total_expected_samples);
            }
        }

        std::lock_guard<std::mutex> lock(log_mutex);
        res.insert(res.end(), local_res.begin(), local_res.end());
    };

    // Partition fixed total_expected_samples evenly across threads for hardware-independent statistics
    const size_t base_samples = total_expected_samples / cfg.num_threads;
    const size_t remainder_samples = total_expected_samples % cfg.num_threads;

    uint64_t seed_state = cfg.master_seed;
    size_t current_offset = 0;
    for (unsigned int i = 0; i < cfg.num_threads; ++i) {
        const size_t thread_samples = base_samples + (i < remainder_samples ? 1 : 0);
        threads.emplace_back(worker_wrapper,
                             splitmix64(seed_state),
                             current_offset,
                             thread_samples,
                             std::ref(results));
        current_offset += thread_samples;
    }
    for (auto& th : threads) {
        th.join();
    }

    std::cout << "\n\n[+] Diagnostics complete. Exporting unified telemetry matrices...\n";

    std::ofstream csv_file(cfg.report_csv);
    if (!csv_file.is_open()) {
        std::cerr << "[!] Error: Unable to open " << cfg.report_csv << " for writing.\n";
        return 1;
    }
    csv_file << std::setprecision(9);
    csv_file << "Seed,StreamSaturationSteps,DiscreteLyapunovNats,LinearComplexity,MeanHammingDistance,MonobitZScore,ExecTimeMS\n";

    double avg_time = 0.0, avg_lc = 0.0, avg_sat = 0.0, avg_lyap = 0.0, avg_ham = 0.0, avg_abs_z = 0.0;
    size_t failed_avalanches = 0;
    size_t monobit_passes = 0;
    std::array<double, CURVE_STEPS> mean_state_curve{};
    std::array<double, CURVE_STEPS> mean_output_curve{};

    for (const auto& run : results) {
        avg_time += run.execution_time_ms;
        avg_lc += static_cast<double>(run.linear_complexity);
        avg_ham += run.mean_hamming_distance;

        const double abs_z = std::abs(run.monobit_z_score);
        avg_abs_z += abs_z;
        if (abs_z < 1.96) {
            monobit_passes++;
        }

        if (run.steps_to_saturation < 0.0) {
            failed_avalanches++;
        } else {
            avg_sat += run.steps_to_saturation;
            avg_lyap += run.discrete_lyapunov_nats_per_step;
        }

        for (size_t k = 0; k < CURVE_STEPS; ++k) {
            mean_state_curve[k] += static_cast<double>(run.state_hamming_curve[k]);
            mean_output_curve[k] += static_cast<double>(run.output_hamming_curve[k]);
        }

        csv_file << run.seed << ","
                 << run.steps_to_saturation << ","
                 << run.discrete_lyapunov_nats_per_step << ","
                 << run.linear_complexity << ","
                 << run.mean_hamming_distance << ","
                 << run.monobit_z_score << ","
                 << run.execution_time_ms << "\n";
    }
    csv_file.close();

    // Two-pass variance calculation for both state-space and output-space curves
    const double n_samples = static_cast<double>(results.size());
    for (size_t k = 0; k < CURVE_STEPS; ++k) {
        mean_state_curve[k] /= n_samples;
        mean_output_curve[k] /= n_samples;
    }

    std::array<double, CURVE_STEPS> sq_diff_state_curve{};
    std::array<double, CURVE_STEPS> sq_diff_output_curve{};
    for (const auto& run : results) {
        for (size_t k = 0; k < CURVE_STEPS; ++k) {
            const double diff_state = static_cast<double>(run.state_hamming_curve[k]) - mean_state_curve[k];
            const double diff_out = static_cast<double>(run.output_hamming_curve[k]) - mean_output_curve[k];
            sq_diff_state_curve[k] += diff_state * diff_state;
            sq_diff_output_curve[k] += diff_out * diff_out;
        }
    }

    std::ofstream curve_file(cfg.curve_csv);
    if (!curve_file.is_open()) {
        std::cerr << "[!] Error: Unable to open " << cfg.curve_csv << " for writing.\n";
        return 1;
    }
    curve_file << std::setprecision(9);
    curve_file << "Step,MeanStateHamming,StdDevStateHamming,MeanOutputHamming,StdDevOutputHamming\n";
    for (size_t k = 0; k < CURVE_STEPS; ++k) {
        const double sd_state = (results.size() > 1)
            ? std::sqrt(sq_diff_state_curve[k] / (n_samples - 1.0))
            : 0.0;
        const double sd_out = (results.size() > 1)
            ? std::sqrt(sq_diff_output_curve[k] / (n_samples - 1.0))
            : 0.0;
        curve_file << k << ","
                   << mean_state_curve[k] << "," << sd_state << ","
                   << mean_output_curve[k] << "," << sd_out << "\n";
    }
    curve_file.close();

    const size_t valid_sat_samples = results.size() - failed_avalanches;
    avg_time /= n_samples;
    avg_lc /= n_samples;
    avg_ham /= n_samples;
    avg_abs_z /= n_samples;
    const double monobit_pass_rate = (static_cast<double>(monobit_passes) / n_samples) * 100.0;

    if (valid_sat_samples > 0) {
        avg_sat /= static_cast<double>(valid_sat_samples);
        avg_lyap /= static_cast<double>(valid_sat_samples);
    }

    std::cout << "[+] Comprehensive matrix saved to: " << cfg.report_csv << "\n";
    std::cout << "[+] Step-by-step growth curve saved to: " << cfg.curve_csv << "\n\n";
    std::cout << "====================================================================\n";
    std::cout << "  CORE SYSTEM DIAGNOSTIC TELEMETRY SUMMARY\n";
    std::cout << "====================================================================\n";
    std::cout << "  - Total Stream Iterations Verified:    " << results.size() << "\n";
    std::cout << "  - Mean Linear Complexity Estimate:     " << std::fixed << std::setprecision(4) << avg_lc << " (Ideal: 5000.0000)\n";
    std::cout << "  - Mean Step Count to Saturation:       " << avg_sat << " steps\n";
    std::cout << "  - Mean Discrete Lyapunov Estimate:     " << avg_lyap << " nats/step\n";
    std::cout << "  - Chaotic Avalanche Saturation Failures: " << failed_avalanches << "\n";
    std::cout << "  - Output Hamming Distance Delta:       " << avg_ham << " (Ideal: 32.0000)\n";
    std::cout << "  - Mean Absolute Monobit Z-Score:       " << avg_abs_z << " (Ideal E[|Z|]: 0.7979)\n";
    std::cout << "  - Monobit 95% CI Pass Rate (|Z|<1.96): " << std::setprecision(2) << monobit_pass_rate << " % (Ideal: 95.00 %)\n";
    std::cout << std::setprecision(4);
    std::cout << "  - Mean Engine Compute Latency:         " << avg_time << " ms/pass\n";
    std::cout << "====================================================================\n";

    return 0;
}
