// LSM6DSV16X at 0x6B from data sheet DS13510 (the SparkFun LSM6DSV16X library is not installed): WHO_AM_I, software reset,
// BDU and auto-increment, 120 Hz high-performance, ±4 g and ±500 deg/s, accelerometer data-ready on INT1 (D2), one sample.
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <Wire.h>

const uint8_t ADDR = 0x6B;
void put8(uint8_t reg, uint8_t v) { Wire.beginTransmission(ADDR); Wire.write(reg); Wire.write(v); Wire.endTransmission(); }
void getN(uint8_t reg, uint8_t *d, uint8_t n) {
  Wire.beginTransmission(ADDR); Wire.write(reg); Wire.endTransmission(false);
  Wire.requestFrom(ADDR, n);
  for (uint8_t i = 0; i < n; i++) d[i] = Wire.read();
}
uint8_t get8(uint8_t reg) { uint8_t v; getN(reg, &v, 1); return v; }

void setup() {
  Serial.begin(115200);
  Wire.begin();
  pinMode(2, INPUT);
  Serial.print(F("who 0x")); Serial.println(get8(0x0F), HEX);
  Serial.print(F("ctrl3 0x")); Serial.println(get8(0x12), HEX);
  put8(0x12, 0x01);                                   // SW_RESET
  while (get8(0x12) & 0x01) {}
  put8(0x12, 0x44);                                   // BDU, IF_INC
  put8(0x17, 0x01);                                   // ±4 g
  put8(0x15, 0x02);                                   // ±500 deg/s
  put8(0x0D, 0x01);                                   // INT1_DRDY_XL
  put8(0x10, 0x06);                                   // accelerometer 120 Hz
  put8(0x11, 0x06);                                   // gyroscope 120 Hz
  while (!digitalRead(2)) {}
  Serial.println(F("drdy"));
  delay(10);
  Serial.print(F("status 0x")); Serial.println(get8(0x1E) & 0x03, HEX);
  uint8_t d[14];
  getN(0x20, d, 14);
  int16_t v[7];
  for (uint8_t i = 0; i < 7; i++) v[i] = (int16_t)(d[2 * i + 1] << 8 | d[2 * i]);
  Serial.print(F("temp ")); Serial.println(v[0] / 256.0 + 25, 2);
  Serial.print(F("gyro ")); Serial.print(v[1] * 0.0175, 2); Serial.print(' '); Serial.print(v[2] * 0.0175, 2);
  Serial.print(' '); Serial.println(v[3] * 0.0175, 2);
  Serial.print(F("accel ")); Serial.print(v[4] * 0.000122, 3); Serial.print(' '); Serial.print(v[5] * 0.000122, 3);
  Serial.print(' '); Serial.println(v[6] * 0.000122, 3);
}

void loop() {}
