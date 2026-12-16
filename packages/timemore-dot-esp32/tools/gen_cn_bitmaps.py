#!/usr/bin/env python3
"""生成屏幕用的一位字形。运行时直接从固件读取点阵。"""

import argparse
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont


LABELS = {
    12: "重量 流速 g g/s 已连接 待配对 搜索中 连接中 未找到 "
        "目标 退格 去皮中 已归零 去皮失败 秤未连接 称量异常 "
        "操作失败 请重新配对 请先连接秤 请输入有效粉量",
    14: "意式 手冲 配对 粉量 粉水比 计时 开始 暂停 去皮 清零 "
        "确定 取消 手动输入 自动称粉 请放粉 正在称粉 正在归零 "
        "等待秤读数 请先放好容器",
    16: "设置粉量 设置粉水比 请放粉 标准 萃取曲线 冲煮曲线 返回",
}


def bitmap(image):
    width, height = image.size
    packed = bytearray((width + 7) // 8 * height)
    for y in range(height):
        for x in range(width):
            if image.getpixel((x, y)) >= 112:
                packed[y * ((width + 7) // 8) + x // 8] |= 0x80 >> (x % 8)
    return ", ".join(f"0x{byte:02x}" for byte in packed)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cjk-font", type=Path, required=True, help="Noto Sans CJK SC Regular")
    parser.add_argument("--mono-font", type=Path, required=True, help="DejaVu Sans Mono Regular")
    args = parser.parse_args()
    root = Path(__file__).resolve().parents[1]
    lines = [
        "// 由 tools/gen_cn_bitmaps.py 生成。",
        "// 字形来自 Noto Sans CJK SC 及 DejaVu Sans Mono，许可见 licenses/。",
        "#pragma once",
        "#include <cstdint>",
        "#include <cstring>",
        "struct Glyph { const char* text; uint8_t w, h; const uint8_t* pixels; };",
    ]
    labels = {}
    for size, words in LABELS.items():
        face = ImageFont.truetype(str(args.cjk_font), size)
        for word in words.split():
            labels[word] = (word, face)
    for i, (word, face) in enumerate(labels.values()):
        l, t, r, b = face.getbbox(word)
        canvas = Image.new("L", (r - l + 2, b - t + 2))
        ImageDraw.Draw(canvas).text((1 - l, 1 - t), word, font=face, fill=255)
        lines.append(f"constexpr uint8_t label{i}[] = {{{bitmap(canvas)}}};")
        labels[word] = f'  {{"{word}", {canvas.width}, {canvas.height}, label{i}}},'
    lines.append("constexpr Glyph labels[] = {")
    lines.extend(labels.values())
    lines.append("};")
    lines.extend([
        "inline const Glyph* getLabel(const char* text) {",
        "  if (text) for (const auto& label : labels) {",
        "    if (std::strcmp(label.text, text) == 0) return &label;",
        "  }",
        "  return nullptr;",
        "}",
    ])
    numerals = "0123456789.:+-"
    lines.append(f'constexpr char numerals[] = "{numerals}";')
    lines.append("struct NumberFont { uint8_t w, h; const uint8_t* pixels; };")
    sizes = (13, 18, 20, 24, 30, 45)
    specs = []
    for size in sizes:
        face = ImageFont.truetype(str(args.mono_font), size)
        w = round(face.getlength("0"))
        boxes = [face.getbbox(char, anchor="ls") for char in numerals]
        top = min(box[1] for box in boxes)
        bottom = max(box[3] for box in boxes)
        h = bottom - top + 2
        lines.append(f"constexpr uint8_t number{size}[] = {{")
        for char in numerals:
            canvas = Image.new("L", (w, h))
            ImageDraw.Draw(canvas).text((0, 1 - top), char, font=face, fill=255, anchor="ls")
            lines.append("  " + bitmap(canvas) + ",")
        lines.append("};")
        specs.append(f"  {{{w}, {h}, number{size}}},")
    lines.append("constexpr NumberFont numberFonts[] = {")
    lines.extend(specs)
    lines.append("};")
    (root / "src" / "cn_font.h").write_text("\n".join(lines) + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()
