// DFRobot C4001 (SEN0610, switch on I2C) at 0x2A on an Uno; own sketch with the DFRobot_C4001 library's register
// accesses (write: address + data with a stop; read: address, repeated start, data). The library is not installed.
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <Wire.h>
const byte ADDR = 0x2A;

void wr(byte reg, const byte *d, int n) {
  Wire.beginTransmission(ADDR); Wire.write(reg); Wire.write(d, n); Wire.endTransmission();
}
void wr1(byte reg, byte v) { wr(reg, &v, 1); }
int rd(byte reg, byte *d, int n) {
  Wire.beginTransmission(ADDR); Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return -1;
  Wire.requestFrom(ADDR, (byte)n);
  int i = 0;
  while (Wire.available() && i < n) d[i++] = Wire.read();
  return i;
}
byte rd1(byte reg) { byte v = 0; rd(reg, &v, 1); return v; }
unsigned int rd16(byte reg) { byte d[2] = { 0, 0 }; rd(reg, d, 2); return d[0] | (d[1] << 8); }

void status(const char *tag) {
  byte s = rd1(0x00);
  Serial.print(tag); Serial.print(F(" work=")); Serial.print(s & 1); Serial.print(F(" mode=")); Serial.print((s >> 1) & 1);
  Serial.print(F(" init=")); Serial.println(s >> 7);
}

void setup() {
  Serial.begin(115200);
  Wire.begin();
  Wire.beginTransmission(ADDR);
  Serial.print(F("ack=")); Serial.println(Wire.endTransmission() == 0);
  status("status");
  Serial.print(F("motion=")); Serial.println(rd1(0x10) & 1);
  // setDetectionRange(50, 400, 300): min, max, trig at 0x25, then save
  byte r[6] = { 50, 0, 0x90, 0x01, 0x2C, 0x01 };
  wr(0x25, r, 6); wr1(0x02, 0x5C);
  Serial.print(F("range min=")); Serial.print(rd16(0x25)); Serial.print(F(" max=")); Serial.print(rd16(0x27));
  Serial.print(F(" trig=")); Serial.println(rd16(0x29));
  wr1(0x20, 4); wr1(0x02, 0x5C);
  Serial.print(F("sens=")); Serial.print(rd1(0x20)); Serial.print(' '); Serial.println(rd1(0x21));
  byte dl[3] = { 50, 20, 0 };   // setDelay(50, 20)
  wr(0x22, dl, 3); wr1(0x02, 0x5C);
  Serial.print(F("delay trig=")); Serial.print(rd1(0x22)); Serial.print(F(" keep=")); Serial.println(rd16(0x23));
  wr1(0x02, 0x3B);   // change mode
  delay(10);
  status("speedmode");
  byte t[7];
  rd(0x10, t, 7);
  Serial.print(F("targets n=")); Serial.print(t[0]);
  Serial.print(F(" range=")); Serial.print((int16_t)(t[1] | (t[2] << 8)));
  Serial.print(F(" speed=")); Serial.print((int16_t)(t[3] | (t[4] << 8)));
  Serial.print(F(" energy=")); Serial.println((unsigned)(t[5] | (t[6] << 8)));
  Serial.print(F("speed-bank min=")); Serial.print(rd16(0x22)); Serial.print(F(" max=")); Serial.println(rd16(0x24));
  wr1(0x01, 0x33);   // stop
  status("stopped");
  Serial.print(F("stopped n=")); Serial.println(rd1(0x10));
  wr1(0x02, 0xAA);   // restore factory settings
  wr1(0x01, 0x55);
  status("factory");
  Serial.print(F("factory min=")); Serial.print(rd16(0x25)); Serial.print(F(" max=")); Serial.println(rd16(0x27));
  Serial.println(F("C4001 done"));
}

void loop() {}
