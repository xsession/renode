// APDS-9306 at 0x52 from data sheet AV02-4755EN (no APDS-9306 Arduino library installed): PART_ID, the power-on status,
// ALS on at the reset settings (gain 3, 18 bits / 100 ms), wait for ALS data, lux by the Linux driver's scale.
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <Wire.h>

const uint8_t ADDR = 0x52;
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
  Serial.print(F("part 0x")); Serial.println(get8(0x06), HEX);
  Serial.print(F("status 0x")); Serial.println(get8(0x07), HEX);
  Serial.print(F("again 0x")); Serial.println(get8(0x07), HEX);
  Serial.print(F("rate 0x")); Serial.print(get8(0x04), HEX); Serial.print(F(" gain 0x")); Serial.println(get8(0x05), HEX);
  put8(0x00, 0x02);                                   // ALS_EN
  while (!(get8(0x07) & 0x08)) {}
  uint8_t d[3];
  getN(0x0D, d, 3);
  uint32_t counts = d[0] | (uint32_t)d[1] << 8 | (uint32_t)(d[2] & 0x0F) << 16;
  Serial.print(F("counts ")); Serial.print(counts); Serial.print(F(" lux ")); Serial.println(counts * 16.326432 / 3 / 32, 2);
}

void loop() {}
