// Arduino_LSM6DS3 library test: begin (I2C on the Nano 33 IoT, SPI on the Uno WiFi Rev2), one accelerometer and one
// gyroscope reading.
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <Arduino_LSM6DS3.h>

#ifdef SELFTEST_SERIAL1
#undef Serial
#define Serial Serial1
#endif

void setup() {
  Serial.begin(115200);
  if (!IMU.begin()) {
    Serial.println(F("IMU FAIL"));
    return;
  }
  float x, y, z;
  while (!IMU.accelerationAvailable()) {}
  IMU.readAcceleration(x, y, z);
  Serial.print(F("az=")); Serial.println(z, 2);
  while (!IMU.gyroscopeAvailable()) {}
  IMU.readGyroscope(x, y, z);
  Serial.print(F("gz=")); Serial.println(z, 1);
  Serial.println(F("IMU DONE"));
}

void loop() {
}
