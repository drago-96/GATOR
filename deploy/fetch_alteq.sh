#!/usr/bin/env bash
# Downloads the ALTEQ package (ALTEQ_code_2024.03.05; not a git submodule and not
# in git) into native_signatures/ALTEQ, unless already there, and checks the
# unpacked sources against the digest recorded in common.sh. Needed to build
# GATOR's ALTEQ action and the native ALTEQ benchmarks (`make fetch-alteq`).
#
# Usage: deploy/fetch_alteq.sh

source "$(dirname "$0")/common.sh"

ALTEQ_DIR="$REPO_ROOT/native_signatures/ALTEQ"
if [ ! -d "$ALTEQ_DIR/Reference_Implementation" ]; then
  for tool in curl unzip; do
    command -v "$tool" >/dev/null 2>&1 || { log "ERROR: $tool is required"; exit 1; }
  done
  log "downloading ALTEQ: $ALTEQ_URL"
  tmp="$(mktemp -d "${TMPDIR:-/tmp}/alteq.XXXXXX")" && [ -d "$tmp" ] || { log "ERROR: cannot create a temporary directory"; exit 1; }
  trap 'rm -rf "$tmp"' EXIT
  curl -fL -o "$tmp/alteq.zip" "$ALTEQ_URL" || { log "ERROR: download failed"; exit 1; }
  zip_sha="$($SHA256 "$tmp/alteq.zip" | cut -d' ' -f1)"
  echo "ALTEQ zip SHA-256: $zip_sha"
  if [ "$zip_sha" != "$ALTEQ_ZIP_SHA256" ]; then
    log "WARNING: ALTEQ zip differs from the recorded SHA-256 $ALTEQ_ZIP_SHA256"
  fi
  unzip -q "$tmp/alteq.zip" -d "$tmp/unpacked" || { log "ERROR: unzip failed"; exit 1; }
  src="$(dirname "$(find "$tmp/unpacked" -type d -name Reference_Implementation ! -path '*__MACOSX*' | head -1)")"
  mkdir -p "$ALTEQ_DIR"
  cp -R "$src"/. "$ALTEQ_DIR"/
  rm -rf "$ALTEQ_DIR/__MACOSX"
fi

# The unpacked sources are what gets compiled, so they must match exactly.
digest="$(alteq_tree_digest)"
if [ "$digest" = "$ALTEQ_TREE_DIGEST" ]; then
  log "ALTEQ sources in $ALTEQ_DIR match the recorded digest"
else
  log "ERROR: ALTEQ tree digest $digest differs from the recorded $ALTEQ_TREE_DIGEST"
  log "       (remove $ALTEQ_DIR and run this script again)"
  exit 1
fi
