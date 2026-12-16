# 泰摩 DOT 触控秤 · ESP32-C3 / TimeMore DOT Touch Scale · ESP32-C3

用带触摸屏的 ESP32-C3 通过蓝牙连接泰摩 DOT 电子秤，提供独立称重、意式萃取和手冲界面。屏幕采用 320 × 170 横向布局，菜单为中文，重量和流速以 g 和 g/s 显示。

An ESP32-C3 touchscreen companion for the TimeMore DOT Bluetooth scale, offering standalone weighing, espresso extraction timing and pour-over guidance on a 320 × 170 landscape display (Chinese UI, weight in g, flow in g/s).

> 本目录是 `esp32-screen-lab` 仓库里的第一个烧录包，元数据见 [`package.json`](package.json)。在线烧录页会自动载入它。
> This folder is the first flashing package in the `esp32-screen-lab` repository (metadata in [`package.json`](package.json)); the online flasher loads it automatically.

## 设备需求 / Hardware requirements

| 设备 | 要求 |
| --- | --- |
| 触摸屏一体板 | ESP32-C3FH4、4 MB Flash、1.9 英寸 ST7789P3 LCD（170 × 320 原生分辨率）、CST816D 系列电容触摸（I²C 地址 `0x15`）；引脚见 [固件包说明](docs/hardware.md) 中的硬件配置 |
| 电子秤 | 泰摩 DOT，蓝牙型号标识 `TES017` |
| 烧录设备 | 电脑、USB Type‑C 数据线、支持 Web Serial 的桌面 Chrome 或 Edge |
| 供电 | 可直接用一体板的 USB 供电。使用外接电池方案时，由 5 V 升压模块接板上的 `5V` 和 `GND`，烧录前断开外接 5 V |

其他 ESP32-C3 一体板即使屏幕尺寸相同，也应按 [引脚和触摸校准](docs/hardware.md) 核对硬件配置。

## 功能 / Features

- **配对与回连。** 让秤进入配对模式，点击屏幕右上角「配对」。固件通过 BLE 识别 DOT，保存设备地址和绑定信息，断开后尝试自动回连。
- **三种模式。** 点左上角在「意式」「手冲」「标准」之间切换，主界面显示实时重量、流速和时间。标准模式用于日常称重，提供手动去皮和计时。
- **意式。** 沿用 DOT 自带的放杯去皮、落液起计和停液判断。萃取结束显示重量曲线、最终克数和用时。点曲线返回并重新进入等待落液。杯重和流速阈值由秤端决定。
- **手冲。** 可手动输入粉量，也可在容器放稳后自动称粉。新增重量稳定 2 秒后记录粉量并去皮。粉水比默认 `1:16`，可调 `1:14` 至 `1:18`，并计算目标水量与进度。计时期间记录重量曲线，点击可全屏，再点返回。

## 烧录 / Flashing

1. 用桌面 Chrome 或 Edge 打开 [在线网页烧录器](https://s200938910-oss.github.io/esp32-screen-lab/)（页面源文件：[`webui/index.html`](../../webui/index.html)，本地可直接打开该 HTML）。
2. 页面会自动从站点载入本烧录包；也可以手动选择 [固件烧录 ZIP](firmware/timemore-dot-esp32c3.zip)（无需解压）。
3. 接上 ESP32 自带的 Type‑C，点击「选择串口」，选中 ESP32，再点击「开始烧录」。连接失败时，先关闭占用串口的串口监视器。需要手动进入下载模式时，按住 BOOT，短按复位，再松开 BOOT 并重新选择串口。

网页内嵌串口烧录和 ZIP 解析依赖。它读取 `manifest.json`，校验芯片型号、镜像地址与 SHA-256，再写入四段固件。该布局保留本项目的 NVS 存储区。

## 编译和生成烧录包 / Build the firmware package

在包目录（`packages/timemore-dot-esp32`）用 PlatformIO 运行：

```sh
pio run -e esp32-c3-devkitm-1
python3 tools/package_firmware.py --version 2026.12.16
```

生成 `firmware/timemore-dot-esp32c3.zip`。使用自定义 PlatformIO 安装目录时，可设 `PLATFORMIO_CORE_DIR`，或用 `--boot-app` 指定 Arduino 框架里的 `boot_app0.bin`。直连板子也可用 `pio run -e esp32-c3-devkitm-1 -t upload`。

更新已有包时：把新生成的 ZIP 覆盖到 `firmware/`，并同步修改 `package.json` 的 `version`（与 ZIP 内 `manifest.json` 的 `version` 一致）和 `updated`。

- [硬件移植手册](docs/hardware.md) 记录 GPIO、屏幕方向、触摸校准和 ZIP 清单格式。
- [BLE 协议记录](docs/ble-protocol.md) 记录配对、重量、去皮、计时和冲煮状态。
- [第三方来源与字形生成](licenses/README.md) 列出构建依赖、内嵌烧录库和字形来源。

本包的应用源码对应 11 月 28 日的标准模式与曲线功能，并更换了发布用的字形点阵。固件已重新编译及校验烧录包。旧版实机验证过自动回连，本次生成的 ZIP 还需上板试烧确认。

---

## English overview

### Flashing

1. Open the [online flasher](https://s200938910-oss.github.io/esp32-screen-lab/) in desktop Chrome or Edge (source: [`webui/index.html`](../../webui/index.html); opening the HTML locally also works).
2. The page loads this package from the site automatically. You can also pick the [firmware ZIP](firmware/timemore-dot-esp32c3.zip) manually — no need to unzip it.
3. Plug in the board's USB Type‑C, click “选择串口” (choose port), select the ESP32, then click “开始烧录” (start flashing). If connecting fails, close any serial monitor holding the port. To force download mode: hold BOOT, tap reset, release BOOT, then pick the port again.

### Build

From this package folder (`packages/timemore-dot-esp32`):

```sh
pio run -e esp32-c3-devkitm-1
python3 tools/package_firmware.py --version 2026.12.16
```

This writes `firmware/timemore-dot-esp32c3.zip`. Keep the `version` in `package.json` in sync with the ZIP's `manifest.json` when releasing an update.

### Notes

- The application source matches the Nov 28 standard-mode and curve features, rebuilt with the release font bitmaps.
- The new ZIP has been compiled and validated by the packaging script; on-device flashing is still pending a physical test.
- Third-party components and fonts are listed in [`licenses/README.md`](licenses/README.md); hardware porting notes and the BLE protocol are in [`docs/`](docs/).
