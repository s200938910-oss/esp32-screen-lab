# {{name_zh}} / {{name_en}}

> {{desc_zh}}
>
> {{desc_en}}

| 项目 / Item | 值 / Value |
| --- | --- |
| Package ID | `{{id}}` |
| Version | `{{version}}` |
| Chip | `{{chip}}` |
| Flash size | 待填写 / TBD (e.g. 8 MB) |
| Status | `draft` → 固件就绪后改为 `active` / set to `active` once binaries are ready |

## 功能说明 / What it does

（待补充 / TBD）

## 烧录布局 / Flash layout

| 文件 File | 偏移 Offset | 说明 Notes |
| --- | --- | --- |
| `firmware/bootloader.bin` | `{{bootloader_offset_hex}}` | Bootloader |
| `firmware/partition-table.bin` | `{{partition_offset_hex}}` | Partition table |
| `firmware/app.bin` | `{{app_offset_hex}}` | Application |

> 偏移值来自 `manifest.json`，如使用自定义分区表请同步修改 / Offsets come from `manifest.json`; update both files if you use a custom partition table.

## 更新记录 / Changelog

- `{{version}}` — 初始版本 / Initial release
