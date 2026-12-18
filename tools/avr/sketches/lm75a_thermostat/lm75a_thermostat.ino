// LM75A at 0x48 from its data sheet (no library installed): temperature, the power-on limits, then Tos 30 C and Thyst
// 28 C in comparator mode: OS (D2) goes low above Tos and back high below Thyst; then interrupt mode, where a read
// releases it.
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <Wire.h>

const uint8_t ADDR = 0x48;

int16_t get16(uint8_t reg) {
  Wire.beginTransmission(ADDR); Wire.write(reg); Wire.endTransmission();
  Wire.requestFrom(ADDR, (uint8_t)2);
  int16_t v = Wire.read() << 8;
  return v | Wire.read();
}

void put16(uint8_t reg, int16_t v) {
  Wire.beginTransmission(ADDR); Wire.write(reg); Wire.write(v >> 8); Wire.write(v & 0xFF); Wire.endTransmission();
}

void put8(uint8_t reg, uint8_t v) { Wire.beginTransmission(ADDR); Wire.write(reg); Wire.write(v); Wire.endTransmission(); }

float temp() { return (get16(0x00) >> 5) * 0.125; }

void setup() {
  Serial.begin(115200);
  Wire.begin();
  pinMode(2, INPUT_PULLUP);
  delay(150);
  Serial.print(F("tos ")); Serial.print((get16(0x03) >> 7) * 0.5, 1);
  Serial.print(F(" thyst ")); Serial.println((get16(0x02) >> 7) * 0.5, 1);
  Serial.print(F("temp ")); Serial.println(temp(), 3);
  put16(0x03, 30 * 2 << 7);
  put16(0x02, 28 * 2 << 7);
  put8(0x01, 0x00);                                       // comparator, active low, one fault
}

void loop() {
  static int last = -1;
  static unsigned long t0 = millis();
  int os = digitalRead(2);
  if (os != last) {
    last = os;
    Serial.print(F("os ")); Serial.print(os); Serial.print(F(" at ")); Serial.println(temp(), 3);
  }
  if (millis() - t0 > 2500) {
    put8(0x01, 0x02);                                     // interrupt mode
    Serial.println(F("interrupt mode"));
    while (1) {
      if (!digitalRead(2)) {
        Serial.print(F("int at ")); Serial.println(temp(), 3);
        Serial.print(F("after read os ")); Serial.println(digitalRead(2));
        while (1);
      }
    }
  }
}
