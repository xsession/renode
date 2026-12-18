// VEML6030 at 0x48 from its data sheet (rev 1.8; the SparkFun VEML6030 library is not installed): ID, gain x2 and 100 ms
// (0.0336 lx per count), high threshold 2000 counts with INT (D2, active low), one reading and the interrupt status.
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <Wire.h>

const uint8_t ADDR = 0x48;
void put16(uint8_t reg, uint16_t v) { Wire.beginTransmission(ADDR); Wire.write(reg); Wire.write(v & 0xFF); Wire.write(v >> 8); Wire.endTransmission(); }
uint16_t get16(uint8_t reg) {
  Wire.beginTransmission(ADDR); Wire.write(reg); Wire.endTransmission(false);
  Wire.requestFrom(ADDR, (uint8_t)2);
  uint16_t v = Wire.read(); return v | Wire.read() << 8;
}

void setup() {
  Serial.begin(115200);
  Wire.begin();
  pinMode(2, INPUT_PULLUP);
  Serial.print(F("id 0x")); Serial.println(get16(0x07), HEX);
  Serial.print(F("conf 0x")); Serial.println(get16(0x00), HEX);
  put16(0x01, 2000);                                  // ALS_WH
  put16(0x02, 0);                                     // ALS_WL
  put16(0x00, 0x0802);                                // gain x2, 100 ms, one reading, INT_EN, on
  delay(120);
  Serial.print(F("lux ")); Serial.println(get16(0x04) * 0.0336, 2);
  Serial.print(F("pin ")); Serial.println(digitalRead(2));
  Serial.print(F("int 0x")); Serial.println(get16(0x06), HEX);
}

void loop() {}
