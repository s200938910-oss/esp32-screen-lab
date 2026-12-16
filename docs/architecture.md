# 架构说明 · Architecture

## 设计目标 / Design goals

1. **一个主项目 + 多个分项目**：`webui/` 是稳定的烧录入口；每个固件包 `packages/<id>/` 是独立演进的小项目。
2. **零后端**：全部静态资源，托管在 GitHub Pages，减少维护成本。
3. **一次推送即上线**：推送新的烧录包 → 自动校验 → 自动生成索引 → 自动部署。
4. **可扩展**：包清单、包元数据、索引结构都留有扩展空间（多芯片 build、标签筛选、下载回退）。

1. **One main project + many sub-projects**: `webui/` is the stable flashing entry; each `packages/<id>/` evolves independently.
2. **No backend**: fully static, hosted on GitHub Pages.
3. **Push to ship**: push a package → validate → regenerate index → deploy.
4. **Extensible**: manifest, metadata and index leave room for multi-chip builds, tag filtering and download fallback.

## 目录职责 / Directory responsibilities

| 路径 Path | 角色 Role |
| --- | --- |
| `webui/` | 主项目：静态烧录站点（HTML/CSS/JS + `packages.json` 消费端）Main project: static flasher site |
| `packages/` | 分项目集合：每个子目录一个烧录包 Collection of sub-projects |
| `packages/_template/` | 新包模板，由 `new_package.py` 实例化 Template instantiated by `new_package.py` |
| `scripts/build_site.py` | 校验 + 生成索引 + 组装 `dist/` Validator + index generator + assembler |
| `scripts/new_package.py` | 生成新包骨架 Scaffold generator |
| `scripts/serve.py` | 本地构建与预览 Local build & preview server |
| `.github/workflows/` | CI：校验（PR/push）与 Pages 部署 Deploy pipeline |

## 构建流水线 / Build pipeline

```text
packages/<id>/package.json ─┐
packages/<id>/manifest.json ─┤
packages/<id>/firmware/*.bin ┴─► build_site.py ─► dist/
                                                ├── index.html + assets/   (from webui/)
                                                ├── packages/<id>/manifest.json
                                                ├── packages/<id>/firmware/*.bin
                                                └── packages.json          (generated index)
                                                      │
                        GitHub Actions upload-pages-artifact ─► Pages
```

`status: "draft"` 的包会通过基础校验但不进入 `dist/` 和索引。
Packages with `status: "draft"` pass basic validation but are excluded from `dist/` and the index.

## 运行时流程 / Runtime flow

1. 浏览器加载 `index.html` → `app.js` 并行做两件事：
   - `fetch("packages.json")` 拿到已发布包列表；
   - 动态 `import()` ESP Web Tools（unpkg 优先，jsdelivr 兜底）。
2. 按 `state.lang`（`zh`/`en`）、搜索词、标签筛选渲染卡片。
3. 每张卡片的 `<esp-web-install-button manifest="packages/<id>/manifest.json">` 负责：
   - 读取 manifest → 弹出串口选择 → 擦除/写入各分区 → 显示进度。
4. 固件文件同时通过 `<details>` 暴露下载链接，作为非 WebSerial 环境下的降级方案。

## 关键约定 / Key conventions

- **索引**：`dist/packages.json`，`schemaVersion: 1`。
  ```json
  {
    "schemaVersion": 1,
    "generatedAt": "2026-12-16T01:00:00Z",
    "packages": [
      {
        "id": "my-app",
        "name": { "zh": "…", "en": "…" },
        "description": { "zh": "…", "en": "…" },
        "version": "0.1.0",
        "chipFamily": "ESP32-S3",
        "flashSizeMB": 8,
        "tags": ["demo"],
        "updated": "2026-12-16",
        "manifest": "packages/my-app/manifest.json",
        "readme": true,
        "builds": [
          {
            "chipFamily": "ESP32-S3",
            "files": [
              { "path": "firmware/app.bin", "offset": 65536, "size": 123456 }
            ]
          }
        ]
      }
    ]
  }
  ```
- **烧录清单**：每个包的 `manifest.json` 遵循 [ESP Web Tools manifest 规范](https://esphome.github.io/esp-web-tools/)，`builds[].parts[].path` 相对包目录，必须位于 `firmware/` 下。
- **语言**：页面与包元数据均为中英双语；URL 参数 `?lang=en` 或右上角按钮切换。
- **依赖**：ESP Web Tools 通过 CDN 固定版本 `10.5.2` 动态加载；其余零依赖。

## 后续可扩展方向 / Possible extensions

- 每个包独立 GitHub Release，附带自动生成的烧录包 zip / per-package releases
- `packages/` 中附带 PlatformIO / Arduino 源码，并由 CI 自动编译产出 `firmware/*.bin` / CI-built firmware
- 包级 CHANGELOG 与版本对比页面 / per-package changelog pages
- 使用 `esp-web-tools` 的 `improv` 能力做 Wi-Fi 配网 / Wi-Fi provisioning via Improv
