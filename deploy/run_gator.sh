#!/usr/bin/env bash
# Run the GATOR benchmarks with the paper's settings and record the results:
#   1. standard tables (Tables 2, 4-6): standard-benchmark + format-standard-tables
#   2. pre-signing sweeps (Fig. 7): do-benchmark
#   3. the Fig. 7 plot from the sweeps
# Tables run first so partial results are useful; LESS, MEDS, and ALTEQ (whose
# code changed after the submission) run before CSI-FiSh.
#
# Usage: deploy/run_gator.sh [--quick] [--actions LIST] [--no-tables] [--no-sweeps] [--out DIR]
#   --quick         tiny settings to check the pipeline (smoke test)
#   --actions LIST  comma-separated subset of less,meds,alteq,csifish (default: all four)
#   --no-tables     skip the standard tables
#   --no-sweeps     skip the sweeps and the plot
#   --out DIR       output directory (default deploy/results/gator_<time>_<host>)
#
# Paper settings: tables with 20 trials (CSI-FiSh) / 100 (others); sweeps with
# 5 trials (CSI-FiSh) / 10 (others). Expected run time on the original hardware:
# tables ~2 h (CSI-FiSh ~1.6 h), sweeps ~3.7 h (CSI-FiSh ~1.7 h).

source "$(dirname "$0")/common.sh"

QUICK=0
ACTIONS="less,meds,alteq,csifish"
DO_TABLES=1
DO_SWEEPS=1
OUT=""
while [ $# -gt 0 ]; do
  case "$1" in
    --quick) QUICK=1 ;;
    --actions) ACTIONS="$2"; shift ;;
    --no-tables) DO_TABLES=0 ;;
    --no-sweeps) DO_SWEEPS=0 ;;
    --out) OUT="$2"; shift ;;
    -h|--help) sed -n '2,19p' "$0"; exit 0 ;;
    *) echo "unknown option: $1" >&2; exit 2 ;;
  esac
  shift
done
OUT="${OUT:-$RESULTS_ROOT/gator_$(timestamp)_$(short_host)}"
OUT="$(repo_path "$OUT")"
mkdir -p "$OUT/logs" "$OUT/tables" "$OUT/sweeps"
SUMMARY="$OUT/summary.txt"
: >"$SUMMARY"
FAILED=0

table_trials() { case "$1" in csifish) echo 20 ;; *) echo 100 ;; esac; }
sweep_trials() { case "$1" in csifish) echo 5 ;; *) echo 10 ;; esac; }
table_digits() { case "$1" in meds) echo 3 ;; *) echo 4 ;; esac; }  # as for the submitted tables
quick_s() { case "$1" in csifish) echo 32 ;; less) echo 16 ;; meds) echo 8 ;; alteq) echo 32 ;; esac; }

machine_info "$OUT/machine.txt"
log "GATOR benchmarks: actions=$ACTIONS quick=$QUICK tables=$DO_TABLES sweeps=$DO_SWEEPS; results in $OUT"
PIN="$(pin_prefix)"
cd "$REPO_ROOT" || exit 1

run_step "build native modules" "$OUT/logs/build.log" make PYTHON="$PYTHON" build-all || exit 1

ACTION_LIST=$(echo "$ACTIONS" | tr ',' ' ')

if [ $DO_TABLES -eq 1 ]; then
  for a in $ACTION_LIST; do
    if [ $QUICK -eq 1 ]; then
      extra="--trials 1 --s $(quick_s "$a")"
    else
      extra="--trials $(table_trials "$a")"
    fi
    run_step "table: $a" "$OUT/logs/table_$a.log" \
      $PIN "$PYTHON" benchmark.py standard-benchmark --action "$a" --impl native $extra --out-dir "$OUT/tables" \
      || { FAILED=1; continue; }
    run_step "table format: $a" "$OUT/logs/table_format_$a.log" \
      "$PYTHON" benchmark.py format-standard-tables "$OUT/tables/${a}_standard_full.csv" \
        --out-dir "$OUT/tables" --digits "$(table_digits "$a")" || FAILED=1
  done
fi

if [ $DO_SWEEPS -eq 1 ]; then
  for a in $ACTION_LIST; do
    if [ $QUICK -eq 1 ]; then
      extra="--trials 1 --max-n 4 --max-s 2 --action-trials 2 --keygen-trials 2"
    else
      extra="--trials $(sweep_trials "$a")"
    fi
    run_step "sweep: $a" "$OUT/logs/sweep_$a.log" \
      $PIN "$PYTHON" benchmark.py do-benchmark --action "$a" --impl native $extra --out-dir "$OUT/sweeps" \
      || FAILED=1
  done
  SWEEPS=$(ls "$OUT"/sweeps/*_native_presign_sweep.csv 2>/dev/null)
  if [ -n "$SWEEPS" ]; then
    for ext in pdf png; do
      run_step "plot (Fig. 7, $ext)" "$OUT/logs/plot_$ext.log" \
        "$PYTHON" benchmark.py plot-presign-sweep $SWEEPS --log-x --log-y \
          --thin-n-step 2 --thin-s-step 1 --out "$OUT/actions_tradeoff.$ext" || FAILED=1
    done
  fi
fi

echo
cat "$SUMMARY"
echo "Results: $OUT (machine description: $OUT/machine.txt)"
exit $FAILED
