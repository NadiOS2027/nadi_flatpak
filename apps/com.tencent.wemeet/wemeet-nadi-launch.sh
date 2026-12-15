#!/usr/bin/env bash
set -euo pipefail

WEMEET_ROOT="/app/extra/opt/wemeet"
WEMEET_BIN="$WEMEET_ROOT/bin/wemeetapp"
if [ ! -x "$WEMEET_BIN" ]; then
  echo "wemeet: $WEMEET_BIN not found (apply_extra did not finish)" >&2
  exit 1
fi

export LC_ALL="${LC_ALL:-zh_CN.UTF-8}"
export TZ="${TZ:-Asia/Shanghai}"

export QT_STYLE_OVERRIDE="${QT_STYLE_OVERRIDE:-fusion}"
export QT_AUTO_SCREEN_SCALE_FACTOR="${QT_AUTO_SCREEN_SCALE_FACTOR:-1}"
export QT_ENABLE_HIGHDPI_SCALING="${QT_ENABLE_HIGHDPI_SCALING:-1}"
export GTK_USE_PORTAL="${GTK_USE_PORTAL:-1}"
export GTK_IM_MODULE="${GTK_IM_MODULE:-fcitx}"
export XMODIFIERS="${XMODIFIERS:-@im=fcitx}"
export IBUS_USE_PORTAL="${IBUS_USE_PORTAL:-1}"

if [ -n "${WAYLAND_DISPLAY:-}" ]; then
  export XDG_SESSION_TYPE=wayland
  # Tencent Meeting's libscreen_share_module.so IsUseXDGDesktopPortal() only checks WEMEET_XWAYLAND=1
  export WEMEET_XWAYLAND="${WEMEET_XWAYLAND:-1}"
  if [ -n "${DISPLAY:-}" ]; then
    export QT_QPA_PLATFORM="${QT_QPA_PLATFORM:-wayland;xcb}"
  else
    export QT_QPA_PLATFORM="${QT_QPA_PLATFORM:-wayland}"
  fi
  # Ensure Tencent Meeting's Wayland ScreenCast allowlist matches Veyra
  if [ -z "${XDG_CURRENT_DESKTOP:-}" ] || [ "${XDG_CURRENT_DESKTOP}" = "Veyra" ]; then
    export XDG_CURRENT_DESKTOP=GNOME
  fi
  if [ "${NADI_WEMEET_CSD:-0}" = "1" ]; then
    unset QT_WAYLAND_DISABLE_WINDOWDECORATION || true
  fi
fi

# Qt5 fcitx input context: prefer bundled fcitx plugin on Qt5, fallback to wayland
if [ -z "${QT_IM_MODULE:-}" ]; then
  if [ -f "$WEMEET_ROOT/plugins/platforminputcontexts/libfcitxplatforminputcontextplugin.so" ]; then
    export QT_IM_MODULE=fcitx
  elif [ -n "${WAYLAND_DISPLAY:-}" ]; then
    export QT_IM_MODULE=wayland
  fi
fi

export PATH="$WEMEET_ROOT/bin${PATH:+:$PATH}"
export LD_LIBRARY_PATH="/app/lib:$WEMEET_ROOT/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
export QT_PLUGIN_PATH="$WEMEET_ROOT/plugins"

if [ "${NADI_WEMEET_NO_HOOK:-0}" != "1" ]; then
  if [ -f /app/lib/libnadi_wemeet_qt5.so ]; then
    export LD_PRELOAD="/app/lib/libnadi_wemeet_qt5.so${LD_PRELOAD:+:$LD_PRELOAD}"
  fi
  if [ -f /app/lib/libnadi_wemeet_hook.so ]; then
    export LD_PRELOAD="/app/lib/libnadi_wemeet_hook.so${LD_PRELOAD:+:$LD_PRELOAD}"
  fi
fi

# Optional user overrides (~/.config/nadi-flatpak/com.tencent.wemeet.env)
USER_ENV="${XDG_CONFIG_HOME:-$HOME/.config}/nadi-flatpak/com.tencent.wemeet.env"
if [ -f "$USER_ENV" ]; then
  # shellcheck disable=SC1090
  source "$USER_ENV"
fi

exec "$WEMEET_BIN" "$@"
