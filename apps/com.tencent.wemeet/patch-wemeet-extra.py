#!/usr/bin/env python3
"""Patch extracted Tencent Meeting files for Nadi OS Linux / Wayland compatibility."""

import json
import pathlib
import platform

SDK_PATH = pathlib.Path("opt/wemeet/lib/libwemeet_app_sdk.so")
CHAT_MODULE_PATH = pathlib.Path("opt/wemeet/bin/modules/chat/libchat_module.so")
SCREEN_SHARE_PATH = pathlib.Path("opt/wemeet/bin/modules/screen_share/libscreen_share_module.so")
MANIFEST_PATH = pathlib.Path("opt/wemeet/bin/modules/chat/manifest.json")

# Move ScreenCast D-Bus Start() from dbusSelectSources() into onSelectSourcesResponse()
# (Matheritasiv/wemeet-screenshare-patch Hunk 0 for v3.26.10.401 x86_64).
SCREEN_SHARE_HUNK0: dict[int, tuple[bytes, bytes]] = {
    0x43D2FA: (bytes.fromhex("00"), bytes.fromhex("5d")),
    0x43D331: (bytes.fromhex("88f7"), bytes.fromhex("60fb")),
    0x43D336: (
        bytes.fromhex("83c718488b8588f7ffff48"),
        bytes.fromhex("89fe4883c618e910000000"),
    ),
    0x43D357: (bytes.fromhex("0000"), bytes.fromhex("e208")),
    0x43DC38: (bytes.fromhex("e8c305d9"), bytes.fromhex("e9ecf6ff")),
}

SDK_PATCHES = [
    (
        b'"extension":"extension:chat.bullet","platform":["OS_ANDROID","OS_IOS","OS_LINUX","OS_WIN"]',
        b'"extension":"extension:chat.bullet","platform":["OS_ANDROID","OS_IOS","OS_NEVER","OS_WIN"]',
        True,
    ),
    (
        b"extension:chat.bullet\x00OS_ANDROID\x00OS_IOS\x00OS_LINUX\x00OS_WIN\x00",
        b"extension:chat.bullet\x00OS_ANDROID\x00OS_IOS\x00OS_NEVER\x00OS_WIN\x00",
        False,
    ),
]

CHAT_MODULE_PATCHES = [
    (
        b"contributes:app.inmeeting_float\x00extension:chat.bullet\x00",
        b"contributes:app.inmeeting_never\x00extension:chat.never_\x00",
        True,
    ),
    (
        bytes.fromhex("488d35bfc61d00488d95c0fdffff4889c7ffd1"),
        bytes.fromhex("488d35bfc61d00488d95c0fdffff4889c79090"),
        False,
    ),
    (
        bytes.fromhex("488bbdb8f0ffff4c8b8598f0ffffe8d58bf0ff"),
        bytes.fromhex("488bbdb8f0ffff4c8b8598f0ffff9090909090"),
        False,
    ),
]


def patch_binary_in_place(
    path: pathlib.Path, patches: list[tuple[bytes, bytes, bool]]
) -> None:
    """Apply exact-length in-place byte replacements to a binary file."""
    if not path.is_file():
        raise SystemExit(f"Missing expected binary: {path}")

    orig = path.read_bytes()
    patched = orig
    arch = platform.machine()

    for idx, (old, new, required_all_arches) in enumerate(patches, start=1):
        if len(old) != len(new):
            raise SystemExit(f"{path}: length mismatch in patch pattern #{idx}")
        if not required_all_arches and arch != "x86_64":
            continue
        count = patched.count(old)
        if arch == "x86_64":
            if count != 1:
                raise SystemExit(
                    f"{path}: expected exactly 1 match for pattern #{idx} on x86_64, found {count}"
                )
        elif count < 1:
            raise SystemExit(
                f"{path}: expected at least 1 match for pattern #{idx} on {arch}, found {count}"
            )
        patched = patched.replace(old, new)

    if len(patched) != len(orig):
        raise SystemExit(
            f"{path}: size changed after patching ({len(orig)} -> {len(patched)}), aborting"
        )

    with path.open("r+b") as fh:
        fh.seek(0)
        fh.write(patched)
        fh.flush()


def patch_offset_hunk(path: pathlib.Path, hunks: dict[int, tuple[bytes, bytes]]) -> None:
    """Apply exact-offset in-place byte patches on x86_64 after verifying original bytes."""
    if platform.machine() != "x86_64":
        return
    if not path.is_file():
        raise SystemExit(f"Missing expected binary: {path}")

    with path.open("r+b") as fh:
        size = fh.seek(0, 2)
        for off, (old, new) in sorted(hunks.items()):
            if len(old) != len(new):
                raise SystemExit(f"{path}: length mismatch at 0x{off:x}")
            if off + len(old) > size:
                raise SystemExit(f"{path}: offset 0x{off:x} past EOF 0x{size:x}")
            fh.seek(off)
            actual = fh.read(len(old))
            if actual != old:
                raise SystemExit(
                    f"{path}: mismatch at 0x{off:x}: expected {old.hex()}, got {actual.hex()}"
                )
        for off, (_old, new) in sorted(hunks.items()):
            fh.seek(off)
            fh.write(new)
        fh.flush()


def patch_manifest() -> None:
    """Remove OS_LINUX from disk manifest.json for extension:chat.bullet."""
    if not MANIFEST_PATH.is_file():
        return
    with MANIFEST_PATH.open("r", encoding="utf-8") as fh:
        data = json.load(fh)

    float_items = data.get("contributes", {}).get("contributes:app.inmeeting_float", [])
    for item in float_items:
        if item.get("extension") == "extension:chat.bullet" and isinstance(
            item.get("platform"), list
        ):
            item["platform"] = [x for x in item["platform"] if x != "OS_LINUX"]

    with MANIFEST_PATH.open("w", encoding="utf-8") as fh:
        json.dump(data, fh, ensure_ascii=False, indent=2)


def main() -> None:
    patch_binary_in_place(SDK_PATH, SDK_PATCHES)
    patch_binary_in_place(CHAT_MODULE_PATH, CHAT_MODULE_PATCHES)
    patch_offset_hunk(SCREEN_SHARE_PATH, SCREEN_SHARE_HUNK0)
    patch_manifest()


if __name__ == "__main__":
    main()
