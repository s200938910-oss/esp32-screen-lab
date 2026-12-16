# 第三方来源

- 固件由 PlatformIO Espressif 32 6.5.0 构建，使用 [Arduino-ESP32 2.0.14](https://github.com/espressif/arduino-esp32/tree/2.0.14)（[LGPL-2.1](Arduino-ESP32-LGPL-2.1.md)）。框架随附的 SDK 组件版本可在该版本的 `tools/sdk/esp32c3` 和框架仓库中查询。从本仓库的 `src/`、`platformio.ini` 和 `tools/` 可重新编译和打包。
- 固件还使用 [NimBLE-Arduino 2.5.2](https://github.com/h2zero/NimBLE-Arduino/tree/2.5.2) 和 [TFT_eSPI 2.5.43](https://github.com/Bodmer/TFT_eSPI/tree/V2.5.43)。各库及内含组件的许可和声明见同目录对应文件。
- 网页内嵌 [esptool-js 0.7.1](https://github.com/espressif/esptool-js)、[fflate 0.8.2](https://github.com/101arrowz/fflate) 和 [SparkMD5 3.0.2](https://github.com/satazor/js-spark-md5)。esptool-js 包内含 [pako 2.1.0](https://github.com/nodeca/pako/tree/2.1.0)。网页源码保留这些软件的许可声明。

## 生成字形

`src/cn_font.h` 保存从 [Noto Sans CJK SC Regular 2.004](https://github.com/notofonts/noto-cjk/blob/Sans2.004/Sans/OTF/SimplifiedChinese/NotoSansCJKsc-Regular.otf) 和 [DejaVu Sans Mono 2.35](https://dejavu-fonts.github.io/) 生成的点阵。许可见 [Noto OFL](Noto-Sans-CJK-OFL.txt) 和 [DejaVu](DejaVu.txt)。常规编译直接使用已生成的头文件。要更新字形，准备字体和 Pillow 后运行：

```sh
python3 tools/gen_cn_bitmaps.py --cjk-font /path/to/NotoSansCJKsc-Regular.otf --mono-font /path/to/DejaVuSansMono.ttf
```

本次生成使用 Pillow 13.0.0。为便于重建，可对照原字体文件的 SHA-256。

| 文件 | SHA-256 |
| --- | --- |
| `NotoSansCJKsc-Regular.otf` | `2c76254f6fc379fddfce0a7e84fb5385bb135d3e399294f6eeb6680d0365b74b` |
| `DejaVuSansMono.ttf` | `602ec86b8948cfcd956482fe64f94c36c867770149ef2f791d4613f443bcecb3` |
