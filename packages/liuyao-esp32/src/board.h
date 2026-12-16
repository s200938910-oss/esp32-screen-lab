#pragma once

#include <algorithm>
#include <cstdint>

constexpr int ScreenWidth = 170;
constexpr int ScreenHeight = 320;
constexpr int ScreenRotation = 0;
constexpr int Backlight = 0;
constexpr int TouchReset = 2;
constexpr int TouchIrq = 3;
constexpr int TouchSda = 4;
constexpr int TouchScl = 5;
constexpr uint8_t TouchAddress = 0x15;

struct Point {
  int x;
  int y;
};

inline bool portraitTouch(int rawX, int rawY, Point& point) {
  if (rawX > ScreenWidth || rawY > ScreenHeight) return false;
  // Original board calibration is for rotation 1. In rotation 0, portrait
  // X is the reversed landscape Y, and portrait Y is the landscape X.
  const int landscapeY = rawX >= 99 ? 19 : 146 - std::max(rawX, 1);
  point = {ScreenWidth - 1 - landscapeY, ScreenHeight - 1 - std::min(rawY, 319)};
  return true;
}
