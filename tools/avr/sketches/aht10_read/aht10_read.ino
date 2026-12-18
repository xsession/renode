// AHT10 at 0x38 from its data sheet (no library installed): soft reset, initialise with the calibration on (E1 08 00),
// the status, then a measurement (AC 33 00) every second: busy, then 6 bytes.
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <Wire.h>

const uint8_t ADDR = 0x38;

void send(uint8_t a, uint8_t b, uint8_t c, uint8_t n) {
  Wire.beginTransmission(ADDR); Wire.write(a); if (n > 1) { Wire.write(b); Wire.write(c); } Wire.endTransmission();
}

uint8_t status() {
  Wire.requestFrom(ADDR, (uint8_t)1);
  return Wire.read();
}

void setup() {
  Serial.begin(115200);
  Wire.begin();
  delay(40);
  send(0xBA, 0, 0, 1);
  delay(20);
  send(0xE1, 0x08, 0x00, 3);
  delay(10);
  Serial.print(F("status 0x")); Serial.println(status(), HEX);
}

void loop() {
  static uint8_t n = 0;
  send(0xAC, 0x33, 0x00, 3);
  delay(5);
  Serial.print(F("busy ")); Serial.println(status() >> 7);
  delay(80);
  uint8_t d[6];
  Wire.requestFrom(ADDR, (uint8_t)6);
  for (uint8_t i = 0; i < 6; i++) d[i] = Wire.read();
  uint32_t h = ((uint32_t)d[1] << 12) | ((uint32_t)d[2] << 4) | (d[3] >> 4);
  uint32_t t = ((uint32_t)(d[3] & 0x0F) << 16) | ((uint32_t)d[4] << 8) | d[5];
  Serial.print(F("status 0x")); Serial.print(d[0], HEX);
  Serial.print(F(" humidity ")); Serial.print(h * 100.0 / 1048576.0, 2);
  Serial.print(F(" % temperature ")); Serial.print(t * 200.0 / 1048576.0 - 50, 2); Serial.println(F(" C"));
  if (++n == 2) while (1);
  delay(1000);
}
