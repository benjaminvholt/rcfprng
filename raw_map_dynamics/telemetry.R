#!/usr/bin/env Rscript

# ====================================================================
#   RCFPRNG DATA ANALYSIS & MANUSCRIPT VISUALIZATION UTILITY
#   Version 4.2: Schema-Adaptive Empirical & Avalanche Visualization
# ====================================================================
# PART 1: COMPLIANT THEMING, DATA STREAMING, AND STATISTICAL TELEMETRY
# ====================================================================

library(ggplot2)

csv_path <- "rcfprng_validation_report.csv"
curve_path <- "hamming_divergence_curve.csv"

if (!file.exists(csv_path)) {
    stop(paste("Data file not found at:", csv_path))
}
if (!file.exists(curve_path)) {
    stop(paste("Curve file not found at:", curve_path))
}

df <- read.csv(csv_path)
df_curve <- read.csv(curve_path)

N_seeds <- nrow(df)
M_len <- 10000
ideal_lc <- M_len / 2

# Classify avalanche saturation failures (StreamSaturationSteps == -1)
df$SaturationStatus <- ifelse(df$StreamSaturationSteps < 0, "Saturation Failure", "Saturated")
valid_sat <- df[df$StreamSaturationSteps >= 0, ]

# Compute summary statistics dynamically
mean_lc <- mean(df$LinearComplexity)
var_lc <- var(df$LinearComplexity)
mean_sat_steps <- if (nrow(valid_sat) > 0) mean(valid_sat$StreamSaturationSteps) else NA
mean_lyap_nats <- if (nrow(valid_sat) > 0) mean(valid_sat$DiscreteLyapunovNats) else NA
failed_avalanches <- sum(df$StreamSaturationSteps < 0)
mean_hamming <- mean(df$MeanHammingDistance)
sd_hamming <- sd(df$MeanHammingDistance)

# --- PRINT DIAGNOSTICS FOR MANUSCRIPT TELEMETRY ---
cat("====================================================================\n")
cat("  STATISTICAL TELEMETRY ANALYSIS REPORT\n")
cat("====================================================================\n")
cat(sprintf("Total Configuration Samples (N) : %d\n", N_seeds))
cat(sprintf("Mean Linear Complexity (L)    : %.4f (Ideal: %.2f)\n", mean_lc, ideal_lc))
cat(sprintf("Linear Complexity Variance     : %.4f (Theoretical ideal: 1.0617)\n", var_lc))
cat(sprintf("Minimum Observed Complexity    : %d\n", min(df$LinearComplexity)))
cat(sprintf("Maximum Observed Complexity    : %d\n", max(df$LinearComplexity)))
cat(sprintf("Mean Steps to Saturation       : %.4f steps\n", mean_sat_steps))
cat(sprintf("Mean Discrete Lyapunov (λ)     : %.4f nats/step\n", mean_lyap_nats))
cat(sprintf("Avalanche Saturation Failures  : %d\n", failed_avalanches))
cat(sprintf("Mean Output Hamming Delta      : %.4f ± %.4f bits (Ideal: 32.0000 ± 0.0566)\n", mean_hamming, sd_hamming))
cat(sprintf("Mean Abs. Monobit Z-Score      : %.4f (Ideal: < 1.96)\n", mean(abs(df$MonobitZScore))))
cat(sprintf("Mean Execution Speed per Seed  : %.2f ms\n", mean(df$ExecTimeMS)))
cat("====================================================================\n\n")

# --- COMMON THEME SETTINGS OPTIMIZED FOR PUBLISHING ---
# Enforces Helvetica typography, plain weights, and compact text sizes (7-9pt)
theme_publication <- function() {
  theme_minimal(base_size = 9, base_family = "Helvetica") +
    theme(
      axis.title.x = element_text(size = 9, color = "black", margin = margin(t = 5)),
      axis.title.y = element_text(size = 9, color = "black", margin = margin(r = 5)),
      axis.text.x  = element_text(size = 8, color = "black"),
      axis.text.y  = element_text(size = 8, color = "black"),
      panel.grid.major = element_line(color = "#EAEAEA", linewidth = 0.25),
      panel.grid.minor = element_blank(),
      legend.title = element_text(size = 8, face = "plain"),
      legend.text  = element_text(size = 7),
      plot.margin  = margin(4, 4, 4, 4),
      panel.background = element_rect(fill = "#FFFFFF", color = "black", linewidth = 0.5)
    )
}

# ====================================================================
# PART 2: GRAPHIC RENDERING GENERATION AND PRODUCTION PIPELINES
# ====================================================================

