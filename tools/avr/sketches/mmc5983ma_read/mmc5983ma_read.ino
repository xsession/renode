// MMC5983MA at 0x30 from its data sheet (the SparkFun MMC5983MA library is not installed): product ID, a magnetic
// measurement with the done interrupt on INT (D2), 18-bit X/Y/Z in gauss, the done bit, then a temperature measurement.
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <Wire.h>

const uint8_t ADDR = 0x30;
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
  Serial.print(F("id 0x")); Serial.println(get8(0x2F), HEX);
  put8(0x0A, 0x80);                                   // SW_RST
  delay(15);
  put8(0x09, 0x05);                                   // TM_M with INT_meas_done_en
  while (!digitalRead(2)) {}
  Serial.print(F("status 0x")); Serial.println(get8(0x08) & 0x01, HEX);
  uint8_t d[7];
  getN(0x00, d, 7);
  uint32_t x = (uint32_t)d[0] << 10 | (uint32_t)d[1] << 2 | d[6] >> 6;
  uint32_t y = (uint32_t)d[2] << 10 | (uint32_t)d[3] << 2 | (d[6] >> 4 & 3);
  uint32_t z = (uint32_t)d[4] << 10 | (uint32_t)d[5] << 2 | (d[6] >> 2 & 3);
  Serial.print(F("field ")); Serial.print(((long)x - 131072) / 16384.0, 4); Serial.print(' ');
  Serial.print(((long)y - 131072) / 16384.0, 4); Serial.print(' '); Serial.println(((long)z - 131072) / 16384.0, 4);
  put8(0x08, 0x01);                                   // clear the interrupt
  Serial.print(F("pin after clear ")); Serial.println(digitalRead(2));
  put8(0x09, 0x02);                                   // TM_T
  while (!(get8(0x08) & 0x02)) {}
  Serial.print(F("temp raw ")); Serial.println(get8(0x07));
}

void loop() {}
