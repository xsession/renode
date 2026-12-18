// SC7A20 at 0x19 from Silan's data sheet (LIS2DH register map; no SC7A20 library installed): WHO_AM_I, BDU, ±4 g high
// resolution, 100 Hz, DRDY1 on INT1 (D2), one sample at 2 mg per digit.
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <Wire.h>

const uint8_t ADDR = 0x19;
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
  Serial.print(F("who 0x")); Serial.println(get8(0x0F), HEX);
  Serial.print(F("ctrl1 0x")); Serial.println(get8(0x20), HEX);
  put8(0x23, 0x98);                                   // BDU, ±4 g, HR
  put8(0x22, 0x10);                                   // I1_DRDY1
  put8(0x20, 0x57);                                   // 100 Hz, XYZ
  while (!digitalRead(2)) {}
  Serial.print(F("status 0x")); Serial.println(get8(0x27) & 0x08, HEX);
  uint8_t d[6];
  getN(0xA8, d, 6);
  for (uint8_t i = 0; i < 3; i++) {
    Serial.print(i ? F(" ") : F("accel ")); Serial.print(((int16_t)(d[2 * i + 1] << 8 | d[2 * i]) >> 4) * 0.002, 3);
  }
  Serial.println();
}

void loop() {}
