// Reads an ST LSM6DS-family IMU (LSM6DSOX, LSM6DS3, LSM6DSL) at 0x6A over Wire with plain register accesses:
// WHO_AM_I, then temperature, gyroscope and accelerometer raw values after enabling both sensors at 104 Hz.
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <Wire.h>

#ifdef SELFTEST_SERIAL1
#undef Serial
#define Serial Serial1
#endif

const uint8_t ADDR = 0x6A;

void writeReg(uint8_t reg, uint8_t value) {
  Wire.beginTransmission(ADDR);
  Wire.write(reg);
  Wire.write(value);
  Wire.endTransmission();
}

void readRegs(uint8_t reg, uint8_t *buf, uint8_t n) {
  Wire.beginTransmission(ADDR);
  Wire.write(reg);
  Wire.endTransmission(false);
  Wire.requestFrom(ADDR, n);
  for (uint8_t i = 0; i < n && Wire.available(); i++) buf[i] = Wire.read();
}

void setup() {
  Serial.begin(115200);
  Wire.begin();
  uint8_t who = 0;
  readRegs(0x0F, &who, 1);
  Serial.print(F("who=")); Serial.println(who, HEX);
  writeReg(0x10, 0x40);   // CTRL1_XL: 104 Hz, +-2 g
  writeReg(0x11, 0x40);   // CTRL2_G: 104 Hz, 250 dps
  delay(20);
  uint8_t st = 0;
  readRegs(0x1E, &st, 1);
  Serial.print(F("status=")); Serial.println(st, HEX);
  uint8_t d[14];
  readRegs(0x20, d, 14);
  int16_t v[7];
  for (int i = 0; i < 7; i++) v[i] = (int16_t)(d[2 * i] | d[2 * i + 1] << 8);
  Serial.print(F("temp=")); Serial.println(v[0]);
  Serial.print(F("gx=")); Serial.print(v[1]); Serial.print(F(" gy=")); Serial.print(v[2]); Serial.print(F(" gz=")); Serial.println(v[3]);
  Serial.print(F("ax=")); Serial.print(v[4]); Serial.print(F(" ay=")); Serial.print(v[5]); Serial.print(F(" az=")); Serial.println(v[6]);
  Serial.println(F("IMU DONE"));
}

void loop() {}
