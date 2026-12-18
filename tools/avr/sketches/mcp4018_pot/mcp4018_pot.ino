// MCP4018 7-bit digital pot at 0x2F (own sketch from DS22147A): terminal A at 5 V, wiper -> A0.
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <Wire.h>
void p(const char *k, long v) { Serial.print(k); Serial.print('='); Serial.println(v); }
int readW() { Wire.requestFrom((uint8_t)0x2F, (uint8_t)1); return Wire.read(); }

void setup() {
  Serial.begin(115200);
  Wire.begin();
  p("por", readW()); p("A0 por", analogRead(A0));
  Wire.beginTransmission(0x2F); Wire.write(100); Wire.endTransmission();
  p("w", readW()); p("A0", analogRead(A0));
  Wire.beginTransmission(0x2F); Wire.write(0xFF); Wire.endTransmission();   // MSb is a don't care
  p("w ff", readW()); p("A0 ff", analogRead(A0));
  Serial.println(F("POT DONE"));
}

void loop() {}