# --------------------------------------------------------------------
# LINEAR COMPLEXITY DISTRIBUTION HISTOGRAM (LINE ART TYPE)
# --------------------------------------------------------------------
hist_counts <- table(df$LinearComplexity)
peak_bin_y <- max(as.numeric(hist_counts))

plot_lc <- ggplot(df, aes(x = LinearComplexity)) +
    geom_histogram(binwidth = 1, fill = "#1f77b4", color = "white", alpha = 0.85) +
    geom_vline(xintercept = mean_lc, color = "#d62728", linetype = "dashed", linewidth = 0.5) +
    annotate("text", x = mean_lc + 0.5, y = peak_bin_y * 0.88, 
             label = sprintf("Mean\nL = %.3f", mean_lc), 
             color = "#d62728", family = "Helvetica", size = 2.5, hjust = 0) +
    labs(
        x = "Linear Complexity Value (L)",
        y = "Frequency Count"
    ) +
    scale_x_continuous(breaks = seq(4994, 5008, by = 2)) +
    theme_publication() +
    coord_cartesian(clip = "off") + 
    theme(plot.margin = margin(4, 14, 4, 4))

# --- Linear Complexity Histogram Export Pipelines (3.37 in Single-Column Scale) ---
ggsave("linear_complexity_dist.eps", plot = plot_lc, device = cairo_ps, width = 3.37, height = 2.5)
ggsave("linear_complexity_dist.pdf", plot = plot_lc, device = cairo_pdf, width = 3.37, height = 2.5)

tiff("linear_complexity_dist.tiff", width = 3.37, height = 2.5, units = "in", res = 1200, compression = "lzw")
print(plot_lc)
dev.off()

# --------------------------------------------------------------------
# MID-STREAM 1-BIT PERTURBATION AVALANCHE GROWTH CURVE
# --------------------------------------------------------------------
# Auto-detect whether hamming_divergence_curve.csv uses the new or legacy schema
if ("MeanOutputHamming" %in% names(df_curve)) {
    y_col <- df_curve$MeanOutputHamming
    sd_col <- df_curve$StdDevOutputHamming
} else if ("MeanHammingDistance" %in% names(df_curve)) {
    y_col <- df_curve$MeanHammingDistance
    sd_col <- df_curve$StdDevHammingDistance
} else {
    stop("Error: Expected Hamming columns not found in hamming_divergence_curve.csv")
}

df_curve$PlotMean <- y_col
df_curve$Lower <- pmax(0, y_col - sd_col)
df_curve$Upper <- pmin(64, y_col + sd_col)

plot_avalanche <- ggplot(df_curve, aes(x = Step, y = PlotMean)) +
    geom_hline(yintercept = 32.0, color = "#d62728", linetype = "dashed", linewidth = 0.5) +
    geom_ribbon(aes(ymin = Lower, ymax = Upper), fill = "#1f77b4", alpha = 0.20) +
    geom_line(color = "#1f77b4", linewidth = 0.7) +
    geom_point(color = "#1f77b4", size = 1.2) +
    annotate("text", x = max(df_curve$Step), y = 37.2, 
             label = "Ideal Avalanche Saturation (32 bits)", 
             color = "#d62728", family = "Helvetica", size = 2.3, hjust = 1, vjust = 0) +
    annotate("text", x = max(df_curve$Step), y = 6.0, 
             label = sprintf("Saturation: %.2f steps\nDiscrete λ = %.3f nats/step", 
                             mean_sat_steps, mean_lyap_nats), 
             color = "black", family = "Helvetica", size = 2.4, hjust = 1, vjust = 0) +
    labs(
        x = "Map Iteration Step After 1-Bit State Flip",
        y = "Mean Hamming Distance (bits)"
    ) +
    scale_x_continuous(breaks = seq(0, 20, by = 4)) +
    scale_y_continuous(limits = c(0, 42), breaks = seq(0, 40, by = 10)) +
    theme_publication() +
    coord_cartesian(clip = "off") +
    theme(plot.margin = margin(4, 8, 4, 4))

# --- Avalanche Divergence Curve Export Pipelines (3.37 in Single-Column Scale) ---
ggsave("avalanche_divergence_curve.eps", plot = plot_avalanche, device = cairo_ps, width = 3.37, height = 2.5)
ggsave("avalanche_divergence_curve.pdf", plot = plot_avalanche, device = cairo_pdf, width = 3.37, height = 2.5)

tiff("avalanche_divergence_curve.tiff", width = 3.37, height = 2.5, units = "in", res = 1200, compression = "lzw")
print(plot_avalanche)
dev.off()

cat("[+] Complete: All figures successfully generated.\n")

