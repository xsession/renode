// Nano 33 BLE Sense sensors through Arduino's own libraries: IMU (LSM9DS1, or BMI270/BMM150 with -DREV2), HTS221
// (or HS300x with -DREV2), LPS22HB and APDS-9960. Prints one line per reading.
// Copyright (c) 2026 embeddyn contributors. MIT License.
#ifdef REV2
#include <Arduino_BMI270_BMM150.h>
#include <Arduino_HS300x.h>
#define ENV HS300x
#else
#include <Arduino_LSM9DS1.h>
#include <Arduino_HTS221.h>
#define ENV HTS
#endif
#include <Arduino_LPS22HB.h>
#include <Arduino_APDS9960.h>

void setup() {
  Serial1.begin(115200);
  Serial1.print(F("imu=")); Serial1.println(IMU.begin() ? F("ok") : F("fail"));
  Serial1.print(F("env=")); Serial1.println(ENV.begin() ? F("ok") : F("fail"));
  Serial1.print(F("baro=")); Serial1.println(BARO.begin() ? F("ok") : F("fail"));
  Serial1.print(F("apds=")); Serial1.println(APDS.begin() ? F("ok") : F("fail"));
  delay(100);
  float x = 0, y = 0, z = 0;
  for (int i = 0; i < 100 && !IMU.accelerationAvailable(); i++) delay(5);
  IMU.readAcceleration(x, y, z);
  Serial1.print(F("accz=")); Serial1.println(z, 2);
  for (int i = 0; i < 100 && !IMU.gyroscopeAvailable(); i++) delay(5);
  IMU.readGyroscope(x, y, z);
  Serial1.print(F("gyrox=")); Serial1.println(x, 1);
  for (int i = 0; i < 100 && !IMU.magneticFieldAvailable(); i++) delay(5);
  IMU.readMagneticField(x, y, z);
  Serial1.print(F("magx=")); Serial1.println(x, 1);
  Serial1.print(F("temp=")); Serial1.println(ENV.readTemperature(), 1);
  Serial1.print(F("hum=")); Serial1.println(ENV.readHumidity(), 1);
  Serial1.print(F("press=")); Serial1.println(BARO.readPressure(), 1);
  for (int i = 0; i < 100 && !APDS.proximityAvailable(); i++) delay(5);
  Serial1.print(F("prox=")); Serial1.println(APDS.readProximity());
  int r = 0, g = 0, b = 0;
  for (int i = 0; i < 100 && !APDS.colorAvailable(); i++) delay(5);
  APDS.readColor(r, g, b);
  Serial1.print(F("color=")); Serial1.print(r); Serial1.print(','); Serial1.print(g); Serial1.print(','); Serial1.println(b);
  Serial1.println(F("LIBS DONE"));
}

void loop() {
}
