#pragma once

#include <Arduino.h>
#include <Wire.h>
#include <algorithm>

// CST816D pins and rotation-1 calibration measured on the 1.9-inch C3 board.
class TouchPanel {
 public:
  bool begin() {
    pinMode(ResetPin, OUTPUT);
    digitalWrite(ResetPin, LOW);
    delay(50);
    digitalWrite(ResetPin, HIGH);
    delay(100);
    if (!Wire.begin(4, 5, 400000)) return false;
    Wire.setTimeOut(20);
    Wire.beginTransmission(Address);
    Wire.write(0xfe);
    Wire.write(0x01);
    return Wire.endTransmission() == 0;
  }

  bool sample(int& x, int& y) {
    Wire.beginTransmission(Address);
    Wire.write(0x02);
    if (Wire.endTransmission(false) != 0 || Wire.requestFrom(Address, uint8_t(5)) != 5) {
      return false;
    }

    const int fingers = Wire.read() & 15;
    const int xHigh = Wire.read();
    const int xLow = Wire.read();
    const int yHigh = Wire.read();
    const int yLow = Wire.read();
    if (fingers != 1 || (xHigh & 0x40)) return false;
    const int rawX = ((xHigh & 15) << 8) | xLow;
    const int rawY = ((yHigh & 15) << 8) | yLow;
    if (rawX > 170 || rawY > 320) return false;

    x = 319 - std::min(rawY, 319);
    y = rawX >= 99 ? 19 : 146 - std::max(rawX, 1);
    return true;
  }

 private:
  static constexpr uint8_t Address = 0x15;
  static constexpr uint8_t ResetPin = 2;
};
