#include <Arduino.h>
#include <TFT_eSPI.h>
#include <Wire.h>
#include <bootloader_random.h>
#include <esp_system.h>

#include <algorithm>
#include <cstdio>

#include "board.h"
#include "font.h"
#include "hexagrams.h"
#include "iching.h"

namespace {

constexpr uint16_t color(unsigned rgb) {
  return ((rgb >> 8) & 0xf800) | ((rgb >> 5) & 0x07e0) | ((rgb >> 3) & 0x001f);
}

constexpr auto Ink = color(0x112321);
constexpr auto Panel = color(0x1a302b);
constexpr auto Border = color(0x38594e);
constexpr auto Paper = color(0xf1e7ca);
constexpr auto Muted = color(0xa3baaa);
constexpr auto Brass = color(0xe5bc71);
constexpr auto DeepBrass = color(0x7a552e);
constexpr auto Bronze = color(0xc29452);
constexpr auto Copper = color(0x77482c);
constexpr auto Vermilion = color(0xd4775f);

constexpr unsigned ShakeMs = 420;
constexpr unsigned LastRevealMs = 850;
constexpr unsigned FrameMs = 38;
constexpr unsigned PollMs = 8;
constexpr unsigned ReleaseMs = 39;

enum class Screen { Cast, Result, Reading };
enum class Toss { Ready, Shaking, LastReveal };

TFT_eSPI lcd;
TFT_eSprite sprite(&lcd);
TFT_eSPI* surface = &lcd;
bool buffered = false;
Screen screen = Screen::Cast;
Toss toss = Toss::Ready;
iching::Lines lines{};
int count = 0;
uint8_t faces = 0;
uint32_t stateStarted = 0;
int renderedFrame = -1;
iching::Outcome result;
iching::Readings plan;
std::size_t readingPage = 0;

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

bool readTouch(Point& point) {
  Wire.beginTransmission(TouchAddress);
  Wire.write(0x02);
  if (Wire.endTransmission(false) != 0 || Wire.requestFrom(TouchAddress, uint8_t{5}) != 5) {
    return false;
  }

  const int fingers = Wire.read() & 0x0f;
  const int xh = Wire.read();
  const int xl = Wire.read();
  const int yh = Wire.read();
  const int yl = Wire.read();
  if (fingers != 1 || (xh & 0x40)) return false;
  return portraitTouch(((xh & 0x0f) << 8) | xl, ((yh & 0x0f) << 8) | yl, point);
}

void centered(int x, int y, const char* label, uint16_t ink = Paper, int size = 16) {
  bitmapFont::center(*surface, x, y, label, ink, size);
}

void line(int x, int y, int width, bool yang, uint16_t ink, int height = 4) {
  const int gap = height + 3;
  if (yang) {
    surface->fillRect(x, y, width, height, ink);
  } else {
    const int arm = (width - gap) / 2;
    surface->fillRect(x, y, arm, height, ink);
    surface->fillRect(x + width - arm, y, arm, height, ink);
  }
}

void header(const char* title) {
  surface->fillScreen(Ink);
  centered(85, 19, title, Paper, 24);
  surface->drawFastHLine(17, 56, 136, Border);
  surface->drawFastHLine(72, 56, 26, Brass);
}

void chevron(int x, int y, int direction, uint16_t ink) {
  surface->drawLine(x + 3 * direction, y, x - 2 * direction, y - 5, ink);
  surface->drawLine(x + 3 * direction, y, x - 2 * direction, y + 5, ink);
}

void button(int x, int y, int w, int h, const char* label, bool primary) {
  surface->fillRoundRect(x, y, w, h, 8, primary ? Brass : Panel);
  if (!primary) surface->drawRoundRect(x, y, w, h, 8, Border);
  centered(x + w / 2, y + (h - 16) / 2, label, primary ? Ink : Paper);
}

void coin(int x, int y, bool front, int rx) {
  if (rx <= 4) {
    surface->fillRoundRect(x - 2, y - 16, 5, 33, 2, DeepBrass);
    surface->drawFastVLine(x, y - 14, 29, Brass);
    return;
  }
  surface->fillEllipse(x, y + 3, rx + 1, 17, Ink);
  surface->fillEllipse(x, y + 1, rx, 17, DeepBrass);
  surface->fillEllipse(x, y, rx, 16, front ? Bronze : Copper);
  surface->drawEllipse(x, y, rx - 1, 15, Brass);
  surface->drawEllipse(x, y, rx - 4, 12, DeepBrass);
  surface->fillRect(x - 4, y - 4, 9, 9, Brass);
  surface->fillRect(x - 3, y - 3, 7, 7, Panel);
  if (front && rx > 10) {
    for (int offset : {-9, 9}) {
      surface->drawFastHLine(x - 2, y + offset, 5, DeepBrass);
      surface->drawFastVLine(x + offset, y - 2, 5, DeepBrass);
    }
  }
}

void coinPanel(int frame) {
  surface->fillRoundRect(12, 71, 146, 99, 10, Panel);
  surface->drawRoundRect(12, 71, 146, 99, 10, Border);
  constexpr int Wobble[] = {0, 2, 4, 2, 0, -3, -4, -2};
  constexpr int Turn[] = {16, 11, 4, 9, 16, 12, 4, 11};
  for (int i = 0; i < 3; ++i) {
    const int x = 39 + 46 * i;
    if (frame >= 0) {
      const int phase = (frame + i * 2) % 8;
      coin(x + Wobble[phase], 112 - 2 * Wobble[phase], frame % 4 < 2, Turn[phase]);
    } else {
      const bool front = count == 0 || (faces & (1 << i));
      coin(x, 112, front, 16);
      if (count) centered(x, 141, front ? "正面" : "反面", front ? Brass : Muted);
    }
  }
}

void hands(int x, int y, uint16_t ink, uint16_t background) {
  // The upper and lower palms face each other, with the wrists at the corners.
  constexpr Point outline[] = {
      {-17, 6}, {-12, 4}, {-9, 0}, {-6, -1}, {-3, 0}, {-2, 2},
      {1, 3}, {6, 1}, {9, 1}, {9, 3}, {6, 6}, {0, 9},
      {-7, 10}, {-12, 9}, {-17, 12}};
  for (std::size_t i = 1; i < std::size(outline); ++i) {
    const auto a = outline[i - 1];
    const auto b = outline[i];
    surface->drawWideLine(x + a.x, y + a.y, x + b.x, y + b.y, 1.7f, ink, background);
    surface->drawWideLine(x - a.x, y - a.y, x - b.x, y - b.y, 1.7f, ink, background);
  }
  surface->drawLine(x + 2, y + 6, x + 6, y + 3, ink);
  surface->drawLine(x - 2, y - 6, x - 6, y - 3, ink);
}

void paintCast() {
  header("六爻");
  coinPanel(toss == Toss::Shaking ? std::max(renderedFrame, 0) : -1);

  const char* numbers[] = {"初爻", "二爻", "三爻", "四爻", "五爻", "上爻"};
  const char* types[] = {"老阴", "少阳", "少阴", "老阳"};
  if (!count) {
    centered(85, 180, "每摇一次得一爻", Muted);
  } else {
    const int value = lines[count - 1];
    char label[32];
    snprintf(label, sizeof(label), "%s  %d  %s", numbers[count - 1], value, types[value - 6]);
    centered(85, 180, label, iching::moving(value) ? Vermilion : Paper);
  }

  for (int i = 0; i < iching::LineCount; ++i) {
    const bool present = i < count;
    const uint16_t ink = !present ? Border : iching::moving(lines[i]) ? Vermilion : Brass;
    line(42, 244 - 7 * i, 34, !present || iching::yang(lines[i]), ink, 2);
  }
  char progress[8];
  snprintf(progress, sizeof(progress), "%d / 6", count);
  centered(106, 219, progress, Muted);

  const bool ready = toss == Toss::Ready;
  const uint16_t background = ready ? Brass : Panel;
  const uint16_t ink = ready ? Ink : Muted;
  surface->fillRoundRect(17, 259, 136, 47, 8, background);
  hands(55, 282, ink, background);
  centered(99, 274, toss == Toss::LastReveal ? "成卦" : toss == Toss::Shaking ? "摇动中" : "摇卦", ink);
}

void movingMark(int x, int y, bool yang) {
  if (yang) surface->drawCircle(x, y, 3, Vermilion);
  else {
    surface->drawLine(x - 2, y - 2, x + 2, y + 2, Vermilion);
    surface->drawLine(x + 2, y - 2, x - 2, y + 2, Vermilion);
  }
}

void hexagramColumn(int center, uint8_t mask, const char* label, bool original) {
  const auto& hexagram = hexagramFor(mask);
  centered(center, 75, label, Muted);
  centered(center, 99, hexagram.name, Brass);
  for (int i = 0; i < iching::LineCount; ++i) {
    const int y = 210 - 15 * i;
    const bool yang = mask & (1 << i);
    const bool changed = result.moved & (1 << i);
    line(center - 21, y, 42, yang, original && changed ? Vermilion : Paper);
    if (original && changed) movingMark(center + 28, y + 1, yang);
  }
}

void paintResult() {
  header("卦象");
  if (result.moves) {
    surface->drawFastVLine(85, 77, 140, Border);
    hexagramColumn(45, result.original, "本卦", true);
    hexagramColumn(125, result.changed(), "变卦", false);
  } else {
    hexagramColumn(85, result.original, "本卦", true);
  }
  char moves[24];
  snprintf(moves, sizeof(moves), "%d 个动爻", result.moves);
  centered(85, 229, result.moves ? moves : "无动爻", Muted);
  button(12, 263, 68, 43, "再摇", false);
  button(87, 263, 71, 43, "解卦", true);
}

void paintReading() {
  header("解卦");
  surface->drawRoundRect(12, 15, 29, 31, 6, Border);
  chevron(26, 30, -1, Paper);

  const auto& reading = plan.pages[readingPage];
  const auto& hexagram = hexagramFor(reading.mask);
  const char* kind = "卦辞";
  const char* passage = hexagram.judgment;
  switch (reading.text) {
    case iching::Text::Judgment:
      break;
    case iching::Text::Line:
      kind = "爻辞";
      passage = hexagram.lines[reading.line];
      break;
    case iching::Text::Special:
      kind = "用辞";
      passage = hexagram.special;
      break;
    case iching::Text::Brief:
      kind = "白话";
      passage = hexagram.brief;
      break;
  }
  const char* side = reading.mask == result.original ? "本卦" : "变卦";
  char title[40];
  snprintf(title, sizeof(title), "%s %s", side, hexagram.name);
  centered(85, 68, title, Brass);

  surface->fillRoundRect(10, 95, 150, 158, 9, Panel);
  surface->drawRoundRect(10, 95, 150, 158, 9, Border);
  const char* role = reading.role == iching::Role::Primary ? "  主"
                   : reading.role == iching::Role::Secondary ? "  参" : "";
  char label[24];
  snprintf(label, sizeof(label), "%s%s", kind, role);
  bitmapFont::draw(*surface, 17, 104, label, Brass);
  surface->drawFastHLine(17, 126, 136, Border);
  bitmapFont::paragraph(*surface, 17, 132, 136, passage, Paper);

  const auto prevInk = readingPage > 0 ? Paper : Border;
  const auto nextInk = readingPage + 1 < plan.size ? Paper : Border;
  surface->drawRoundRect(12, 263, 56, 43, 8, Border);
  surface->drawRoundRect(102, 263, 56, 43, 8, Border);
  chevron(40, 284, -1, prevInk);
  chevron(130, 284, 1, nextInk);
  char page[16];
  snprintf(page, sizeof(page), "%u/%u", unsigned(readingPage + 1), unsigned(plan.size));
  centered(85, 276, page, Muted);
}

void redraw() {
  switch (screen) {
    case Screen::Cast: paintCast(); break;
    case Screen::Result: paintResult(); break;
    case Screen::Reading: paintReading(); break;
  }
  if (buffered) sprite.pushSprite(0, 0);
}

void startToss(uint32_t now) {
  faces = esp_random() & 7;
  stateStarted = now;
  renderedFrame = 0;
  toss = Toss::Shaking;
  redraw();
}

void advanceToss(uint32_t now) {
  const auto elapsed = now - stateStarted;
  if (toss == Toss::Shaking) {
    if (elapsed >= ShakeMs) {
      lines[count++] = iching::tossValue(faces);
      toss = count == iching::LineCount ? Toss::LastReveal : Toss::Ready;
      stateStarted = now;
      redraw();
    } else if (int(elapsed / FrameMs) != renderedFrame) {
      renderedFrame = elapsed / FrameMs;
      coinPanel(renderedFrame);
      if (buffered) sprite.pushSprite(0, 71, 0, 71, ScreenWidth, 99);
    }
  } else if (toss == Toss::LastReveal && elapsed >= LastRevealMs) {
    result = iching::outcome(lines);
    plan = iching::readings(result);
    screen = Screen::Result;
    redraw();
  }
}

void tap(Point point, uint32_t now) {
  const bool footer = point.y >= 254 && point.y <= 312;
  const bool left = point.x < ScreenWidth / 2;
  switch (screen) {
    case Screen::Cast:
      if (footer && toss == Toss::Ready) startToss(now);
      break;
    case Screen::Result:
      if (!footer) break;
      if (left) {
        count = 0;
        lines.fill(0);
        toss = Toss::Ready;
        screen = Screen::Cast;
      } else {
        readingPage = 0;
        screen = Screen::Reading;
      }
      redraw();
      break;
    case Screen::Reading:
      if (point.y <= 53 && left) {
        screen = Screen::Result;
      } else if (footer && left && readingPage > 0) {
        --readingPage;
      } else if (footer && !left && readingPage + 1 < plan.size) {
        ++readingPage;
      } else {
        break;
      }
      redraw();
      break;
  }
}

void pollTouch(uint32_t now) {
  static uint32_t sampledEdge = 0;
  static uint32_t lastPoll = 0;
  static uint32_t lastContact = 0;
  static bool held = false;
  const uint32_t edge = touchEdges;
  if (edge == sampledEdge && now - lastPoll < PollMs) return;
  sampledEdge = edge;
  lastPoll = now;

  Point point;
  if (readTouch(point)) {
    if (!held) tap(point, now);
    lastContact = now;
    held = true;
  } else if (now - lastContact >= ReleaseMs) {
    held = false;
  }
}

}  // namespace

void setup() {
  Serial.begin(115200);
  // The board uses no Wi-Fi, Bluetooth, ADC API, or I2S. Keep the entropy source on.
  bootloader_random_enable();
  pinMode(Backlight, OUTPUT);
  digitalWrite(Backlight, LOW);
  lcd.init();
  lcd.setRotation(ScreenRotation);
  sprite.setColorDepth(16);
  buffered = sprite.createSprite(ScreenWidth, ScreenHeight) != nullptr;
  if (buffered) surface = &sprite;
  redraw();
  digitalWrite(Backlight, HIGH);

  if (!beginTouch()) Serial.println("Touch controller did not ACK");
  pinMode(TouchIrq, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(TouchIrq), onTouchIrq, FALLING);
}

void loop() {
  const uint32_t now = millis();
  pollTouch(now);
  if (screen == Screen::Cast) advanceToss(now);
  delay(1);
}
