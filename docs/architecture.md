# 架构说明 · Architecture

## 设计目标 / Design goals

1. **一个烧录页 + 多个烧录包**：`webui/index.html` 是稳定的烧录入口；每个固件包 `packages/<id>/` 独立演进。
2. **零后端、单文件页面**：页面内嵌串口烧录与 ZIP 解析依赖，直接托管在 GitHub Pages（HTTPS 满足 WebSerial 要求）。
3. **一次推送即上线**：推送新包 → 自动校验 → 生成索引 → 部署页面与固件 ZIP。
4. **校验前后端一致**：`scripts/build_site.py` 按页面的读取规则校验 ZIP，坏包在 CI 阶段即被拦截。

1. **One flasher page + many packages**: `webui/index.html` is the stable entry; each `packages/<id>/` evolves independently.
2. **No backend, single-file page**: serial flashing and ZIP parsing are bundled; hosted statically on GitHub Pages (HTTPS satisfies WebSerial).
3. **Push to ship**: push a package → validate → regenerate index → deploy page and firmware ZIPs.
4. **Validation mirrors the page**: `scripts/build_site.py` checks ZIPs with the same rules the page uses, so broken packages fail in CI.

## 目录职责 / Directory responsibilities

| 路径 Path | 角色 Role |
| --- | --- |
| `webui/index.html` | 主页面：单文件烧录器（来自 `timemore-dot-esp32` 包）+ 在线烧录包载入脚本 |
| `packages/<id>/` | 一个烧录包：`package.json`、`firmware/*.zip`、`README.md`、源码与 `licenses/` |
| `scripts/build_site.py` | 校验包与 ZIP、生成 `packages.json`、组装 `dist/` |
| `scripts/new_package.py` | 用已有 ZIP（或空骨架）创建新包 |
| `scripts/serve.py` | 本地构建并预览 `dist/` |
| `.github/workflows/` | `validate-packages.yml`（校验）与 `deploy-webui.yml`（部署 Pages） |

## 构建流水线 / Build pipeline

```text
packages/<id>/package.json ─┐
packages/<id>/firmware/*.zip ┴─► build_site.py ─► dist/
                                                 ├── index.html
                                                 ├── packages/<id>/firmware/*.zip
                                                 └── packages.json
                                                       │
                      GitHub Actions upload-pages-artifact ─► GitHub Pages
```

`status: "draft"` 的包只做基础元数据检查，不进入 `dist/` 与索引。
Draft packages only get basic metadata checks and stay out of `dist/` and the index.

## 页面运行时 / Page runtime

1. 页面本体（原始烧录逻辑）：`firmware` 文件选择 → `readPackage()` 解析 ZIP、校验 `manifest.json`（芯片、偏移、越界、SHA-256、分区重叠）→ 选择串口 → `esptool-js` 写入并复位。`targetChip = "ESP32-C3"`、`flashBytes = 4 MB` 为页面内常量。
2. 追加的「在线烧录包」脚本：
   - `fetch("./packages.json")` 获取站点上的 active 包列表；
   - 默认选中 URL `?pkg=<id>` 或第一个包，`fetch` 对应 ZIP → 构造 `File` → 通过 `DataTransfer` 填入文件输入框并触发 `change`，复用页面原有解析与校验流程；
   - 下拉框切换包；「下载 ZIP」提供原始 ZIP 下载；
   - `file://` 打开或索引不可用时自动隐藏该区块，手动选择 ZIP 的流程不受影响。

## 数据格式 / Data formats

### `dist/packages.json`（schemaVersion 2）

```json
{
  "schemaVersion": 2,
  "generatedAt": "2026-12-16T01:21:32Z",
  "packages": [
    {
      "id": "timemore-dot-esp32",
      "name": { "zh": "泰摩 DOT 触控秤", "en": "TimeMore DOT Touch Scale" },
      "description": { "zh": "…", "en": "…" },
      "version": "2026.12.16",
      "chipFamily": "ESP32-C3",
      "flashSizeMB": 4,
      "tags": ["timemore", "bluetooth-scale"],
      "updated": "2026-12-16",
      "firmware": "packages/timemore-dot-esp32/firmware/timemore-dot-esp32c3.zip",
      "firmwareSize": 361439,
      "firmwareSha256": "6864d902…",
      "readme": true
    }
  ]
}
```

### 固件 ZIP 内的 `manifest.json`

```json
{
  "name": "泰摩 DOT 触控秤",
  "version": "2026.12.16",
  "builds": [
    {
      "chipFamily": "ESP32-C3",
      "parts": [
        { "path": "bootloader.bin", "offset": 0, "sha256": "…" },
        { "path": "partitions.bin", "offset": 32768, "sha256": "…" },
        { "path": "boot_app0.bin", "offset": 57344, "sha256": "…" },
        { "path": "firmware.bin", "offset": 65536, "sha256": "…" }
      ]
    }
  ]
}
```

字段细则与校验规则见 [adding-a-package.md](adding-a-package.md)。

## 当前限制与后续扩展 / Limits & possible extensions

- 页面当前只支持 **ESP32-C3、4 MB Flash**（`targetChip` / `flashBytes` 为常量）；其它芯片需先扩展页面与构建脚本。
- 可扩展方向：多芯片支持（按 `chipFamily` 选择烧录参数）、页面多语言、每个包的 Release 资产与更新日志页面。
