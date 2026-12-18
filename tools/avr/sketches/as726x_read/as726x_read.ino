// AS7263 or (-DAS7265X) AS7265x at 0x49 through the virtual-register interface of the AS726x/AS7265x data sheets (the
// SparkFun AS726X and AS7265x libraries are not installed): HW version, gain 16x, 36 x 2.8 ms, one-shot (bank mode 3),
// DATA_RDY, the six calibrated values (IEEE floats, high byte first) and the temperature. AS7265x: the slaves present
// in DEV_SEL and the calibrated values of each device.
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <Wire.h>

const uint8_t ADDR = 0x49;
uint8_t phys(uint8_t reg) {
  Wire.beginTransmission(ADDR); Wire.write(reg); Wire.endTransmission();
  Wire.requestFrom(ADDR, (uint8_t)1);
  return Wire.read();
}
void physWrite(uint8_t reg, uint8_t v) { Wire.beginTransmission(ADDR); Wire.write(reg); Wire.write(v); Wire.endTransmission(); }
uint8_t vread(uint8_t reg) {
  if (phys(0x00) & 0x01) phys(0x02);                  // drop a stale answer
  while (phys(0x00) & 0x02) {}
  physWrite(0x01, reg);
  while (!(phys(0x00) & 0x01)) {}
  return phys(0x02);
}
void vwrite(uint8_t reg, uint8_t v) {
  while (phys(0x00) & 0x02) {}
  physWrite(0x01, reg | 0x80);
  while (phys(0x00) & 0x02) {}
  physWrite(0x01, v);
}
float vfloat(uint8_t reg) {
  uint32_t b = 0;
  for (uint8_t i = 0; i < 4; i++) b = b << 8 | vread(reg + i);
  float f; memcpy(&f, &b, 4); return f;
}
void six(const char *label) {
  Serial.print(label);
  for (uint8_t i = 0; i < 6; i++) { Serial.print(' '); Serial.print(vfloat(0x14 + 4 * i), 2); }
  Serial.println();
}

void setup() {
  Serial.begin(115200);
  Wire.begin();
  Serial.print(F("hw 0x")); Serial.print(vread(0x00), HEX); Serial.print(F(" 0x")); Serial.println(vread(0x01), HEX);
  Serial.print(F("control 0x")); Serial.print(vread(0x04), HEX); Serial.print(F(" time ")); Serial.println(vread(0x05));
  vwrite(0x05, 36);
  vwrite(0x04, 0x2C);                                  // 16x, bank mode 3
  while (!(vread(0x04) & 0x02)) {}
  Serial.println(F("ready"));
#ifdef AS7265X
  Serial.print(F("devsel 0x")); Serial.println(vread(0x4F), HEX);
  vwrite(0x4F, 2); six("uv");
  vwrite(0x4F, 1); six("vis");
  vwrite(0x4F, 0); six("nir");
#else
  six("nir");
#endif
  Serial.print(F("temp ")); Serial.println((int8_t)vread(0x06));
}

void loop() {}
