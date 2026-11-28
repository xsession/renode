// GIGA Display Shield test: Arduino_H7_Video + ArduinoGraphics on the ST7701 (DSI, LTDC, DMA2D, SDRAM) in portrait
// 480x800, then the GT911 touch controller polled over I2C (Wire1).
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include "Arduino_H7_Video.h"
#include "ArduinoGraphics.h"
#include "Arduino_GigaDisplayTouch.h"

Arduino_H7_Video Display(480, 800, GigaDisplayShield);
Arduino_GigaDisplayTouch Touch;

void setup() {
  Serial1.begin(115200);
  int r = Display.begin();
  Serial1.print(F("display=")); Serial1.println(r);
  Display.beginDraw();
  Display.background(0, 0, 0);
  Display.clear();
  Display.noStroke();
  Display.fill(255, 0, 0);
  Display.rect(0, 0, 100, 50);
  Display.fill(0, 0, 255);
  Display.rect(200, 400, 40, 40);
  Display.endDraw();
  Serial1.println(F("DRAWN"));
  Serial1.print(F("touch=")); Serial1.println(Touch.begin() ? F("ok") : F("fail"));
}

void loop() {
  GDTpoint_t points[5];
  uint8_t contacts = Touch.getTouchPoints(points);
  if (contacts > 0) {
    Serial1.print(F("contacts=")); Serial1.print(contacts);
    Serial1.print(F(" x=")); Serial1.print(points[0].x);
    Serial1.print(F(" y=")); Serial1.println(points[0].y);
  }
  delay(50);
}
