# 六爻 · ESP32-C3 / Liuyao · ESP32-C3

适配 ESP32-C3FH4、4 MB Flash、ST7789P3 和 `0x15` I²C 电容触摸一体板。界面为 **170 × 320 竖屏**，可完全离线使用。

An ESP32-C3FH4 (4 MB flash) touchscreen app with a 1.9″ ST7789P3 display and `0x15` I²C capacitive touch: **170 × 320 portrait** UI for three-coin Liuyao (I Ching) divination, fully offline.

> 本目录是 `esp32-screen-lab` 仓库的第二个烧录包，元数据见 [`package.json`](package.json)。在线烧录页会自动收录它。
> This is the second flashing package in the `esp32-screen-lab` repository (metadata in [`package.json`](package.json)); the online flasher lists it automatically.

## 功能 / Features

- **三钱起卦**：点击双手图标，三枚铜钱翻动后显示正反面。每次记录一爻，由下往上排列，连续六次成卦。
- **查看卦象**：自动显示本卦，有动爻时标出对应爻位并显示变卦。
- **离线解卦**：点击「解卦」查看经文与白话简释。固件收录《周易》六十四卦的卦辞、384 条爻辞及乾坤用辞。
- **重新起卦**：在结果页点击「再摇」，即可开始新一卦。

## 烧录和操作 / Flashing & usage

