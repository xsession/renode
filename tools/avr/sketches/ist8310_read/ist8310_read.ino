// IST8310 at 0x0E as PX4's driver uses it (no IST8310 Arduino library installed): WAI, soft reset, 16-bit output (CNTL3
// 0x70), single measurements polled on STAT1 DRDY, X/Y/Z in microtesla at 1320 LSB per gauss.
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <Wire.h>

const uint8_t ADDR = 0x0E;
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
  Serial.print(F("wai 0x")); Serial.println(get8(0x00), HEX);
  put8(0x0B, 0x01);                                   // SRST
  delay(5);
  put8(0x0D, 0x70);                                   // 16-bit X, Y, Z
  put8(0x0A, 0x01);                                   // single measurement
  uint8_t s;
  while (!((s = get8(0x02)) & 0x01)) {}
  Serial.print(F("cntl1 0x")); Serial.println(get8(0x0A), HEX);
  uint8_t d[6];
  getN(0x03, d, 6);
  Serial.print(F("field"));
  for (uint8_t i = 0; i < 3; i++) {
    Serial.print(' '); Serial.print((int16_t)(d[2 * i + 1] << 8 | d[2 * i]) / 13.2, 1);
  }
  Serial.println();
  Serial.print(F("stat after read 0x")); Serial.println(get8(0x02), HEX);
}

void loop() {}
