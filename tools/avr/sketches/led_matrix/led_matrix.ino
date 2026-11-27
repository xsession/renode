// Lights the top row and the bottom-left LED of the board's LED matrix (Uno R4 WiFi: 12x8, UNO Q: 13x8) with
// loadFrame (bits packed MSB first, row by row).
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include "Arduino_LED_Matrix.h"

#ifdef SELFTEST_SERIAL1
#undef Serial
#define Serial Serial1
#endif

ArduinoLEDMatrix matrix;

#if defined(ARDUINO_ARCH_ZEPHYR)
const uint32_t frame[4] = { 0xFFF80000, 0x00000000, 0x00000010, 0x00000000 };   // 13 columns
#else
const uint32_t frame[3] = { 0xFFF00000, 0x00000000, 0x00000800 };               // 12 columns
#endif

void setup() {
  Serial.begin(115200);
  matrix.begin();
  matrix.loadFrame(frame);
  Serial.println(F("MATRIX ON"));
}

void loop() {}
