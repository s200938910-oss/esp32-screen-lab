#pragma once

#include <Arduino.h>
#include <Wire.h>

#include "board_config.h"

class TouchPanel {
 public:
  bool begin() {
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

  bool sample(int& x, int& y) {
    Wire.beginTransmission(TouchAddress);
    Wire.write(0x02);
    if (Wire.endTransmission(false) != 0 ||
        Wire.requestFrom(uint8_t(TouchAddress), uint8_t(5)) != 5) return false;

    const int fingers = Wire.read() & 15;
    const int xh = Wire.read();
    const int xl = Wire.read();
    const int yh = Wire.read();
    const int yl = Wire.read();
    if (fingers != 1 || (xh & 0x40)) return false;
    const int rawX = ((xh & 15) << 8) | xl;
    const int rawY = ((yh & 15) << 8) | yl;
    if (rawX > ScreenHeight || rawY > ScreenWidth) return false;

    x = ScreenWidth - 1 - std::min(rawY, ScreenWidth - 1);
    // 触摸芯片在两端会报出重复坐标，把它们放在顶栏和底部控件内。
    y = rawX >= TouchRawTop ? TouchHeaderY
                            : TouchYIntercept - std::max(rawX, TouchRawBottom);
    return true;
  }
};
