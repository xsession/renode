// APDS-9930 at 0x39 from its data sheet, set up as the APDS9930 library does (no library installed): ID, light in lux,
// proximity, then an ALS interrupt (window that the light is outside of) on INT (D2), cleared by the special function 0xE6.
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <Wire.h>

const uint8_t ADDR = 0x39;

void put(uint8_t reg, uint8_t v) {
  Wire.beginTransmission(ADDR); Wire.write(0xA0 | reg); Wire.write(v); Wire.endTransmission();
}

uint8_t get(uint8_t reg) {
  Wire.beginTransmission(ADDR); Wire.write(0xA0 | reg); Wire.endTransmission();
  Wire.requestFrom(ADDR, (uint8_t)1);
  return Wire.read();
}

uint16_t get16(uint8_t reg) { uint16_t lo = get(reg); return lo | (uint16_t)get(reg + 1) << 8; }

void special(uint8_t f) { Wire.beginTransmission(ADDR); Wire.write(0xE0 | f); Wire.endTransmission(); }

float lux() {
  float c0 = get16(0x14), c1 = get16(0x16);
  float a = c0 - 1.862 * c1, b = 0.746 * c0 - 1.291 * c1;
  if (b > a) a = b;
  if (a < 0) a = 0;
  return a * 0.49 * 52 / (2.73 * (256 - 0xED) * 1);
}

void setup() {
  Serial.begin(115200);
  Wire.begin();
  pinMode(2, INPUT_PULLUP);
  uint8_t id = get(0x12);
  Serial.print(F("id 0x")); Serial.println(id, HEX);
  if (id != 0x39 && id != 0x30) { Serial.println(F("no APDS-9930")); while (1); }
  put(0x00, 0x00);
  Serial.print(F("atime 0x")); Serial.println(get(0x01), HEX);
  put(0x01, 0xED); put(0x02, 0xFF); put(0x03, 0xFF); put(0x0E, 0x08); put(0x1E, 0); put(0x0D, 0);
  put(0x0F, 0x20 | 0x0C);                                // 100 mA, CH1 diode, proximity gain 8x, ALS gain 1x
  put(0x08, 0); put(0x09, 0); put(0x0A, 50); put(0x0B, 0);
  put(0x04, 0xFF); put(0x05, 0xFF); put(0x06, 0); put(0x07, 0);
  put(0x0C, 0x22);
  put(0x00, 0x07);                                       // PON, AEN, PEN
  delay(120);
  Serial.print(F("status 0x")); Serial.println(get(0x13) & 0x03, HEX);
  Serial.print(F("lux ")); Serial.println(lux(), 1);
  Serial.print(F("prox ")); Serial.println(get16(0x18));
  special(0x07);
  put(0x04, 0x00); put(0x05, 0x00); put(0x06, 0x10); put(0x07, 0x00);   // window 0..16 counts: the light is above it
  put(0x0C, 0x22);                                       // two ALS cycles outside in a row
  put(0x00, 0x17);                                       // and AIEN
  Serial.print(F("int pin ")); Serial.println(digitalRead(2));
  delay(250);
  Serial.print(F("alert int pin ")); Serial.print(digitalRead(2)); Serial.print(F(" AINT ")); Serial.println((get(0x13) >> 4) & 1);
  put(0x00, 0x07);
  special(0x06);
  Serial.print(F("cleared int pin ")); Serial.print(digitalRead(2)); Serial.print(F(" AINT ")); Serial.println((get(0x13) >> 4) & 1);
}

void loop() {}
