// ISL29125 at 0x44 from data sheet FN8424.3 (the SparkFun ISL29125 library is not installed): ID, the power-up status, reset
// (which clears it), GRB at 10000 lx and 16 bits, one cycle of three conversions, the channels in lux.
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <Wire.h>

const uint8_t ADDR = 0x44;
void put8(uint8_t reg, uint8_t v) { Wire.beginTransmission(ADDR); Wire.write(reg); Wire.write(v); Wire.endTransmission(); }
void getN(uint8_t reg, uint8_t *d, uint8_t n) {
  Wire.beginTransmission(ADDR); Wire.write(reg); Wire.endTransmission(false);
  Wire.requestFrom(ADDR, n);
  for (uint8_t i = 0; i < n; i++) d[i] = Wire.read();
}
uint8_t get8(uint8_t reg) { uint8_t v; getN(reg, &v, 1); return v; }

void setup() {
  Serial.begin(115200);
  Wire.begin();
  Serial.print(F("id 0x")); Serial.println(get8(0x00), HEX);
  Serial.print(F("power-up status 0x")); Serial.println(get8(0x08), HEX);
  put8(0x00, 0x46);                                   // reset: clears STATUS too
  Serial.print(F("status 0x")); Serial.println(get8(0x08), HEX);
  put8(0x01, 0x0D);                                   // GRB, 10000 lx, 16 bits
  delay(320);
  uint8_t d[6];
  getN(0x09, d, 6);
  const char *names[] = {"green ", " red ", " blue "};
  for (uint8_t i = 0; i < 3; i++) {
    Serial.print(names[i]); Serial.print((d[2 * i] | d[2 * i + 1] << 8) * 10000.0 / 65535, 1);
  }
  Serial.println();
}

void loop() {}
