# Benchmark deployment (PKC 2027 camera-ready)

Scripts to run all benchmarks for the paper on one rented x86-64 machine:
GATOR (Tables 2, 4–6, Fig. 7) and the native LESS, MEDS, ALTEQ, and CSI-FiSh
schemes (Table 7). Everything is prepared and smoke-tested before the long runs start.

| Script | What it does | Duration |
|---|---|---|
| `setup.sh` | system packages, `deploy/.venv`, LESS/MEDS/CSI-FiSh submodules, ALTEQ download + check (`fetch_alteq.sh`), build | ~5–10 min |
| `smoke_test.sh` | environment check, build, golden digests, unit + interop tests, both benchmark scripts with `--quick`, output check | ~10–20 min |
| `run_native.sh` | all native recipes for this CPU, 100 iterations, pinned | ~5–10 min |
| `run_gator.sh` | standard tables, then pre-signing sweeps, then the Fig. 7 plot (paper settings) | up to ~6 h |

All results go to `deploy/results/<kind>_<time>_<host>/` (git-ignored), each with
`machine.txt` (CPU, flags, SMT, governor, compilers, commits, ALTEQ digest),
`summary.txt` (pass/fail and duration per step), and `logs/`. Build files go to the
git-ignored `build/` instead (`build/native` for GATOR, `build/native_signatures`
for the native schemes), so `deploy/results/` stays small (a few MB). Recorded paths (in
`summary.txt`, logs, and generated `.tex` files) are relative to the repository root,
with the home directory written as `~`, so results can be published as they are.

## Machine

A Google Cloud `c4-standard-4` (Intel Xeon, x86-64 with AVX2/AVX-512, 15 GB RAM)
running Ubuntu 24.04 LTS. The submitted CSI-FiSh and LESS numbers were measured on a
C4 machine with a Xeon Platinum 8581C; check `machine.txt` for the CPU you got.

Optional settings that reduce timing noise, if your project and region offer them for
C4: one thread per core (SMT off) and a fixed all-core turbo frequency. Either way, the
timing runs are single-threaded and pinned to one core (`PIN_CPU`, default core 1;
`PIN_CPU=none` disables pinning), and nothing else should run on the machine.

## Steps

```sh
# 0. Locally: push the public repository first (the VM clones it).
# 1. On the VM:
git clone --recurse-submodules https://github.com/drago-96/GATOR.git && cd GATOR
./deploy/setup.sh
./deploy/smoke_test.sh            # must end with "SMOKE TEST PASSED"
                                  # (its golden step compares x86 against the ARM reference digests)

# 2. Long runs inside tmux, so they survive SSH disconnects:
tmux new -s bench
./deploy/run_native.sh
./deploy/run_gator.sh             # or e.g. --actions less,meds,alteq / --no-sweeps

# 3. Copy the results back, from the repository root on your machine:
gcloud compute scp --recurse <vm>:~/GATOR/deploy/results ./deploy/
#   or, with plain SSH access (copies only new files, skips build folders of older runs):
rsync -av --exclude build/ <user>@<vm-address>:GATOR/deploy/results/ ./deploy/results/
```

`run_gator.sh` runs the tables first, then the sweeps, with LESS, MEDS, and ALTEQ
(whose code changed after the submission) before CSI-FiSh, so partial results
are already useful. Paper settings: tables with 20 trials for CSI-FiSh and 100 for
the others; sweeps with 5 trials for CSI-FiSh and 10 for the others.

## Expected durations

From the submission's measurements (before the speed-ups):

| | Tables | Sweeps |
|---|---|---|
| CSI-FiSh | ~1.6 h | ~1.7 h |
| LESS + MEDS + ALTEQ | ~0.4 h | ~2.0 h |

LESS, MEDS, and ALTEQ are faster now, so expect less.
