# 烧录包目录 / Firmware Packages

每个子目录是一个烧录包（仓库的分项目）。WebUI 会读取这里所有 `status: "active"` 的包并展示在在线烧录页里。

Each sub-directory is one flashing package (a sub-project). Every package with `status: "active"` is picked up by the build and offered on the flasher page.

```text
packages/
└── <package-id>/            # 一个烧录包 / one flashing package
    ├── package.json         # 元数据：双语名称/简介、版本、芯片、标签、固件路径
    ├── firmware/
    │   └── <firmware>.zip   # 烧录 ZIP：根目录为 manifest.json + *.bin
    ├── README.md            # 功能说明、烧录方式、更新记录 / docs & changelog
    └── ...                  # 源码、工具、许可（可选，如本项目源码）/ source, tools, licenses
```

## 当前已有的包 / Current packages

| ID | 版本 Version | 芯片 Chip | 说明 |
| --- | --- | --- | --- |
| [`timemore-dot-esp32`](timemore-dot-esp32/) | `2026.12.16` | ESP32-C3 · 4 MB | 泰摩 DOT 触控秤 / TimeMore DOT Touch Scale |
| [`liuyao-esp32`](liuyao-esp32/) | `1.0.0` | ESP32-C3 · 4 MB | 六爻占卦 / Liuyao I Ching Divination |
| [`esp32-clash-hotspot`](esp32-clash-hotspot/) | `1.2.0` | ESP32-C3 · 4 MB | ESP32 Clash 热点 / ESP32 Clash Hotspot |

## 用已有 ZIP 新增包 / Add a package from a ZIP

```bash
python3 scripts/new_package.py my-app \
  --name-zh "我的屏幕程序" --name-en "My Screen App" \
  --desc-zh "一句话说明" --desc-en "One-line summary" \
  --chip ESP32-C3 --flash-size 4 --zip /path/to/firmware.zip
python3 scripts/build_site.py
```

`package.json` 字段与 ZIP 格式说明见 [docs/adding-a-package.md](../docs/adding-a-package.md)。
For `package.json` fields and the ZIP format, see [docs/adding-a-package.md](../docs/adding-a-package.md).
