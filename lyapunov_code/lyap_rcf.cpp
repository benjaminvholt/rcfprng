/*
 * ============================================================================
 * Compilation & Reproducibility Instructions (C++17)
 * ============================================================================
 * Chaotic systems exhibit sensitive dependence on initial conditions; even a
 * 1-ULP difference from Fused Multiply-Add (FMA) or fast-math instruction
 * reordering will cause trajectories to diverge after ~50 iterations.
 *
 * 1. GCC / Clang (Linux / macOS):
 *    g++ -std=c++17 -O2 -fno-fast-math -ffp-contract=off -frounding-math -pthread main.cpp -o lyapunov_sim
 *
 *    Note on x86_64 vs. ARM64/Windows:
 *    On x86_64 Linux/macOS, `long double` uses 80-bit extended precision. On
 *    ARM64 (Apple Silicon) and Windows (MSVC), `long double` is 64-bit IEEE-754.
 *    To force identical 64-bit behavior on x86_64 GCC, add: -mlong-double-64
 *
 * 2. MSVC (Windows):
 *    cl /std:c++17 /O2 /fp:strict /fp:contract- /EHsc main.cpp /Fe:lyapunov_sim.exe
 *
 * Flag Reference:
 * -fno-fast-math / /fp:strict : Disables associative math & NaN/Inf assumptions.
 * -ffp-contract=off / /fp:contract- : Prevents FMA contraction across CPUs.
 * -frounding-math : Disables compile-time constant folding rounding assumptions.
 * -O2 : Optimizes safely without aggressive floating-point vector reordering.
 *
 * Cross-Compiler Caveat:
 * While this binary is 100% deterministic across runs on the same machine,
 * `std::uniform_real_distribution`, `std::pow`, and `std::log` can vary by
 * 0.5-1 ULP across different C++ standard libraries (libstdc++, libc++, UCRT).
 * ============================================================================
 */

#include <iostream>
#include <iomanip>
#include <cmath>
#include <fstream>
#include <string>
#include <vector>
#include <random>
#include <algorithm>
#include <thread>
#include <atomic>
#include <mutex>

using namespace std;

inline long double G(long double u) {
    return std::fmod(1.0L, u) / u;
}

struct FigureConfig {
    string filename;
    long double r_min;
    long double r_max;
    long double alpha_min;
    long double alpha_max;
    long double alpha_step;
};

struct SampleResult {
    bool valid = false;
    long double r = 0.0L;
    long double lyap = 0.0L;
};

void print_progress(int current, int total) {
    const int bar_width = 40;
    double progress = static_cast<double>(current) / total;
    int pos = static_cast<int>(bar_width * progress);

    cout << "\r  [";
    for (int i = 0; i < bar_width; ++i) {
        if (i < pos) cout << "=";
        else if (i == pos) cout << ">";
        else cout << " ";
    }
    cout << "] " << setw(3) << static_cast<int>(progress * 100.0) << "% ("
         << current << "/" << total << ")" << flush;
}

SampleResult evaluate_trajectory(uint64_t seed,
                                 long double r_min,
                                 long double r_max,
                                 long double alpha,
                                 int warm_up,
                                 int num_iterations) {
    std::mt19937_64 engine(seed);
    std::uniform_real_distribution<long double> dist(std::nextafter(0.0L, 1.0L), 1.0L);

    long double x = dist(engine);
    long double r = r_min + (r_max - r_min) * dist(engine);
    const bool is_unit_alpha = (std::abs(alpha - 1.0L) < 1e-15L);
    const long double inv_r = 1.0L / r;
    const long double log_alpha_r = std::log(alpha * r);
    const long double alpha_plus_1 = alpha + 1.0L;

    // 1. Transient Phase
    for (int j = 0; j < warm_up; j++) {
        if (x <= 0.0L) return {false, 0.0L, 0.0L};
        long double u = is_unit_alpha ? (x * inv_r) : (std::pow(x, alpha) * inv_r);
        if (u <= 0.0L) return {false, 0.0L, 0.0L};
        x = G(u);
    }

    // 2. Time-Averaging Phase
    long double sum_log_x = 0.0L;
    for (int j = 1; j <= num_iterations; j++) {
        if (x <= 0.0L) return {false, 0.0L, 0.0L};
        sum_log_x += std::log(x);
        long double u = is_unit_alpha ? (x * inv_r) : (std::pow(x, alpha) * inv_r);
        if (u <= 0.0L) return {false, 0.0L, 0.0L};
        x = G(u);
    }

    // Algebraic equivalent of (1/N) * sum( ln(alpha * r / x^(alpha + 1)) )
    long double lyap = log_alpha_r - alpha_plus_1 * (sum_log_x / static_cast<long double>(num_iterations));
    if (std::isnan(lyap) || std::isinf(lyap)) {
        return {false, 0.0L, 0.0L};
    }

    return {true, r, lyap};
}

