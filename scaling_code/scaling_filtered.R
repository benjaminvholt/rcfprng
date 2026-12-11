#!/usr/bin/env Rscript

if (!require("ggplot2", quietly = TRUE)) install.packages("ggplot2", repos = "https://r-project.org")
library(ggplot2)

# Load the updated C++ dataset
data <- read.csv("filtered_scaling_data.csv")
data <- subset(data, AvgCycleLength > 0)

# Compute base log2 values for the cycle metrics
data$EmpiricalLog2 <- log2(data$AvgCycleLength)

# Fit linear regression to find the exact scaling exponent (gamma)
fit <- lm(EmpiricalLog2 ~ BitWidth, data = data)
fit_summary <- summary(fit)

intercept <- coef(fit)["(Intercept)"]
se_intercept <- fit_summary$coefficients["(Intercept)", "Std. Error"]
slope <- coef(fit)["BitWidth"]
se_slope <- fit_summary$coefficients["BitWidth", "Std. Error"]
t_stat <- fit_summary$coefficients["BitWidth", "t value"]
p_val <- fit_summary$coefficients["BitWidth", "Pr(>|t|)"]
r_squared <- fit_summary$r.squared

cat("\n===================================================\n")
cat("CYCLE-LENGTH SCALING REGRESSION RESULTS\n")
cat("Model: log2(AvgCycleLength) = gamma * BitWidth + Intercept\n")
cat("---------------------------------------------------\n")
cat(sprintf("Gamma (Slope):     %.4f +/- %.4f (Random Mapping Ideal: 1.0000)\n", slope, se_slope))
cat(sprintf("Intercept:         %.4f +/- %.4f\n", intercept, se_intercept))
cat(sprintf("T-Statistic:       %.2f\n", t_stat))
cat(sprintf("P-Value:           %.4e\n", p_val))
cat(sprintf("R^2 Value:         %.6f\n", r_squared))
cat("===================================================\n\n")

# Anchor the ideal O(2^N) random-mapping reference line (Slope = 1.0) at the initial bit-width
start_log2 <- data$EmpiricalLog2[which.min(data$BitWidth)]
start_bits <- min(data$BitWidth)
data$RandomMappingLog2 <- start_log2 + 1.0 * (data$BitWidth - start_bits)

# Left-aligned plotmath labels
r2_str <- sprintf("italic(R)^2 == %.5f", r_squared)
gamma_str <- sprintf("gamma == %.4f", slope)

x_pos <- min(data$BitWidth)
y_max <- max(c(data$EmpiricalLog2, data$RandomMappingLog2))
y_span <- y_max - min(data$EmpiricalLog2)
y_pos_r2    <- y_max - (0.02 * y_span)
y_pos_gamma <- y_max - (0.12 * y_span)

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
      legend.position = "bottom",
      legend.box = "horizontal",
      legend.margin = margin(t = -2, b = 0),
      legend.text = element_text(size = 7.5),
      legend.key.size = unit(10, "pt"),
      plot.margin  = margin(4, 8, 4, 4),
      panel.background = element_rect(fill = "#FFFFFF", color = "black", linewidth = 0.5)
    )
}

p <- ggplot(data, aes(x = BitWidth)) +
  geom_line(aes(y = RandomMappingLog2, color = "Random Mapping Scaling O(2^N)"),
            linetype = "dashed", linewidth = 0.7) +
  geom_line(aes(y = EmpiricalLog2, color = "Empirical Cycle Mean"), linewidth = 0.7) +
  geom_point(aes(y = EmpiricalLog2, color = "Empirical Cycle Mean"),
             fill = "white", shape = 21, size = 2.0, stroke = 0.8) +
  annotate("text", x = x_pos, y = y_pos_r2,
           label = r2_str, parse = TRUE, hjust = 0, vjust = 1, size = 2.8, family = "Helvetica", color = "black") +
  annotate("text", x = x_pos, y = y_pos_gamma,
           label = gamma_str, parse = TRUE, hjust = 0, vjust = 1, size = 2.8, family = "Helvetica", color = "black") +
  scale_x_continuous(breaks = data$BitWidth) +
  labs(
    x = expression("State Space Bit Width " * italic(N)),
    y = expression(log[2] * " \u27e8" * italic(L)[cyc] * "\u27e9")
  ) +
  scale_color_manual(name = NULL, values = c(
    "Empirical Cycle Mean" = "#1f77b4",
    "Random Mapping Scaling O(2^N)" = "#d62728"
  )) +
  theme_publication()

# Single-Column Production Exports (3.37 in)
width_in <- 3.37
height_in <- 2.65

ggsave("orbit_collapse_scaling.pdf", plot = p, device = cairo_pdf, width = width_in, height = height_in)
ggsave("orbit_collapse_scaling.eps", plot = p, device = cairo_ps, width = width_in, height = height_in)

tiff(filename = "orbit_collapse_scaling.tiff", width = width_in, height = height_in,
     units = "in", res = 600, compression = "lzw")
print(p)
dev.off()

cat("[SUCCESS] Cycle scaling artwork exported.\n")


