# ESP32-C3 1.9 寸触摸一体板移植手册

这份资料对应「ESP32-1.9寸带电容触摸」资料包里的 **ESP32-C3FH4、4 MB Flash、ST7789P3 170 × 320 LCD** 一体板。泰摩项目实际使用 **TFT_eSPI 2.5.43 的 `setRotation(1)`**，得到 **320 × 170 横屏**。同一安装方向下，触摸必须同时使用下文的轴交换、反向和短边校准。

**交给新项目时，「打包成可烧录文件」指交付一个能在本手册的网页烧录器里直接选择的 ZIP。** 页面用法和打包规范见[网页烧录与固件交付](#网页烧录与固件交付)。

## 板上引脚

| 功能 | GPIO 或参数 | 说明 |
| --- | --- | --- |
| LCD SPI MOSI | GPIO7 | 屏线上的 LCD SDA 是 SPI 数据线 |
| LCD SPI SCLK | GPIO6 | SPI 写入频率 40 MHz |
| LCD D/C | GPIO10 | 数据／命令选择 |
| LCD RESET | GPIO8 | 屏幕复位 |
| LCD CS | `-1` | 原理图直接接地，常选中 |
| LCD MISO | `-1` | 屏幕读取线未接 |
| LCD 背光 | GPIO0 | 高电平点亮，LCD 初始化完成后打开 |
| 触摸 I²C SDA / SCL | GPIO4 / GPIO5 | 400 kHz，7 位地址 `0x15` |
| 触摸 RESET / INT | GPIO2 / GPIO3 | RESET 低有效，INT 输入上拉、下降沿触发 |
| 板上 Type‑C D− / D+ | GPIO18 / GPIO19 | ESP32-C3 原生 USB，用于烧录和 CDC 串口 |
| BOOT / 复位键 | GPIO9 / EN | BOOT 按下拉低 GPIO9，复位键拉低 EN |

LCD 和触摸逻辑供电为 3.3 V。GPIO2、GPIO8 和 GPIO9 还参与启动模式选择，扩展电路时保留板上的启动电平。资料包附 CST816D 数据手册，厂商参考工程将触摸驱动命名为 CST836U。移植以本板实测的 `0x15` 地址和下文的寄存器读法为准。

## 显示方向与偏移

- TFT_eSPI 初始化尺寸填 **宽 170、高 320**。`lcd.init()` 后调用 `lcd.setRotation(1)`，此时 `lcd.width() == 320`、`lcd.height() == 170`。
- 横屏坐标左上为 `(0,0)`，右下为 `(319,169)`，向右是 X 正方向，向下是 Y 正方向。
- TFT_eSPI 2.5.43 针对 170 × 320 启用显存偏移，横屏方向 1 的偏移为 **列 0、行 35**，库已自动处理。若改用其他库，按它的偏移和旋转约定实现，参考该方向下 ST7789 的 `MADCTL (0x36) = 0x68`（MX、MV、BGR）。当前驱动初始化默认发 `INVON (0x21)`。

## 触摸协议和真机校准

1. GPIO2 拉低 50 ms，再拉高，等待 100 ms。初始化 I²C 后，向地址 `0x15` 写入 `0xFE, 0x01`，沿用当前能工作的固件初始化序列。
2. 从寄存器 `0x02` 起用重复起始读取 5 字节，顺序为 `[点数, XH, XL, YH, YL]`。点数取低 4 位。要求单指且 `(XH & 0x40) == 0`，从 XH/YH 低 4 位拼出两个 12 位原始坐标。固件丢弃 `rawX > 170` 或 `rawY > 320` 的报点。
3. 原始 Y 对应横屏 X，屏幕从左到右时 `rawY` 递减。原始 X 对应横屏 Y，屏幕从上到下时 `rawX` 递减。最终固件使用以下映射。

```text
x = 319 - min(rawY, 319)
y = rawX >= 99 ? 19 : 146 - max(rawX, 1)
```

这块板实测在短边两端会报相同值，向上饱和在 `rawX = 99`，向下饱和在 `rawX = 1`。当前映射把这两端归到 **y = 19** 和 **y = 145**，触摸 Y 的可能输出为 19 或 48–145。用这套映射做新界面时，把顶部、底部按钮的点击区域覆盖对应行。绘图的 Y 坐标仍可用 0–169。短边端部的原始坐标已合并，用软件变换也无法区分这些报点。

以下为 2026‑11‑26 实机串口采集的按下帧。最后一列用最终固件的公式重算。原始诊断日志的 `map=` 列使用当时的临时公式。

| 报点区域 | 0x02 开始的 5 字节（十六进制） | `rawX, rawY` | 最终 `x, y` |
| --- | --- | --- | --- |
| 顶部偏左 | `01 00 63 01 20` | 99, 288 | 31, 19 |
| 左侧中段 | `01 00 3A 01 27` | 58, 295 | 24, 88 |
| 左侧偏下 | `01 00 07 01 1E` | 7, 286 | 33, 139 |
| 顶部左侧 | `01 00 63 01 24` | 99, 292 | 27, 19 |
| 顶部右侧 | `01 00 63 00 0E` | 99, 14 | 305, 19 |
| 底部左侧 | `01 00 01 01 2F` | 1, 303 | 16, 145 |
| 底部右侧 | `01 00 01 00 05` | 1, 5 | 314, 145 |
| 底部右侧 | `01 00 01 00 09` | 1, 9 | 310, 145 |
| 右侧偏上 | `01 00 51 00 2C` | 81, 44 | 275, 65 |
| 右侧中下 | `01 00 27 00 20` | 39, 32 | 287, 107 |
| 右侧底部 | `01 00 01 00 21` | 1, 33 | 286, 145 |

同一次采集还记录了触摸状态变化。以 `rawX = 99, rawY = 288` 为例，按下帧为 `01 00 63 01 20`，持续接触帧为 `01 80 63 01 20`。松手帧可能保留上次坐标，点数归零且 XH 带 `0x40`，例如 `00 40 63 01 1C`。

## 可直接复制的 PlatformIO 示例

新建空项目。把下面两段分别保存为项目里的 `platformio.ini` 和 `src/main.cpp`。板型 `esp32-c3-devkitm-1` 是当前固件使用的编译目标。示例已在独立项目中编译通过，只依赖 TFT_eSPI 和 Arduino 自带的 Wire。TFT_eSPI 的 `TOUCH_CS pin not defined` 提示对应库自带的 SPI 触摸接口，本板的 I²C 触摸由 Wire 读取。

```ini
[env:esp32-c3-devkitm-1]
platform = espressif32@6.5.0
board = esp32-c3-devkitm-1
framework = arduino
monitor_speed = 115200
upload_speed = 921600
lib_deps = bodmer/TFT_eSPI@2.5.43
build_unflags = -std=gnu++11
build_flags =
    -std=gnu++17
    -DARDUINO_USB_MODE=1
    -DARDUINO_USB_CDC_ON_BOOT=1
    -DUSER_SETUP_LOADED=1
    -DST7789_DRIVER=1
    -DTFT_WIDTH=170
    -DTFT_HEIGHT=320
    -DTFT_MISO=-1
    -DTFT_MOSI=7
    -DTFT_SCLK=6
    -DTFT_CS=-1
    -DTFT_DC=10
    -DTFT_RST=8
    -DTFT_BL=0
    -DTFT_BACKLIGHT_ON=HIGH
    -DLOAD_GLCD=1
    -DSPI_FREQUENCY=40000000
    -DSPI_READ_FREQUENCY=20000000
```

```cpp
#include <Arduino.h>
#include <TFT_eSPI.h>
#include <Wire.h>
#include <algorithm>

constexpr int Backlight = 0;
constexpr int TouchSda = 4;
constexpr int TouchScl = 5;
constexpr int TouchReset = 2;
constexpr int TouchIrq = 3;
constexpr uint8_t TouchAddress = 0x15;
constexpr unsigned PollMs = 8;
constexpr unsigned ReleaseMs = 39;

TFT_eSPI lcd;
volatile uint32_t touchEdges = 0;

void IRAM_ATTR onTouchIrq() { ++touchEdges; }

bool beginTouch() {
  pinMode(TouchReset, OUTPUT);
  digitalWrite(TouchReset, LOW);
  delay(50);
  digitalWrite(TouchReset, HIGH);
  delay(100);
  Wire.begin(TouchSda, TouchScl, 400000);
  Wire.setTimeOut(20);
  Wire.beginTransmission(TouchAddress);
  Wire.write(0xfe);
  Wire.write(0x01);
  return Wire.endTransmission() == 0;
}

struct TouchPoint {
  int rawX, rawY;
  int x, y;
};

bool readTouch(TouchPoint& point) {
  Wire.beginTransmission(TouchAddress);
  Wire.write(0x02);
  if (Wire.endTransmission(false) != 0 ||
      Wire.requestFrom(TouchAddress, uint8_t{5}) != 5) return false;

  const int count = Wire.read() & 0x0f;
  const int xh = Wire.read();
  const int xl = Wire.read();
  const int yh = Wire.read();
  const int yl = Wire.read();
  if (count != 1 || (xh & 0x40)) return false;

  point.rawX = ((xh & 0x0f) << 8) | xl;
  point.rawY = ((yh & 0x0f) << 8) | yl;
  if (point.rawX > 170 || point.rawY > 320) return false;

  point.x = 319 - std::min(point.rawY, 319);
  point.y = point.rawX >= 99 ? 19 : 146 - std::max(point.rawX, 1);
  return true;
}

void setup() {
  Serial.begin(115200);
  pinMode(Backlight, OUTPUT);
  digitalWrite(Backlight, LOW);
  lcd.init();
  lcd.setRotation(1);
  lcd.fillScreen(TFT_BLACK);
  lcd.drawRect(0, 0, lcd.width(), lcd.height(), TFT_WHITE);
  lcd.drawFastHLine(1, 19, lcd.width() - 2, TFT_DARKGREY);
  lcd.drawFastHLine(1, 145, lcd.width() - 2, TFT_DARKGREY);
  lcd.setTextColor(TFT_WHITE);
  lcd.drawString("TOP LEFT", 8, 4);
  lcd.drawString("TOP RIGHT", 258, 4);
  digitalWrite(Backlight, HIGH);
  if (!beginTouch()) Serial.println("Touch controller did not ACK");
  pinMode(TouchIrq, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(TouchIrq), onTouchIrq, FALLING);
}

void loop() {
  static uint32_t sampledEdge = 0;
  static uint32_t lastPoll = 0;
  static uint32_t lastContact = 0;
  static bool held = false;
  const uint32_t now = millis();
  const uint32_t edge = touchEdges;
  if (edge != sampledEdge || now - lastPoll >= PollMs) {
    sampledEdge = edge;
    lastPoll = now;
    TouchPoint point;
    if (readTouch(point)) {
      lastContact = now;
      if (!held) {
        Serial.printf("raw=%d,%d screen=%d,%d\n",
                      point.rawX, point.rawY, point.x, point.y);
        lcd.fillCircle(point.x, point.y, 3, TFT_GREEN);
      }
      held = true;
    } else if (now - lastContact >= ReleaseMs) {
      held = false;
    }
  }
  delay(1);
}
```

运行 `pio run` 编译，用板上 Type‑C 连接电脑后，运行 `pio run -t upload` 烧录。用 `pio device monitor` 查看触摸报点。先确认屏上 TOP LEFT 在视觉左上，再点顶部、底部及中间，比较绿点和串口坐标。在本项目的横屏校准下，顶部和底部绿点分别落在 y = 19 和 145 的灰线上。

## 网页烧录与固件交付

用电脑上的 **Chrome 或 Edge** 打开[网页烧录器 HTML](index.html)，用 USB 数据线接上 ESP32-C3。依次**选择 ZIP → 选择串口 → 开始烧录**。HTML 已内嵌烧录工具，可离线使用，ZIP 可以直接选取。本仓库的发布构建使用[泰摩 DOT ESP32-C3 烧录包](../firmware/timemore-dot-esp32c3.zip)。

### 发给新项目的指令

> 把当前最新程序打包成可烧录文件。目标是手册里的 ESP32-C3 4 MB 一体板。请编译当前工程，读取构建配置里的实际烧录地址，把启动程序、分区表、应用和其他必须写入的镜像按下文格式打成一个 ZIP。交付前校验 ZIP、镜像和地址，并把 ZIP 的路径发给我。我会用手册里的网页选择这个 ZIP 烧录。

同一对话里已经给过这份手册时，直接说「把当前程序打包成可烧录文件」即可。

### ZIP 里放什么

- ZIP 根目录放一份 UTF‑8 的 `manifest.json` 和它列出的全部 `.bin`。镜像文件名用英文字母、数字、下划线、短横线或点。文件直接放根目录，解开后即可看到。
- `manifest.json` 填项目名 `name`、版本 `version`，以及 `builds` 数组。目标项用 `"chipFamily": "ESP32-C3"`。它的 `parts` 数组为每段填 `path`、**十进制整数** `offset` 和该镜像的 `sha256`，散列值用 64 个小写十六进制字符。下方脚本会生成完整清单。
- 以当前构建配置为准取地址。各段从 4 KiB 边界开始，写入范围在 4 MB 内，按 4 KiB 扇区计算也不能重叠。网页保留镜像写入所需的闪存参数，打包使用为这块板构建的镜像。
- 网页逐段写入。泰摩项目的蓝牙配对存储区 NVS 在 `0x9000–0xDFFF`，本包的四段都避开这段地址。移植其他项目时，应按该项目的分区表确认需要保留的数据区域。

### 泰摩项目的已验证地址

这是本手册的 PlatformIO Arduino 项目所用的布局。如果新项目使用不同环境、分区表或框架，先核对它的实际烧录布局，再改生成脚本中的文件和偏移。

| ZIP 内文件 | 烧录地址 | 清单里的 `offset` | 来源 |
| --- | --- | ---: | --- |
| `bootloader.bin` | `0x0000` | 0 | 本次构建的启动程序 |
| `partitions.bin` | `0x8000` | 32768 | 本次构建的分区表 |
| `boot_app0.bin` | `0xE000` | 57344 | 本次构建对应的 Arduino 框架文件 |
| `firmware.bin` | `0x10000` | 65536 | 本次构建的应用 |

### PlatformIO 打包示例

在项目根目录运行 `pio run -e esp32-c3-devkitm-1`。用 `pio run -e esp32-c3-devkitm-1 -t envdump` 核对构建的 `FLASH_EXTRA_IMAGES` 和 `ESP32_APP_OFFSET`，其中也能找到实际的 `boot_app0.bin` 路径。将下面脚本的项目名、版本、输出名和框架文件路径换成当前工程的值。脚本使用 Python 标准库，生成的 ZIP 就是网页选择的文件。

```python
import hashlib
import json
from pathlib import Path
from zipfile import ZIP_DEFLATED, ZipFile

build_dir = Path(".pio/build/esp32-c3-devkitm-1")
boot_app = Path.home() / ".platformio/packages/framework-arduinoespressif32/tools/partitions/boot_app0.bin"
outputs = (
    ("bootloader.bin", 0x0000, build_dir / "bootloader.bin"),
    ("partitions.bin", 0x8000, build_dir / "partitions.bin"),
    ("boot_app0.bin", 0xE000, boot_app),
    ("firmware.bin", 0x10000, build_dir / "firmware.bin"),
)
destination = Path("项目名-ESP32-C3-烧录包.zip")
parts = []
images = {}
previous_end = 0
for name, offset, path in sorted(outputs, key=lambda entry: entry[1]):
    data = path.read_bytes()
    if not data or offset < previous_end or offset % 4096 or offset + len(data) > 4 * 1024 * 1024:
        raise ValueError(f"{name} 的烧录区间无效")
    previous_end = ((offset + len(data) + 4095) // 4096) * 4096
    images[name] = data
    parts.append({"path": name, "offset": offset, "sha256": hashlib.sha256(data).hexdigest()})

manifest = {
    "name": "项目名",
    "version": "1.0.0",
    "builds": [{"chipFamily": "ESP32-C3", "parts": parts}],
}
with ZipFile(destination, "w", compression=ZIP_DEFLATED) as package:
    package.writestr("manifest.json", json.dumps(manifest, ensure_ascii=False, indent=2))
    for name, data in images.items():
        package.writestr(name, data)

with ZipFile(destination) as package:
    if package.testzip() is not None:
        raise ValueError("ZIP 校验失败")
    for part in parts:
        if hashlib.sha256(package.read(part["path"])).hexdigest() != part["sha256"]:
            raise ValueError(f'{part["path"]} 校验失败')
print(destination.resolve())
```

## 核对来源

- 厂商资料包中的《原理图.pdf》、CST816D 数据手册和 ESP32 C3 LCD 参考工程。
- 泰摩固件中的 `platformio.ini`、`board_config.h`、`cst816d.h` 和 `main.cpp`。
- 2026‑11‑26 实机串口记录 `timemore_touch_capture.log`。本次校准用到的按下帧已收入上表，单独转发这份 Markdown 即可复用。
