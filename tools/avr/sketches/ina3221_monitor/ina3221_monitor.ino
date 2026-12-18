// INA3221 at 0x40 from its data sheet (no library installed): identity, the three channels, then a critical limit on
// channel 1 that the current crosses: CF1 in Mask/Enable and the CRITICAL pin (D2) low; reading Mask/Enable clears both.
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <Wire.h>

const uint8_t ADDR = 0x40;
const float SHUNT = 0.05;

void put16(uint8_t reg, uint16_t v) {
  Wire.beginTransmission(ADDR); Wire.write(reg); Wire.write(v >> 8); Wire.write(v & 0xFF); Wire.endTransmission();
}

uint16_t get16(uint8_t reg) {
  Wire.beginTransmission(ADDR); Wire.write(reg); Wire.endTransmission();
  Wire.requestFrom(ADDR, (uint8_t)2);
  uint16_t v = Wire.read() << 8;
  return v | Wire.read();
}

void setup() {
  Serial.begin(115200);
  Wire.begin();
  pinMode(2, INPUT_PULLUP);
  pinMode(3, INPUT_PULLUP);
  uint16_t maker = get16(0xFE), die = get16(0xFF);
  Serial.print(F("maker 0x")); Serial.print(maker, HEX); Serial.print(F(" die 0x")); Serial.println(die, HEX);
  if (maker != 0x5449 || die != 0x3220) { Serial.println(F("no INA3221")); while (1); }
  put16(0x00, 0x8000);                                    // reset
  Serial.print(F("config 0x")); Serial.println(get16(0x00), HEX);
  put16(0x00, 0x7127);                                    // 3 channels, 1 sample, 1.1 ms, shunt and bus continuous
  delay(20);
  Serial.print(F("ready ")); Serial.println(get16(0x0F) & 1);
  for (uint8_t ch = 0; ch < 3; ch++) {
    float bus = (int16_t)get16(2 + 2 * ch) / 8 * 0.008;
    float shunt = (int16_t)get16(1 + 2 * ch) / 8 * 40e-6;
    Serial.print(F("ch")); Serial.print(ch + 1); Serial.print(F(" bus ")); Serial.print(bus, 3);
    Serial.print(F(" V current ")); Serial.print(shunt / SHUNT * 1000, 1); Serial.println(F(" mA"));
  }
  Serial.print(F("crit pin ")); Serial.println(digitalRead(2));
  put16(0x07, (int16_t)(0.5 * SHUNT / 40e-6) * 8);         // critical limit of channel 1: 500 mA
  put16(0x0F, 0x0400);                                     // CEN: the critical pin latches
  delay(10);
  Serial.print(F("crit pin ")); Serial.println(digitalRead(2));
  uint16_t flags = get16(0x0F);
  Serial.print(F("CF1 ")); Serial.println((flags >> 9) & 1);
  Serial.print(F("after read pin ")); Serial.println(digitalRead(2));
  Serial.print(F("sum 0x")); Serial.println(get16(0x0D), HEX);
}

void loop() {}
