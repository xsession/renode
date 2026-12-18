// WitMotion WT901 over I2C at 0x50 on an Uno, own sketch reading registers as WitMotion's JY901 Arduino driver does
// (register address, repeated start, 16-bit registers low byte first, auto-increment) and writing them (address + pairs).
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <Wire.h>

void readRegs(byte reg, int16_t *v, int n) {
  Wire.beginTransmission(0x50); Wire.write(reg); Wire.endTransmission(false);
  Wire.requestFrom(0x50, n * 2);
  for (int i = 0; i < n; i++) { byte lo = Wire.read(); byte hi = Wire.read(); v[i] = (int16_t)(lo | (hi << 8)); }
}

void writeReg(byte reg, unsigned int v) {
  Wire.beginTransmission(0x50); Wire.write(reg); Wire.write((byte)v); Wire.write((byte)(v >> 8)); Wire.endTransmission();
}

void setup() {
  Serial.begin(115200);
  Wire.begin();
  int16_t a[13];
  readRegs(0x34, a, 13);   // AX..HZ, Roll, Pitch, Yaw, TEMP
  Serial.print(F("acc=")); for (int i = 0; i < 3; i++) { Serial.print(a[i] / 32768.0 * 16, 2); Serial.print(i < 2 ? "," : "\n"); }
  Serial.print(F("gyro=")); for (int i = 3; i < 6; i++) { Serial.print(a[i] / 32768.0 * 2000, 1); Serial.print(i < 5 ? "," : "\n"); }
  Serial.print(F("mag=")); for (int i = 6; i < 9; i++) { Serial.print(a[i]); Serial.print(i < 8 ? "," : "\n"); }
  Serial.print(F("angle=")); for (int i = 9; i < 12; i++) { Serial.print(a[i] / 32768.0 * 180, 1); Serial.print(i < 11 ? "," : "\n"); }
  Serial.print(F("temp=")); Serial.println(a[12] / 100.0, 2);
  int16_t r[3];
  readRegs(0x1A, r, 1);
  Serial.print(F("iicaddr=")); Serial.println(r[0], HEX);
  writeReg(0x03, 0x0009);          // locked: ignored
  readRegs(0x02, r, 3);
  Serial.print(F("locked rsw=")); Serial.print(r[0], HEX); Serial.print(F(" rrate=")); Serial.println(r[1]);
  writeReg(0x69, 0xB588);
  writeReg(0x03, 0x0009);
  readRegs(0x02, r, 3);
  Serial.print(F("unlocked rsw=")); Serial.print(r[0], HEX); Serial.print(F(" rrate=")); Serial.println(r[1]);
  delay(600);                      // roll 45 from 0.5 s
  readRegs(0x3D, r, 1);
  Serial.print(F("roll=")); Serial.println(r[0] / 32768.0 * 180, 1);
  Serial.println(F("WT901 done"));
}

void loop() {}
