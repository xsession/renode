// BH1745NUC at 0x38 from its data sheet (no BH1745 Arduino library installed): part ID and manufacturer ID, reset,
// 160 ms at gain 1x, MODE_CONTROL3 0x02, wait for VALID, red/green/blue/clear counts.
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <Wire.h>

const uint8_t ADDR = 0x38;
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
  Serial.print(F("part 0x")); Serial.print(get8(0x40) & 0x3F, HEX); Serial.print(F(" maker 0x")); Serial.println(get8(0x92), HEX);
  put8(0x40, 0x80);                                   // SW_RESET
  put8(0x41, 0x00);                                   // 160 ms
  put8(0x42, 0x10);                                   // RGBC_EN, 1x
  put8(0x44, 0x02);
  while (!(get8(0x42) & 0x80)) {}
  uint8_t d[8];
  getN(0x50, d, 8);
  Serial.print(F("rgbc"));
  for (uint8_t i = 0; i < 4; i++) { Serial.print(' '); Serial.print(d[2 * i] | d[2 * i + 1] << 8); }
  Serial.println();
}

void loop() {}
