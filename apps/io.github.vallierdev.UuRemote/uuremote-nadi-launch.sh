#!/usr/bin/env bash
set -euo pipefail

# Nadi OS Flatpak launcher for UU Remote Unofficial (viewer + host)

export GTK_USE_PORTAL=1
export UU_ENGINE_DIR="/app/lib/uu-remote-linux"
export UU_DESKTOP_BACKEND="${UU_DESKTOP_BACKEND:-auto}"

if [ -n "${WAYLAND_DISPLAY:-}" ]; then
  export GDK_BACKEND="${GDK_BACKEND:-wayland,x11}"
  # Use GTK3's native Wayland input-method module (zwp_text_input_manager_v3) for fcitx5
  export GTK_IM_MODULE="${GTK_IM_MODULE:-wayland}"
  export SDL_VIDEODRIVER="${SDL_VIDEODRIVER:-wayland}"
  case "${XDG_CURRENT_DESKTOP:-}" in
    *Veyra*|*veyra*)
      export UU_WAYLAND_MULTISCREEN="${UU_WAYLAND_MULTISCREEN:-1}"
      # Veyra is a tiling compositor binding Super+X/C/F/V and Super+drag;
      # pass macOS Command through as Super by default unless overridden.
      export UU_MAC_SHORTCUTS="${UU_MAC_SHORTCUTS:-0}"
      # Swap macOS Option -> Super_L and Command -> Alt_L/Alt_R by default on Veyra
      # so physical keys match PC Ctrl/Super/Alt (override to 1, right, left, or 0 in conf).
      export UU_MAC_ALT_AS_SUPER="${UU_MAC_ALT_AS_SUPER:-swap}"
      ;;
  esac
else
  export GTK_IM_MODULE="${GTK_IM_MODULE:-fcitx5}"
  export XMODIFIERS="${XMODIFIERS:-@im=fcitx}"
fi

CONFIG_BASE="${XDG_CONFIG_HOME:-$HOME/.config}"
CONF_FILE="$CONFIG_BASE/nadi-flatpak/io.github.vallierdev.UuRemote.conf"

load_env_conf() {
  local file="$1"
  [ -f "$file" ] || return 0
  while IFS= read -r line || [ -n "$line" ]; do
    line="${line%%#*}"
    line="${line#"${line%%[![:space:]]*}"}"
    line="${line%"${line##*[![:space:]]}"}"
    [ -z "$line" ] && continue
    case "$line" in
      [A-Za-z_][A-Za-z0-9_]*=*)
        local key="${line%%=*}"
        local val="${line#*=}"
        if [[ "$val" =~ ^\"(.*)\"$ ]] || [[ "$val" =~ ^\'(.*)\'$ ]]; then
          val="${BASH_REMATCH[1]}"
        fi
        export "$key=$val"
        ;;
    esac
  done < "$file"
}

load_env_conf "$CONF_FILE"

if [ "$#" -eq 0 ]; then
  if [ -f "$CONFIG_BASE/uuremote/nadi-host-enabled" ]; then
    /app/bin/systemctl --user start uuremote-native.service >/dev/null 2>&1 || true
  fi
  exec /app/bin/uuremote-viewer ui
fi

case "$1" in
  host)
    exec /app/bin/uuremote-server show
    ;;
  server)
    shift
    exec /app/bin/uuremote-server "$@"
    ;;
  doctor)
    shift
    exec /app/bin/uuremote-server doctor "$@"
    ;;
  viewer)
    shift
    exec /app/bin/uuremote-viewer "$@"
    ;;
  *)
    exec /app/bin/uuremote-viewer "$@"
    ;;
esac
