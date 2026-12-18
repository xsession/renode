// INA238 at 0x40 from its data sheet (no library installed): identity, SHUNT_CAL for the 0.015 ohm shunt and 10 A, the
// readings in continuous mode, then one triggered conversion with the ALERT pin (D2) on conversion ready.
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <Wire.h>

const uint8_t ADDR = 0x40;
const float CURRENT_LSB = 10.0 / 32768.0;

void put16(uint8_t reg, uint16_t v) {
  Wire.beginTransmission(ADDR); Wire.write(reg); Wire.write(v >> 8); Wire.write(v & 0xFF); Wire.endTransmission();
}

uint32_t getN(uint8_t reg, uint8_t n) {
  Wire.beginTransmission(ADDR); Wire.write(reg); Wire.endTransmission();
  Wire.requestFrom(ADDR, n);
  uint32_t v = 0;
  for (uint8_t i = 0; i < n; i++) v = v << 8 | Wire.read();
  return v;
}

void show() {
  Serial.print(F("bus ")); Serial.print((uint16_t)getN(0x05, 2) * 3.125e-3, 3); Serial.println(F(" V"));
  Serial.print(F("shunt ")); Serial.print((int16_t)getN(0x04, 2) * 5e-3, 2); Serial.println(F(" mV"));
  Serial.print(F("current ")); Serial.print((int16_t)getN(0x07, 2) * CURRENT_LSB * 1000, 0); Serial.println(F(" mA"));
  Serial.print(F("power ")); Serial.print(getN(0x08, 3) * 0.2 * CURRENT_LSB * 1000, 0); Serial.println(F(" mW"));
  Serial.print(F("die ")); Serial.print(((int16_t)getN(0x06, 2) >> 4) * 0.125, 3); Serial.println(F(" C"));
}

void setup() {
  Serial.begin(115200);
  Wire.begin();
  pinMode(2, INPUT_PULLUP);
  uint16_t maker = getN(0x3E, 2), device = getN(0x3F, 2);
  Serial.print(F("maker 0x")); Serial.print(maker, HEX); Serial.print(F(" device 0x")); Serial.println(device, HEX);
  if (maker != 0x5449 || (device >> 4) != 0x238) { Serial.println(F("no INA238")); while (1); }
  put16(0x00, 0x8000);
  Serial.print(F("adc config 0x")); Serial.println((uint16_t)getN(0x01, 2), HEX);
  Serial.print(F("shunt cal 0x")); Serial.println((uint16_t)getN(0x02, 2), HEX);
  put16(0x02, (uint16_t)(819.2e6 * CURRENT_LSB * 0.015 + 0.5));
  delay(20);
  show();
  put16(0x0B, 0x4000);                                    // CNVR: ALERT on conversion ready
  put16(0x01, 0x7B68);                                    // triggered bus, shunt and temperature
  Serial.print(F("alert pin ")); Serial.println(digitalRead(2));
  unsigned long t = millis();
  while (digitalRead(2) && millis() - t < 100);
  Serial.print(F("converted alert pin ")); Serial.println(digitalRead(2));
  Serial.print(F("CNVRF ")); Serial.println(((uint16_t)getN(0x0B, 2) >> 1) & 1);
  Serial.print(F("after read pin ")); Serial.println(digitalRead(2));
  show();
}

void loop() {}
