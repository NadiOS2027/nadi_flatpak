# UU Remote Unofficial (`io.github.vallierdev.UuRemote`)

Nadi OS 专属 Flatpak 封装，基于上游开源项目 [VallierDev/uu-remote-linux](https://github.com/VallierDev/uu-remote-linux) (`v0.2.85`)，集成原生控制端 (`uuremote-viewer`) 与被控端 (`uuremote-server`)。

## 封装特性

- **双模启动入口**：
  - 主入口（`UU 远程（非官方）`）运行 `uuremote-nadi-launch` 启动 `uuremote-viewer ui`；若先前启用了本机被控端托管（`nadi-host-enabled`），会在进入时自动在后台拉起被控端守护进程。
  - 辅助入口（`UU 远程主机（非官方）` / `uuremote-nadi-launch host` / 桌面操作菜单）调用 `uuremote-server show` 打开远程协助与本机被控窗口。
- **Pure Wayland & fcitx5 调优**：
  - 预设 `GTK_USE_PORTAL=1`、`GDK_BACKEND=wayland,x11`、`GTK_IM_MODULE=wayland`（通过 Veyra 原生 `zwp_text_input_manager_v3` 协议对接 `fcitx5`）、`SDL_VIDEODRIVER=wayland`。
  - 预置 `UU_ENGINE_DIR=/app/lib/uu-remote-linux`，正常加载 `libuu-wayland.so`。
  - 当检测到 Veyra 桌面时默认启用 `UU_WAYLAND_MULTISCREEN=1`，以激活原生虚拟屏幕与多屏实时拓扑跟踪。
  - 支持读取 `~/.config/nadi-flatpak/io.github.vallierdev.UuRemote.conf` 中的 `KEY=VALUE` 环境变量覆盖。
- **Veyra 原生虚拟屏幕与硬件防窥**：
  - 通过 Flatpak manifest 授予的 `--talk-name=org.veyra.Services1` 权限调用 `org.veyra.Services1.{Config,System}`（以及可选的 `VEYRA_IPC_SOCKET` 回退）。
  - 远控会话建立时按 Nexus Settings `远程桌面` 配置自动创建 `VIRTUAL-1` 虚拟显示器；当手机或桌面控制端切换“适应客户端/指定分辨率”时实时原地调整 `VIRTUAL-1` 分辨率；最后一个远控会话结束时自动销毁 `VIRTUAL-1` 并将窗口安全迁回物理显示器。
  - 注册原生 `veyra` 防窥后端，通过 `SetRemoteConfig` 直接切换物理显示器的 DRM DPMS 硬件息屏。
- **沙箱内被控端生命周期垫片（`/app/bin/systemctl`）**：
  - 仅接管 `systemctl --user ... uuremote-native.service` 与 `daemon-reload`（其余系统级或非目标 unit 请求一律失败返回），使 `uuremote-viewer` 中的“允许同账号控制本机”与“打开主机窗口”能够在 Flatpak 沙箱内正常托管 `uuremote-server`。

## 在 Veyra Wayland 上的被控端能力

- **已完整打通的能力**：
  - `libuu-wayland.so` 正常加载，`zwlr_screencopy_manager_v1` 4K 画面抓取正常（`desktop-probe` 验证 `3840x2160`）。
  - Freedesktop 26.08 运行时提供 `libx264`、`libx265`、`h264_nvenc`、`hevc_nvenc`、`h264_vaapi`、`hevc_vaapi` 编码器。
  - `veyra-compositor` 原生支持 `zwp_virtual_keyboard_manager_v1`（键盘输入）与 `zwlr_virtual_pointer_manager_v1` v2（相对/绝对鼠标移动、按键与滚轮注入）。
  - `NadiOS` 在 `hardware-common.nix` 中通过优先级 `60` 的 `60-nadi-uinput.rules`（位于 `73-seat-late.rules` 之前）为 `/dev/uinput` 授予桌面用户 `uaccess` ACL 权限，使物理键盘快捷键（Veyra 与应用内快捷键）、`fcitx5` 中文输入法及虚拟手柄完整生效（`libuu-portal.so` 因 26.08 运行时缺少 `libei.so.1` 且 `veyra-portal` 尚未实现 `RemoteDesktop` EIS，默认不作为主路径）。

## MacBook 控制端快捷键映射建议

- **推荐用法（Nadi OS 默认）**：在 macOS 官方 UU 远程控制窗口菜单中**关闭「使用 macOS 快捷键」**：
  - Nadi OS / Veyra 启动器默认预设 `UU_MAC_ALT_AS_SUPER=swap`（同时保持 `UU_MAC_SHORTCUTS=0`），使 MacBook 下排物理键位与 PC 键盘 `Ctrl / Super / Alt` 完全对应：
    - **macOS `Option` 键映射为 Veyra `Super`**（`Super_L`），彻底绕开 `⌘H`（隐藏）、`⌘M`（最小化）、`⌘Q`（退出）、`⌘Space`（聚焦）被 macOS 本地抢占的问题，`Option + H/J/K/L/M/Q/X/D/Space/1..0` 与 `Option + 拖拽` 均可直接使用；
    - **macOS `Command` 键映射为 `Alt`**（`Alt_L / Alt_R`），可用于应用内 `Alt` 菜单/快捷键及浏览器前进后退等组合；
  - 应用内复制 / 粘贴 / 剪切 / 撤销请使用 `Control + C / V / X / Z`，`Ctrl + 空格` / `Ctrl + Shift` 正常切换本机 `fcitx5` 中文输入法；
  - 如需调整策略，可在 `~/.config/nadi-flatpak/io.github.vallierdev.UuRemote.conf` 中覆盖：`UU_MAC_ALT_AS_SUPER=1`（仅 Option→Super，Command 仍保持 Super）、`right`（仅右 Option→Super）、`left`（仅左 Option→Super）、`0`（关闭），或 `UU_MAC_SHORTCUTS=1`。

## 本地验证命令

```bash
./scripts/build-local.sh apps/io.github.vallierdev.UuRemote/io.github.vallierdev.UuRemote.yml
flatpak run io.github.vallierdev.UuRemote doctor
timeout 10 flatpak run io.github.vallierdev.UuRemote server desktop-probe
```
