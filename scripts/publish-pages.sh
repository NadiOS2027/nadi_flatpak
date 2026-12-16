#!/usr/bin/env bash
set -euo pipefail

# Stage and validate (or deploy) a Flatpak OSTree repo for Cloudflare Pages.
# Cloudflare Pages free tier limits enforced before deploy:
#   - Max 20,000 files per deployment
#   - Max 25 MiB (26,214,400 bytes) per single file
#
# Usage:
#   ./scripts/publish-pages.sh [--stage-only]
#
# Optional env:
#   REPO_DIR           default: <root>/repo
#   DIST_DIR           default: <root>/pages-dist
#   FLATPAKREPO_FILE   optional path to generated nadi.flatpakrepo
#   LOGO_FILE          optional path to repo SVG icon (default: assets/logo.svg if present)
#   REPO_BASE_URL      optional URL shown on landing page
#   CF_PAGES_PROJECT   required unless --stage-only is passed
#   CF_PAGES_BRANCH    default: main

STAGE_ONLY=0
if [ "${1:-}" = "--stage-only" ]; then
  STAGE_ONLY=1
fi

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
REPO_DIR="${REPO_DIR:-$ROOT_DIR/repo}"
DIST_DIR="${DIST_DIR:-$ROOT_DIR/pages-dist}"
LOGO_FILE="${LOGO_FILE:-$ROOT_DIR/assets/logo.svg}"
REPO_BASE_URL="${REPO_BASE_URL:-}"
MAX_FILES=20000
MAX_FILE_BYTES=26214400

if [ ! -d "$REPO_DIR" ]; then
  echo "Error: repo directory not found at $REPO_DIR" >&2
  exit 1
fi

rm -rf "$DIST_DIR"
mkdir -p "$DIST_DIR"

echo "==> Staging OSTree repo into $DIST_DIR/repo..."
cp -a "$REPO_DIR" "$DIST_DIR/repo"

if [ -n "${LOGO_FILE:-}" ] && [ -f "$LOGO_FILE" ]; then
  cp -f "$LOGO_FILE" "$DIST_DIR/logo.svg"
fi

REPO_FILENAME="nadi.flatpakrepo"
if [ -n "${FLATPAKREPO_FILE:-}" ] && [ -f "$FLATPAKREPO_FILE" ]; then
  REPO_FILENAME="$(basename "$FLATPAKREPO_FILE")"
  cp -f "$FLATPAKREPO_FILE" "$DIST_DIR/$REPO_FILENAME"
fi

cat > "$DIST_DIR/_headers" <<EOF
/repo/objects/*
  Cache-Control: public, max-age=31536000, immutable

/repo/deltas/*
  Cache-Control: public, max-age=31536000, immutable

/repo/*
  Cache-Control: no-cache, max-age=60

/$REPO_FILENAME
  Cache-Control: no-cache, max-age=60
  Content-Type: application/vnd.flatpak.repo

/logo.svg
  Cache-Control: public, max-age=86400
  Content-Type: image/svg+xml
EOF

DISPLAY_BASE="${REPO_BASE_URL%/}"
if [ -z "$DISPLAY_BASE" ]; then
  DISPLAY_BASE="https://flatpak.nadios.org"
fi

cat > "$DIST_DIR/index.html" <<EOF
<!doctype html>
<html lang="zh-CN">
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width,initial-scale=1">
  <title>Nadi OS Optimized Flatpak Repository</title>
  <style>
    body { font-family: system-ui, -apple-system, sans-serif; max-width: 720px; margin: 4rem auto; padding: 0 1.25rem; line-height: 1.6; color: #1f2328; }
    code, pre { background: #f3f4f6; border-radius: 8px; }
    code { padding: 0.15rem 0.35rem; }
    pre { padding: 1rem; overflow-x: auto; }
    .hdr { display: flex; align-items: center; gap: 0.75rem; }
    img { width: 40px; height: 40px; }
  </style>
</head>
<body>
  <div class="hdr">
    <img src="/logo.svg" alt="Nadi OS">
    <h1>Nadi OS Optimized Flatpak Repository</h1>
  </div>
  <p>专为 Nadi OS 纯 Wayland 桌面环境优化与适配的官方 Flatpak 软件源。</p>
  <pre><code>flatpak remote-add --if-not-exists nadi ${DISPLAY_BASE}/${REPO_FILENAME}
flatpak install nadi com.tencent.wemeet</code></pre>
</body>
</html>
EOF

if [ ! -d "$DIST_DIR/repo/refs/heads/app" ] || [ -z "$(find "$DIST_DIR/repo/refs/heads/app" -type f -print -quit)" ]; then
  echo "Error: staged OSTree repo at $DIST_DIR/repo has no app/* refs" >&2
  exit 1
fi

FILE_COUNT="$(find "$DIST_DIR" -type f | wc -l)"
LARGEST_LINE="$(find "$DIST_DIR" -type f -printf "%s %p\n" | awk 'BEGIN { max = -1 } $1 + 0 > max { max = $1 + 0; line = $0 } END { print line }')"
LARGEST_BYTES="$(printf '%s\n' "$LARGEST_LINE" | awk '{print $1}')"
LARGEST_PATH="$(printf '%s\n' "$LARGEST_LINE" | cut -d' ' -f2-)"
TOTAL_SIZE="$(du -sh "$DIST_DIR" | awk '{print $1}')"

echo "==> Cloudflare Pages deployment check:"
echo "    Total size   : $TOTAL_SIZE"
echo "    File count   : $FILE_COUNT (limit: $MAX_FILES)"
echo "    Largest file : $LARGEST_BYTES bytes (${LARGEST_PATH#$DIST_DIR/}, limit: $MAX_FILE_BYTES bytes)"

if [ "$FILE_COUNT" -ge "$MAX_FILES" ]; then
  echo "Error: file count ($FILE_COUNT) meets/exceeds Cloudflare Pages limit ($MAX_FILES)" >&2
  exit 1
fi

if [ "${LARGEST_BYTES:-0}" -gt "$MAX_FILE_BYTES" ]; then
  echo "Error: largest file ($LARGEST_BYTES bytes) exceeds Cloudflare Pages 25 MiB limit ($MAX_FILE_BYTES bytes)" >&2
  exit 1
fi

if [ "$STAGE_ONLY" -eq 1 ]; then
  echo "==> Staged cleanly in $DIST_DIR (--stage-only)."
  exit 0
fi

: "${CF_PAGES_PROJECT:?CF_PAGES_PROJECT is required when not using --stage-only}"
if ! command -v wrangler >/dev/null 2>&1; then
  echo "Error: 'wrangler' CLI must be installed in PATH to deploy directly" >&2
  exit 1
fi

wrangler pages deploy "$DIST_DIR" \
  --project-name="$CF_PAGES_PROJECT" \
  --branch="${CF_PAGES_BRANCH:-main}"
