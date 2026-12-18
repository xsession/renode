// BQ27441-G1 at 0x55 as the SparkFun BQ27441 library drives it (library not installed): DEVICE_TYPE, the gauge readings,
// then setCapacity(): unseal, SET_CFGUPDATE, block 82 offset 10 with the checksum, SOFT_RESET, seal.
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <Wire.h>

const uint8_t ADDR = 0x55;

void put8(uint8_t reg, uint8_t v) { Wire.beginTransmission(ADDR); Wire.write(reg); Wire.write(v); Wire.endTransmission(); }
uint8_t get8(uint8_t reg) {
  Wire.beginTransmission(ADDR); Wire.write(reg); Wire.endTransmission(true);
  Wire.requestFrom(ADDR, (uint8_t)1);
  return Wire.read();
}
uint16_t get16(uint8_t reg) {
  Wire.beginTransmission(ADDR); Wire.write(reg); Wire.endTransmission(true);
  Wire.requestFrom(ADDR, (uint8_t)2);
  uint16_t v = Wire.read(); return v | Wire.read() << 8;
}
uint16_t control(uint16_t sub) {
  Wire.beginTransmission(ADDR); Wire.write(0x00); Wire.write(sub & 0xFF); Wire.write(sub >> 8); Wire.endTransmission();
  return get16(0x00);
}

void setup() {
  Serial.begin(115200);
  Wire.begin();
  Serial.print(F("device 0x")); Serial.println(control(0x0001), HEX);
  Serial.print(F("flags 0x")); Serial.println(get16(0x06), HEX);
  Serial.print(F("voltage ")); Serial.print(get16(0x04)); Serial.print(F(" soc ")); Serial.print(get16(0x1C));
  Serial.print(F(" current ")); Serial.print((int16_t)get16(0x10)); Serial.print(F(" temp ")); Serial.println(get16(0x02) / 10.0 - 273.15, 2);
  Serial.print(F("status 0x")); Serial.println(control(0x0000), HEX);
  control(0x8000); control(0x8000);                    // unseal
  Serial.print(F("unsealed 0x")); Serial.println(control(0x0000), HEX);
  control(0x0013);                                    // SET_CFGUPDATE
  while (!(get16(0x06) & 0x10)) {}
  Serial.println(F("config update"));
  put8(0x61, 0x00);                                   // block data control
  put8(0x3E, 82);                                     // class 82 (State)
  put8(0x3F, 0);                                      // block 0
  uint8_t old = get8(0x60);
  uint16_t capacity = 2000;
  uint8_t oldHigh = get8(0x40 + 10), oldLow = get8(0x40 + 11);
  put8(0x40 + 10, capacity >> 8);
  put8(0x40 + 11, capacity & 0xFF);
  uint8_t sum = 0;
  for (uint8_t i = 0; i < 32; i++) sum += get8(0x40 + i);
  uint8_t checksum = 255 - sum;
  Serial.print(F("old capacity ")); Serial.print(oldHigh << 8 | oldLow); Serial.print(F(" old checksum ")); Serial.println(old);
  put8(0x60, checksum);
  control(0x0042);                                    // SOFT_RESET
  while (get16(0x06) & 0x10) {}
  Serial.print(F("flags after 0x")); Serial.println(get16(0x06), HEX);
  control(0x0020);                                    // seal
  Serial.print(F("design capacity ")); Serial.println(get16(0x3C));
  Serial.print(F("remaining ")); Serial.println(get16(0x0C));
  Serial.print(F("sealed 0x")); Serial.println(control(0x0000), HEX);
}

void loop() {}
