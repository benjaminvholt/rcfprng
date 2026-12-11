# ==============================================================================
# Publication Visualization Script - 100% REPRODUCIBLE VERSION
# Target Footprint: Single-Column Format (3.37 inches width)
# Output Formats: PDF (Vector), TIFF (High-Res Raster), EPS (Cairo-Vector Fixed)
# ==============================================================================

if (!requireNamespace("ggplot2", quietly = TRUE)) install.packages("ggplot2")
if (!requireNamespace("dplyr", quietly = TRUE)) install.packages("dplyr")
library(ggplot2)
library(dplyr)

csv_path <- "lyapunov_results.csv"

if (!file.exists(csv_path)) {
  stop(paste("Error: File '", csv_path, "' not found. Run your deterministic C++ binary first.", sep=""))
}

# Ingest, filter, and explicitly SORT to ensure identical layer-stacking graphics
data <- read.csv(csv_path) %>%
  mutate(
    Lambda1 = as.numeric(Lambda1),
    Lambda2 = as.numeric(Lambda2)
  ) %>%
  filter(!is.na(Lambda1) & !is.infinite(Lambda1)) %>%
  arrange(x0, x1) 

# Calculate the 99% Confidence Interval for the Mean Lambda1
n_samples <- nrow(data)

if (n_samples < 2) {
  cat("Warning: Not enough valid rows to compute a confidence interval.\n")
} else {
  mean_l1 <- mean(data$Lambda1)
  sd_l1   <- sd(data$Lambda1)
  se_l1   <- sd_l1 / sqrt(n_samples)
  
  t_critical <- qt(0.995, df = n_samples - 1)
  margin_error <- t_critical * se_l1
  ci_lower     <- mean_l1 - margin_error
  ci_upper     <- mean_l1 + margin_error
  
  cat("\n=========================================================\n")
  cat("Statistical Summary (FULLY DETERMINISTIC RUN):\n")
  cat(paste("  Number of valid samples analyzed (N):", n_samples, "\n"))
  cat(paste("  Sample Mean (Lambda 1):             ", round(mean_l1, 6), "\n"))
  cat(paste("  Sample Standard Deviation:          ", round(sd_l1, 6), "\n"))
  cat(paste("  Standard Error of the Mean:         ", round(se_l1, 6), "\n"))
  cat(paste("  99% Confidence Interval (Mean L1):  [", round(ci_lower, 6), ", ", round(ci_upper, 6), "]\n"))
  cat("=========================================================\n\n")
}

# Construct the publication-grade plot
pub_plot <- ggplot(data, aes(x = x0, y = x1, color = Lambda1)) +
  geom_point(size = 0.8, alpha = 0.95) +
  
  scale_color_viridis_c(
    name = expression(italic(lambda)),
    option = "plasma"
  ) +
  
  labs(
    x = expression(italic(x)[0]),
    y = expression(italic(x)[1])
  ) +
  
  coord_cartesian(xlim = c(0, 1), ylim = c(0, 1)) +
  
  theme_bw(base_size = 10, base_family = "Helvetica") + 
  theme(
    axis.title        = element_text(size = 10, color = "black"),
    axis.text         = element_text(size = 9, color = "black"),
    legend.title      = element_text(size = 9, color = "black"),
    legend.text       = element_text(size = 8, color = "black"),
    legend.position   = "right",
    legend.key.height = unit(0.35, "inches"),
    legend.key.width  = unit(0.12, "inches"),
    panel.grid.major  = element_blank(),
    panel.grid.minor  = element_blank(),
    panel.border      = element_rect(linewidth = 0.7, color = "black"),
    axis.ticks        = element_line(linewidth = 0.5, color = "black")
  )

# Export as PDF (Standard Vector)
ggsave(filename = "fig_lyapunov_map.pdf", plot = pub_plot, width = 3.37, height = 3.37, units = "in", device = "pdf")

# Export as EPS (FORCED TO CAIRO_PS TO HANDLE TRANSPARENCY AND GRADIENTS CORRECTLY)
ggsave(filename = "fig_lyapunov_map.eps", plot = pub_plot, width = 3.37, height = 3.37, units = "in", device = cairo_ps)

# Export as high-resolution raster backup (600 DPI)
ggsave(filename = "fig_lyapunov_map.tiff", plot = pub_plot, width = 3.37, height = 3.37, units = "in", dpi = 600, device = "tiff")

cat("Success: Fully matching plots generated safely!\n")

