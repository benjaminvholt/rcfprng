#!/usr/bin/env Rscript

suppressPackageStartupMessages({
  library(ggplot2)
  library(scales)
})

csv_filename <- "survival_scaling_data.csv"

# ==========================================
# 1. Verification Safeguards
# ==========================================
if (!file.exists(csv_filename)) {
  cat(" [ERROR] Cannot find '", csv_filename, "'\n", sep="")
  quit(status = 1)
}
if (file.info(csv_filename)$size == 0) {
  cat(" [ERROR] '", csv_filename, "' is empty (0 bytes).\n", sep="")
  quit(status = 1)
}

data <- read.csv(csv_filename, stringsAsFactors = FALSE)

# ==========================================
# 2. Header Normalization
# ==========================================
clean_names <- gsub("[._ ]", "", tolower(colnames(data)))

colnames(data)[clean_names %in% c("absorbedmeansteps", "avgsurvivalsteps", "mean")] <- "Mean"
colnames(data)[clean_names %in% c("bitwidth", "bits", "b")] <- "BitWidth"
colnames(data)[clean_names %in% c("absorbedstddev", "stddev", "sigma")] <- "StdDev"
colnames(data)[clean_names %in% c("samplesize", "samples", "n")] <- "SampleSize"

if (!all(c("Mean", "BitWidth", "StdDev", "SampleSize") %in% colnames(data))) {
  cat(" [ERROR] Required column names couldn't be automatically mapped.\n")
  cat(" Present columns: ", paste(colnames(data), collapse=", "), "\n")
  quit(status = 1)
}

data$Mean <- as.numeric(data$Mean)
data$BitWidth <- as.numeric(data$BitWidth)

# ==========================================
# 3. Log-Domain Regression & Variable Extraction
# ==========================================
model <- lm(log2(Mean) ~ BitWidth, data = data)
model_summary <- summary(model)

alpha <- model_summary$coefficients["BitWidth", "Estimate"]
se_alpha <- model_summary$coefficients["BitWidth", "Std. Error"]
t_stat <- model_summary$coefficients["BitWidth", "t value"]
p_val <- model_summary$coefficients["BitWidth", "Pr(>|t|)"]
intercept <- model_summary$coefficients["(Intercept)", "Estimate"]
r_squared <- model_summary$r.squared

cat("\n====================================================================\n")
cat("SINGULARITY BOUNDARY SCALING REGRESSION RESULTS\n")
cat("Model: log2(Absorbed Mean Escape Time) ~ alpha * BitWidth + Intercept\n")
cat("--------------------------------------------------------------------\n")
cat(sprintf("Scaling Coefficient (alpha):       %.4f  (Ideal: 1.0000 for Boundary O(2^N))\n", alpha))
cat(sprintf("Standard Error of alpha:           %.4f\n", se_alpha))
cat(sprintf("T-Statistic:                       %.2f\n", t_stat))
cat(sprintf("P-Value:                           %.4e\n", p_val))
cat(sprintf("Intercept (log2 constant):         %.4f\n", intercept))
cat(sprintf("Coefficient of Determination (R²): %.6f\n", r_squared))
cat("====================================================================\n\n")

# ==========================================
# 4. Theoretical 90% Exponential Quantile Bars (5th to 95th Percentile)
# ==========================================
data$YMin <- 0.051293 * data$Mean
data$YMax <- 2.995732 * data$Mean

# ==========================================
# 5. Single-Column Figure Construction (3.37 in)
# ==========================================
r2_str <- sprintf("italic(R)^2 == %.5f", r_squared)
alpha_str <- sprintf("alpha == %.4f", alpha)

y_pos_line1 <- max(data$YMax)
y_pos_line2 <- 10^(log10(max(data$YMax)) - 0.55)

theme_publication <- function() {
  theme_minimal(base_size = 9, base_family = "Helvetica") +
    theme(
      plot.title = element_blank(),
      plot.subtitle = element_blank(),
      axis.title.x = element_text(size = 9, color = "black", margin = margin(t = 5)),
      axis.title.y = element_text(size = 9, color = "black", margin = margin(r = 5)),
      axis.text.x  = element_text(size = 8, color = "black"),
      axis.text.y  = element_text(size = 8, color = "black"),
      panel.grid.major = element_line(color = "#EAEAEA", linewidth = 0.25),
      panel.grid.minor = element_blank(),
      plot.margin  = margin(4, 8, 4, 4),
      panel.background = element_rect(fill = "#FFFFFF", color = "black", linewidth = 0.5)
    )
}

p <- ggplot(data, aes(x = BitWidth, y = Mean)) +
  geom_errorbar(aes(ymin = YMin, ymax = YMax), width = 0.4, linewidth = 0.4, color = "black") +
  geom_line(color = "#1f77b4", linewidth = 0.7) +
  geom_point(color = "#1f77b4", fill = "white", shape = 21, size = 2.0, stroke = 0.8) +
  annotate("text", x = min(data$BitWidth), y = y_pos_line1, 
           label = r2_str, parse = TRUE, hjust = 0, vjust = 1, size = 2.8, family = "Helvetica", color = "black") +
  annotate("text", x = min(data$BitWidth), y = y_pos_line2, 
           label = alpha_str, parse = TRUE, hjust = 0, vjust = 1, size = 2.8, family = "Helvetica", color = "black") +
  scale_x_continuous(breaks = data$BitWidth) +
  scale_y_log10(
    breaks = 10^(0:6),
    labels = trans_format("log10", math_format(10^.x))
  ) +
  labs(
    x = expression("State Space Bit Width " * italic(N)),
    y = expression("Mean Survival Steps \u27e8" * tau[abs] * "\u27e9")
  ) +
  theme_publication()

# ==========================================
# 6. Save in Multiple Production Formats
# ==========================================
ggsave("survival_scaling_plot.eps", plot = p, device = cairo_ps, width = 3.37, height = 2.5)
ggsave("survival_scaling_plot.pdf", plot = p, device = cairo_pdf, width = 3.37, height = 2.5)

tiff("survival_scaling_plot.tiff", width = 3.37, height = 2.5, units = "in", res = 600, compression = "lzw")
print(p)
dev.off()

cat(" [SUCCESS] Plots successfully written to current directory:\n")
cat("           -> survival_scaling_plot.eps\n")
cat("           -> survival_scaling_plot.pdf\n")
cat("           -> survival_scaling_plot.tiff\n")

