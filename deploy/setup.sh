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

ALTEQ_DIR="$REPO_ROOT/native_signatures/ALTEQ"
if [ ! -d "$ALTEQ_DIR/Optimized_Implementation" ]; then
  log "downloading ALTEQ: $ALTEQ_URL"
  tmp="$(mktemp -d)"
  curl -fL -o "$tmp/alteq.zip" "$ALTEQ_URL"
  zip_sha="$($SHA256 "$tmp/alteq.zip" | cut -d' ' -f1)"
  echo "ALTEQ zip SHA-256: $zip_sha"
  if [ "$zip_sha" != "$ALTEQ_ZIP_SHA256" ]; then
    log "WARNING: ALTEQ zip differs from the recorded SHA-256 $ALTEQ_ZIP_SHA256"
  fi
  unzip -q "$tmp/alteq.zip" -d "$tmp/unpacked"
  src="$(dirname "$(find "$tmp/unpacked" -type d -name Optimized_Implementation ! -path '*__MACOSX*' | head -1)")"
  mkdir -p "$ALTEQ_DIR"
  cp -R "$src"/. "$ALTEQ_DIR"/
  rm -rf "$ALTEQ_DIR/__MACOSX" "$tmp"
fi
digest="$(alteq_tree_digest)"
if [ "$digest" = "$ALTEQ_TREE_DIGEST" ]; then
  log "ALTEQ sources match the recorded digest"
else
  log "WARNING: ALTEQ tree digest $digest differs from the recorded $ALTEQ_TREE_DIGEST"
fi

log "building all native modules"
make -C "$REPO_ROOT" PYTHON="$PYTHON" build-all

log "setup done. Next: deploy/smoke_test.sh"
