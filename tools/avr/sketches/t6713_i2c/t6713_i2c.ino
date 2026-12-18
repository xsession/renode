// Telaire T6713 CO2 module on I2C (0x15) of an Arduino Uno, the frames and delays of the T67XX user instructions
// (and the T67XX library: write the PDU, wait 10 ms, read): 04 13 8B 00 01 gas ppm, 04 13 89 firmware, 04 13 8A status,
// 05 03 EE FF 00 / 00 00 ABC, 05 03 EC FF 00 single-point calibration, 01 03 EE ABC state, a read too early (zeros).
#include <Wire.h>

uint8_t d[5];

void cmd(uint8_t a, uint8_t b, uint8_t c, uint8_t e, uint8_t f, uint8_t n, uint16_t wait = 10) {
  Wire.beginTransmission(0x15);
  Wire.write(a); Wire.write(b); Wire.write(c); Wire.write(e); Wire.write(f);
  Wire.endTransmission();
  delay(wait);
  Wire.requestFrom(0x15, (int)n);
  for (uint8_t i = 0; i < n; i++) d[i] = Wire.available() ? Wire.read() : 0xEE;
}

uint16_t reg(uint8_t lo) { cmd(0x04, 0x13, lo, 0x00, 0x01, 4); return (uint16_t)(d[2] << 8 | d[3]); }

void hex5() { for (uint8_t i = 0; i < 5; i++) { if (d[i] < 16) Serial.print('0'); Serial.print(d[i], HEX); } Serial.println(); }

void setup() {
  Serial.begin(115200);
  Wire.begin();
  delay(100);
  cmd(0x04, 0x13, 0x8B, 0x00, 0x01, 4);
  Serial.print(F("frame=")); Serial.print(d[0]); Serial.print(' '); Serial.println(d[1]);
  Serial.print(F("ppm=")); Serial.println(((d[2] & 0x3F) << 8) | d[3]);   // as the manual's own example reads it
  Serial.print(F("firmware=")); Serial.println(reg(0x89), HEX);
  Serial.print(F("status=")); Serial.println(reg(0x8A), HEX);
  cmd(0x04, 0x13, 0x8B, 0x00, 0x01, 4, 0);
  Serial.print(F("early=")); Serial.println(d[0] | d[1] | d[2] | d[3]);
  cmd(0x05, 0x03, 0xEE, 0x00, 0x00, 5); Serial.print(F("abc-off=")); hex5();
  cmd(0x01, 0x03, 0xEE, 0x00, 0x01, 3); Serial.print(F("abc=")); Serial.println(d[2]);
  cmd(0x05, 0x03, 0xEC, 0xFF, 0x00, 5); Serial.print(F("cal-start=")); hex5();
  Serial.print(F("cal-status=")); Serial.println(reg(0x8A), HEX);
  delay(1500);
  Serial.print(F("after-cal status=")); Serial.print(reg(0x8A), HEX); Serial.print(F(" ppm=")); Serial.println(reg(0x8B));
  cmd(0x04, 0x13, 0x00, 0x00, 0x01, 2); Serial.print(F("bad-reg=")); Serial.print(d[0], HEX); Serial.print(' '); Serial.println(d[1]);
  Serial.println(F("T6713 DONE"));
}

void loop() {}
