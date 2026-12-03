#!/usr/bin/env bash
# One-time setup of a fresh benchmark machine (Debian/Ubuntu, uses sudo apt-get):
# system packages, a Python venv (deploy/.venv), the LESS/MEDS submodules, the
# ALTEQ package (downloaded and checked), and a build of all native modules.
#
# Usage: deploy/setup.sh [--no-apt]

source "$(dirname "$0")/common.sh"

APT=1
while [ $# -gt 0 ]; do
  case "$1" in
    --no-apt) APT=0 ;;
    -h|--help) sed -n '2,7p' "$0"; exit 0 ;;
    *) echo "unknown option: $1" >&2; exit 2 ;;
  esac
  shift
done
set -e

if [ $APT -eq 1 ] && command -v apt-get >/dev/null 2>&1; then
  log "installing system packages"
  sudo apt-get update
  sudo apt-get install -y build-essential cmake git python3 python3-venv python3-dev \
    libssl-dev libgmp-dev curl unzip util-linux xsltproc
fi

log "python venv: $DEPLOY_DIR/.venv"
[ -x "$DEPLOY_DIR/.venv/bin/python" ] || python3 -m venv "$DEPLOY_DIR/.venv"
"$DEPLOY_DIR/.venv/bin/pip" install --upgrade pip pybind11 matplotlib
PYTHON="$DEPLOY_DIR/.venv/bin/python"

log "submodules (LESS, MEDS, CSI-FiSh)"
git -C "$REPO_ROOT" submodule update --init native_signatures/LESS native_signatures/MEDS native_signatures/CSI-FiSh

log "ALTEQ package"
"$DEPLOY_DIR/fetch_alteq.sh"

log "building all native modules"
make -C "$REPO_ROOT" PYTHON="$PYTHON" build-all

log "setup done. Next: deploy/smoke_test.sh"
