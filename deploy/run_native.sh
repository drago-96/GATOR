#!/usr/bin/env bash
# Benchmark the native LESS, MEDS, ALTEQ, and CSI-FiSh signature schemes (all
# recipes in native_signatures/run_native_benchmarks.py that fit this CPU) and
# record the results with a description of the machine. The schemes are built from
# scratch in build/native_signatures/ (git-ignored), not in the results directory.
#
# Usage: deploy/run_native.sh [--quick] [--iterations N] [--out DIR]
#   --quick         3 iterations (smoke test)
#   --iterations N  iterations per scheme (default 100)
#   --out DIR       output directory (default deploy/results/native_<time>_<host>)

source "$(dirname "$0")/common.sh"

ITERATIONS=100
OUT=""
while [ $# -gt 0 ]; do
  case "$1" in
    --quick) ITERATIONS=3 ;;
    --iterations) ITERATIONS="$2"; shift ;;
    --out) OUT="$2"; shift ;;
    -h|--help) sed -n '2,10p' "$0"; exit 0 ;;
    *) echo "unknown option: $1" >&2; exit 2 ;;
  esac
  shift
done
OUT="${OUT:-$RESULTS_ROOT/native_$(timestamp)_$(short_host)}"
OUT="$(repo_path "$OUT")"
mkdir -p "$OUT/logs"
SUMMARY="$OUT/summary.txt"
: >"$SUMMARY"

machine_info "$OUT/machine.txt"
log "native benchmarks: $ITERATIONS iterations, results in $OUT"

BUILD_DIR="$REPO_ROOT/build/native_signatures"
rm -rf "$BUILD_DIR"

PIN_ARGS=""
if [ -n "$(pin_prefix)" ]; then PIN_ARGS="--pin-cpu $PIN_CPU"; fi

run_step "native signatures ($ITERATIONS iterations)" "$OUT/logs/native.log" \
  "$PYTHON" "$REPO_ROOT/native_signatures/run_native_benchmarks.py" \
    --iterations "$ITERATIONS" --out "$OUT/native_results.csv" --build-dir "$BUILD_DIR" $PIN_ARGS
RC=$?

grep -E 'sign |skipped' "$OUT/logs/native.log" || true
echo "Results: $OUT/native_results.csv (machine description: $OUT/machine.txt)"
exit $RC
