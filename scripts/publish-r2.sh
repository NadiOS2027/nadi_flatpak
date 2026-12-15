#!/usr/bin/env bash
set -euo pipefail

# Two-phase Cloudflare R2 uploader for OSTree Flatpak repositories.
# Required env:
#   R2_BUCKET          e.g. nadi-flatpak
#   R2_ENDPOINT        e.g. https://<account_id>.r2.cloudflarestorage.com
#   R2_ACCESS_KEY_ID
#   R2_SECRET_ACCESS_KEY
# Optional env:
#   R2_REMOTE_PREFIX   optional subfolder inside bucket (default: "repo")
#   FLATPAKREPO_FILE   optional path to generated nadi.flatpakrepo
#   LOGO_FILE          optional path to SVG repo logo (uploaded as logo.svg at bucket root)

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
REPO_DIR="${REPO_DIR:-$ROOT_DIR/repo}"
R2_REMOTE_PREFIX="${R2_REMOTE_PREFIX:-repo}"

: "${R2_BUCKET:?R2_BUCKET is required}"
: "${R2_ENDPOINT:?R2_ENDPOINT is required}"
: "${R2_ACCESS_KEY_ID:?R2_ACCESS_KEY_ID is required}"
: "${R2_SECRET_ACCESS_KEY:?R2_SECRET_ACCESS_KEY is required}"

if [ ! -d "$REPO_DIR" ]; then
  echo "Error: repo directory not found at $REPO_DIR" >&2
  exit 1
fi

export RCLONE_CONFIG_R2_TYPE=s3
export RCLONE_CONFIG_R2_PROVIDER=Cloudflare
export RCLONE_CONFIG_R2_ACCESS_KEY_ID="$R2_ACCESS_KEY_ID"
export RCLONE_CONFIG_R2_SECRET_ACCESS_KEY="$R2_SECRET_ACCESS_KEY"
export RCLONE_CONFIG_R2_ENDPOINT="$R2_ENDPOINT"
export RCLONE_CONFIG_R2_ACL=private
export RCLONE_CONFIG_R2_NO_CHECK_BUCKET=true

TARGET_BASE="r2:${R2_BUCKET}/${R2_REMOTE_PREFIX}"

echo "==> Phase 1: Uploading immutable OSTree objects & static deltas..."
for subdir in objects deltas; do
  if [ -d "$REPO_DIR/$subdir" ]; then
    rclone copy "$REPO_DIR/$subdir" "${TARGET_BASE}/${subdir}" \
      --fast-list \
      --transfers=16 \
      --checkers=16 \
      --header-upload "Cache-Control: public, max-age=31536000, immutable"
  fi
done

echo "==> Phase 2: Syncing mutable repository metadata with short cache TTL..."
rclone sync "$REPO_DIR" "$TARGET_BASE" \
  --exclude "objects/**" \
  --exclude "deltas/**" \
  --fast-list \
  --transfers=8 \
  --header-upload "Cache-Control: no-cache, max-age=60"

if [ -n "${LOGO_FILE:-}" ] && [ -f "$LOGO_FILE" ]; then
  echo "==> Uploading $(basename "$LOGO_FILE") to bucket root as logo.svg..."
  rclone copyto "$LOGO_FILE" "r2:${R2_BUCKET}/logo.svg" \
    --header-upload "Cache-Control: public, max-age=86400" \
    --header-upload "Content-Type: image/svg+xml"
fi

if [ -n "${FLATPAKREPO_FILE:-}" ] && [ -f "$FLATPAKREPO_FILE" ]; then
  echo "==> Uploading $(basename "$FLATPAKREPO_FILE") to bucket root..."
  rclone copyto "$FLATPAKREPO_FILE" "r2:${R2_BUCKET}/$(basename "$FLATPAKREPO_FILE")" \
    --header-upload "Cache-Control: no-cache, max-age=60" \
    --header-upload "Content-Type: application/vnd.flatpak.repo"
fi

echo "==> Publish complete!"
