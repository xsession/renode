// Pololu Tic over I2C (address 14), the commands and variables of the Tic user's guide written by hand: exit safe
// start, energize, max speed 2000000 (200 steps/s), max acceleration 40000 (400 steps/s^2), target position 100; keeps
// the command timeout reset for 1.5 s, then stops sending and reads the error status.
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <Wire.h>
const uint8_t TIC = 14;

void quick(uint8_t c) { Wire.beginTransmission(TIC); Wire.write(c); Wire.endTransmission(); }
void w32(uint8_t c, long v) {
  Wire.beginTransmission(TIC); Wire.write(c);
  for(int i = 0; i < 4; i++) Wire.write((uint8_t)(v >> (8 * i)));
  Wire.endTransmission();
}
long readVar(uint8_t off, uint8_t n) {
  Wire.beginTransmission(TIC); Wire.write(0xA1); Wire.write(off); Wire.endTransmission(false);
  Wire.requestFrom(TIC, n);
  long v = 0;
  for(int i = 0; i < n; i++) v |= (long)Wire.read() << (8 * i);
  if(n == 4) return v;
  return v;
}
void p(const char *k, long v) { Serial.print(k); Serial.print('='); Serial.println(v); }

void setup() {
  Serial.begin(115200);
  Wire.begin();
  p("state start", readVar(0x00, 1));
  p("errors start", readVar(0x02, 2));
  p("maxspeed default", readVar(0x16, 4));
  p("accel default", readVar(0x1E, 4));
  quick(0x83);
  quick(0x85);
  w32(0xE6, 2000000);
  w32(0xEA, 40000);
  w32(0xE0, 100);
  p("state run", readVar(0x00, 1));
  unsigned long t0 = millis();
  while(millis() - t0 < 1500) { quick(0x8C); delay(100); }
  p("pos", readVar(0x22, 4));
  p("errors run", readVar(0x02, 2));
  delay(1200);
  p("errors timeout", readVar(0x02, 2));
  p("state timeout", readVar(0x00, 1));
  Serial.println(F("TIC DONE"));
}
void loop() {}
