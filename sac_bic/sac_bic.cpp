#include <iostream>
#include <vector>
#include <cmath>
#include <iomanip>
#include <fstream>
#include <cstdint>
#include <random>
#include <string>
#include <algorithm>
#include "../src/rcf.h"

struct Anomaly {
    int input_bit;
    int output_bit;
    double probability;
    double deviation;
    std::string severity;
};

void run_integrated_sac_bic_flagged(uint64_t common_seed) {
    std::cout << "============================================================================================\n";
    std::cout << "[1/3] Initializing Unified SAC/BIC...\n";
    std::cout << "============================================================================================\n";

    const uint64_t total_samples = 50000;
    const double n_samples = static_cast<double>(total_samples);

    // SAC Matrix: [input_bit][output_bit]
    std::vector<std::vector<uint64_t>> sac_matrix(64, std::vector<uint64_t>(64, 0));

    // BIC Matrix: [input_bit][output_j][output_k]
    std::vector<std::vector<std::vector<uint64_t>>> bic_matrix(
        64, std::vector<std::vector<uint64_t>>(64, std::vector<uint64_t>(64, 0))
    );

    // Master seeder responsible for ensuring distinct state space diversity
    std::mt19937_64 sample_seeder(common_seed);

    for (uint64_t s = 0; s < total_samples; ++s) {
        if (s % 500 == 0 || s == total_samples - 1) {
            double percent = (static_cast<double>(s + 1) / n_samples) * 100.0;
            int bar_width = 50;
            int progress = static_cast<int>((percent / 100.0) * bar_width);
            
            std::cout << "\r   [Progress]: [";
            for (int b = 0; b < bar_width; ++b) {
                if (b < progress) std::cout << "=";
                else if (b == progress) std::cout << ">";
                else std::cout << " ";
            }
            std::cout << "] " << std::fixed << std::setprecision(1) << percent << "%" << std::flush;
        }

        uint64_t unique_state_seed = sample_seeder();
        
        RCFPRNG base_engine;
        base_engine.seed_rcf(unique_state_seed);

        // Settle the newly seeded internal parameters
        base_engine.rcfi64_raw();

        for (int input_bit = 0; input_bit < 64; ++input_bit) {
            RCFPRNG engine1 = base_engine;
            RCFPRNG engine2 = base_engine;

            // Flip bit `input_bit` of the 64-bit seed and advance one warm-up step
            engine2.seed_rcf(unique_state_seed ^ (1ULL << input_bit));
            engine2.rcfi64_raw(); 

            uint64_t out1 = engine1.rcfi64_raw();
            uint64_t out2 = engine2.rcfi64_raw();
            uint64_t diff_mask = out1 ^ out2;

            for (int j = 0; j < 64; ++j) {
                bool bit_j_flipped = (diff_mask >> j) & 1ULL;
                if (bit_j_flipped) {
                    sac_matrix[input_bit][j]++;
                }

                for (int k = j + 1; k < 64; ++k) {
                    bool bit_k_flipped = (diff_mask >> k) & 1ULL;
                    if (bit_j_flipped && bit_k_flipped) {
                        bic_matrix[input_bit][j][k]++;
                    }
                }
            }
        }
    }
    
    std::cout << "\n\n[2/3] Processing Matrices and Exporting Pipeline CSVs...\n";

    std::ofstream sac_file("sac_data.csv");
    std::ofstream bic_file("bic_data.csv");
    
    if (sac_file.is_open()) sac_file << "InputBit,OutputBit,Probability\n";
    if (bic_file.is_open()) bic_file << "InputBit,OutputBitJ,OutputBitK,Correlation\n";

    double sac_total_sum = 0.0, sac_max_dev = 0.0, sac_variance_sum = 0.0;
    double bic_total_corr_sum = 0.0, bic_max_corr = 0.0;
    size_t bic_pair_count = 0;

    const double expected_p = 0.50000;
    const double sigma_p = std::sqrt(expected_p * (1.0 - expected_p) / n_samples); 
    const double threshold_3sigma = 3.0 * sigma_p; 
    const double threshold_5sigma = 5.0 * sigma_p; 

    std::vector<Anomaly> anomalies;

    for (int i = 0; i < 64; ++i) {
        for (int j = 0; j < 64; ++j) {
            double p_j = static_cast<double>(sac_matrix[i][j]) / n_samples;
            sac_total_sum += p_j;
            double dev = std::abs(p_j - expected_p);
            
            if (dev > sac_max_dev) sac_max_dev = dev;
            sac_variance_sum += (p_j - expected_p) * (p_j - expected_p);

            if (dev >= threshold_3sigma) {
                std::string level = (dev >= threshold_5sigma) ? "CRITICAL (5-Sigma+)" : "WARNING (3-Sigma)";
                anomalies.push_back({i, j, p_j, dev, level});
            }

            if (sac_file.is_open()) {
                sac_file << i << "," << j << "," << std::fixed << std::setprecision(5) << p_j << "\n";
            }
        }

        for (int j = 0; j < 63; ++j) {
            double p_j = static_cast<double>(sac_matrix[i][j]) / n_samples;
            double std_dev_j = std::sqrt(p_j * (1.0 - p_j));

            for (int k = j + 1; k < 64; ++k) {
                double p_k = static_cast<double>(sac_matrix[i][k]) / n_samples;
                double p_jk = static_cast<double>(bic_matrix[i][j][k]) / n_samples;

                double covariance = p_jk - (p_j * p_k);
                double std_dev_k = std::sqrt(p_k * (1.0 - p_k));
  
                double correlation = 0.0;
                double denominator = std_dev_j * std_dev_k;

                if (denominator > 1e-12) {
                    correlation = covariance / denominator;
                    if (correlation > 1.0) correlation = 1.0;
                    if (correlation < -1.0) correlation = -1.0;
                } else {
                    correlation = 0.0; 
                }                

                double abs_corr = std::abs(correlation);
                bic_total_corr_sum += abs_corr;
                if (abs_corr > bic_max_corr) bic_max_corr = abs_corr;
                bic_pair_count++;

                if (bic_file.is_open()) {
                    bic_file << i << "," << j << "," << k << "," << std::fixed << std::setprecision(5) << correlation << "\n";
                }
            }
        }
    }

    if (sac_file.is_open()) sac_file.close();
    if (bic_file.is_open()) bic_file.close();

    double global_sac_avg = sac_total_sum / (64.0 * 64.0);
    double sac_std_dev = std::sqrt(sac_variance_sum / (64.0 * 64.0));
    double avg_bic_correlation = (bic_pair_count > 0) ? (bic_total_corr_sum / bic_pair_count) : 0.0;

    std::cout << "============================================================================================\n";
    std::cout << "Battery Execution Complete. Consolidated Metrics Summary:\n";
    std::cout << "   >> SAC Matrix-Wide Average Probability: " << std::fixed << std::setprecision(5) << global_sac_avg << " (Target: 0.50000)\n";
    std::cout << "   >> SAC Max Single-Element Deviation:   " << std::fixed << std::setprecision(5) << sac_max_dev << "\n";
    std::cout << "   >> SAC Matrix Standard Deviation (σ):   " << std::fixed << std::setprecision(5) << sac_std_dev << " (Target: ~0.00224)\n";
    std::cout << "   >> BIC Mean Absolute Correlation:       " << std::fixed << std::setprecision(5) << avg_bic_correlation << " (Target: ~0.00357 due to noise floor)\n";
    std::cout << "   >> BIC Maximum Correlation Spike:       " << std::fixed << std::setprecision(5) << bic_max_corr << "\n";
    std::cout << "============================================================================================\n\n";

    std::cout << "[3/3] Strict Avalanche Criterion (SAC) Anomaly Report:\n";
    std::cout << "   >> Statistical Detection Filter: 3-Sigma threshold at deviation >= " << std::fixed << std::setprecision(5) << threshold_3sigma << "\n";
    
    if (anomalies.empty()) {
        std::cout << "   >> SUCCESS: No anomalous cells detected. Matrix matches uniform independence perfectly.\n";
    } else {
        std::cout << "   >> ALERT: " << anomalies.size() << " anomalous cells detected out of 4,096 total elements.\n\n";
        std::cout << "   " << std::left << std::setw(12) << "Severity" 
                  << std::setw(12) << "Input Bit" 
                  << std::setw(12) << "Output Bit" 
                  << std::setw(16) << "Probability" 
                  << "Deviation\n";
        std::cout << "   ----------------------------------------------------------------------\n";
        
        size_t print_limit = 20; 
        for (size_t idx = 0; idx < anomalies.size(); ++idx) {
            if (idx >= print_limit) {
                std::cout << "   ... and " << (anomalies.size() - print_limit) << " more anomalies suppressed from stdout terminal view.\n";
                break;
            }
            const auto& a = anomalies[idx];
            std::cout << "   " << std::left << std::setw(12) << a.severity 
                      << std::setw(12) << a.input_bit 
                      << std::setw(12) << a.output_bit 
                      << std::setw(16) << std::fixed << std::setprecision(5) << a.probability 
                      << "+" << a.deviation << "\n";
        }
    }
    std::cout << "============================================================================================\n";
}

int main() {
    uint64_t run_seed = 0x9215316bf4e01e82ULL; 
    run_integrated_sac_bic_flagged(run_seed);
    return 0;
}
