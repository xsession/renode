// ST25DV64KC from data sheet DS10925 (the SparkFun ST25DV64KC library is not installed): IC_REF, MEM_SIZE and UID from
// the system area (0x57), a write and read-back of user memory (0x53), the I2C password session, MB_MODE, and a
// message into the mailbox.
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <Wire.h>

void writeAt(uint8_t dev, uint16_t at, const uint8_t *d, uint8_t n) {
  Wire.beginTransmission(dev); Wire.write(at >> 8); Wire.write(at & 0xFF);
  for (uint8_t i = 0; i < n; i++) Wire.write(d[i]);
  Wire.endTransmission();
  delay(6);                                            // 5 ms per row
}
void readAt(uint8_t dev, uint16_t at, uint8_t *d, uint8_t n) {
  Wire.beginTransmission(dev); Wire.write(at >> 8); Wire.write(at & 0xFF); Wire.endTransmission(false);
  Wire.requestFrom(dev, n);
  for (uint8_t i = 0; i < n; i++) d[i] = Wire.read();
}
uint8_t read8(uint8_t dev, uint16_t at) { uint8_t v; readAt(dev, at, &v, 1); return v; }

void setup() {
  Serial.begin(115200);
  Wire.begin();
  Serial.print(F("icref 0x")); Serial.println(read8(0x57, 0x0017), HEX);
  uint8_t m[2]; readAt(0x57, 0x0014, m, 2);
  Serial.print(F("blocks ")); Serial.print((m[0] | m[1] << 8) + 1); Serial.print(F(" block size ")); Serial.println(read8(0x57, 0x0016) + 1);
  uint8_t uid[8]; readAt(0x57, 0x0018, uid, 8);
  Serial.print(F("uid"));
  for (int8_t i = 7; i >= 0; i--) { Serial.print(' '); Serial.print(uid[i], HEX); }
  Serial.println();
  const uint8_t text[] = "hello tag";
  writeAt(0x53, 0x0100, text, 9);
  char back[10] = {0}; readAt(0x53, 0x0100, (uint8_t *)back, 9);
  Serial.print(F("memory ")); Serial.println(back);
  Serial.print(F("session ")); Serial.println(read8(0x53, 0x2004));
  uint8_t mode = 1; writeAt(0x57, 0x000D, &mode, 1);   // refused: no session
  Serial.print(F("mb mode closed ")); Serial.println(read8(0x57, 0x000D));
  uint8_t pwd[17] = {0, 0, 0, 0, 0, 0, 0, 0, 0x09, 0, 0, 0, 0, 0, 0, 0, 0};
  writeAt(0x57, 0x0900, pwd, 17);
  Serial.print(F("session ")); Serial.println(read8(0x53, 0x2004));
  writeAt(0x57, 0x000D, &mode, 1);
  Serial.print(F("mb mode ")); Serial.println(read8(0x57, 0x000D));
  uint8_t on = 1; writeAt(0x53, 0x2006, &on, 1);
  const uint8_t msg[] = {0xCA, 0xFE, 0x01};
  writeAt(0x53, 0x2008, msg, 3);
  Serial.print(F("mb ctrl 0x")); Serial.print(read8(0x53, 0x2006), HEX); Serial.print(F(" len ")); Serial.println(read8(0x53, 0x2007) + 1);
}

void loop() {}
