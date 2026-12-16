#!/usr/bin/env python3
"""Build the 14-pixel bitmap glyphs for names from Noto Sans CJK SC."""

import argparse
from pathlib import Path
import struct

from fontTools.ttLib import TTFont
from PIL import Image, ImageDraw, ImageFont


def glyphs_for_encoding(encoding, lead_bytes):
    for lead in lead_bytes:
        for trail in range(0x40, 0xFF):
            try:
                value = bytes((lead, trail)).decode(encoding)
            except UnicodeDecodeError:
                continue
            if len(value) == 1:
                yield ord(value)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('font', type=Path, help='NotoSansCJKsc-Regular.otf from Sans2.004')
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    characters = set(range(0xA1, 0x180)) | set(range(0x2000, 0x2070))
    characters.update(glyphs_for_encoding('gb2312', range(0xA1, 0xF8)))
    characters.update(glyphs_for_encoding('big5', range(0xA4, 0xC7)))
    with TTFont(args.font) as source:
        points = sorted(characters & source.getBestCmap().keys())
    font = ImageFont.truetype(str(args.font), 14)
    output = bytearray(struct.pack('<H', len(points)))
    for point in points:
        character = chr(point)
        left, top, right, bottom = font.getbbox(character)
        image = Image.new('L', (14, 14))
        offset = ((14 - (right - left)) // 2 - left, (14 - (bottom - top)) // 2 - top)
        ImageDraw.Draw(image).text(offset, character, font=font, fill=255)
        output.extend(struct.pack('<H', point))
        output.extend(image.point(lambda value: 255 if value >= 110 else 0, mode='1').tobytes())
    args.output.write_bytes(output)


if __name__ == '__main__':
    main()
