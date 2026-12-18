// MPU-6500 / ICM-20602 / ICM-20689 from their product specifications (Adafruit_MPU6050 rejects these WHO_AM_I values):
// WHO_AM_I, reset, ±4 g and ±500 deg/s, data-ready interrupt on INT (D2, active high, latched), one sample.
// I2C at 0x68, or SPI with nCS on D10 when built with -DUSE_SPI. -DICM: the ICM's temperature (326.8 LSB/C, 0 at 25 C);
// otherwise the MPU-6500's (333.87 LSB/C, 0 at 21 C).
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <Wire.h>
#include <SPI.h>

#ifdef USE_SPI
void put8(uint8_t reg, uint8_t v) { digitalWrite(10, LOW); SPI.transfer(reg); SPI.transfer(v); digitalWrite(10, HIGH); }
void getN(uint8_t reg, uint8_t *d, uint8_t n) {
  digitalWrite(10, LOW); SPI.transfer(reg | 0x80);
  for (uint8_t i = 0; i < n; i++) d[i] = SPI.transfer(0);
  digitalWrite(10, HIGH);
}
#else
void put8(uint8_t reg, uint8_t v) { Wire.beginTransmission(0x68); Wire.write(reg); Wire.write(v); Wire.endTransmission(); }
void getN(uint8_t reg, uint8_t *d, uint8_t n) {
  Wire.beginTransmission(0x68); Wire.write(reg); Wire.endTransmission(false);
  Wire.requestFrom((uint8_t)0x68, n);
  for (uint8_t i = 0; i < n; i++) d[i] = Wire.read();
}
#endif
uint8_t get8(uint8_t reg) { uint8_t v; getN(reg, &v, 1); return v; }

void setup() {
  Serial.begin(115200);
#ifdef USE_SPI
  pinMode(10, OUTPUT); digitalWrite(10, HIGH);
  SPI.begin(); SPI.beginTransaction(SPISettings(1000000, MSBFIRST, SPI_MODE3));
#else
  Wire.begin();
#endif
  pinMode(2, INPUT);
  Serial.print(F("who 0x")); Serial.println(get8(0x75), HEX);
  Serial.print(F("pwr 0x")); Serial.println(get8(0x6B), HEX);
  put8(0x6B, 0x80);                                   // DEVICE_RESET
  delay(100);
  put8(0x6B, 0x01);                                   // PLL clock
  put8(0x1A, 0x01);                                   // DLPF 1: 1 kHz internal rate
  put8(0x19, 9);                                      // 100 Hz
  put8(0x1C, 0x08);                                   // ±4 g
  put8(0x1B, 0x08);                                   // ±500 deg/s
  put8(0x37, 0x20);                                   // INT active high, push-pull, latched until INT_STATUS is read
  put8(0x38, 0x01);                                   // RAW_RDY_EN
  unsigned long t = micros();
  while (!digitalRead(2)) {}
  Serial.print(F("int after ms ")); Serial.println((micros() - t + 500) / 1000);
  uint8_t d[14];
  getN(0x3B, d, 14);
  int16_t v[7];
  for (uint8_t i = 0; i < 7; i++) v[i] = (int16_t)(d[2 * i] << 8 | d[2 * i + 1]);
  Serial.print(F("accel ")); Serial.print(v[0] / 8192.0, 4); Serial.print(' '); Serial.print(v[1] / 8192.0, 4);
  Serial.print(' '); Serial.println(v[2] / 8192.0, 4);
#ifdef ICM
  Serial.print(F("temp ")); Serial.println(v[3] / 326.8 + 25, 2);
#else
  Serial.print(F("temp ")); Serial.println(v[3] / 333.87 + 21, 2);
#endif
  Serial.print(F("gyro ")); Serial.print(v[4] / 65.5, 2); Serial.print(' '); Serial.print(v[5] / 65.5, 2);
  Serial.print(' '); Serial.println(v[6] / 65.5, 2);
  Serial.print(F("status 0x")); Serial.println(get8(0x3A), HEX);
  Serial.print(F("pin after status ")); Serial.println(digitalRead(2));
}

void loop() {}
