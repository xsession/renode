// PCF8591 at 0x48 from its data sheet (no PCF8591 library installed): the first byte read is the previous conversion
// (0x80 after power-on), auto-increment over the four inputs, differential mode, and the DAC output.
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <Wire.h>

const uint8_t ADDR = 0x48;

void control(uint8_t c) { Wire.beginTransmission(ADDR); Wire.write(c); Wire.endTransmission(); }

void setup() {
  Serial.begin(115200);
  Wire.begin();
  control(0x04);                                       // four inputs, auto-increment from 0
  Wire.requestFrom(ADDR, (uint8_t)5);
  Serial.print(F("first 0x")); Serial.print(Wire.read(), HEX);
  for (uint8_t i = 0; i < 4; i++) { Serial.print(' '); Serial.print(Wire.read()); }
  Serial.println();
  control(0x30);                                       // two differential inputs, channel 0: AIN0 - AIN1
  Wire.requestFrom(ADDR, (uint8_t)2);
  Wire.read();
  Serial.print(F("diff ")); Serial.println((int8_t)Wire.read());
  Wire.beginTransmission(ADDR); Wire.write(0x40); Wire.write(128); Wire.endTransmission();
  Serial.println(F("dac set"));
}

void loop() {}
