# =========================================================================
# Unified SAC/BIC Academic Visualization & Statistical Verification Suite
# Fully Optimized for Common Standards (Zero-Whitespace Single-Column)
# =========================================================================
# PART 1: COMPLIANT THEMING AND SAC HEATMAP GENERATION
# =========================================================================

# Ensure required libraries are loaded
library(ggplot2)
library(dplyr)
library(readr)
library(viridis)
library(scales)

# Common theme settings optimized for high-impact journal typesetting
# Enforces Helvetica typography and keeps all text footprints between 7-9pt
theme_publication <- function() {
  theme_minimal(base_size = 9, base_family = "Helvetica") +
    theme(
      axis.title.x = element_text(size = 9, color = "black", margin = margin(t = 5)),
      axis.title.y = element_text(size = 9, color = "black", margin = margin(r = 5)),
      axis.text.x  = element_text(size = 8, color = "black"),
      axis.text.y  = element_text(size = 8, color = "black"),
      panel.grid   = element_blank(),
      legend.title = element_text(size = 8, face = "plain"),
      legend.text  = element_text(size = 7),
      legend.key.height = unit(0.35, "cm"), 
      legend.key.width  = unit(0.2, "cm"),
      legend.margin     = margin(0, 0, 0, 0),
      plot.margin       = margin(4, 4, 4, 4),
      panel.background  = element_rect(fill = "#FFFFFF", color = "black", linewidth = 0.5)
    )
}

# Initialize variables to accumulate properties for the final terminal summary table
sac_ran <- FALSE
bic_ran <- FALSE

# -------------------------------------------------------------------------
# 1. GENERATE SAC HEATMAP + GLOBAL & COMPONENT STATISTICAL VERIFICATION
# -------------------------------------------------------------------------
if (file.exists("sac_data.csv")) {
  message(">> Loading 'sac_data.csv'...")
  sac_data <- read_csv("sac_data.csv", show_col_types = FALSE)
  
  total_samples <- 50000
  
  # --- METRIC BLOCK A: GLOBAL 2D CHI-SQUARE UNIFORMITY TEST ---
  sac_counts <- sac_data %>%
    mutate(
      Observed_Flips   = round(Probability * total_samples),
      Observed_NoFlips = total_samples - Observed_Flips
    )
  
  expected_count <- total_samples * 0.5
  
  chi_sq_terms <- ((sac_counts$Observed_Flips - expected_count)^2 / expected_count) +
                  ((sac_counts$Observed_NoFlips - expected_count)^2 / expected_count)
  chi_sq_stat  = sum(chi_sq_terms)
  df_sac       = nrow(sac_data) 
  
  p_value_sac    <- pchisq(chi_sq_stat, df = df_sac, lower.tail = FALSE)
  p_string       <- if(p_value_sac < 0.001) "< 0.001" else sprintf("%.5f", p_value_sac)
  
  # --- METRIC BLOCK B: BINOMIAL COMPONENT OUTLIER VERIFICATION ---
  threshold_3sigma <- 3.0 * sqrt(0.25 / total_samples) 
  flagged_cells    <- sac_data %>% 
    filter(abs(Probability - 0.5) >= threshold_3sigma)
  
  observed_outliers <- nrow(flagged_cells)
  expected_outliers <- df_sac * 0.0027002 
  
  # Compute empirical standard deviation of the cell probabilities
  sac_observed_sigma <- sd(sac_data$Probability, na.rm = TRUE)
  
  summary_stats <- tibble(
    Metric = c("Chi-Square Test Statistic", "Degrees of Freedom (DF)", "Asymptotic p-value (Uniformity)", 
               "Observed 3-Sigma Outliers", "Expected 3-Sigma Outliers"),
    Value  = c(round(chi_sq_stat, 2), df_sac, format.pval(p_value_sac, digits = 5), 
              observed_outliers, round(expected_outliers, 2))
  )
  write_csv(summary_stats, "sac_statistical_summary.csv")
  
  # --- RENDER GENERATION ---
  sac_plot <- ggplot(sac_data, aes(x = InputBit, y = OutputBit)) +
    geom_raster(aes(fill = Probability), raster = TRUE) +
    geom_tile(data = flagged_cells, color = "white", fill = NA, linewidth = 0.4, width = 1, height = 1) +
    
    scale_fill_viridis_c(option = "plasma", limits = c(0.485, 0.515), oob = scales::squish) +
    scale_x_continuous(breaks = seq(0, 64, by = 8), expand = c(0, 0)) +
    scale_y_continuous(breaks = seq(0, 64, by = 8), expand = c(0, 0)) +
    
    coord_fixed(ratio = 1) + 
    
    labs(
      x    = expression(paste("Input Bit Position Flipping Vector (", {italic(i)}, ")")),
      y    = expression(paste("Output Stream Observed Bit Index (", {italic(j)}, ")")),
      fill = expression(paste(italic(P), "(Flip)"))
    ) +
    theme_publication()
  
  # --- COMPLETE EXPORT PIPELINE (3.37 x 2.8 INCHES TO CLIP WHITE SPACE) ---
  ggsave("sac_heatmap.eps", plot = sac_plot, device = cairo_ps, width = 3.37, height = 2.8)
  ggsave("sac_heatmap.pdf", plot = sac_plot, device = cairo_pdf, width = 3.37, height = 2.8)
  
  tiff("sac_heatmap.tiff", width = 3.37, height = 2.8, units = "in", res = 600, compression = "lzw")
  print(sac_plot)
  dev.off()
  
  message(">> Successfully generated: 'sac_heatmap' assets (EPS, PDF, TIFF) & 'sac_statistical_summary.csv'")
  sac_ran <- TRUE
  
} else {
  warning(">> Execution Skipped: 'sac_data.csv' missing.")
}
# ==============================================================================
# PART 2: FILE BUFFERED PROCESSING ENGINE & BIC UPPER TRIANGLE HEATMAP MAPS
# ==============================================================================

