#include "name_label.h"

#include <TFT_eSPI.h>

extern "C" const uint8_t hotspot_name_font[];

namespace {
constexpr int GlyphSize = 14;
constexpr int GlyphAdvance = GlyphSize + 1;
constexpr int RecordSize = 2 + 2 * GlyphSize;
constexpr uint8_t Font = 2;

uint16_t littleEndian(const uint8_t* data) {
  return uint16_t(data[0]) | (uint16_t(data[1]) << 8);
}

const uint8_t* bitmapFor(uint32_t codepoint) {
  int low = 0;
  int high = littleEndian(hotspot_name_font);
  while (low < high) {
    const int middle = (low + high) / 2;
    const uint8_t* entry = hotspot_name_font + 2 + middle * RecordSize;
    const uint16_t value = littleEndian(entry);
    if (codepoint == value) return entry + 2;
    if (codepoint < value) high = middle;
    else low = middle + 1;
  }
  return nullptr;
}

uint32_t readCodepoint(const uint8_t*& text) {
  const uint8_t first = *text++;
  if (first < 0x80) return first;
  if (first < 0xc2 || first > 0xf4) return '?';
  const int remaining = first < 0xe0 ? 1 : first < 0xf0 ? 2 : 3;
  uint32_t point = first & (0x7f >> (remaining + 1));
  for (int i = 0; i < remaining; ++i) {
    if ((*text & 0xc0) != 0x80) return '?';
    point = (point << 6) | (*text++ & 0x3f);
  }
  if ((remaining == 2 && point < 0x800) || remaining == 3 ||
      (point >= 0xd800 && point <= 0xdfff)) return '?';
  return point;
}

struct Glyph {
  const uint8_t* bitmap;
  char ascii;
  int advance;
};

Glyph glyphFor(TFT_eSPI& lcd, uint32_t point) {
  if (point >= 127) {
    if (const auto* bitmap = bitmapFor(point)) return {bitmap, 0, GlyphAdvance};
    point = '?';
  }
  const char ascii[] = {point >= 32 ? char(point) : '?', '\0'};
  return {nullptr, ascii[0], lcd.textWidth(ascii, Font)};
}
}

void drawNameLabel(TFT_eSPI& lcd, const char* name, int center, int y, int maxWidth, uint16_t color) {
  const auto* text = reinterpret_cast<const uint8_t*>(name);
  Glyph visible[64];
  int count = 0;
  int width = 0;
  bool truncated = false;
  while (*text && count < 64) {
    const Glyph glyph = glyphFor(lcd, readCodepoint(text));
    if (width + glyph.advance > maxWidth) {
      truncated = true;
      break;
    }
    visible[count++] = glyph;
    width += glyph.advance;
  }
  if (truncated) {
    const int dots = lcd.textWidth("...", Font);
    while (count && width + dots > maxWidth) width -= visible[--count].advance;
    width += dots;
  }
  int x = center - width / 2;
  for (int i = 0; i < count; ++i) {
    const Glyph& glyph = visible[i];
    if (glyph.bitmap) lcd.drawBitmap(x, y + 1, glyph.bitmap, GlyphSize, GlyphSize, color);
    else lcd.drawChar(glyph.ascii, x, y, Font);
    x += glyph.advance;
  }
  if (truncated) lcd.drawString("...", x, y, Font);
}
