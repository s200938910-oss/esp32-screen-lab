# 固件包 / Firmware Packages

这个目录存放所有「小烧录包」—— 仓库的分项目。每个子目录就是一个独立的烧录包，WebUI 会自动发现并展示它们。

This directory holds every "small flashing package" — the sub-projects of this repo. Each sub-directory is one independent package, discovered and listed by the WebUI automatically.

```text
packages/
├── _template/          # 模板，下划线开头，不参与构建 / template, ignored by the build
└── <package-id>/       # 一个烧录包 / one flashing package
    ├── package.json    # 双语元数据、版本、芯片、标签、状态 / metadata
    ├── manifest.json   # ESP Web Tools 烧录清单 / flash manifest
    ├── firmware/       # 固件 .bin 文件 / firmware binaries
    └── README.md       # 功能说明与更新记录 / docs & changelog
```

## 最简流程 / Minimal workflow

```bash
python3 scripts/new_package.py my-app \
  --name-zh "我的屏幕程序" --name-en "My Screen App" \
  --desc-zh "一句话说明" --desc-en "One-line summary" \
  --chip ESP32-S3

# 放入 firmware/*.bin 后把 package.json 的 "status" 改成 "active"
python3 scripts/build_site.py
```

字段说明与烧录偏移示例见 [docs/adding-a-package.md](../docs/adding-a-package.md)。
For every field and offset examples, see [docs/adding-a-package.md](../docs/adding-a-package.md).
