/*
Compile as (C++17, strict IEEE-754 reproducibility):
 g++ -std=c++17 -O2 -fno-fast-math -ffp-contract=off -frounding-math -pthread lyap_rcf_2.cpp -o lyap_rcf_2

Note on x86_64 vs. ARM64/Windows:
 Add -mlong-double-64 on x86_64 GCC to match 64-bit long double behavior on ARM64/Windows.
*/

#include <iostream>
#include <iomanip>
#include <cmath>
#include <vector>
#include <random>
#include <fstream>
#include <algorithm>
#include <thread>
#include <atomic>
#include <mutex>

inline double G(long double u) {
    return static_cast<double>(std::fmod(1.0L, u) / u);
}

const double A = 1000.0;
const double B = 10000.0;

class SecondOrderMap {
public:
    double f(double x, double y) const {
        long double lx = static_cast<long double>(x);
        long double ly = static_cast<long double>(y);
        long double denom = static_cast<long double>(A) + (static_cast<long double>(B) - static_cast<long double>(A)) * ly;
        return G(lx / denom);
    }

    double df_dx(double x, double y) const {
        return -(A + (B - A) * y) / (x * x);
    }

    double df_dy(double x, double y) const {
        return (B - A) / x;
    }
};

struct LyapunovSpectrum {
    double lambda1;
    double lambda2;
};

struct SampleResult {
    double x0 = 0.0;
    double x1 = 0.0;
    LyapunovSpectrum spectrum{NAN, NAN};
};

void print_progress(int current, int total) {
    const int bar_width = 40;
    double progress = static_cast<double>(current) / total;
    int pos = static_cast<int>(bar_width * progress);

    std::cout << "\r  [";
    for (int i = 0; i < bar_width; ++i) {
        if (i < pos) std::cout << "=";
        else if (i == pos) std::cout << ">";
        else std::cout << " ";
    }
    std::cout << "] " << std::setw(3) << static_cast<int>(progress * 100.0) << "% ("
              << current << "/" << total << ")" << std::flush;
}

LyapunovSpectrum estimateLyapunovExponents(const SecondOrderMap& map,
                                           double init_x1, double init_x0,
                                           int warmUpSteps, int totalSteps) {
    double state_x = init_x1;
    double state_y = init_x0;

    // 1. Transient phase
    for (int i = 0; i < warmUpSteps; ++i) {
        if (state_x <= 0.0 || !std::isfinite(state_x)) return {NAN, NAN};
        double next_x = map.f(state_x, state_y);
        state_y = state_x;
        state_x = next_x;
    }

    // 2. Initialize orthonormal basis {v1, v2}
    double v1_x = 1.0, v1_y = 0.0;
    double v2_x = 0.0, v2_y = 1.0;

    double sum_log_r1 = 0.0;
    double sum_log_r2 = 0.0;

    // 3. Main Benettin evolution loop
    for (int i = 0; i < totalSteps; ++i) {
        if (state_x <= 0.0 || !std::isfinite(state_x)) return {NAN, NAN};

        double j11 = map.df_dx(state_x, state_y);
        double j12 = map.df_dy(state_x, state_y);

        // J = [ j11  j12 ]
        //     [  1    0  ]
        double next_v1_x = j11 * v1_x + j12 * v1_y;
        double next_v1_y = v1_x;

        double next_v2_x = j11 * v2_x + j12 * v2_y;
        double next_v2_y = v2_x;

        // 4. Overflow-safe Gram-Schmidt orthonormalization
        double r11 = std::hypot(next_v1_x, next_v1_y);
        if (r11 <= 0.0 || !std::isfinite(r11)) return {NAN, NAN};
        v1_x = next_v1_x / r11;
        v1_y = next_v1_y / r11;

        double dot_prod = next_v2_x * v1_x + next_v2_y * v1_y;
        next_v2_x -= dot_prod * v1_x;
        next_v2_y -= dot_prod * v1_y;

        double r22 = std::hypot(next_v2_x, next_v2_y);
        if (r22 <= 0.0 || !std::isfinite(r22)) return {NAN, NAN};
        v2_x = next_v2_x / r22;
        v2_y = next_v2_y / r22;

        sum_log_r1 += std::log(r11);
        sum_log_r2 += std::log(r22);

        double next_x = map.f(state_x, state_y);
        state_y = state_x;
        state_x = next_x;
    }

    return {sum_log_r1 / totalSteps, sum_log_r2 / totalSteps};
}

int main() {
    SecondOrderMap map;
    const int warmUp = 5000;
    const int steps = 100000;
    const int numSamples = 10000;
    const unsigned long long deterministic_seed = 0x9215316bf4e01e82ULL;
    const unsigned int num_threads = std::max(1u, std::thread::hardware_concurrency());

    std::ofstream csvFile("lyapunov_results.csv", std::ios::trunc);
    if (!csvFile.is_open()) {
        std::cerr << "Error: Could not open file for writing!\n";
        return 1;
    }

    csvFile << "x0,x1,Lambda1,Lambda2\n" << std::setprecision(16);

    // Pre-generate deterministic initial conditions so results match single-threaded runs 1:1
    std::mt19937_64 gen(deterministic_seed);
    std::uniform_real_distribution<double> dis(std::nextafter(0.0, 1.0), 1.0);

    std::vector<SampleResult> results(numSamples);
    for (int i = 0; i < numSamples; ++i) {
        results[i].x0 = dis(gen);
        results[i].x1 = dis(gen);
    }

    std::atomic<int> next_sample{0};
    std::atomic<int> completed_samples{0};
    std::mutex io_mutex;
    int update_interval = std::max(1, numSamples / 100);

    std::cout << "--- Estimating 2D Lyapunov Spectrum on " << num_threads
              << " threads (A = " << A << ", B = " << B << ") ---\n";
    print_progress(0, numSamples);

    std::vector<std::thread> workers;
    workers.reserve(num_threads);

    for (unsigned int t = 0; t < num_threads; ++t) {
        workers.emplace_back([&]() {
            while (true) {
                int i = next_sample.fetch_add(1, std::memory_order_relaxed);
                if (i >= numSamples) break;

                results[i].spectrum = estimateLyapunovExponents(
                    map, results[i].x1, results[i].x0, warmUp, steps
                );

                int done = completed_samples.fetch_add(1, std::memory_order_relaxed) + 1;
                if (done % update_interval == 0 || done == numSamples) {
                    std::lock_guard<std::mutex> lock(io_mutex);
                    print_progress(done, numSamples);
                }
            }
        });
    }

    for (auto& w : workers) {
        w.join();
    }

    int validCount = 0;
    int divergedCount = 0;

    for (int i = 0; i < numSamples; ++i) {
        const auto& res = results[i];
        if (!std::isfinite(res.spectrum.lambda1) || !std::isfinite(res.spectrum.lambda2)) {
            divergedCount++;
            csvFile << res.x0 << "," << res.x1 << ",DIVERGED,DIVERGED\n";
        } else {
            validCount++;
            csvFile << res.x0 << "," << res.x1 << ","
                    << res.spectrum.lambda1 << "," << res.spectrum.lambda2 << "\n";
        }
    }

    csvFile.close();
    std::cout << "\nCompleted 'lyapunov_results.csv' | Valid Trajectories: " << validCount
              << " | Diverged/Discarded: " << divergedCount
              << " (out of " << numSamples << " total)\n";

    return 0;
}
