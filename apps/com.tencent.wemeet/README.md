# 腾讯会议 (com.tencent.wemeet) — Nadi OS 优化版

## 优化要点
1. **纯 Wayland 原生适配**：自动设置 `XDG_SESSION_TYPE=wayland` 与 `QT_QPA_PLATFORM=wayland`（在无 XWayland 时不再尝试回退 `xcb` 崩溃），并在 Wayland 下将 `XDG_CURRENT_DESKTOP=Veyra` 映射为 `GNOME`，配合内置的 `libportal` 与 `opencv_imgproc` 激活 `xdg-desktop-portal-veyra` PipeWire 屏幕共享。
2. **PipeWire 音频输出修复**：通过 `libnadi_wemeet_hook.so`（`LD_PRELOAD`）为非硬件标记的 PipeWire 虚拟输出补齐 `PA_SINK_HARDWARE` 标志，解决部分设备上扬声器选项缺失的问题；同时附带 `_ZN7QWidget16setPaintsEnabledEb` 兼容符号避免特定页面崩溃。
3. **深色模式与 HiDPI 修复**：强制 `QT_STYLE_OVERRIDE=fusion`、`QT_AUTO_SCREEN_SCALE_FACTOR=1`，避免深色主题字体发白/不可见与缩放模糊。

## 环境变量覆盖（可选）
如需在用户侧覆盖参数，可编辑 `~/.config/nadi-flatpak/com.tencent.wemeet.env`：
- `NADI_WEMEET_NO_HOOK=1`：禁用 PipeWire `LD_PRELOAD` 钩子
- `NADI_WEMEET_CSD=1`：允许应用自绘 Wayland 客户端标题栏
