# ESP32 Screen Lab

[![Deploy WebUI](https://github.com/s200938910-oss/esp32-screen-lab/actions/workflows/deploy-webui.yml/badge.svg)](https://github.com/s200938910-oss/esp32-screen-lab/actions/workflows/deploy-webui.yml)
[![Validate packages](https://github.com/s200938910-oss/esp32-screen-lab/actions/workflows/validate-packages.yml/badge.svg)](https://github.com/s200938910-oss/esp32-screen-lab/actions/workflows/validate-packages.yml)
[![License: MIT](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)

> 围绕 ESP32 屏幕的 **WebUI 在线烧录器 + 固件包合集**。
> A **browser flasher WebUI + firmware package collection** for ESP32 display projects.

**在线烧录 / Live flasher:** https://s200938910-oss.github.io/esp32-screen-lab/

---

## 简体中文

### 这是什么

仓库由「一个烧录 WebUI + 多个烧录包」组成：

- **烧录 WebUI `webui/index.html`** —— 单文件静态页面，内嵌串口烧录（esptool-js）、ZIP 解析（fflate）与校验逻辑。用桌面版 Chrome / Edge 打开后，自动从站点载入在线烧录包，选串口即可烧录；也可以手动选择本地 ZIP，或直接下载 ZIP 手动保存。
- **烧录包 `packages/<id>/`** —— 每个小烧录包一个目录：包元数据 `package.json`（双语名称/简介、版本、芯片、标签）、烧录文件 `firmware/*.zip`（根目录含 `manifest.json` 与 `*.bin`）以及完整源码和说明。现有三个包：[`timemore-dot-esp32`](packages/timemore-dot-esp32/)（泰摩 DOT 触控秤）、[`liuyao-esp32`](packages/liuyao-esp32/)（六爻占卦）和 [`esp32-clash-hotspot`](packages/esp32-clash-hotspot/)（ESP32 Clash Verge 热点）。

推送新的烧录包后，GitHub Actions 会自动校验（ZIP 结构、芯片、偏移、SHA-256）并把页面和所有 active 包部署到 GitHub Pages。

### 已有烧录包

| 包 Package | 版本 Version | 芯片 Chip | 说明 Description | 固件 Firmware |
| --- | --- | --- | --- | --- |
| [`timemore-dot-esp32`](packages/timemore-dot-esp32/) | `2026.12.16` | ESP32-C3 · 4 MB | 泰摩 DOT 触控秤：意式 / 手冲 / 标准称重 · TimeMore DOT touchscreen scale | [`timemore-dot-esp32c3.zip`](packages/timemore-dot-esp32/firmware/timemore-dot-esp32c3.zip) |
| [`liuyao-esp32`](packages/liuyao-esp32/) | `1.0.0` | ESP32-C3 · 4 MB | 六爻占卦：三钱起卦、本卦变卦、离线解卦 · Liuyao (I Ching) divination | [`六爻-ESP32-C3-烧录包.zip`](packages/liuyao-esp32/firmware/六爻-ESP32-C3-烧录包.zip) |
| [`esp32-clash-hotspot`](packages/esp32-clash-hotspot/) | `1.2.0` | ESP32-C3 · 4 MB | ESP32 Clash Verge 热点：Wi-Fi 热点 + Mac USB 转发 + 实时速率显示 · Clash hotspot with Mac USB bridge | [`ESP32-Clash-热点烧录包.zip`](packages/esp32-clash-hotspot/firmware/ESP32-Clash-热点烧录包.zip) |

### 仓库结构

```text
esp32-screen-lab/
├── webui/
│   └── index.html              # 烧录 WebUI（单文件，含在线烧录包载入逻辑）
├── packages/
│   ├── timemore-dot-esp32/     # 第一个烧录包：完整项目 + package.json + firmware/*.zip
│   └── <package-id>/           # 之后每个小烧录包一个目录
├── scripts/
│   ├── new_package.py          # 用已有 ZIP 一条命令生成新包骨架
│   ├── build_site.py           # 校验所有包、生成 packages.json、组装 dist/
│   └── serve.py                # 本地构建并预览 http://127.0.0.1:8000
├── docs/
│   ├── architecture.md         # 架构与数据格式（双语）
│   └── adding-a-package.md     # 新增 / 更新烧录包指南（双语）
└── .github/workflows/          # 自动校验 + 部署 GitHub Pages
```

### 快速开始（本地）

```bash
# 构建并预览：http://127.0.0.1:8000
python3 scripts/serve.py

# 用一个固件 ZIP 新增烧录包
python3 scripts/new_package.py my-app \
  --name-zh "我的屏幕程序" --name-en "My Screen App" \
  --desc-zh "一句话说明" --desc-en "One-line summary" \
  --chip ESP32-C3 --flash-size 4 --zip /path/to/firmware.zip
```

### 新增 / 更新一个烧录包

1. 把编译好的烧录 ZIP（根目录必须是 `manifest.json` 和 `*.bin`）放到 `packages/<id>/firmware/`，或直接用 `scripts/new_package.py ... --zip ...` 生成。
2. 写好 `packages/<id>/package.json`（`version` 必须与 ZIP 内 `manifest.json` 的 `version` 一致）。
3. `python3 scripts/build_site.py` 本地校验通过。
4. 推送到 `main`，GitHub Actions 自动部署；页面打开后即可选择并烧录该包。

详细字段与校验规则见 [docs/adding-a-package.md](docs/adding-a-package.md)，架构见 [docs/architecture.md](docs/architecture.md)。

### 说明

- 当前烧录页面向 **ESP32-C3、4 MB Flash** 设备（与 ESP32-C3 触摸屏一体板匹配）；其它芯片的包会被校验拦截，待页面扩展后再支持。
- 烧录需要桌面版 Chrome / Edge（WebSerial）；手机浏览器不可用。
- 本仓库根目录代码采用 MIT 许可；各烧录包内的第三方组件与字体按包内 `licenses/` 保留原始许可。

---

## English

### What is this

The repository is **one flasher WebUI + many flashing packages**:

- **WebUI `webui/index.html`** — a single-file static page bundling serial flashing (esptool-js), ZIP parsing (fflate) and validation. Open it in desktop Chrome / Edge: it automatically loads the hosted package from the site, then you pick the serial port and flash. You can still pick a local ZIP manually or download the hosted ZIP.
- **Packages `packages/<id>/`** — one folder per flashing package: metadata in `package.json` (bilingual name/description, version, chip, tags), the flashable `firmware/*.zip` (with `manifest.json` and `*.bin` at the ZIP root), plus the full source and docs. Current packages: [`timemore-dot-esp32`](packages/timemore-dot-esp32/), [`liuyao-esp32`](packages/liuyao-esp32/) and [`esp32-clash-hotspot`](packages/esp32-clash-hotspot/).

On every push, GitHub Actions validates the packages (ZIP layout, chip family, offsets, SHA-256) and deploys the page plus all active packages to GitHub Pages.

### Packages

| Package | Version | Chip | Description | Firmware |
| --- | --- | --- | --- | --- |
| [`timemore-dot-esp32`](packages/timemore-dot-esp32/) | `2026.12.16` | ESP32-C3 · 4 MB | TimeMore DOT touchscreen scale: espresso / pour-over / standard weighing | [`timemore-dot-esp32c3.zip`](packages/timemore-dot-esp32/firmware/timemore-dot-esp32c3.zip) |
| [`liuyao-esp32`](packages/liuyao-esp32/) | `1.0.0` | ESP32-C3 · 4 MB | Liuyao (I Ching) divination: three-coin casting, primary/changed hexagrams, offline readings | [`六爻-ESP32-C3-烧录包.zip`](packages/liuyao-esp32/firmware/六爻-ESP32-C3-烧录包.zip) |
| [`esp32-clash-hotspot`](packages/esp32-clash-hotspot/) | `1.2.0` | ESP32-C3 · 4 MB | Clash Verge Wi-Fi hotspot with Mac USB bridge and live device/rate display | [`ESP32-Clash-热点烧录包.zip`](packages/esp32-clash-hotspot/firmware/ESP32-Clash-热点烧录包.zip) |

### Quick start (local)

```bash
# Build and preview: http://127.0.0.1:8000
python3 scripts/serve.py

# Add a package from an existing firmware ZIP
python3 scripts/new_package.py my-app \
  --name-zh "我的屏幕程序" --name-en "My Screen App" \
  --desc-zh "一句话说明" --desc-en "One-line summary" \
  --chip ESP32-C3 --flash-size 4 --zip /path/to/firmware.zip
```

### Adding or updating a package

1. Put the built ZIP (`manifest.json` + `*.bin` at its root) into `packages/<id>/firmware/`, or scaffold the folder with `scripts/new_package.py ... --zip ...`.
2. Fill in `packages/<id>/package.json` (`version` must equal the `version` inside the ZIP's `manifest.json`).
3. Run `python3 scripts/build_site.py` locally to confirm validation passes.
4. Push to `main`; GitHub Actions deploys, and the new package is selectable on the page.

See [docs/adding-a-package.md](docs/adding-a-package.md) for every field and validation rule, and [docs/architecture.md](docs/architecture.md) for the design.

### Notes

- The current page targets **ESP32-C3 with 4 MB flash** (matching the ESP32-C3 touchscreen board); packages for other chips are rejected by validation until the page is extended.
- Flashing requires desktop Chrome / Edge (WebSerial); mobile browsers are unsupported.
- Code in this repository is MIT-licensed; third-party components and fonts inside each package keep their original licenses under that package's `licenses/`.
