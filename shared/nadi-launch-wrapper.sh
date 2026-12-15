#!/usr/bin/env bash
set -euo pipefail

# Unified Nadi OS Flatpak launcher wrapper (/app/bin/nadi-wrap)
# Usage: nadi-wrap --mode=<electron|chromium|qt|gtk|generic> --app-id=<id> -- <binary> [args...]

MODE="generic"
APP_ID=""

while [ "$#" -gt 0 ]; do
  case "$1" in
    --mode=*)
      MODE="${1#--mode=}"
      shift
      ;;
    --app-id=*)
      APP_ID="${1#--app-id=}"
      shift
      ;;
    --)
      shift
      break
      ;;
    *)
      break
      ;;
  esac
done

if [ "$#" -eq 0 ]; then
  echo "nadi-wrap: missing target executable" >&2
  exit 2
fi

EXTRA_FLAGS=()

load_flags_file() {
  local file="$1"
  [ -f "$file" ] || return 0
  while IFS= read -r line || [ -n "$line" ]; do
    line="${line%%#*}"
    line="$(printf '%s' "$line" | sed -e 's/^[[:space:]]*//' -e 's/[[:space:]]*$//')"
    [ -z "$line" ] && continue
    # Split whitespace-separated flags intentionally
    # shellcheck disable=SC2206
    local parts=($line)
    EXTRA_FLAGS+=("${parts[@]}")
  done < "$file"
}

export GTK_USE_PORTAL="${GTK_USE_PORTAL:-1}"
export GTK_IM_MODULE="${GTK_IM_MODULE:-fcitx}"
export QT_IM_MODULE="${QT_IM_MODULE:-fcitx}"
export XMODIFIERS="${XMODIFIERS:-@im=fcitx}"

if [ -n "${WAYLAND_DISPLAY:-}" ]; then
  case "$MODE" in
    electron|chromium)
      export ELECTRON_OZONE_PLATFORM_HINT="${ELECTRON_OZONE_PLATFORM_HINT:-auto}"
      export NIXOS_OZONE_WL="${NIXOS_OZONE_WL:-1}"
      EXTRA_FLAGS+=(
        "--ozone-platform-hint=auto"
        "--enable-wayland-ime"
        "--wayland-text-input-version=3"
        "--enable-features=UseOzonePlatform,WaylandWindowDecorations"
      )
      if [ "${NADI_DISABLE_GPU:-0}" = "1" ]; then
        EXTRA_FLAGS+=("--disable-gpu")
      fi
      ;;
    qt)
      export QT_QPA_PLATFORM="${QT_QPA_PLATFORM:-wayland;xcb}"
      export QT_WAYLAND_DISABLE_WINDOWDECORATION="${QT_WAYLAND_DISABLE_WINDOWDECORATION:-1}"
      export QT_AUTO_SCREEN_SCALE_FACTOR="${QT_AUTO_SCREEN_SCALE_FACTOR:-1}"
      ;;
    gtk|generic)
      export GDK_BACKEND="${GDK_BACKEND:-wayland,x11}"
      ;;
  esac
fi

load_flags_file "/app/etc/nadi-flags.conf"
if [ -n "$APP_ID" ]; then
  CONFIG_BASE="${XDG_CONFIG_HOME:-$HOME/.config}"
  load_flags_file "$CONFIG_BASE/nadi-flatpak/$APP_ID.conf"
fi

TARGET_BIN="$1"
shift
exec "$TARGET_BIN" "${EXTRA_FLAGS[@]}" "$@"
