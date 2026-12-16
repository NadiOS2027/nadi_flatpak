#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
REPO_DIR="$ROOT_DIR/repo"
BUILD_DIR="$ROOT_DIR/build-dir"
STATE_DIR="$ROOT_DIR/.flatpak-builder"

for cmd in ostree flatpak-builder flatpak; do
  if ! command -v "$cmd" >/dev/null 2>&1; then
    echo "Error: '$cmd' must be installed in PATH" >&2
    exit 1
  fi
done

if ! command -v appstreamcli >/dev/null 2>&1; then
  echo "Error: 'appstreamcli' (appstream package) must be installed in PATH for AppStream compose" >&2
  exit 1
fi

if [ ! -f "$REPO_DIR/config" ]; then
  ostree init --mode=archive-z2 --repo="$REPO_DIR"
fi

MANIFESTS=()
if [ "$#" -gt 0 ]; then
  MANIFESTS=("$@")
else
  shopt -s nullglob
  MANIFESTS=("$ROOT_DIR"/apps/*/*.yml "$ROOT_DIR"/apps/*/*.yaml)
  shopt -u nullglob
fi

if [ "${#MANIFESTS[@]}" -eq 0 ]; then
  echo "No manifests found under $ROOT_DIR/apps/*/*.yml."
  echo "Use ./scripts/new-app.sh <app-id> \"<English Name>\" \"<中文名>\" [electron|chromium|qt|gtk] to scaffold one."
  exit 0
fi

GPG_ARGS=()
if [ -n "${GPG_KEY_ID:-}" ]; then
  GPG_ARGS+=("--gpg-sign=$GPG_KEY_ID")
fi

EXTRA_BUILDER_ARGS=()
if [ -n "${FLATPAK_BUILDER_EXTRA_ARGS:-}" ]; then
  read -r -a EXTRA_BUILDER_ARGS <<< "$FLATPAK_BUILDER_EXTRA_ARGS"
fi

for manifest in "${MANIFESTS[@]}"; do
  echo "==> Building $manifest"
  flatpak-builder \
    --force-clean \
    --disable-rofiles-fuse \
    --state-dir="$STATE_DIR" \
    --repo="$REPO_DIR" \
    --default-branch=stable \
    "${EXTRA_BUILDER_ARGS[@]}" \
    "${GPG_ARGS[@]}" \
    "$BUILD_DIR" \
    "$manifest"
done

if ! ostree --repo="$REPO_DIR" refs | grep '^app/' >/dev/null; then
  echo "Error: no app/* refs found in $REPO_DIR after flatpak-builder" >&2
  exit 1
fi

if [ "${KEEP_DEBUGINFO:-0}" != "1" ]; then
  while IFS= read -r ref; do
    [ -n "$ref" ] && ostree --repo="$REPO_DIR" refs --delete "$ref"
  done < <(ostree --repo="$REPO_DIR" refs | grep '^runtime/.*\.Debug/' || true)
fi

flatpak build-update-repo \
  --generate-static-deltas \
  --prune \
  --title="Nadi OS Optimized" \
  "${GPG_ARGS[@]}" \
  "$REPO_DIR"

echo ""
echo "Local repository ready at: $REPO_DIR"
echo "Test in Nadi OS / Nadi Play via:"
if [ -n "${GPG_KEY_ID:-}" ]; then
  gpg --export "$GPG_KEY_ID" > "$ROOT_DIR/nadi-local.gpg"
  echo "  flatpak remote-add --if-not-exists --gpg-import=$ROOT_DIR/nadi-local.gpg nadi file://$REPO_DIR"
else
  echo "  flatpak remote-add --if-not-exists --no-gpg-verify nadi file://$REPO_DIR"
fi
echo "  flatpak update --appstream nadi"
