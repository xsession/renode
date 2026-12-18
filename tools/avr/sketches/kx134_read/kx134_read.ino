// KX134-1211 at 0x1F as the SparkFun KX13X library drives it (library not installed): WHO_AM_I and COTR, software reset,
// ±16 g, 50 Hz, data ready routed to INT1 (D2, active high, latched), one sample, INT_REL.
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <Wire.h>

const uint8_t ADDR = 0x1F;
void put8(uint8_t reg, uint8_t v) { Wire.beginTransmission(ADDR); Wire.write(reg); Wire.write(v); Wire.endTransmission(); }
void getN(uint8_t reg, uint8_t *d, uint8_t n) {
  Wire.beginTransmission(ADDR); Wire.write(reg); Wire.endTransmission(false);
  Wire.requestFrom(ADDR, n);
  for (uint8_t i = 0; i < n; i++) d[i] = Wire.read();
}
uint8_t get8(uint8_t reg) { uint8_t v; getN(reg, &v, 1); return v; }

void setup() {
  Serial.begin(115200);
  Wire.begin();
  pinMode(2, INPUT);
  Serial.print(F("who 0x")); Serial.print(get8(0x13), HEX); Serial.print(F(" cotr 0x")); Serial.println(get8(0x12), HEX);
  put8(0x1C, 0x80);                                   // SRST
  delay(5);
  put8(0x1B, 0x00);                                   // standby to configure
  put8(0x21, 0x06);                                   // 50 Hz
  put8(0x22, 0x30);                                   // INT1 on, active high, latched
  put8(0x25, 0x10);                                   // DRDY to INT1
  put8(0x1B, 0xE8);                                   // operate, high resolution, DRDY on, ±16 g
  while (!digitalRead(2)) {}
  Serial.print(F("ins2 0x")); Serial.println(get8(0x17), HEX);
  uint8_t d[6];
  getN(0x08, d, 6);
  for (uint8_t i = 0; i < 3; i++) {
    Serial.print(i ? F(" ") : F("accel ")); Serial.print((int16_t)(d[2 * i + 1] << 8 | d[2 * i]) / 2048.0, 3);
  }
  Serial.println();
  get8(0x1A);                                         // INT_REL
  Serial.print(F("after release pin ")); Serial.print(digitalRead(2)); Serial.print(F(" ins2 0x")); Serial.println(get8(0x17), HEX);
}

void loop() {}
