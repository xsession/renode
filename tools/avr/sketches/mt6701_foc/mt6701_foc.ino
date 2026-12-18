// MT6701 over SSI (CS on D10, SPI mode 2) through SimpleFOCDrivers' MagneticSensorMT6701SSI, as a SimpleFOC sensor.
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <SimpleFOC.h>
#include <SimpleFOCDrivers.h>
#include "encoders/mt6701/MagneticSensorMT6701SSI.h"

MagneticSensorMT6701SSI sensor(10);

void setup() {
  Serial.begin(115200);
  sensor.init();
}

void loop() {
  sensor.update();
  Serial.print(F("angle ")); Serial.println(sensor.getMechanicalAngle() * 180 / PI, 2);
  delay(200);
}
