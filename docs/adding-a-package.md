# 新增 / 更新一个烧录包 · Adding a flashing package

本文档说明如何把一个「小烧录包」接入 `ESP32 Screen Lab`：从生成骨架、放入固件，到出现在 WebUI 并自动部署。

This guide explains how to plug a "small flashing package" into `ESP32 Screen Lab`: scaffold it, drop in firmware, and let it show up in the WebUI automatically.

---

## 1. 生成包骨架 / Scaffold the package

```bash
python3 scripts/new_package.py my-app \
  --name-zh "我的屏幕程序" \
  --name-en "My Screen App" \
  --desc-zh "一句话说明这个程序做什么" \
  --desc-en "One-line summary of what it does" \
  --chip ESP32-S3 \
  --tag demo --tag screen
```

生成后的目录 / Resulting layout:

```text
packages/my-app/
├── package.json      # 元数据（改这里）/ metadata (edit this)
├── manifest.json     # ESP Web Tools 烧录清单 / flash manifest
├── firmware/         # 放 .bin 文件 / put binaries here
└── README.md         # 说明与更新记录 / docs & changelog
```

> 包 ID 规则 / Package id rules: 3–40 位小写字母、数字和短横线，例如 `clock-face`、`hello-screen`。
> 以下划线 `_` 开头的目录（如 `_template`）会被忽略 / Folders starting with `_` (like `_template`) are ignored.

## 2. 放入固件并填写清单 / Add firmware & manifest

把编译产物放进 `firmware/`，然后在 `manifest.json` 里声明每个文件的**偏移**：

```json
{
  "name": "My Screen App",
  "version": "0.1.0",
  "new_install_prompt_erase": true,
  "builds": [
    {
      "chipFamily": "ESP32-S3",
      "parts": [
        { "path": "firmware/bootloader.bin", "offset": 0 },
        { "path": "firmware/partition-table.bin", "offset": 32768 },
        { "path": "firmware/app.bin", "offset": 65536 }
      ]
    }
  ]
}
```

常用芯片的默认偏移 / Default offsets by chip family:

| 芯片 Chip | bootloader | partition-table | app |
| --- | --- | --- | --- |
| ESP32 | `0x1000` | `0x8000` | `0x10000` |
| ESP32-S2 / S3 / C3 / C6 / H2 | `0x0` | `0x8000` | `0x10000` |
| ESP32-P4 | `0x2000` | `0x8000` | `0x10000` |

- `offset` 写十进制字节数（`0x8000` = `32768`）/ `offset` is a decimal byte offset (`0x8000` = `32768`).
- 如果你的合并固件只有一个文件，就只保留一个 part，例如 `{ "path": "firmware/firmware.bin", "offset": 0 }` / If you have a single merged image, keep just one part.
- 使用自定义分区表时，请以实际 `flash_args` 为准 / With a custom partition table, follow the offsets from your build's `flash_args`.
- 多芯片共用同一包时，在 `builds` 里添加多个条目 / To support several chips in one package, add multiple entries under `builds`.

## 3. 更新元数据 / Update metadata

`package.json` 关键字段 / key fields:

| 字段 Field | 说明 Notes |
| --- | --- |
| `id` | 必须与目录名一致 / must equal the folder name |
| `name.zh` / `name.en` | WebUI 显示的双语名称 / bilingual display name |
| `description.zh` / `description.en` | WebUI 显示的双语简介 / bilingual summary |
| `version` | 语义化版本，必须与 `manifest.json` 的 `version` 一致 / semver, must match manifest |
| `chipFamily` | `ESP32` / `ESP32-S2` / `ESP32-S3` / `ESP32-C3` / `ESP32-C6` / `ESP32-H2` / `ESP32-P4` |
| `flashSizeMB` | 可选，仅用于展示（例如 `8`）/ optional, display only |
| `tags` | 可选，WebUI 筛选用 / optional tags for filtering |
| `status` | 固件未就绪时保持 `draft`，可烧录时改为 `active` / keep `draft` until binaries exist, then `active` |
| `updated` | 可选，`YYYY-MM-DD` / optional |

同时更新 `README.md` 的功能说明与更新记录 / Also update the package `README.md` (what it does + changelog).

## 4. 本地校验与预览 / Validate & preview

```bash
python3 scripts/build_site.py   # 只校验并构建 dist/ · validate and build
python3 scripts/serve.py        # 构建并启动 http://127.0.0.1:8000
```

校验会检查 / Validation covers:

- `package.json` / `manifest.json` 字段完整、版本一致 / required fields and version match
- `manifest.json` 中每个 `path` 都指向 `firmware/` 下真实、非空的文件 / every manifest part points to a real, non-empty file under `firmware/`
- `chipFamily` 已包含在 `builds` 中 / `chipFamily` is covered by `builds`

## 5. 提交与上线 / Commit & deploy

```bash
git checkout -b pkg/my-app
git add packages/my-app
git commit -m "feat(pkg): add my-app v0.1.0"
git push -u origin pkg/my-app
# 在 GitHub 上发起 PR → Validate packages 通过 → 合并到 main → Deploy WebUI 自动部署
```

合并到 `main` 后，WebUI 会自动出现这个包，地址为 `/esp32-screen-lab/`。

After merging to `main`, the package shows up in the WebUI at `/esp32-screen-lab/` automatically.

## 6. 更新已有包 / Updating an existing package

1. 替换 `firmware/` 里的 `.bin`（如分区偏移有变，同步改 `manifest.json`）。
2. `package.json` 与 `manifest.json` 的 `version` 同时递增（例如 `0.1.0` → `0.2.0`），更新 `updated` 日期。
3. 在包的 `README.md` 追加一条更新记录。
4. 运行 `python3 scripts/build_site.py`，提交并推送。

> 版本号变化后，同一台设备再次打开 WebUI 会显示「更新 / Update」而不是「安装 / Install」。

## 常见问题 / FAQ

- **烧录按钮提示浏览器不支持**：请使用桌面版 Chrome / Edge（89+），并确保通过 HTTPS 访问（GitHub Pages 默认满足）。
- **串口列表里没有设备**：检查 USB 线是否支持数据传输、驱动是否安装（CH340 / CP210x 等）。
- **校验报 offset 错误**：`offset` 必须是十进制非负整数。
- **想暂时隐藏某个包**：把 `status` 改为 `draft` 即可，该包会从 WebUI 移除但保留在仓库里。
- **固件文件较大**：GitHub 对单文件有 100 MB 限制；一般 ESP32 固件远小于此。
