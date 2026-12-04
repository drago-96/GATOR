#!/usr/bin/env bash
# Quick end-to-end check of everything before the long benchmark runs:
# environment, build of all native modules, golden digests, unit and interop tests, and the
# two benchmark scripts in --quick mode (so the real pipelines are exercised),
# followed by a check that all expected outputs exist.
#
# Usage: deploy/smoke_test.sh [--no-unit-tests] [--out DIR]

source "$(dirname "$0")/common.sh"

UNIT_TESTS=1
OUT=""
while [ $# -gt 0 ]; do
  case "$1" in
    --no-unit-tests) UNIT_TESTS=0 ;;
    --out) OUT="$2"; shift ;;
    -h|--help) sed -n '2,7p' "$0"; exit 0 ;;
    *) echo "unknown option: $1" >&2; exit 2 ;;
  esac
  shift
done
OUT="${OUT:-$RESULTS_ROOT/smoke_$(timestamp)_$(short_host)}"
OUT="$(repo_path "$OUT")"
mkdir -p "$OUT/logs"
SUMMARY="$OUT/summary.txt"
: >"$SUMMARY"
FAILED=0
IS_X86=0
case "$(uname -m)" in x86_64|amd64) IS_X86=1 ;; esac

machine_info "$OUT/machine.txt"
log "smoke test, results in $OUT"

env_check() {
  local ok=1 tool
  for tool in cc cmake git make; do
    command -v "$tool" >/dev/null 2>&1 || { echo "missing tool: $tool"; ok=0; }
  done
  "$PYTHON" -c 'import pybind11, matplotlib' || { echo "python lacks pybind11/matplotlib: $PYTHON"; ok=0; }
  if [ $IS_X86 -eq 1 ] && ! grep -qw avx2 /proc/cpuinfo; then echo "CPU has no AVX2"; ok=0; fi
  if git -C "$REPO_ROOT" submodule status | grep -q '^-'; then echo "submodules not initialized"; ok=0; fi
  if [ "$(alteq_tree_digest)" != "$ALTEQ_TREE_DIGEST" ]; then
    echo "ALTEQ sources missing or different (digest $(alteq_tree_digest))"; ok=0
  fi
  [ $ok -eq 1 ] && echo "environment OK"
  [ $ok -eq 1 ]
}

outputs_check() {
  local ok=1 a rows recipe
  rows=$(( $(wc -l <"$OUT/native/native_results.csv" 2>/dev/null || echo 1) - 1 ))
  expected=$("$PYTHON" "$REPO_ROOT/native_signatures/run_native_benchmarks.py" --count-runnable)
  echo "native result rows: $rows (expected $expected recipes for this CPU)"
  [ "$rows" -ge "$expected" ] || { echo "missing native results"; ok=0; }
  if [ $IS_X86 -eq 1 ]; then
    for recipe in LESS-252-192-avx2 ALTEQ-Balanced-I-avx2 CSI-FiSh-d1-t56-k16 CSI-FiSh-d6-t16-k16; do
      grep -q ",$recipe," "$OUT/native/native_results.csv" || { echo "missing native result: $recipe"; ok=0; }
    done
  fi
  for a in less meds alteq csifish; do
    [ -s "$OUT/gator/tables/${a}_standard_full.csv" ] || { echo "missing: ${a}_standard_full.csv"; ok=0; }
    [ -s "$OUT/gator/tables/${a}_standard_table.tex" ] || { echo "missing: ${a}_standard_table.tex"; ok=0; }
    [ -s "$OUT/gator/sweeps/${a}_native_presign_sweep.csv" ] || { echo "missing: ${a}_native_presign_sweep.csv"; ok=0; }
  done
  [ -s "$OUT/gator/actions_tradeoff.pdf" ] || { echo "missing: actions_tradeoff.pdf"; ok=0; }
  [ $ok -eq 1 ] && echo "all expected outputs present"
  [ $ok -eq 1 ]
}

run_step "environment" "$OUT/logs/environment.log" env_check || FAILED=1
run_step "build all native modules" "$OUT/logs/build.log" make -C "$REPO_ROOT" PYTHON="$PYTHON" build-all || FAILED=1
# Same digests on every platform (reference generated on ARM, so this also checks
# e.g. the x86 assembly paths of CSIDH and the AVX2 code of LESS).
run_step "golden digests (make test-golden)" "$OUT/logs/test_golden.log" make -C "$REPO_ROOT" PYTHON="$PYTHON" test-golden || FAILED=1
if [ $UNIT_TESTS -eq 1 ]; then
  run_step "unit tests (make test-all)" "$OUT/logs/test_all.log" make -C "$REPO_ROOT" PYTHON="$PYTHON" test-all || FAILED=1
  run_step "Python/C interop tests" "$OUT/logs/test_interop.log" make -C "$REPO_ROOT" PYTHON="$PYTHON" test-interop || FAILED=1
fi
run_step "native benchmarks (--quick)" "$OUT/logs/run_native.log" "$DEPLOY_DIR/run_native.sh" --quick --out "$OUT/native" || FAILED=1
run_step "GATOR benchmarks (--quick)" "$OUT/logs/run_gator.log" "$DEPLOY_DIR/run_gator.sh" --quick --out "$OUT/gator" || FAILED=1
run_step "expected outputs" "$OUT/logs/outputs.log" outputs_check || FAILED=1

echo
echo "================ SMOKE TEST $( [ $FAILED -eq 0 ] && echo PASSED || echo FAILED ) ================"
cat "$SUMMARY"
echo "Details: $OUT"
exit $FAILED
