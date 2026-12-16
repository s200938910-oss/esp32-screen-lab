# ESP32 Screen Lab

[![Deploy WebUI](https://github.com/s200938910-oss/esp32-screen-lab/actions/workflows/deploy-webui.yml/badge.svg)](https://github.com/s200938910-oss/esp32-screen-lab/actions/workflows/deploy-webui.yml)
[![Validate packages](https://github.com/s200938910-oss/esp32-screen-lab/actions/workflows/validate-packages.yml/badge.svg)](https://github.com/s200938910-oss/esp32-screen-lab/actions/workflows/validate-packages.yml)
[![License: MIT](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)

> 围绕一块 ESP32 屏幕打造的 **WebUI 烧录中心 + 固件包合集**。
> A **WebUI flashing hub + firmware package collection** built around an ESP32 display.

**在线烧录 / Live flasher:** https://s200938910-oss.github.io/esp32-screen-lab/

---

## 简体中文

### 这是什么

这个仓库采用「一个主项目 + 多个分项目」的结构：

- **主项目 `webui/`** —— 一个纯静态的烧录 WebUI。用 Chrome / Edge 打开后，通过 WebSerial（基于 [ESP Web Tools](https://esphome.github.io/esp-web-tools/)）直接在浏览器里给 ESP32 屏幕烧录固件，无需安装任何软件。
- **分项目 `packages/<id>/`** —— 每一个小烧录包都是独立目录，自带元数据、烧录清单、固件二进制和说明。以后新增一个小程序，就是新增一个包目录。

每当你推送新的固件包，GitHub Actions 会自动校验所有包、生成索引并部署最新 WebUI 到 GitHub Pages。

### 仓库结构

```text
esp32-screen-lab/
├── webui/                     # 主项目：烧录 WebUI（部署到 GitHub Pages）
│   ├── index.html
│   └── assets/{style.css,app.js}
├── packages/                  # 分项目：每个小烧录包一个目录
│   ├── _template/             # 新包模板（不参与构建，以下划线开头会被忽略）
│   └── <package-id>/          # 你的固件包
│       ├── package.json       # 包元数据（双语名称/简介、版本、芯片、标签）
│       ├── manifest.json      # ESP Web Tools 烧录清单（芯片 + 分区偏移 + bin 路径）
│       ├── firmware/          # 烧录用二进制文件（.bin）
│       └── README.md          # 这个包的功能与更新说明
├── scripts/
│   ├── new_package.py         # 从模板生成一个新包骨架
│   ├── build_site.py          # 校验包、生成 packages.json、组装 dist/
│   └── serve.py               # 本地构建并启动预览服务器
├── docs/                      # 架构与操作文档（双语）
└── .github/workflows/         # 自动校验 + 部署 Pages
```

### 快速开始（本地）

```bash
# 本地构建并预览：http://127.0.0.1:8000
python3 scripts/serve.py

# 新增一个固件包骨架
python3 scripts/new_package.py hello-screen \
  --name-zh "屏幕点灯示例" --name-en "Hello Screen" \
  --desc-zh "联机测试用的小烧录包" --desc-en "Smallest package for smoke testing" \
  --chip ESP32-S3
```

### 新增 / 更新一个烧录包

1. 运行 `scripts/new_package.py` 生成 `packages/<id>/`（或手动复制 `packages/_template/`）。
2. 把编译好的 `.bin` 放入该包的 `firmware/`，在 `manifest.json` 填写分区路径与偏移（如 ESP32-S3：bootloader `0x0`、分区表 `0x8000`、应用 `0x10000`）。
3. 在 `package.json` 更新版本号、简介、标签，并把 `"status"` 改为 `"active"`。
4. 在本地运行 `python3 scripts/build_site.py` 确认校验通过。
5. `git push` 到 `main`，GitHub Actions 会自动部署到 Pages。

详细步骤与字段说明见 [docs/adding-a-package.md](docs/adding-a-package.md)；架构说明见 [docs/architecture.md](docs/architecture.md)。

### 说明

- 烧录需要 **桌面版 Chrome / Edge**（支持 WebSerial），手机浏览器不支持。
- WebUI 是纯静态页面，不依赖任何后端；固件包二进制直接放在仓库里由 Pages 托管。
- 首次烧录会提示擦除设备，这是正常行为；之后同一设备升级同一包时，ESP Web Tools 会自动显示「更新」。

### 许可证

[MIT](LICENSE) © 2026 s200938910-oss

---

## English

### What is this

This repository uses a **"one main project + many sub-projects"** layout:

- **Main project `webui/`** — a pure-static flashing WebUI. Open it in Chrome / Edge and flash firmware to the ESP32 display straight from the browser via WebSerial (powered by [ESP Web Tools](https://esphome.github.io/esp-web-tools/)) — no software to install.
- **Sub-projects `packages/<id>/`** — every small flashing package is its own folder with metadata, flash manifest, firmware binaries and a README. Adding a new mini app means adding a package folder.

Every push triggers GitHub Actions to validate all packages, regenerate the index and deploy the latest WebUI to GitHub Pages.

### Repository layout

```text
esp32-screen-lab/
├── webui/                     # Main project: flasher WebUI (deployed to GitHub Pages)
├── packages/                  # Sub-projects: one folder per flashing package
│   ├── _template/             # Starter template (ignored by the build — underscore prefix)
│   └── <package-id>/          # Your firmware package
│       ├── package.json       # Metadata (bilingual names/descriptions, version, chip, tags)
│       ├── manifest.json      # ESP Web Tools manifest (chip + offsets + bin paths)
│       ├── firmware/          # Flashable binaries (.bin)
│       └── README.md          # What this package does and its changelog
├── scripts/                   # new_package.py / build_site.py / serve.py
├── docs/                      # Architecture & how-to guides (bilingual)
└── .github/workflows/         # Auto validation + Pages deployment
```

### Quick start (local)

```bash
# Build and preview locally: http://127.0.0.1:8000
python3 scripts/serve.py

# Scaffold a new package
python3 scripts/new_package.py hello-screen \
  --name-zh "屏幕点灯示例" --name-en "Hello Screen" \
  --desc-zh "联机测试用的小烧录包" --desc-en "Smallest package for smoke testing" \
  --chip ESP32-S3
```

### Add or update a flashing package

1. Scaffold `packages/<id>/` via `scripts/new_package.py` (or copy `packages/_template/`).
2. Drop compiled `.bin` files into its `firmware/` and fill each part's path & offset in `manifest.json` (e.g. ESP32-S3: bootloader `0x0`, partition table `0x8000`, app `0x10000`).
3. Bump the version, update descriptions/tags in `package.json`, and set `"status"` to `"active"`.
4. Run `python3 scripts/build_site.py` locally to confirm validation passes.
5. `git push` to `main`; GitHub Actions deploys to Pages automatically.

See [docs/adding-a-package.md](docs/adding-a-package.md) for the full guide and field reference, and [docs/architecture.md](docs/architecture.md) for the design.

### Notes

- Flashing requires **desktop Chrome / Edge** (WebSerial). Mobile browsers are not supported.
- The WebUI is fully static with no backend; firmware binaries live in this repo and are served by GitHub Pages.
- The first flash prompts to erase the device — that is expected. Subsequent upgrades of the same package on the same device automatically show "Update".

### License

[MIT](LICENSE) © 2026 s200938910-oss
