// Reads the ID register of every sensor on a Nano 33 BLE Sense's internal I2C bus (Wire1) and prints it.
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <Wire.h>

#ifdef SELFTEST_SERIAL1
#undef Serial
#define Serial Serial1
#endif

int readReg(uint8_t addr, uint8_t reg) {
  Wire1.beginTransmission(addr);
  Wire1.write(reg);
  if (Wire1.endTransmission(false) != 0) return -1;
  if (Wire1.requestFrom(addr, (uint8_t)1) != 1) return -1;
  return Wire1.read();
}

void show(const char *name, int v) {
  Serial.print(name); Serial.print('=');
  if (v < 0) Serial.println(F("none")); else Serial.println(v, HEX);
}

void setup() {
  Serial.begin(115200);
  Wire1.begin();
  show("lsm9ds1", readReg(0x6B, 0x0F));
  show("hts221", readReg(0x5F, 0x0F));
  show("lps22hb", readReg(0x5C, 0x0F));
  show("apds9960", readReg(0x39, 0x92));
  show("bmi270", readReg(0x68, 0x00));
  Serial.println(F("PROBE DONE"));
}

void loop() {}