1. 用 Chrome 或 Edge 打开 [在线网页烧录器](https://s200938910-oss.github.io/esp32-screen-lab/)（页面源文件：[`webui/index.html`](../../webui/index.html)），用 USB 数据线连接设备。
2. 页面会自动从站点载入本包；也可以手动选择 [烧录 ZIP](firmware/六爻-ESP32-C3-烧录包.zip)。然后依次选择串口、开始烧录。烧录会替换设备当前运行的应用。
3. 点击铜钱下方的双手按钮。每点一次，铜钱翻动后显示各自的正反面，并记一爻。第六次自动显示卦象，朱红色爻和旁边的标记表示动爻。
4. 点「解卦」阅读经文和白话简释，用底部箭头翻页。轻点左上角回看卦象，点「再摇」起新卦。

## 六爻原理速览（简单版）/ Liuyao in plain words

六爻可以理解为古人用一套符号来描述「一件事当下处在什么状态、接下来可能怎么变」的模型。规则不复杂，记住下面五步就能看懂本应用在做什么。

### 1. 阴阳：最底层的两个状态

- **阳爻** `———`：主动、外放、刚。
- **阴爻** `— —`：收敛、承载、柔。

### 2. 八卦与六十四卦

三条爻叠起来是一个「八卦」（乾☰天、坤☷地、震☳雷、巽☴风、坎☵水、离☲火、艮☶山、兑☱泽）；把两个八卦上下相叠，就成了六条爻的**六十四卦**，对应 64 种典型处境。下面三爻叫**内卦（下卦）**，上面三爻叫**外卦（上卦）**。

### 3. 三枚铜钱怎么起卦

本应用按「正面记 3、反面记 2」计算，三枚相加只可能出现四种结果：

| 三枚结果（正/反） | 合计 | 名称 | 画成 | 是否动爻 | 概率 |
| --- | --- | --- | --- | --- | --- |
| 两正一反 | 7 | 少阳 | 阳爻 `———` | 静爻，不变 | 3/8 |
| 一正两反 | 8 | 少阴 | 阴爻 `— —` | 静爻，不变 | 3/8 |
| 三反 | 6 | 老阴 | 阴爻 `— —`（×） | **动爻**：阴变阳 | 1/8 |
| 三正 | 9 | 老阳 | 阳爻 `———`（○） | **动爻**：阳变阴 | 1/8 |

- 老阴、老阳为什么「动」？古人讲「物极必反」：阴到极处生阳、阳到极处生阴，所以这一爻要翻转。
- 每枚铜钱正反各半，所以少阳、少阴各有 3 种组合（3/8），老阴、老阳只有 1 种（1/8）。本应用里每一枚铜钱独立随机翻面，与真实掷币的概率一致。

### 4. 由下往上，六次成卦

第一次掷出的是最底下的**初爻**，第六次是最上面的**上爻**（顺序不能反）。六条爻排好后得到的就是**本卦**——代表当下的处境；把动爻阴阳互换后得到的另一个卦就是**变卦**（也叫之卦）——代表事情若顺着这个趋势走，可能变成的样子。没有动爻时称为**静卦**，本卦与变卦相同。

### 5. 该读哪一句：七种情况

《易经》原文只有卦辞（每卦一句总纲）和爻辞（每爻一句，共 384 条），加上乾坤两卦的用九、用六。起卦后到底看哪条？本应用沿用南宋朱熹《易学启蒙·考变占》的通行规则：

| 动爻数 | 读什么 |
| --- | --- |
| 0 动 | 本卦卦辞 |
| 1 动 | 本卦该动爻的爻辞 |
| 2 动 | 本卦两条动爻爻辞，以上面那条为主 |
| 3 动 | 本卦与变卦的卦辞，结合来看（初爻动先读本卦，初爻静先读变卦） |
| 4 动 | 变卦中两个没动的爻，以下面那条为主 |
| 5 动 | 变卦中唯一没动的爻 |
| 6 动 | 乾坤两卦读用九、用六；其余读变卦卦辞 |

### 举个栗子

六次由下往上掷出：`7、7、9、8、8、8`

- 本卦：下三爻「阳阳阳」= 乾（天），上三爻「阴阴阴」= 坤（地）→ **地天泰**。
- 只有第三爻是 9（老阳），所以是**九三动**，变阴后下卦成兑（泽）→ 变卦 **地泽临**。
- 一个动爻 → 读本卦动爻：泰卦**九三**爻辞「无平不陂，无往不复，艰贞无咎。勿恤其孚，于食有福。」大意是：平地也会变成斜坡，出去的总会回来，处境艰难时守正就没错，不必忧虑，诚心自有福。泰卦讲的是通达，但九三提醒「盛极有变、居安思危」。

> 规则依据：三枚铜钱法（三钱起卦）与动变之说见《增删卜易·占卦法》；读卦规则见朱熹《易学启蒙·考变占》。本应用只做三枚铜钱起卦与经文/白话对照展示，不涉及纳甲、六亲、世应等更复杂的排盘体系。

## 起卦和解卦 / How the reading works

三枚铜钱各自独立取两面，界面约定正面记 3、反面记 2。合计 6、7、8、9 分别是老阴、少阳、少阴、老阳。第一掷是最底下的初爻，第六掷是最上面的上爻。老阴、老阳翻转阴阳后得到变卦。三钱起卦参照[《增删卜易·占卦法》](https://zh.wikisource.org/zh-hans/增刪卜易/2)。

经文按《易学启蒙·考变占》取读。零动读本卦卦辞，一动读本卦动爻，两动以本卦较高的动爻为主。三动并读两卦卦辞，依胡方平的图序解释，初爻动时先读本卦，初爻静时先读变卦。四动读变卦的两个静爻，以低者为主，五动读变卦的静爻。六动读变卦卦辞，乾、坤全动分别读用九、用六。[《易学启蒙》古籍影印](https://www.shidianguji.com/book/NA00534/chapter/1m2s6izxhwzdn) · [《周易象意》卷四](https://www.shidianguji.com/book/HY2329/chapter/1kp9fm370wf1i)

固件包含 64 条卦辞、384 条爻辞、乾坤用辞和 64 条原创白话简释。白话简释按卦提供。古文取自维基文库《周易》各卦的经文部分。[《周易》目录](https://zh.wikisource.org/zh-hant/周易) · [结构化抄录来源](https://github.com/laowangqi/liuyao/blob/main/src/data/hexagram-texts.ts)

## 编译 / Build

在包目录（`packages/liuyao-esp32`）运行：

```sh
pio run
python3 tools/package.py
```

打包脚本从 PlatformIO 构建配置读取烧录偏移，并核查应用分区、镜像扇区和 ZIP 内的 SHA-256。构建直接使用 `src/` 中的经文和中文字模。编辑 `data/` 后，可用 Pillow 和 fontTools 重新生成，字体使用 `NotoSansCJKsc-Regular.otf`，许可见 [OFL](data/OFL-Noto-Sans-CJK.txt)。

```sh
python3 tools/build_assets.py /path/to/NotoSansCJKsc-Regular.otf
```

显示使用 TFT_eSPI `setRotation(0)`。触摸坐标由 [硬件移植手册](../timemore-dot-esp32/docs/hardware.md) 的横屏实测校准换算。控制区覆盖竖屏短边的饱和报点。

更新已有包时：把新生成的 ZIP 覆盖到 `firmware/`，同步修改 `package.json` 的 `version`（与 ZIP 内 `manifest.json` 一致）和 `updated`。

---

## English overview

### How Liuyao works (short version)

Liuyao is a traditional Chinese model for describing a situation and how it may change, using six lines (yao) built from two states: **yang** (solid, `———`) and **yin** (broken, `— —`). Three lines form one of the eight trigrams; two trigrams stacked make one of the **64 hexagrams**, each an archetypal situation. The lower three lines are the inner trigram, the upper three the outer trigram.

Three coins are tossed six times. This app counts heads as 3 and tails as 2:

| Result (heads/tails) | Sum | Name | Line | Moving? | Probability |
| --- | --- | --- | --- | --- | --- |
| 2 heads, 1 tail | 7 | young yang | `———` | no | 3/8 |
| 1 head, 2 tails | 8 | young yin | `— —` | no | 3/8 |
| 3 tails | 6 | old yin | `— —` (×) | **yes** → becomes yang | 1/8 |
| 3 heads | 9 | old yang | `———` (○) | **yes** → becomes yin | 1/8 |

The first toss is the bottom line (初爻), the sixth is the top line (上爻). The six lines form the **primary hexagram** (the current situation). Old yin and old yang lines "move" — yin turns to yang and vice versa — producing the **changed hexagram** (the direction things may take). If no line moves, the hexagram is "still" and the changed hexagram equals the primary one.

Which text to read follows the classic rule from Zhu Xi's *Yixue Qimeng* (考变占):

| Moving lines | What to read |
| --- | --- |
| 0 | Judgment (卦辞) of the primary hexagram |
| 1 | The moving line's text in the primary hexagram |
| 2 | Both moving lines, the upper one as primary |
| 3 | Judgments of both hexagrams combined |
| 4 | The two unmoved lines in the changed hexagram, the lower one as primary |
| 5 | The single unmoved line in the changed hexagram |
| 6 | Use Nine / Use Six for Qian and Kun; otherwise the changed hexagram's judgment |

**Worked example**: tossing 7, 7, 9, 8, 8, 8 (bottom to top) gives lines yang–yang–yang below and yin–yin–yin above → **Tai (泰, 地天泰)**. The third line is 9 (old yang), so line 3 moves and becomes yin → lower trigram Dui → changed hexagram **Lin (临, 地泽临)**. One moving line → read Tai's nine-three line: “无平不陂，无往不复，艰贞无咎。勿恤其孚，于食有福” — no plain without slopes, nothing goes away without returning; stay upright in hardship and have no blame.

### Features

- **Three-coin casting**: tap the hands icon; the three coins flip and show heads/tails, recording one line per tap, built from the bottom line upward — six taps complete a hexagram.
- **Hexagram view**: the primary hexagram appears automatically; moving lines are highlighted and the changed hexagram is shown when any line moves.
- **Offline interpretation**: tap “解卦” to read the classic text and a plain-Chinese explanation. The firmware bundles the judgments of all 64 hexagrams, all 384 line texts and the 用九 / 用六 texts of Qian and Kun.
- **Cast again**: tap “再摇” on the result page to start a new reading.

### Flashing

1. Open the [online flasher](https://s200938910-oss.github.io/esp32-screen-lab/) in desktop Chrome or Edge (source: [`webui/index.html`](../../webui/index.html)) and connect the board over USB.
2. The page loads this package from the site automatically; you can also pick the [firmware ZIP](firmware/六爻-ESP32-C3-烧录包.zip) manually. Then choose the serial port and start flashing. Flashing replaces the currently running application.
3. Script / font licence: see [`data/OFL-Noto-Sans-CJK.txt`](data/OFL-Noto-Sans-CJK.txt).

### Build

From `packages/liuyao-esp32`:

```sh
pio run
python3 tools/package.py
```

This regenerates `firmware/六爻-ESP32-C3-烧录包.zip`. Keep `package.json` -> `version` in sync with the ZIP manifest when releasing updates.
