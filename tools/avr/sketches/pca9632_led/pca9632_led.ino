// PCA9632 at 0x62 (8-pin version), own sketch from the data sheet (rev. 6): wake, individual PWM, group dimming and
// blinking. Copyright (c) 2026 embeddyn contributors. MIT License.
#include <Wire.h>
const uint8_t A = 0x62;
void w(uint8_t ctrl, const uint8_t *d, int n) { Wire.beginTransmission(A); Wire.write(ctrl); Wire.write(d, n); Wire.endTransmission(); }
uint8_t r(uint8_t reg) { Wire.beginTransmission(A); Wire.write(reg); Wire.endTransmission(false); Wire.requestFrom(A, (uint8_t)1); return Wire.read(); }
void hex(const char *k, uint8_t v) { Serial.print(k); Serial.print('='); Serial.println(v, HEX); }

void setup() {
  Serial.begin(115200);
  Wire.begin();
  hex("mode1", r(0x00)); hex("mode2", r(0x01)); hex("grppwm", r(0x06)); hex("subadr1", r(0x09)); hex("allcall", r(0x0C));
  uint8_t mode1 = 0x00; w(0x00, &mode1, 1);                        // SLEEP off
  uint8_t pwm[] = { 0x40, 0x80, 0xFF, 0x83 };   w(0xA2, pwm, 4);   // AI 101: PWM0..3
  uint8_t ledout = 0xE6;                          w(0x08, &ledout, 1); // LED0 PWM, LED1 fully on, LED2 PWM, LED3 PWM + group
  hex("pwm3", r(0x05)); hex("ledout", r(0x08));
  Serial.println(F("DIM"));
  delay(100);
  uint8_t grp[] = { 0x80, 0x17 };                 w(0xC6, grp, 2);   // AI 110: GRPPWM 50 %, GRPFREQ 1 s
  uint8_t mode2 = 0x21;                           w(0x01, &mode2, 1); // DMBLNK
  hex("grpfreq", r(0x07));
  Serial.println(F("BLINK"));
  delay(100);
  mode1 = 0x10; w(0x00, &mode1, 1);
  Serial.println(F("SLEEP"));
}

void loop() {}