# -------------------------------------------------------------------------
# 2. GENERATE BIC HEATMAP (UPPER-TRIANGULAR CORRELATION MATRIX)
# -------------------------------------------------------------------------
if (file.exists("bic_data.csv")) {
  message(">> Loading 'bic_data.csv'...")
  bic_data <- read_csv("bic_data.csv", show_col_types = FALSE)
  
  # Compute absolute peak correlation across the raw ungrouped file observations
  raw_max_abs_corr <- max(abs(bic_data$Correlation), na.rm = TRUE)
  
  # Compress the high-dimensional 3D tensor to 2D channel-space coordinates
  bic_summary <- bic_data %>%
    mutate(AbsCorr = abs(Correlation)) %>%
    group_by(OutputBitJ, OutputBitK) %>%
    summarise(MeanAbsCorr = mean(AbsCorr), .groups = 'drop')
  
  # --- STATISTICAL SUMMARY FOR LOGGING ---
  bic_interactions      <- bic_summary %>% filter(OutputBitJ != OutputBitK)
  overall_mean_abs_corr <- mean(bic_interactions$MeanAbsCorr, na.rm = TRUE)
  overall_max_abs_corr  <- max(bic_interactions$MeanAbsCorr, na.rm = TRUE)
  
  # --- RENDER GENERATION ---
  bic_plot <- ggplot(bic_summary, aes(x = OutputBitJ, y = OutputBitK)) +
    geom_raster(aes(fill = MeanAbsCorr), raster = TRUE) +
    
    scale_fill_viridis_c(option = "plasma", labels = scales::label_number(accuracy = 0.0001)) + 
    scale_x_continuous(breaks = seq(0, 64, by = 8), expand = c(0, 0)) +
    scale_y_continuous(breaks = seq(0, 64, by = 8), expand = c(0, 0)) +
    
    coord_fixed(ratio = 1) + 
    
    labs(
      x    = expression(paste("Output Bit Index (", {italic(j)}, ")")),
      y    = expression(paste("Output Bit Index (", {italic(k)}, ") (Upper Triangle)")),
      fill = expression(paste("Mean |", {italic(r)}, "|"))
    ) +
    theme_publication()
  
  # --- COMPLETE EXPORT PIPELINE (3.37 x 2.8 INCHES TO CLIP WHITE SPACE) ---
  ggsave("bic_heatmap.eps", plot = bic_plot, device = cairo_ps, width = 3.37, height = 2.8)
  ggsave("bic_heatmap.pdf", plot = bic_plot, device = cairo_pdf, width = 3.37, height = 2.8)
  
  tiff("bic_heatmap.tiff", width = 3.37, height = 2.8, units = "in", res = 600, compression = "lzw")
  print(bic_plot)
  dev.off()
  
  message(">> Successfully generated: 'bic_heatmap' assets (EPS, PDF, TIFF)")
  bic_ran <- TRUE
  
} else {
  warning(">> Execution Skipped: 'bic_data.csv' missing.")
}

# -------------------------------------------------------------------------
# 3. UNIFIED TERMINAL STATISTICAL DIAGNOSTIC ENGINE (TABLE OUTPUT)
# -------------------------------------------------------------------------
cat("\n")
cat("=====================================================================\n")
cat("      STATISTICAL REPORT        \n")
cat("=====================================================================\n")
cat(sprintf(" %-42s | %-20s\n", "Statistical Metric/Property", "Observed Value"))
cat("---------------------------------------------------------------------\n")

if (sac_ran) {
  cat(sprintf(" %-42s | %-20s\n", "SAC Total Samples Evaluated", as.character(total_samples)))
  cat(sprintf(" %-42s | %-20s\n", "SAC Observed 3-Sigma Outliers", as.character(observed_outliers)))
  cat(sprintf(" %-42s | %-20s\n", "SAC Expected 3-Sigma Outliers", sprintf("%.2f", expected_outliers)))
  cat(sprintf(" %-42s | %-20s\n", "SAC 3-Sigma Threshold (|P - 0.5| >= x)", sprintf("%.5f", threshold_3sigma)))
  cat(sprintf(" %-42s | %-20s\n", "SAC Empirical Matrix Std Dev (Observed Sigma)", sprintf("%.5f", sac_observed_sigma)))
  cat(sprintf(" %-42s | %-20s\n", "SAC Chi-Square Stat (Chi-Sq)", sprintf("%.2f", chi_sq_stat)))
  cat(sprintf(" %-42s | %-20s\n", "SAC Degrees of Freedom (df)", as.character(df_sac)))
  cat(sprintf(" %-42s | %-20s\n", "SAC Asymptotic p-value", p_string))
} else {
  cat(sprintf(" %-42s | %-20s\n", "[SAC Data Simulation Block]", "Skipped/Missing Data"))
}

cat("---------------------------------------------------------------------\n")

if (bic_ran) {
  cat(sprintf(" %-42s | %-20s\n", "BIC Matrix-Wide Mean Abs Correlation (|r|)", sprintf("%.6f", overall_mean_abs_corr)))
  cat(sprintf(" %-42s | %-20s\n", "BIC Max Mean Abs Correlation (Channel Pairs)", sprintf("%.6f", overall_max_abs_corr)))
  cat(sprintf(" %-42s | %-20s\n", "BIC Raw Peak Abs Correlation Value", sprintf("%.6f", raw_max_abs_corr)))
} else {
  cat(sprintf(" %-42s | %-20s\n", "[BIC Data Simulation Block]", "Skipped/Missing Data"))
}

cat("=====================================================================\n\n")

