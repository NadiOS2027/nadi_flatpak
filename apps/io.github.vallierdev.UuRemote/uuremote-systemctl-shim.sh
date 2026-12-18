#!/usr/bin/env bash
set -euo pipefail

# In-sandbox systemctl --user shim scoped strictly to uuremote-native.service.
# Allows uuremote-viewer ("Allow this account to control this computer") and
# uuremote-server show to manage the companion host process inside Flatpak.

UNIT_NAME="uuremote-native.service"
SERVER_BIN="/app/bin/uuremote-server"

CONFIG_HOME="${XDG_CONFIG_HOME:-$HOME/.config}"
STATE_HOME="${XDG_STATE_HOME:-$HOME/.local/state}"
UU_CONF_DIR="$CONFIG_HOME/uuremote"
PID_FILE="$UU_CONF_DIR/host.pid"
ENABLED_FLAG="$UU_CONF_DIR/nadi-host-enabled"
USER_UNIT_FILE="$CONFIG_HOME/systemd/user/$UNIT_NAME"
LOG_DIR="$STATE_HOME/uuremote"
LOG_FILE="$LOG_DIR/host.log"

IS_USER=0
QUIET=0
NOW=0
POSITIONAL=()

while [ "$#" -gt 0 ]; do
  case "$1" in
    --user)
      IS_USER=1
      shift
      ;;
    --quiet|-q)
      QUIET=1
      shift
      ;;
    --now)
      NOW=1
      shift
      ;;
    -p)
      shift
      [ "$#" -gt 0 ] && shift
      ;;
    -p=*)
      shift
      ;;
    --*)
      shift
      ;;
    *)
      POSITIONAL+=("$1")
      shift
      ;;
  esac
done

# Refuse system-level calls (e.g., reboot/poweroff) and non-user calls.
if [ "$IS_USER" -ne 1 ] || [ "${#POSITIONAL[@]}" -eq 0 ]; then
  exit 1
fi

CMD="${POSITIONAL[0]}"
TARGET="${POSITIONAL[1]:-}"

if [ "$CMD" = "daemon-reload" ]; then
  exit 0
fi

if [ "$TARGET" != "$UNIT_NAME" ]; then
  exit 1
fi

read_running_pid() {
  [ -r "$PID_FILE" ] || return 1
  local pid
  pid="$(tr -d '[:space:]' < "$PID_FILE" 2>/dev/null || true)"
  case "$pid" in
    ''|*[!0-9]*) return 1 ;;
  esac
  [ "$pid" -gt 1 ] || return 1
  kill -0 "$pid" 2>/dev/null || return 1
  local exe
  exe="$(readlink "/proc/$pid/exe" 2>/dev/null || true)"
  [ "$exe" = "$SERVER_BIN" ] || return 1
  printf '%s\n' "$pid"
  return 0
}

wait_for_start() {
  local i=0
  while [ "$i" -lt 30 ]; do
    if read_running_pid >/dev/null 2>&1; then
      return 0
    fi
    sleep 0.1
    i=$((i + 1))
  done
  return 1
}

start_host() {
  if read_running_pid >/dev/null 2>&1; then
    return 0
  fi
  mkdir -p "$UU_CONF_DIR" "$LOG_DIR"
  rm -f "$PID_FILE"
  if command -v setsid >/dev/null 2>&1; then
    setsid "$SERVER_BIN" </dev/null >>"$LOG_FILE" 2>&1 &
  else
    nohup "$SERVER_BIN" </dev/null >>"$LOG_FILE" 2>&1 &
  fi
  wait_for_start
}

stop_host() {
  local pid
  if ! pid="$(read_running_pid 2>/dev/null)"; then
    rm -f "$PID_FILE"
    return 0
  fi
  kill -TERM "$pid" 2>/dev/null || true
  local i=0
  while [ "$i" -lt 30 ]; do
    if ! kill -0 "$pid" 2>/dev/null; then
      rm -f "$PID_FILE"
      return 0
    fi
    sleep 0.1
    i=$((i + 1))
  done
  kill -KILL "$pid" 2>/dev/null || true
  rm -f "$PID_FILE"
  return 0
}

case "$CMD" in
  is-active)
    if read_running_pid >/dev/null 2>&1; then
      [ "$QUIET" -eq 1 ] || echo "active"
      exit 0
    else
      [ "$QUIET" -eq 1 ] || echo "inactive"
      exit 3
    fi
    ;;
  cat)
    if [ -f "$USER_UNIT_FILE" ]; then
      cat "$USER_UNIT_FILE"
      exit 0
    elif [ -f "$ENABLED_FLAG" ]; then
      printf '[Unit]\nDescription=UU Remote Linux host (Nadi Flatpak shim)\n\n[Service]\nExecStart=%s\n' "$SERVER_BIN"
      exit 0
    else
      exit 1
    fi
    ;;
  enable)
    mkdir -p "$UU_CONF_DIR"
    : > "$ENABLED_FLAG"
    if [ "$NOW" -eq 1 ]; then
      start_host
    fi
    ;;
  start)
    start_host
    ;;
  disable)
    rm -f "$ENABLED_FLAG"
    if [ "$NOW" -eq 1 ]; then
      stop_host
    fi
    ;;
  stop)
    stop_host
    ;;
  restart)
    stop_host
    start_host
    ;;
  try-restart)
    if read_running_pid >/dev/null 2>&1; then
      stop_host
      start_host
    fi
    ;;
  show)
    if read_running_pid >/dev/null 2>&1; then
      printf 'ActiveState=active\nSubState=running\nConditionResult=yes\n'
    else
      printf 'ActiveState=inactive\nSubState=dead\nConditionResult=yes\n'
    fi
    ;;
  *)
    exit 1
    ;;
esac
