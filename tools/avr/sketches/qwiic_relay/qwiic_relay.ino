// SparkFun Qwiic Single Relay at 0x18, the commands of SparkFun's library written by hand: version, on, status,
// off, status. Copyright (c) 2026 embeddyn contributors. MIT License.
#include <Wire.h>
const uint8_t ADDR = 0x18;

int status() {
  Wire.beginTransmission(ADDR); Wire.write(0x05); Wire.endTransmission();
  Wire.requestFrom(ADDR, (uint8_t)1);
  return Wire.available() ? Wire.read() : -1;
}

void setup() {
  Serial.begin(115200);
  Wire.begin();
  Wire.beginTransmission(ADDR); Wire.write(0x04); Wire.endTransmission();
  Wire.requestFrom(ADDR, (uint8_t)2);
  int maj = Wire.read(), min = Wire.read();
  Serial.print(F("version=")); Serial.print(maj); Serial.print('.'); Serial.println(min);
  Wire.beginTransmission(ADDR); Wire.write(0x01); Serial.print(F("ack on=")); Serial.println(Wire.endTransmission());
  Serial.print(F("status on=")); Serial.println(status());
  Wire.beginTransmission(ADDR); Wire.write(0x00); Wire.endTransmission();
  Serial.print(F("status off=")); Serial.println(status());
  Wire.beginTransmission(ADDR); Wire.write(0x01); Wire.endTransmission();
  Serial.println(F("QWIIC DONE"));
}

void loop() {}