int main() {
    const int warm_up = 5000;
    const int num_iterations = 100000;
    const int num_pts = 10000;
    const unsigned long long deterministic_seed = 0x9215316bf4e01e82ULL;
    const unsigned int num_threads = std::max(1u, std::thread::hardware_concurrency());
    std::mutex io_mutex;

    vector<FigureConfig> configs = {
        {"data_fig1.csv", 1.0L,    10.0L,      1.0L, 1.0L, 0.5L},
        {"data_fig2.csv", 1000.0L, 10000.0L,   1.0L, 1.0L, 0.5L},
        {"data_fig3.csv", 1.0L,    1000000.0L, 1.0L, 1.0L, 0.5L},
        {"data_fig4.csv", 1.0L,    10.0L,      1.0L, 3.0L, 0.5L}
    };

    cout << "Running deterministic Lyapunov sweep on " << num_threads << " hardware threads...\n";

    for (size_t fig = 0; fig < configs.size(); ++fig) {
        ofstream out_file(configs[fig].filename, ios::trunc);
        if (!out_file.is_open()) {
            cerr << "[-] Error: Failed to open " << configs[fig].filename << endl;
            return 1;
        }
        out_file << "r,lyap,alpha\n" << setprecision(20);

        long double r_min = configs[fig].r_min;
        long double r_max = configs[fig].r_max;
        long double alpha_min = configs[fig].alpha_min;
        long double alpha_max = configs[fig].alpha_max;
        long double alpha_step = configs[fig].alpha_step;

        int num_alpha_steps = static_cast<int>(std::floor((alpha_max - alpha_min + 1e-12L) / alpha_step)) + 1;
        int total_steps = num_alpha_steps * num_pts;
        int update_interval = std::max(1, total_steps / 100);

        std::atomic<int> completed_steps{0};
        long double avg = 0.0L;
        int valid_pts = 0;

        cout << "\n--- Running Case " << (fig + 1)
             << " -> " << configs[fig].filename
             << " (r: [" << r_min << ", " << r_max << "], "
             << "alpha: [" << alpha_min << ", " << alpha_max << "]) ---\n";

        print_progress(0, total_steps);

        for (int alpha_idx = 0; alpha_idx < num_alpha_steps; ++alpha_idx) {
            long double alpha = alpha_min + alpha_idx * alpha_step;
            std::vector<SampleResult> slice_results(num_pts);
            std::atomic<int> next_pt{0};
            std::vector<std::thread> workers;

            for (unsigned int t = 0; t < num_threads; ++t) {
                workers.emplace_back([&]() {
                    while (true) {
                        int pt = next_pt.fetch_add(1, std::memory_order_relaxed);
                        if (pt >= num_pts) break;

                        uint64_t pt_seed = deterministic_seed ^
                                           (static_cast<uint64_t>(fig * 100 + alpha_idx) * 0x9e3779b97f4a7c15ULL) ^
                                           (static_cast<uint64_t>(pt) * 0xbf58476d1ce4e5b9ULL);

                        slice_results[pt] = evaluate_trajectory(pt_seed, r_min, r_max, alpha, warm_up, num_iterations);

                        int done = completed_steps.fetch_add(1, std::memory_order_relaxed) + 1;
                        if (done % update_interval == 0 || done == total_steps) {
                            std::lock_guard<std::mutex> lock(io_mutex);
                            print_progress(done, total_steps);
                        }
                    }
                });
            }

            for (auto& w : workers) w.join();

            // Write results in exact deterministic order
            for (int pt = 0; pt < num_pts; ++pt) {
                if (slice_results[pt].valid) {
                    valid_pts++;
                    avg += slice_results[pt].lyap;
                    out_file << slice_results[pt].r << "," << slice_results[pt].lyap << "," << alpha << "\n";
                }
            }
        }

        out_file.close();
        cout << "\nCompleted " << configs[fig].filename << " | Valid Points: " << valid_pts
             << " | Avg Lyap: " << setprecision(6) << (valid_pts > 0 ? avg / valid_pts : 0.0L) << endl;
    }

    cout << "\n[+] All " << configs.size() << " CSV datasets generated successfully." << endl;
    return 0;
}
