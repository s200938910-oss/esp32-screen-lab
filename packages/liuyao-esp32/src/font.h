#pragma once

#include <TFT_eSPI.h>
#include <algorithm>
#include <cstdint>

#include "glyphs.h"

namespace bitmapFont {

inline uint32_t next(const char*& text) {
  const uint8_t lead = *text++;
  if (lead < 0x80) return lead;
  int remaining = lead < 0xe0 ? 1 : lead < 0xf0 ? 2 : 3;
  uint32_t point = lead & (0x7f >> (remaining + 1));
  for (; remaining > 0; --remaining) {
    if ((*text & 0xc0) != 0x80) return '?';
    point = (point << 6) | (*text++ & 0x3f);
  }
  return point;
}

inline int advance(uint32_t point, int px) { return point < 0x80 ? px / 2 : px; }

inline int width(const char* text, int px) {
  int result = 0;
  while (*text) result += advance(next(text), px);
  return result;
}

template <std::size_t Count, std::size_t DataSize>
void glyph(TFT_eSPI& canvas, int x, int y, uint32_t point, int px, uint16_t color,
           const uint32_t (&points)[Count], const uint8_t (&bitmap)[DataSize]) {
  const auto* found = std::lower_bound(points, points + Count, point);
  if (found == points + Count || *found != point) return;

  const int stride = px / 8;
  const uint8_t* rows = bitmap + (found - points) * px * stride;
  const int cellWidth = advance(point, px);
  for (int row = 0; row < px; ++row) {
    const auto filled = [&](int col) { return rows[col / 8] & (0x80 >> (col % 8)); };
    int col = 0;
    while (col < cellWidth) {
      if (!filled(col)) {
        ++col;
        continue;
      }
      const int start = col++;
      while (col < cellWidth && filled(col)) ++col;
      canvas.drawFastHLine(x + start, y + row, col - start, color);
    }
    rows += stride;
  }
}

inline void draw(TFT_eSPI& canvas, int x, int y, const char* text, uint16_t color, int px = 16) {
  while (*text) {
    const uint32_t point = next(text);
    if (px == 24) glyph(canvas, x, y, point, px, color, GlyphPoints24, GlyphBitmap24);
    else glyph(canvas, x, y, point, px, color, GlyphPoints16, GlyphBitmap16);
    x += advance(point, px);
  }
}

inline void center(TFT_eSPI& canvas, int x, int y, const char* text, uint16_t color, int px = 16) {
  draw(canvas, x - width(text, px) / 2, y, text, color, px);
}

inline bool closingPunctuation(uint32_t point) {
  return point == U'，' || point == U'。' || point == U'；' || point == U'：' ||
         point == U'！' || point == U'？' || point == U'、' || point == U'）' ||
         point == U'」' || point == U'》';
}

inline void paragraph(TFT_eSPI& canvas, int x, int y, int lineWidth, const char* text, uint16_t color) {
  constexpr int Px = 16;
  constexpr int LineHeight = 21;
  int lineX = 0;
  while (*text) {
    const uint32_t point = next(text);
    const int w = advance(point, Px);
    const char* following = text;
    const uint32_t after = *following ? next(following) : 0;
    const int pairWidth = w + (closingPunctuation(after) ? advance(after, Px) : 0);
    if (lineX && lineX + pairWidth > lineWidth && !closingPunctuation(point)) {
      lineX = 0;
      y += LineHeight;
    }
    glyph(canvas, x + lineX, y, point, Px, color, GlyphPoints16, GlyphBitmap16);
    lineX += w;
  }
}

}  // namespace bitmapFont
