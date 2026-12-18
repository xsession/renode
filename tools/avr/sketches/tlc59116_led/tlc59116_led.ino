// TLC59116 at 0x60 (own sketch from SLDS157E): wake (OSC = 0), PWM with auto-increment, LEDOUT, group dimming,
// IREF, error flags. Copyright (c) 2026 embeddyn contributors. MIT License.
#include <Wire.h>
const uint8_t A = 0x60;
void w(uint8_t ctrl, const uint8_t *d, int n) { Wire.beginTransmission(A); Wire.write(ctrl); Wire.write(d, n); Wire.endTransmission(); }
uint8_t r(uint8_t reg) { Wire.beginTransmission(A); Wire.write(reg); Wire.endTransmission(false); Wire.requestFrom(A, (uint8_t)1); return Wire.read(); }
void hex(const char *k, uint8_t v) { Serial.print(k); Serial.print('='); Serial.println(v, HEX); }

void setup() {
  Serial.begin(115200);
  Wire.begin();
  hex("mode1", r(0x00)); hex("iref", r(0x1C)); hex("subadr3", r(0x1A)); hex("allcall", r(0x1B));
  uint8_t m = 0x00; w(0x00, &m, 1);
  uint8_t pwm[16];
  for(int i = 0; i < 16; i++) pwm[i] = i * 16;
  w(0xA2, pwm, 16);                                   // AI 101 from PWM0
  uint8_t out[] = { 0x55, 0xAA, 0xFF, 0x00 };          // 0-3 on, 4-7 PWM, 8-11 PWM + group, 12-15 off
  w(0x94, out, 4);                                    // AI 100 from LEDOUT0
  uint8_t g = 0x40; w(0x12, &g, 1);
  hex("pwm15", r(0x11)); hex("ledout2", r(0x16));
  hex("eflag1", r(0x1D)); hex("eflag2", r(0x1E));
  uint8_t iref = 0x00; w(0x1C, &iref, 1);             // CM 0, HC 0, CC 0: CG = 1/12
  Serial.println(F("TLC59116 DONE"));
}

void loop() {
  static bool once = false;
  if(!once && millis() > 300) { once = true; hex("eflag1 open", r(0x1D)); }
}
