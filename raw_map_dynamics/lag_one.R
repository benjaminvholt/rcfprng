#!/usr/bin/env Rscript

# ==============================================================================
# HIGH-PERFORMANCE SCIENTIFIC VISUALIZATION SUITE FOR LARGE DATASETS
# ==============================================================================

options(repos = c(CRAN = "https://r-project.org"))

# --- CORE SCIENTIFIC TOOLKIT DEPENDENCIES ---
if (!require("ggplot2", quietly = TRUE)) install.packages("ggplot2")
if (!require("data.table", quietly = TRUE)) install.packages("data.table")
if (!require("ggrastr", quietly = TRUE)) install.packages("ggrastr")

library(ggplot2)
library(data.table)
library(ggrastr)

# --- THEME SCHEMA: REFINED SINGLE-COLUMN NO-TITLE FRAMEWORK ---
# Employs clean Helvetica typography, standard 8-9 pt scaling, and complete
# suppression of inline title objects.
theme_publication <- function() {
  theme_minimal(base_size = 9, base_family = "Helvetica") + 
    theme(
      plot.title = element_blank(),       # INLINE TITLES SUPPRESSED
      plot.subtitle = element_blank(),    # INLINE SUBTITLES SUPPRESSED
      axis.title.x = element_text(size = 9, color = "black", margin = margin(t = 5)),
      axis.title.y = element_text(size = 9, color = "black", margin = margin(r = 5)),
      axis.text.x = element_text(size = 8, color = "black"),
      axis.text.y = element_text(size = 8, color = "black"),
      legend.title = element_text(size = 8, face = "plain"),
      legend.text = element_text(size = 7),
      legend.key.size = unit(0.3, "cm"),
      legend.margin = margin(0, 0, 0, 0),
      plot.margin = margin(4, 6, 4, 4),
      panel.background = element_rect(fill = "#FFFFFF", color = "black", linewidth = 0.5), 
      panel.grid.major = element_line(color = "#EAEAEA", linewidth = 0.25),                
      panel.grid.minor = element_blank()
    )
}

# ==============================================================================
# PHASE SPACE TOPOLOGY & DENSITY SCATTER PORTRAIT
# ==============================================================================
if (!file.exists("stream_outputs.txt")) {
  stop("Input file not found: stream_outputs.txt")
}

cat("[*] Processing return map coordinates...\n")
raw_strings <- fread("stream_outputs.txt", header = FALSE, colClasses = "character")$V1
raw_outputs <- as.numeric(raw_strings)
rm(raw_strings)
raw_outputs <- raw_outputs[!is.na(raw_outputs)]

max_64bit <- 18446744073709551615
norm_outputs <- raw_outputs / max_64bit
rm(raw_outputs)

total_samples <- length(norm_outputs)
phase_space_df <- data.frame(
  X_n = norm_outputs[1:(total_samples - 1)],
  X_next = norm_outputs[2:total_samples]
)
rm(norm_outputs)

dynamic_bins <- max(50, min(500, round(0.7 * sqrt(total_samples))))

# Base plot for EPS/TIFF: Flush [0, 1]^2 unit square with single-stream indexing
p1_scatter <- ggplot(phase_space_df, aes(x = X_n, y = X_next)) +
  geom_bin2d(bins = dynamic_bins) +
  scale_fill_viridis_c(option = "inferno") + 
  scale_x_continuous(limits = c(0, 1), expand = c(0, 0), breaks = seq(0, 1, by = 0.25)) +
  scale_y_continuous(limits = c(0, 1), expand = c(0, 0), breaks = seq(0, 1, by = 0.25)) +
  labs(x = expression(italic(X)[t]/2^64), y = expression(italic(X)[t+1]/2^64), fill = "Count") +
  coord_fixed(ratio = 1) + 
  theme_publication()

# --- Figure Export Pipeline (3.37 in Single-Column Scale) ---
ggsave("phase_space_scatter.eps", plot = p1_scatter, device = cairo_ps, width = 3.37, height = 2.8)

# PDF optimization: Rasterizing only the dense data layer drops file size massively
p1_pdf <- ggplot(phase_space_df, aes(x = X_n, y = X_next)) +
  ggrastr::rasterise(geom_bin2d(bins = dynamic_bins), dpi = 300) +
  scale_fill_viridis_c(option = "inferno") + 
  scale_x_continuous(limits = c(0, 1), expand = c(0, 0), breaks = seq(0, 1, by = 0.25)) +
  scale_y_continuous(limits = c(0, 1), expand = c(0, 0), breaks = seq(0, 1, by = 0.25)) +
  labs(x = expression(italic(X)[t]/2^64), y = expression(italic(X)[t+1]/2^64), fill = "Count") +
  coord_fixed(ratio = 1) + 
  theme_publication()
ggsave("phase_space_scatter.pdf", plot = p1_pdf, device = cairo_pdf, width = 3.37, height = 2.8)

tiff("phase_space_scatter.tiff", width = 3.37, height = 2.8, units = "in", res = 600, compression = "lzw")
print(p1_scatter)
dev.off()

rm(phase_space_df, p1_scatter, p1_pdf)
gc()
cat("[+] Phase-space portraits exported successfully.\n")

