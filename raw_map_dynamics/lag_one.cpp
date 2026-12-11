#include <iostream>
#include <vector>
#include <cstdint>
#include <fstream>
#include <sstream>
#include <cmath>
#include <iomanip>
#include <algorithm>
#include "../src/rcf.h"

// =================================================================
// 1. SINGLE-STREAM EQUIDISTRIBUTION & SERIAL CORRELATION MONITOR
// =================================================================
class RCFPRNGStreamMonitor {
private:
    std::ofstream txt_stream;

    int last_bit;
    uint64_t transition_matrix[2][2]; // [0->0], [0->1], [1->0], [1->1]

    uint64_t total_bytes;
    std::vector<uint64_t> byte_frequencies;

public:
    RCFPRNGStreamMonitor() : byte_frequencies(256, 0) {
        reset();
    }

    void initialize_telemetry(const std::string& txt_path) {
        if (!txt_path.empty()) {
            txt_stream.open(txt_path);
        }
    }

    void reset() {
        last_bit = -1;
        total_bytes = 0;
        std::fill(byte_frequencies.begin(), byte_frequencies.end(), 0);
        for (int i = 0; i < 2; ++i) {
            for (int j = 0; j < 2; ++j) {
                transition_matrix[i][j] = 0;
            }
        }
    }

    void monitor_word(uint64_t out) {
        if (txt_stream.is_open()) {
            txt_stream << out << "\n";
        }

        // 1. Accumulate 8-bit byte categories for Chi-Square equidistribution
        for (int i = 0; i < 8; ++i) {
            uint8_t byte_val = static_cast<uint8_t>((out >> (i * 8)) & 0xFF);
            byte_frequencies[byte_val]++;
            total_bytes++;
        }

        // 2. Accumulate lag-1 bit-to-bit Markov transitions
        for (int i = 63; i >= 0; --i) {
            int current_bit = static_cast<int>((out >> i) & 1ULL);
            if (last_bit != -1) {
                transition_matrix[last_bit][current_bit]++;
            }
            last_bit = current_bit;
        }
    }

    void close_files() {
        if (txt_stream.is_open()) {
            txt_stream.close();
        }
    }

    void write_final_metrics_report(const std::string& report_path) {
        if (total_bytes == 0) return;

        long double n00 = transition_matrix[0][0];
        long double n01 = transition_matrix[0][1];
        long double n10 = transition_matrix[1][0];
        long double n11 = transition_matrix[1][1];
        long double denom = std::sqrt((n00 + n01) * (n10 + n11) * (n00 + n10) * (n01 + n11));
        double serial_corr = (denom > 0.0L) ? static_cast<double>((n00 * n11 - n01 * n10) / denom) : 0.0;

        double expected_weight = static_cast<double>(total_bytes) / 256.0;
        double chi_sq = 0.0;
        for (int i = 0; i < 256; ++i) {
            double diff = static_cast<double>(byte_frequencies[i]) - expected_weight;
            chi_sq += (diff * diff) / expected_weight;
        }

        std::ostringstream oss;
        oss << "=================================================================\n";
        oss << "   RCFPRNG SERIAL CORRELATION & BYTE EQUIDISTRIBUTION REPORT     \n";
        oss << "=================================================================\n\n";
        oss << "1. LAG-1 SERIAL BIT-LEVEL TRANSITION CORRELATION\n";
        oss << "   - [0->0]: " << static_cast<uint64_t>(n00) << " | [0->1]: " << static_cast<uint64_t>(n01) << "\n";
        oss << "   - [1->0]: " << static_cast<uint64_t>(n10) << " | [1->1]: " << static_cast<uint64_t>(n11) << "\n";
        oss << "   - Serial Correlation Coeff. (r1) : " << std::fixed << std::setprecision(6) << serial_corr << " (Ideal: 0.000000)\n\n";
        oss << "2. 8-BIT BYTE-LEVEL CHI-SQUARE EQUIDISTRIBUTION TEST (df = 255)\n";
        oss << "   - Total Sampled Bytes            : " << total_bytes << "\n";
        oss << "   - Expected Bin Frequency         : " << expected_weight << "\n";
        oss << "   - Chi-Square Statistic (chi^2)   : " << chi_sq << " (99% Range: 198.2 to 319.3)\n\n";
        oss << "=================================================================\n";

        std::string report_str = oss.str();

        // Output to terminal
        std::cout << "\n\n" << report_str << std::flush;

        // Output to report file
        std::ofstream report(report_path);
        if (report.is_open()) {
            report << report_str;
            report.close();
        }
    }
};

// =================================================================
// 2. TERMINAL PROGRESS BAR & MAIN EXECUTION LOOP
// =================================================================
void display_progress_bar(size_t current_step, size_t total_steps) {
    size_t update_frequency = total_steps / 100;
    if (update_frequency == 0) update_frequency = 1;

    if (current_step % update_frequency == 0 || current_step == total_steps - 1) {
        double percentage = (static_cast<double>(current_step + 1) / total_steps) * 100.0;
        int bar_width = 40;
        int progress = static_cast<int>((percentage / 100.0) * bar_width);

        std::cout << "\r[*] Progress: [";
        for (int i = 0; i < bar_width; ++i) {
            if (i < progress) std::cout << "=";
            else if (i == progress) std::cout << ">";
            else std::cout << " ";
        }
        std::cout << "] " << std::fixed << std::setprecision(1) << percentage << "%" << std::flush;
    }
}

int main() {
    std::ios_base::sync_with_stdio(false);
    std::cin.tie(NULL);

    RCFPRNG engine;
    RCFPRNGStreamMonitor monitor;

    monitor.initialize_telemetry("stream_outputs.txt");

    uint64_t initial_seed = 0x9215316bf4e01e82ULL;
    engine.seed_rcf(initial_seed);
    monitor.reset();

    std::cout << "===========================================================\n";
    std::cout << "  RCFPRNG SINGLE-STREAM EQUIDISTRIBUTION & SERIAL MONITOR\n";
    std::cout << "===========================================================\n\n";

    const size_t TOTAL_WORDS = 500000; // 500,000 total 64-bit words (32,000,000 bits)

    for (size_t step = 0; step < TOTAL_WORDS; ++step) {
        display_progress_bar(step, TOTAL_WORDS);
        uint64_t output_word = engine.rcfi64_raw();
        monitor.monitor_word(output_word);
    }

    monitor.close_files();
    monitor.write_final_metrics_report("experimental_verification_report.txt");

    std::cout << "\n[+] Diagnostics complete. Report saved to experimental_verification_report.txt\n";
    return 0;
}
