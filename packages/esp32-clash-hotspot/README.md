# ESP32‑C3 Clash Verge 热点 / ESP32-C3 Clash Verge Hotspot

这套固件适用于带 1.9 英寸 ST7789P3 触摸屏的 ESP32‑C3FH4 4 MB 一体板。ESP32 建立 2.4 GHz Wi‑Fi 热点，通过 Type‑C 把流量交给 Mac 上的 Clash Verge。热点设备连上 Wi‑Fi 即可使用。

An ESP32‑C3FH4 (4 MB flash) firmware for the 1.9″ ST7789P3 touchscreen board: the ESP32 runs a 2.4 GHz Wi‑Fi hotspot and hands traffic to Clash Verge on a Mac over USB Type‑C. Any device that joins the hotspot uses that proxy.

> 本目录是 `esp32-screen-lab` 仓库的第三个烧录包，元数据见 [`package.json`](package.json)。在线烧录页会自动收录它。
> This is the third flashing package in the `esp32-screen-lab` repository (metadata in [`package.json`](package.json)); the online flasher lists it automatically.

| 项目 | 默认配置 |
| --- | --- |
| 热点名称 | `ESP32-Clash` |
| 热点密码 | `sun123456` |
| 连接上限 | 4 台 |
| Clash Verge 混合端口 | `127.0.0.1:7897` |
| 随附固件版本 | `1.2.0` |

屏幕左上角显示在线设备数，无人连接时显示灰色 `0`。右侧显示所选设备的名称、下载和上传速率，每秒更新一次。多台设备在线时，轻点速率区可依次切换。设备名称来自 DHCP 或 Bonjour 通告，设备未通告名称时显示其 Wi‑Fi MAC 地址末三组。

## 网页烧录（推荐）

