// PCA9533/01 at 0x62: the data sheet's programming example (table 11) and an INPUT read-back of the blinking pin.
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <Wire.h>
const uint8_t A = 0x62;
uint8_t r(uint8_t reg) { Wire.beginTransmission(A); Wire.write(reg); Wire.endTransmission(false); Wire.requestFrom(A, (uint8_t)1); return Wire.read(); }
void hex(const char *k, uint8_t v) { Serial.print(k); Serial.print('='); Serial.println(v, HEX); }

void setup() {
  Serial.begin(115200);
  Wire.begin();
  hex("psc0", r(1)); hex("pwm0", r(2)); hex("ls0", r(5)); hex("input", r(0));
  Wire.beginTransmission(A);
  uint8_t seq[] = { 0x11, 0x97, 0x80, 0x00, 0x40, 0xE1 };
  Wire.write(seq, 6);
  Wire.endTransmission();
  Wire.beginTransmission(A); Wire.write(0x11); Wire.endTransmission(false);   // AI read from PSC0
  Wire.requestFrom(A, (uint8_t)5);
  Serial.print(F("regs="));
  while(Wire.available()) { Serial.print(Wire.read(), HEX); Serial.print(','); }
  Serial.println();
  delay(250); hex("input 250ms", r(0));      // LED2 blinking 1 s at 50 %: low (on) in the first half
  delay(500); hex("input 750ms", r(0));
  Serial.println(F("PCA9533 DONE"));
}

void loop() {}
