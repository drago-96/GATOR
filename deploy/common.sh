#!/usr/bin/env bash
# Shared helpers for the deployment scripts in this directory. Source it.
# Kept compatible with bash 3.2 (macOS) so the scripts can be tested locally.

set -uo pipefail

DEPLOY_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "$DEPLOY_DIR/.." && pwd)"

# All scripts run from the repository root, and record paths relative to it (results
# are published, and absolute paths contain the user's home directory).
CALLER_PWD="$PWD"
cd "$REPO_ROOT" || exit 1

# repo_path PATH: PATH (absolute, or relative to the caller's directory) relative to
# the repository root if it is inside the repository, otherwise absolute.
repo_path() {
  local p="$1"
  case "$p" in /*) ;; *) p="$CALLER_PWD/$p" ;; esac
  case "$p" in "$REPO_ROOT"/*) p="${p#"$REPO_ROOT"/}" ;; "$REPO_ROOT") p="." ;; esac
  printf '%s\n' "$p"
}

# strip_paths: filter writing the repository root as a relative path and the home
# directory as ~ (for logs: build tools and tracebacks print absolute paths).
strip_paths() {
  awk -v root="$REPO_ROOT" -v home="${HOME:-/nonexistent}" '
    function repl(s, a, b,   i, out) {
      out = ""
      while (a != "" && (i = index(s, a)) > 0) { out = out substr(s, 1, i - 1) b; s = substr(s, i + length(a)) }
      return out s
    }
    { print repl(repl(repl($0, root "/", ""), root, "."), home "/", "~/"); fflush() }'
}

RESULTS_ROOT="$(repo_path "${RESULTS_ROOT:-$DEPLOY_DIR/results}")"

# Python: the deploy venv if it exists, otherwise python3 (override with PYTHON=...).
if [ -z "${PYTHON:-}" ]; then
  if [ -x "$DEPLOY_DIR/.venv/bin/python" ]; then
    PYTHON="$DEPLOY_DIR/.venv/bin/python"
  else
    PYTHON="$(command -v python3)"
  fi
fi
export PYTHON
export MPLCONFIGDIR="${MPLCONFIGDIR:-${TMPDIR:-/tmp}/gator-mplconfig}"

# Core used for the timing runs (Linux, via taskset). PIN_CPU=none disables pinning.
PIN_CPU="${PIN_CPU:-1}"

ALTEQ_URL="https://pqcalteq.github.io/ALTEQ_code_2024.03.05.zip"
ALTEQ_ZIP_SHA256="92c935b1f6e1e062748eb25606a360b600acafe09476a32d8123b4c4c2d3007c"
# Digest of the unpacked ALTEQ tree (see alteq_tree_digest below).
ALTEQ_TREE_DIGEST="a8349eae1760a23dba0facf5aac895e62a059bf334a19c3781d05a20e05ca05e"

if command -v sha256sum >/dev/null 2>&1; then
  SHA256="sha256sum"
else
  SHA256="shasum -a 256"
fi

timestamp() { date -u +%Y%m%dT%H%M%SZ; }
short_host() { hostname -s 2>/dev/null || hostname; }
log() { printf '[%s] %s\n' "$(date +%H:%M:%S)" "$*"; }

# Prefix for pinned commands, e.g. `$(pin_prefix) "$PYTHON" ...`.
pin_prefix() {
  if [ "$PIN_CPU" != "none" ] && command -v taskset >/dev/null 2>&1; then
    echo "taskset -c $PIN_CPU"
  fi
}

# run_step NAME LOGFILE CMD...: runs CMD with output (paths stripped, see strip_paths)
# in LOGFILE and appends "NAME  PASS/FAIL  seconds  LOGFILE" to $SUMMARY. Returns
# CMD's status (pipefail).
run_step() {
  local name="$1" logfile="$2" start status rc
  shift 2
  start=$(date +%s)
  log "START $name"
  "$@" 2>&1 | strip_paths >"$logfile"
  rc=$?
  if [ $rc -eq 0 ]; then status=PASS; else status=FAIL; fi
  printf '%-44s %s %7ss  %s\n' "$name" "$status" "$(( $(date +%s) - start ))" "$logfile" | tee -a "$SUMMARY"
  return $rc
}

alteq_tree_digest() {
  local dir="$REPO_ROOT/native_signatures/ALTEQ"
  if [ ! -d "$dir" ]; then echo "missing"; return; fi
  (cd "$dir" && find . -type f ! -name .DS_Store -print0 | LC_ALL=C sort -z \
     | xargs -0 $SHA256 | $SHA256 | cut -d' ' -f1)
}

# machine_info FILE: records everything needed to describe the benchmark platform.
machine_info() {
  local f="$1"
  {
    echo "date_utc: $(date -u +%FT%TZ)"
    # short host name only: cloud FQDNs can include the project ID
    echo "host: $(short_host)"
    echo "uname: $(uname -srvm)"
    if [ -r /proc/cpuinfo ]; then
      echo "cpu: $(grep -m1 'model name' /proc/cpuinfo | cut -d: -f2- | sed 's/^ //')"
      echo "cpu_flags: $(grep -m1 '^flags' /proc/cpuinfo | tr ' ' '\n' | grep -E '^(avx2|avx512f|aes|bmi2|sha_ni|vaes)$' | tr '\n' ' ')"
    else
      echo "cpu: $(sysctl -n machdep.cpu.brand_string 2>/dev/null || uname -m)"
    fi
    echo "nproc: $(nproc 2>/dev/null || sysctl -n hw.ncpu 2>/dev/null || echo unknown)"
    [ -r /sys/devices/system/cpu/smt/active ] && echo "smt_active: $(cat /sys/devices/system/cpu/smt/active)"
    [ -r /sys/devices/system/cpu/cpu0/cpufreq/scaling_governor ] && \
      echo "governor: $(cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_governor)"
    [ -r /sys/devices/system/cpu/intel_pstate/no_turbo ] && \
      echo "intel_pstate_no_turbo: $(cat /sys/devices/system/cpu/intel_pstate/no_turbo)"
    echo "pin_cpu: $PIN_CPU (taskset: $(command -v taskset || echo none))"
    if command -v lscpu >/dev/null 2>&1; then echo "--- lscpu"; lscpu; fi
    if command -v free >/dev/null 2>&1; then echo "--- memory"; free -h; fi
    if [ -r /etc/os-release ]; then echo "--- os-release"; cat /etc/os-release; fi
    echo "--- toolchain"
    cc --version 2>&1 | head -1
    cmake --version 2>&1 | head -1
    echo "python: $(repo_path "$PYTHON") ($("$PYTHON" --version 2>&1))"
    "$PYTHON" -m pip list 2>/dev/null | grep -iE '^(pybind11|matplotlib|numpy) ' || true
    echo "--- sources"
    echo "repo_commit: $(git -C "$REPO_ROOT" rev-parse HEAD)"
    echo "repo_modified_tracked_files: $(git -C "$REPO_ROOT" status --porcelain --untracked-files=no | wc -l | tr -d ' ')"
    git -C "$REPO_ROOT" submodule status
    echo "alteq_tree_digest: $(alteq_tree_digest) (expected $ALTEQ_TREE_DIGEST)"
  } >"$f" 2>&1
}
