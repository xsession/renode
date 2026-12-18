// HDC2080 / HDC2010 at 0x40 from the data sheets (no HDC2080 library installed): IDs, a triggered measurement polled by
// DRDY, then 1 Hz auto mode with DRDY on INT (D2, active high).
// Build with -DOFFSET=40.0 for the HDC2010 (default 40.5, the HDC2080's).
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <Wire.h>
#ifndef OFFSET
#define OFFSET 40.5
#endif

const uint8_t ADDR = 0x40;

uint8_t get8(uint8_t reg) {
  Wire.beginTransmission(ADDR); Wire.write(reg); Wire.endTransmission();
  Wire.requestFrom(ADDR, (uint8_t)1);
  return Wire.read();
}

void put8(uint8_t reg, uint8_t v) { Wire.beginTransmission(ADDR); Wire.write(reg); Wire.write(v); Wire.endTransmission(); }

void show() {
  Wire.beginTransmission(ADDR); Wire.write(0x00); Wire.endTransmission();
  Wire.requestFrom(ADDR, (uint8_t)4);
  uint16_t t = Wire.read(); t |= Wire.read() << 8;
  uint16_t h = Wire.read(); h |= Wire.read() << 8;
  Serial.print(F("temp ")); Serial.print(t * 165.0 / 65536 - OFFSET, 2);
  Serial.print(F(" hum ")); Serial.println(h * 100.0 / 65536, 2);
}

void setup() {
  Serial.begin(115200);
  Wire.begin();
  pinMode(2, INPUT);
  Serial.print(F("manufacturer 0x")); Serial.print(get8(0xFD), HEX); Serial.println(get8(0xFC), HEX);
  Serial.print(F("device 0x")); Serial.print(get8(0xFF), HEX); Serial.println(get8(0xFE), HEX);
  put8(0x0E, 0x80);                                     // soft reset
  delay(5);
  put8(0x0F, 0x01);                                     // 14 bits, both, trigger
  uint8_t s;
  while (!((s = get8(0x04)) & 0x80)) {}
  Serial.print(F("status 0x")); Serial.println(s, HEX);
  show();
  put8(0x07, 0x80);                                     // DRDY interrupt
  put8(0x0E, 0x56);                                     // 1 Hz, INT enabled, active high, level
  Serial.print(F("pin before ")); Serial.println(digitalRead(2));
  while (!digitalRead(2)) {}
  Serial.print(F("drdy pin 1 status 0x")); Serial.println(get8(0x04), HEX);
  Serial.print(F("pin after read ")); Serial.println(digitalRead(2));
  show();
  Serial.println(F("HDC DONE"));
}

void loop() {}
