#include <Arduino.h>
#include <TFT_eSPI.h>

#include "board_config.h"
#include "cst816d.h"
#include "dot_scale.h"
#include "ui_scale.h"

namespace {
TFT_eSPI lcd;
TouchPanel touchPanel;
DotScale scale;
ScaleUI ui;
bool radioReady = false;
bool touchHeld = false;
uint32_t nextTouch = 0;
uint32_t lastContact = 0;
volatile uint32_t touchEdges = 0;
uint32_t sampledEdge = 0;
void IRAM_ATTR onTouchIrq() { ++touchEdges; }
}

void setup() {
  Serial.begin(115200);
  pinMode(Backlight, OUTPUT);
  digitalWrite(Backlight, LOW);
  lcd.init();
  lcd.setRotation(ScreenRotation);
  ui.begin(lcd, [](Command command, uint32_t id) {
    return radioReady && scale.request(command, id);
  });
  digitalWrite(Backlight, HIGH);

  if (!touchPanel.begin()) Serial.println("触摸控制器初始化未应答");
  pinMode(TouchIrq, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(TouchIrq), onTouchIrq, FALLING);
  radioReady = scale.begin();
  if (!radioReady) Serial.println("蓝牙初始化失败");
}

void loop() {
  const auto state = scale.snapshot();
  const uint32_t now = millis();
  ui.update(state, now);
  const uint32_t edge = touchEdges;
  if (edge != sampledEdge || int32_t(now - nextTouch) >= 0) {
    sampledEdge = edge;
    nextTouch = now + 8;
    int x, y;
    if (touchPanel.sample(x, y)) {
      lastContact = now;
      if (!touchHeld) ui.touch(x, y);
      touchHeld = true;
    } else if (now - lastContact >= 39) {
      touchHeld = false;
    }
  }
  delay(1);
}
