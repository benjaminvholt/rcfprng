# =========================================================================
# LYAPUNOV EXPONENT DISPERSION PORTRAIT & BIFURCATION PROFILER (4-FIGURE BATCH)
# PROTOCOL: PURE BASE R VECTOR SUB-PIXEL PRECISION MAPPING (NO PACKAGES)
# FEATURES: PDF 1.4 LaTeX Compatibility + Unobstructed Legend + 99% CI
# =========================================================================

t_start <- Sys.time()
cat(sprintf("[%s] Starting R visualization pipeline...\n", format(t_start, "%H:%M:%S")))

csv_files    <- c("data_fig1.csv", "data_fig2.csv", "data_fig3.csv", "data_fig4.csv")
out_prefixes <- c("fig1a", "fig1b", "fig1c", "fig9")
base_palette <- c("#1f77b4", "#d62728", "#2ca02c", "#9467bd", "#ff7f0e", "#8c564b", "#e377c2", "#17becf")

plot_micro_squares <- function(x_data, y_data, alpha_data) {
  unique_alphas   <- sort(unique(round(alpha_data, 8)))
  has_multi_alpha <- length(unique_alphas) > 1
  
  par(mar = c(3.2, 3.2, 0.5, 0.5), mgp = c(2, 0.6, 0), las = 1, tcl = -0.3)
  
  # Add 14% top headroom only when rendering a multi-alpha legend so curves are never clipped
  y_range <- range(y_data)
  y_limits <- if (has_multi_alpha) {
    c(y_range[1], y_range[2] + 0.14 * diff(y_range))
  } else {
    y_range
  }
  
  plot(x_data, y_data, 
       type = "n",
       ylim = y_limits,
       xlab = expression(italic(r)), 
       ylab = expression(italic(lambda)),
       bty = "l")
  
  usr_coords   <- par("usr")
  pixel_width  <- diff(usr_coords[1:2]) / (3.37 * 600)
  pixel_height <- diff(usr_coords[3:4]) / (2.8 * 600)
  
  scale_factor <- 0.5
  dx <- pixel_width  * scale_factor
  dy <- pixel_height * scale_factor
  
  if (!has_multi_alpha) {
    rect(xleft   = x_data - dx, 
         ybottom = y_data - dy, 
         xright  = x_data + dx, 
         ytop    = y_data + dy, 
         col     = "#1f77b4", 
         border  = NA)
  } else {
    colors <- rep(base_palette, length.out = length(unique_alphas))
    
    for (k in seq_along(unique_alphas)) {
      idx <- abs(alpha_data - unique_alphas[k]) < 1e-8
      rect(xleft   = x_data[idx] - dx, 
           ybottom = y_data[idx] - dy, 
           xright  = x_data[idx] + dx, 
           ytop    = y_data[idx] + dy, 
           col     = colors[k], 
           border  = NA)
    }
    
    # Single-row horizontal legend across the top headroom with opaque white background
    legend_labels <- as.expression(lapply(unique_alphas, function(a) bquote(alpha == .(a))))
    legend("top", 
           legend    = legend_labels, 
           fill      = colors, 
           border    = NA, 
           horiz     = TRUE,
           bty       = "o", 
           bg        = "white",
           box.col   = NA,
           cex       = 0.68,
           x.intersp = 0.45)
  }
}

for (i in seq_along(csv_files)) {
  csv_path <- csv_files[i]
  prefix   <- out_prefixes[i]
  
  if (!file.exists(csv_path)) {
    warning(paste("Missing CSV input file:", csv_path, "- Skipping."))
    next
  }
  
  cat(sprintf("[%s] Reading %s -> %s...\n", format(Sys.time(), "%H:%M:%S"), csv_path, prefix))
  df <- read.csv(csv_path, header = TRUE, colClasses = c("numeric", "numeric", "numeric"))
  
  valid_indices <- is.finite(df$r) & is.finite(df$lyap) & is.finite(df$alpha)
  x_clean       <- df$r[valid_indices]
  y_clean       <- df$lyap[valid_indices]
  alpha_clean   <- df$alpha[valid_indices]
  n_samples     <- length(y_clean)
  
  if (n_samples >= 2) {
    mean_l1      <- mean(y_clean)
    sd_l1        <- sd(y_clean)
    se_l1        <- sd_l1 / sqrt(n_samples)
    t_critical   <- qt(0.995, df = n_samples - 1)
    margin_error <- t_critical * se_l1
    ci_lower     <- mean_l1 - margin_error
    ci_upper     <- mean_l1 + margin_error
    
    cat("\n=========================================================\n")
    cat(paste0("Statistical Summary - ", toupper(prefix), " (", csv_path, "):\n"))
    cat(paste("  Number of valid samples analyzed (N):", n_samples, "\n"))
    cat(paste("  Sample Mean (Lambda 1):             ", round(mean_l1, 6), "\n"))
    cat(paste("  Sample Standard Deviation:          ", round(sd_l1, 6), "\n"))
    cat(paste("  Standard Error of the Mean:         ", round(se_l1, 6), "\n"))
    cat(paste("  99% Confidence Interval (Mean L1):  [", round(ci_lower, 6), ", ", round(ci_upper, 6), "]\n"))
    cat("=========================================================\n")
  }
  
  # --- Pipeline A: Vector EPS ---
  cairo_ps(paste0(prefix, ".eps"), width = 3.37, height = 2.8, pointsize = 9, family = "sans")
  plot_micro_squares(x_clean, y_clean, alpha_clean)
  dev.off()
  
  # --- Pipeline B: LaTeX-Safe Vector PDF 1.4 (no Cairo page groups) ---
  pdf(paste0(prefix, ".pdf"), width = 3.37, height = 2.8, pointsize = 9, 
      family = "Helvetica", version = "1.4", useDingbats = FALSE)
  plot_micro_squares(x_clean, y_clean, alpha_clean)
  dev.off()
  
  # --- Pipeline C: Lossless 600 DPI TIFF ---
  tiff(paste0(prefix, ".tiff"), width = 3.37, height = 2.8, units = "in", res = 600,
       family = "sans", compression = "lzw", type = "cairo")
  plot_micro_squares(x_clean, y_clean, alpha_clean)
  dev.off()
  
  cat(sprintf("[%s] [+] Deployed %s.eps, %s.pdf, and %s.tiff\n",
              format(Sys.time(), "%H:%M:%S"), prefix, prefix, prefix))
}

elapsed <- round(as.numeric(difftime(Sys.time(), t_start, units = "secs")), 2)
cat(sprintf("\n[+] Execution Finished in %s seconds.\n", elapsed))

