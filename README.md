# Nadi-Flatpak

**Nadi OS 专属 Flatpak 仓库模板与统一优化封装框架**，配合 **Cloudflare Pages（无限流量/零费用/无需绑卡）+ 自定义域名 + GitHub Actions** 实现自动化构建与发布，并与 **Nadi Play** 的「专为 Nadi OS 优化」专区深度联动。

---

## 目录结构

- `apps/`：已适配的专属 Flatpak 应用清单（首批：`com.tencent.wemeet` 腾讯会议）。
- `assets/logo.svg`：发布到站点的仓库图标（对应 `nadi.flatpakrepo` 中的 `Icon=`）。
- `shared/`
  - `nadi-launch-wrapper.sh`：统一封装入口脚本（安装至 `/app/bin/nadi-wrap`），在 Wayland 下自动注入 Electron/Chromium `fcitx5` 输入法（`text-input-v3`）、Ozone Wayland、Qt Wayland、Portal 环境变量与用户覆盖配置（`~/.config/nadi-flatpak/<app-id>.conf`）。
  - `nadi-finish-args.yaml`：标准 Nadi OS Flatpak 沙箱权限参考片段（Wayland/X11/DRM/Portal/StatusNotifier 托盘）。
- `templates/`
  - `electron-wrapper.yml.tmpl`：封装 Manifest 模板（兼容 `extra-data` 与轻量化打包）。
  - `metainfo.xml.tmpl`：包含 `X-Nadi-Optimized`、`X-Nadi-Tags`、`X-Nadi-Note` 的 AppStream XML 模板。
  - `nadi.flatpakrepo.tmpl`：`.flatpakrepo` 引导文件模板。
- `scripts/`
  - `new-app.sh`：快速生成新应用骨架。
  - `gen-gpg-key.sh`：在隔离临时目录生成仓库专用无密码 RSA-4096 GPG 签名密钥并导出 `GPG_KEY_ID`。
  - `build-local.sh`：本地构建、自动剔除 `*.Debug` 调试符号分支（除非 `KEEP_DEBUGINFO=1`）保持体积轻量、签名并生成 OSTree `repo/` 与 `appstream2` 索引。
  - `publish-pages.sh`：整理并校验 Cloudflare Pages 发布目录 `pages-dist/`（检查 `< 20,000` 文件数与单文件 `<= 25 MiB`，生成 `_headers` 与引导页）。
  - `publish-r2.sh`：可选的 Cloudflare R2 两阶段同步脚本（若未来托管 >25 MiB 的超大自包含包，可无缝切换自定义域名解析）。
- `.github/workflows/build-and-publish.yml`：GitHub Actions 全自动构建与 Cloudflare Pages 发布流水线。

---

## 1. 快速本地新建与测试应用

```bash
# 1. 生成应用骨架（模式可选 electron | chromium | qt | gtk）
./scripts/new-app.sh com.example.DemoApp "Demo App" "示例应用" electron

# 2. 按 apps/com.example.DemoApp/README.md 补充打包脚本与图标

# 3. 本地构建 OSTree 仓库并验证
./scripts/build-local.sh apps/com.example.DemoApp/com.example.DemoApp.yml

# 4. 将本地仓库临时添加到宿主机并在 Nadi Play 中预览「专为 Nadi OS 优化」专区
flatpak remote-add --if-not-exists --no-gpg-verify nadi "file://$(pwd)/repo"
flatpak update --appstream nadi
```

---

## 2. 配置 Cloudflare Pages（零费用/不绑卡）与 GitHub Actions

1. **准备 Cloudflare API Token（无需手动建项目）**：
   - 在 Cloudflare 侧边栏记下 **Account ID**，并在 **My Profile → API Tokens** 创建一个具备 **Account → Cloudflare Pages → Edit** 权限的 API Token。
   - 首次运行 GitHub Actions 时会自动创建对应的 Cloudflare Pages 项目（如 `nadi-flatpak`）；部署完成后再在 Cloudflare Pages 控制台绑定自定义域名（如 `https://flatpak.nadios.org`）即可。
2. **生成仓库专用 GPG 密钥**：
   ```bash
   ./scripts/gen-gpg-key.sh "Nadi OS Flatpak Repo <flatpak@nadios.org>"
   # 输出 16 位 GPG_KEY_ID，并生成 nadi-flatpak-signing-private.gpg（已被 .gitignore 忽略）
   ```
3. **在 GitHub 仓库设置中添加 Variables & Secrets**：
   - **Variables**:
     - `REPO_BASE_URL` = `https://flatpak.nadios.org`（未绑自定义域名时也可先用 `https://<project>.pages.dev`）
     - `CF_PAGES_PROJECT` = 你的 Pages 项目名（如 `nadi-flatpak`）
   - **Secrets**:
     - `CLOUDFLARE_API_TOKEN` = 第 1 步创建的 Cloudflare API Token
     - `CLOUDFLARE_ACCOUNT_ID` = 你的 Cloudflare Account ID
     - `GPG_KEY_ID` = 第 2 步输出的 16 位 Key ID
     - `GPG_PRIVATE_KEY` = `nadi-flatpak-signing-private.gpg` 的完整内容（填入后请妥善保管并删除本地私钥文件）
4. **发布与接入**：
   - 推送代码到 `main` 分支后，GitHub Actions 会自动构建并部署到 `https://flatpak.nadios.org/nadi.flatpakrepo`。
   - 在 **Nadi Play → 源与维护 → 添加 Flatpak 源** 中填入名称 `nadi` 和 `.flatpakrepo` 地址即可生效。
