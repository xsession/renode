// Grove HM3301 at 0x40 as Seeed's library talks to it (no library installed): 0x88 selects I2C, then 29 bytes with
// their checksum every second; the atmospheric PM1.0, PM2.5, PM10 and the CF=1 ones.
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <Wire.h>

const uint8_t ADDR = 0x40;

void setup() {
  Serial.begin(115200);
  Wire.begin();
  Wire.beginTransmission(ADDR); Wire.write(0x88);
  Serial.print(F("select ")); Serial.println(Wire.endTransmission());
}

void loop() {
  static uint8_t n = 0;
  delay(1100);
  uint8_t d[29], sum = 0;
  Wire.requestFrom(ADDR, (uint8_t)29);
  for (uint8_t i = 0; i < 29; i++) d[i] = Wire.read();
  for (uint8_t i = 0; i < 28; i++) sum += d[i];
  Serial.println(sum == d[28] ? F("checksum ok") : F("checksum bad"));
  Serial.print(F("CF1 PM1.0 ")); Serial.print(d[4] << 8 | d[5]); Serial.print(F(" PM2.5 ")); Serial.print(d[6] << 8 | d[7]);
  Serial.print(F(" PM10 ")); Serial.println(d[8] << 8 | d[9]);
  Serial.print(F("ATM PM1.0 ")); Serial.print(d[10] << 8 | d[11]); Serial.print(F(" PM2.5 ")); Serial.print(d[12] << 8 | d[13]);
  Serial.print(F(" PM10 ")); Serial.println(d[14] << 8 | d[15]);
  if (++n == 2) while (1);
}