1. 用桌面版 Chrome 或 Edge 打开 [在线网页烧录器](https://s200938910-oss.github.io/esp32-screen-lab/)（页面源文件：[`webui/index.html`](../../webui/index.html)），用 Type‑C **数据线**连接开发板，退出正在占用串口的转发器或串口监视器。
2. 页面会自动从站点载入本包；也可以在「在线烧录包」下拉里选择「ESP32 Clash 热点 · 1.2.0」，或手动选择 [烧录 ZIP](firmware/ESP32-Clash-热点烧录包.zip)。
3. 点击「选择串口」选中 ESP32，再点击「开始烧录」。烧录会替换开发板当前应用。

## 命令行烧录

1. 用 Type‑C **数据线**连接开发板，退出正在占用串口的转发器或串口监视器。
2. 使用 Python 3.10 或更新版本，从项目目录解压固件 ZIP 并安装 esptool 5。在 Mac 上用最后一条命令查看 ESP32 的串口编号。 [esptool 安装说明](https://docs.espressif.com/projects/esptool/en/latest/esp32c3/installation.html)

   ```sh
   hotspot_flash_dir="$(mktemp -d)"
   unzip 'firmware/ESP32-Clash-热点烧录包.zip' -d "$hotspot_flash_dir"
   cd "$hotspot_flash_dir"
   python3 -m venv .venv
   .venv/bin/python -m pip install 'esptool>=5,<6'
   ls /dev/cu.usbmodem*
   ```

3. 把示例中的 `/dev/cu.usbmodem1101` 换成你看到的串口，运行烧录命令。

   ```sh
   .venv/bin/python -m esptool --chip esp32c3 --port /dev/cu.usbmodem1101 \
     --baud 115200 --before usb-reset --no-stub write-flash \
     0x0000 bootloader.bin 0x8000 partitions.bin \
     0xE000 boot_app0.bin 0x10000 firmware.bin
   ```

烧录会替换开发板应用。遇到连接超时，可按住 `BOOT`，按一下 `RESET` 后松开 `BOOT`，重新查看串口，再用 `--before no-reset` 重试。烧录完成后，按一次 `RESET` 可以启动应用。 [Espressif 烧录文档](https://docs.espressif.com/projects/esptool/en/latest/esp32c3/esptool/advanced-options.html)

## 用 Mac 转发

1. 开启 Clash Verge，确认内核已启动，并查看设置里的混合端口。转发器连接本机的 SOCKS5 服务。
2. 保持 ESP32 通过 Type‑C 连接 Mac。Apple Silicon Mac 可在 Finder 双击项目根目录的 `启动热点转发.command`，并保持打开的终端窗口运行。
3. 屏幕显示 `Clash connected` 后，其他设备连接 `ESP32-Clash`，密码为 `sun123456`。出站由 Clash Verge 当前的规则和节点决定。

混合端口与默认值不同时，从项目目录在终端运行以下命令。连接了多块开发板时，用 `--serial` 指定实际串口。

```sh
./启动热点转发.command --proxy-port 7890
```

屏幕显示 `Waiting for Mac bridge` 时，检查数据线和转发器。显示 `Clash port unavailable` 时，核对 Clash Verge 是否启动，以及混合端口是否和转发器一致。热点通过 Clash 转发 IPv4 流量。常规 UDP 转发取决于所用节点的 UDP 支持。

## 功能实现

| 路径 | 作用 |
| --- | --- |
| `firmware/ESP32-Clash-热点烧录包.zip` | 已编译的固件、分区、烧录地址和校验值（GitHub Release 附件因平台限制会命名为 `ESP32-Clash-Hotspot.zip`，内容相同） |
| `src/` | ESP32 固件，包括热点、触摸屏、设备名、实时速率和 USB 转发协议 |
| `mac/bridge.py` | 读取 ESP32 的 USB 串口，把 IPv4 数据包交给 `tun2socks` 和 Clash Verge |
| `mac/tun2socks-darwin-arm64` | Apple Silicon Mac 上的转发组件，由启动脚本自动调用（约 10 MB 的预编译二进制，随 Release 附件提供，需手动放入 `mac/` 目录） |
| `platformio.ini`、`assets/`、`tools/` | 固件构建配置、中文字形和字形生成工具 |

> `mac/tun2socks-darwin-arm64` 体积较大，未纳入 Git 仓库。请从本仓库的 [Releases](https://github.com/s200938910-oss/esp32-screen-lab/releases) 下载本包版本（`clash-hotspot-v1.2.0`）的附件 `tun2socks-darwin-arm64`，放到 `mac/` 目录（与 `bridge.py` 同级）并保留可执行权限，或使用你自己的 tun2socks 可执行文件。

安装 PlatformIO 后，在包目录运行 `pio run -e esp32-c3-devkitm-1` 可编译源码。更新已有包时，把新生成的 `firmware/ESP32-Clash-热点烧录包.zip` 覆盖进去，并同步修改 `package.json` 的 `version` 和 `updated`。

转发组件采用 tun2socks v2.6.0，中文字形取自 Noto Sans CJK SC。许可证随项目提供。 [tun2socks 许可证](mac/tun2socks-LICENSE) · [字体许可证](assets/name_font-LICENSE.txt)

---

## English overview

### What it does

This firmware turns the 1.9″ ST7789P3 touchscreen ESP32‑C3FH4 board into a Wi‑Fi hotspot whose IPv4 traffic is proxied through Clash Verge on a Mac over USB. The screen shows the number of connected devices (top-left, grey `0` when idle) and, on the right, the selected device's name plus live download/upload rates updated every second. Tap the rate area to cycle between devices when several are online. Device names come from DHCP or Bonjour announcements; otherwise the last three MAC octets are shown.

### Defaults

| Item | Default |
| --- | --- |
| Hotspot SSID | `ESP32-Clash` |
| Hotspot password | `sun123456` |
| Max clients | 4 |
| Clash Verge mixed port | `127.0.0.1:7897` |
| Bundled firmware version | `1.2.0` |

### Flashing

Open the [online flasher](https://s200938910-oss.github.io/esp32-screen-lab/) in desktop Chrome or Edge (source: [`webui/index.html`](../../webui/index.html)), connect the board with a Type‑C **data** cable, make sure no serial monitor or bridge is holding the port. The page loads this package automatically; you can also pick the [firmware ZIP](firmware/ESP32-Clash-热点烧录包.zip) manually. Choose the serial port and start flashing. On the GitHub Release the same file is attached as `ESP32-Clash-Hotspot.zip` (GitHub strips non-ASCII characters from asset names). A command-line `esptool` path is documented in the Chinese section above.

### Mac bridge

1. Start Clash Verge, confirm the core is running, and check its mixed port.
2. Keep the ESP32 connected to the Mac over Type‑C. On Apple Silicon, double-click `启动热点转发.command` in this package folder and leave the terminal window open.
3. When the screen shows `Clash connected`, join `ESP32-Clash` (password `sun123456`) from other devices. Routing follows Clash Verge's current rules and node.

If the mixed port differs, run `./启动热点转发.command --proxy-port 7890`. `Waiting for Mac bridge` means the USB link or bridge is not running; `Clash port unavailable` means Clash Verge is not started or the port does not match. IPv4 is proxied; UDP support depends on the selected node.

> The prebuilt `mac/tun2socks-darwin-arm64` (~10 MB) is not committed to Git. Download the `tun2socks-darwin-arm64` asset from the [`clash-hotspot-v1.2.0` release](https://github.com/s200938910-oss/esp32-screen-lab/releases) into the `mac/` folder (next to `bridge.py`, keeping it executable), or use your own tun2socks binary.

### Build

With PlatformIO installed, run `pio run -e esp32-c3-devkitm-1` in this package folder. Keep `package.json` -> `version` in sync with the ZIP manifest when releasing updates. Third-party licences: [tun2socks](mac/tun2socks-LICENSE) and [Noto Sans CJK SC](assets/name_font-LICENSE.txt).
