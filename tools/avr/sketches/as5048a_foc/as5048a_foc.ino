// AS5048A on SPI (CS on D10) through the SimpleFOCDrivers AS5048A class: diagnostics, magnitude, angle, error flag.
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <SimpleFOC.h>
#include <SimpleFOCDrivers.h>
#include "encoders/as5048a/AS5048A.h"

AS5048A sensor(AS5048SPISettings, 10);

void setup() {
  Serial.begin(115200);
  sensor.init();
  AS5048Diagnostics d = sensor.readDiagnostics();
  Serial.print(F("agc ")); Serial.print(d.agc); Serial.print(F(" ocf ")); Serial.print(d.ocf);
  Serial.print(F(" cof ")); Serial.println(d.cof);
  Serial.print(F("magnitude ")); Serial.println(sensor.readMagnitude());
  Serial.print(F("angle ")); Serial.println(sensor.getCurrentAngle() * 180 / PI, 2);
  Serial.print(F("raw ")); Serial.println(sensor.readRawAngle());
  Serial.print(F("error ")); Serial.println(sensor.isErrorFlag());
}

void loop() {}
