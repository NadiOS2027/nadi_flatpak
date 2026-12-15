#!/usr/bin/env bash
set -euo pipefail

# Generate a dedicated RSA-4096 GPG signing key for the Nadi OS Flatpak repo
# inside an isolated temporary GNUPGHOME (never modifies ~/.gnupg).
#
# Usage:
#   ./scripts/gen-gpg-key.sh ["Nadi OS Flatpak Repo <flatpak@nadios.org>"]

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
UID_STR="${1:-Nadi OS Flatpak Repo <flatpak@nadios.org>}"

GPG_BIN="$(command -v gpg 2>/dev/null || true)"
if [ -z "$GPG_BIN" ]; then
  GPG_BIN="$(ls -d /nix/store/*gnupg*/bin/gpg 2>/dev/null | head -n 1 || true)"
fi
if [ -z "$GPG_BIN" ] || [ ! -x "$GPG_BIN" ]; then
  echo "Error: 'gpg' not found in PATH or /nix/store/*gnupg*/bin/gpg" >&2
  exit 1
fi

TMP_GNUPG="$(mktemp -d)"
chmod 700 "$TMP_GNUPG"
trap 'rm -rf "$TMP_GNUPG"' EXIT

export GNUPGHOME="$TMP_GNUPG"

"$GPG_BIN" --batch --pinentry-mode loopback --passphrase "" \
  --quick-generate-key "$UID_STR" rsa4096 sign never

KEY_ID="$("$GPG_BIN" --list-secret-keys --with-colons | awk -F: '/^sec:/ { print $5; exit }')"
if [ -z "$KEY_ID" ]; then
  echo "Error: failed to read generated GPG Key ID" >&2
  exit 1
fi

PRIV_OUT="$ROOT_DIR/nadi-flatpak-signing-private.gpg"
PUB_OUT="$ROOT_DIR/nadi-flatpak-signing-public.gpg"

umask 077
"$GPG_BIN" --batch --pinentry-mode loopback --passphrase "" \
  --export-secret-keys --armor "$KEY_ID" > "$PRIV_OUT"
chmod 600 "$PRIV_OUT"

"$GPG_BIN" --export --armor "$KEY_ID" > "$PUB_OUT"
chmod 644 "$PUB_OUT"

echo ""
echo "Generated Nadi Flatpak GPG signing key:"
echo "  UID         : $UID_STR"
echo "  GPG_KEY_ID  : $KEY_ID"
echo "  Private key : $PRIV_OUT   (paste contents into GitHub Secret GPG_PRIVATE_KEY, then delete or move offline; ignored by git)"
echo "  Public key  : $PUB_OUT"
