# 新增 / 更新一个烧录包 · Adding a flashing package

本文档说明如何把一个烧录包接入 `ESP32 Screen Lab`：从 ZIP 结构、包元数据，到本地上线并出现在在线烧录页。

This guide explains how to plug a flashing package into `ESP32 Screen Lab`: the ZIP format, package metadata, local validation and publishing.

---

## 1. 烧录包结构 / Package layout

一个包就是 `packages/<id>/` 目录，最小内容：

```text
packages/<id>/
├── package.json      # 包元数据（改这里）/ metadata (edit this)
├── firmware/
│   └── <name>.zip    # 可直接烧录的固件包 / flashable ZIP
└── README.md         # 功能说明与更新记录 / docs & changelog
```

`<id>` 规则 / id rules：3–40 位小写字母、数字与短横线，如 `timemore-dot-esp32`、`my-app`。

## 2. 固件 ZIP 格式 / Firmware ZIP format

ZIP 根目录直接放 `manifest.json` 和二进制文件（不要多套一层目录）：

```text
timemore-dot-esp32c3.zip
├── manifest.json
├── bootloader.bin
├── partitions.bin
├── boot_app0.bin
└── firmware.bin
```

`manifest.json` 示例 / example:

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

约束（构建脚本与页面使用同一套规则）/ rules enforced by both build and page:

- `manifest.json` 与所有 `*.bin` 必须在 ZIP 根目录，文件名只能包含字母、数字、`_`、`.`、`-`。
- `builds[]` 中必须有一个 `chipFamily` 等于 `package.json` 的 `chipFamily`（当前只支持 `ESP32-C3`）。
- `parts[].offset` 为十进制字节偏移，必须是 `4096` 的整数倍且 `>= 0`。
- `offset + 文件大小` 不能超过 **4 MB** Flash 容量；各分区按 4 KB 向上取整后不得重叠。
- 若写了 `sha256`，必须与该 `.bin` 实际内容一致（强烈建议写，烧录页会校验）。
- `manifest.json` 的 `version` 必须等于 `package.json` 的 `version`。
- ZIP 整体大小不能超过 4 MB + 64 KB。

> 泰摩 DOT 包的生成脚本 [`packages/timemore-dot-esp32/tools/package_firmware.py`](../packages/timemore-dot-esp32/tools/package_firmware.py) 可作为参考：它把 PlatformIO 产物打包成上述格式。
> The TimeMore DOT package's [`tools/package_firmware.py`](../packages/timemore-dot-esp32/tools/package_firmware.py) is a reference implementation of this ZIP format.

## 3. 包元数据 / package.json

| 字段 Field | 必填 Required | 说明 Notes |
| --- | --- | --- |
| `id` | 是 | 必须与目录名一致 / must equal the folder name |
| `name.zh` / `name.en` | 是 | 双语显示名称 / bilingual display name |
| `description.zh` / `description.en` | 是 | 双语一句话简介 / bilingual one-line summary |
| `version` | 是 | 如 `2026.12.16` 或 `0.1.0`，须与 ZIP 内 `manifest.json` 一致 |
| `chipFamily` | 是 | 目前固定 `ESP32-C3`（页面为该芯片定制） |
| `flashSizeMB` | 否 | 展示用，当前最大 `4` / display only, max 4 |
| `tags` | 否 | 字符串数组，用于检索 / array of strings |
| `firmware` | active 必填 | 相对包目录的 ZIP 路径，如 `firmware/timemore-dot-esp32c3.zip` |
| `status` | 否 | `active`（默认，上线）或 `draft`（仅存档，不上线） |
| `updated` | 否 | `YYYY-MM-DD`，默认当天 / defaults to today |

## 4. 新增包 / Add a package

**方式 A：一条命令（推荐）**

```bash
python3 scripts/new_package.py my-app \
  --name-zh "我的屏幕程序" --name-en "My Screen App" \
  --desc-zh "一句话说明" --desc-en "One-line summary" \
  --chip ESP32-C3 --flash-size 4 \
  --zip /path/to/firmware.zip \
  --tag demo --tag screen
```

脚本会复制 ZIP、从 ZIP 的 `manifest.json` 读取版本号、生成 `package.json` 和双语 README 骨架，并立刻校验。

**方式 B：手动**

在 `packages/<id>/` 放入 `package.json`、`firmware/<name>.zip`、`README.md`（可附源码与 `licenses/`）。

## 5. 本地校验与预览 / Validate & preview

```bash
python3 scripts/build_site.py   # 校验并生成 dist/
python3 scripts/serve.py        # 启动 http://127.0.0.1:8000 预览烧录页
```

校验内容 / What is checked：

- `package.json` 字段完整、id 与目录一致、双语文本非空；
- `chipFamily` 受当前页面支持（ESP32-C3）；
- 固件 ZIP 存在、可解压、`manifest.json` 合法且版本一致；
- 每个 `parts[]` 文件存在非空、偏移按 4096 对齐且不越界、分区不重叠、`sha256` 匹配。

`status: "draft"` 的包只做元数据检查，不进入站点。

## 6. 提交与上线 / Commit & deploy

```bash
git checkout -b pkg/my-app
git add packages/my-app
git commit -m "feat(pkg): add my-app v2026.12.16"
git push -u origin pkg/my-app
# 在 GitHub 上发起 PR → Validate packages 通过 → 合并到 main → Deploy WebUI 自动部署
```

部署完成后：

- 烧录页 https://s200938910-oss.github.io/esp32-screen-lab/ 会读取 `packages.json`，自动载入第一个 active 包（可用 `?pkg=<id>` 指定包）；
- 页面上的「在线烧录包 / Hosted packages」下拉框可切换包，「下载 ZIP / Download」可直接保存。

## 7. 更新已有包 / Update an existing package

1. 用新的 ZIP 覆盖 `packages/<id>/firmware/<name>.zip`（文件名可保持不变）。
2. 同步修改 `package.json` 的 `version`（与 ZIP 内 `manifest.json` 一致）和 `updated`。
3. 在包 `README.md` 追加更新记录。
4. `python3 scripts/build_site.py` → 提交推送。

如果 ZIP 文件名改变，记得同步 `package.json` 的 `firmware` 字段。

## 常见问题 / FAQ

- **页面提示「烧录包无法使用」**：检查 ZIP 内部结构（根目录 `manifest.json` + `*.bin`）、芯片是否为 ESP32-C3、偏移与 SHA-256 是否正确。
- **页面没有自动出现新包**：确认 `package.json` 的 `status` 是 `active`，并且已完成部署（查看 Deploy WebUI 工作流）。
- **想暂时隐藏某个包**：把 `status` 改成 `draft` 即可，包保留在仓库但不进站点索引。
- **想支持其它芯片**：需要同时修改 `webui/index.html`（`targetChip`、`flashBytes`）和 `scripts/build_site.py` 中的 `TARGET_CHIP` / `MAX_FLASH_BYTES`。
