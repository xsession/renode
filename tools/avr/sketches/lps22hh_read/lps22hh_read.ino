// LPS22HH at 0x5C as ST's lps22hh driver starts it (Adafruit LPS2X only accepts the LPS22HB's ID 0xB1): WHO_AM_I, software
// reset, one-shot, then 10 Hz with BDU and DRDY on INT (D2, active high).
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <Wire.h>

const uint8_t ADDR = 0x5C;

uint8_t get8(uint8_t reg) {
  Wire.beginTransmission(ADDR); Wire.write(reg); Wire.endTransmission();
  Wire.requestFrom(ADDR, (uint8_t)1);
  return Wire.read();
}

void put8(uint8_t reg, uint8_t v) { Wire.beginTransmission(ADDR); Wire.write(reg); Wire.write(v); Wire.endTransmission(); }

void show() {
  Wire.beginTransmission(ADDR); Wire.write(0x28); Wire.endTransmission();
  Wire.requestFrom(ADDR, (uint8_t)5);
  int32_t p = Wire.read(); p |= (int32_t)Wire.read() << 8; p |= (int32_t)Wire.read() << 16;
  if (p & 0x800000) p |= 0xFF000000;
  int16_t t = Wire.read(); t |= Wire.read() << 8;
  Serial.print(F("pressure ")); Serial.print(p / 4096.0, 3); Serial.print(F(" hPa temp ")); Serial.println(t / 100.0, 2);
}

void setup() {
  Serial.begin(115200);
  Wire.begin();
  pinMode(2, INPUT);
  Serial.print(F("who 0x")); Serial.println(get8(0x0F), HEX);
  Serial.print(F("ctrl2 0x")); Serial.println(get8(0x11), HEX);
  put8(0x11, 0x14);                                    // SWRESET
  while (get8(0x11) & 0x04) {}
  put8(0x11, 0x11);                                    // one shot
  while (get8(0x11) & 0x01) {}
  Serial.print(F("status 0x")); Serial.println(get8(0x27), HEX);
  show();
  put8(0x12, 0x04);                                    // DRDY on INT
  put8(0x10, 0x22);                                    // 10 Hz, BDU
  while (!digitalRead(2)) {}
  Serial.println(F("drdy pin 1"));
  show();
  Serial.print(F("pin after read ")); Serial.println(digitalRead(2));
}

void loop() {}
