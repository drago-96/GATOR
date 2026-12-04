# Benchmark data of the PKC 2027 camera-ready version

All numbers in the camera-ready version (Tables 2–7 and Fig. 7) come from the three runs
in this directory, made with the scripts in `deploy/` (see `deploy/README.md`) on one
machine: a Google Cloud `c4-standard-4` instance, Intel Xeon Platinum 8581C at 2.30 GHz,
Ubuntu, gcc 15.2. Every timing ran single-threaded and pinned to one core. Each run
directory holds `machine.txt` (CPU, flags, compilers, commits of this repository and of
the submodules, ALTEQ digest), `summary.txt`, and `logs/`. Host names are shortened, and
the home directory is written as `~`.

| Run | Commit | Contents |
|---|---|---|
| `native_20261203T235511Z_gator-pkc-bench` | `75e804b` | native LESS, MEDS, ALTEQ, CSI-FiSh (`native_results.csv`) |
| `gator_20261204T000001Z_gator-pkc-bench` | `75e804b` | GATOR tables for CSI-FiSh, LESS, MEDS; sweeps for all four actions |
| `gator_20261204T113015Z_gator-pkc-bench` | `2c3eb27` | GATOR table and sweep for ALTEQ |

The ALTEQ table of the second run failed: a pre-verification failure, caused by an
edge case in ALTEQ's lazy modular reduction, fixed in `b33dd0f` (see
`GroupActions/PROVENANCE.md`). ALTEQ was rerun with the fix in the third run, whose
results replace the second run's ALTEQ sweep. The commits between `75e804b` and `2c3eb27`
change only ALTEQ and the deployment scripts.

## Paper tables and figure

| Paper | Source |
|---|---|
| Table 2 (CSI-FiSh) | `gator_20261204T000001Z…/tables/csifish_standard_table.csv`, rows s ≤ 64 |
| Table 3 (CSI-FiSh comparison) | GATOR rows: `…/tables/csifish_standard_full.csv` (s = 1, 64); CSI-FiSh rows: `native_results.csv` (`CSI-FiSh-d1-t56-k16`, `CSI-FiSh-d6-t16-k16`) |
| Table 4 (LESS) | `gator_20261204T000001Z…/tables/less_standard_table.csv` |
| Table 5 (MEDS) | `gator_20261204T000001Z…/tables/meds_standard_table.csv` |
| Table 6 (ALTEQ) | `gator_20261204T113015Z…/tables/alteq_standard_table.csv` |
| Table 7 (native comparison) | GATOR rows: Tables 4–6; native rows: `native_results.csv` (`LESS-252-192-avx2`, `MEDS-9923-ref`, `ALTEQ-Balanced-I-avx2`), mean signing time |
| Fig. 7 | `actions_tradeoff.pdf` (here), from the sweeps below |

The `*_standard_full.csv` files have all measured values (raw bytes, seconds, means and
standard deviations); the `*_standard_table.csv` files are the formatted tables (KiB,
ms). The tables use 20 trials for CSI-FiSh and 100 for the other actions; the sweeps use
5 and 10 trials.

Fig. 7 combines the sweeps of both GATOR runs; from the repository root:

```sh
P=benchmark_data/pkc2027
python3 benchmark.py plot-presign-sweep \
  $P/gator_20261204T000001Z_gator-pkc-bench/sweeps/{less,meds,csifish}_native_presign_sweep.csv \
  $P/gator_20261204T113015Z_gator-pkc-bench/sweeps/alteq_native_presign_sweep.csv \
  --log-x --log-y --thin-n-step 2 --thin-s-step 1 --out actions_tradeoff.pdf
```

The `actions_tradeoff.{pdf,png}` files inside the two run directories are each run's
own plot, with only the actions of that run's sweeps.
