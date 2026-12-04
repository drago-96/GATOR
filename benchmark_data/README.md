# Benchmark data used in the paper

**Camera-ready version (PKC 2027):** the data behind the final tables and figure is in
[`pkc2027/`](pkc2027/README.md), measured on a single machine (Intel Xeon Platinum 8581C).
The files directly in this directory are the data of the submitted version, described
below.

This directory includes the raw CSV files needed to reproduce the paper's
standard tables and cross-action tradeoff plot. Sizes in the CSV files are raw
bytes and timings are seconds. Timing columns contain arithmetic means and
sample standard deviations.

- `*_standard_full.csv` underlies the four standard benchmark tables. The
  CSI-FiSh rows use 20 trials; the LESS, MEDS, and ALTEQ rows use 100 trials.
- `*_native_presign_sweep.csv` underlies the cross-action tradeoff plot. The
  CSI-FiSh rows use 5 trials; the other actions use 10 trials.
- `*_native_keygen.csv` supplies public-key sizes for that plot and uses 100
  trials per parameter point.

CSI-FiSh and LESS were measured on an Intel Xeon Platinum 8581C at 2.30 GHz.
MEDS and ALTEQ were measured on an Apple M1 Max. Cross-action timing comparisons
are therefore indicative rather than head-to-head.

To regenerate the standard tables, run `benchmark.py format-standard-tables`
as documented in the top-level README. To regenerate the tradeoff plot, run
the documented `benchmark.py plot-presign-sweep` command on the four sweep
CSVs. The plotting and table scripts report byte counts divided by 1024 as
KiB.
