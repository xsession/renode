// Grow R503 instructions beyond the AS608 set, on a Mega's Serial1 (output on Serial), from the R503 user manual
// V1.4.1: the 0x55 ready byte after power-up, ReadSysPara (capacity 200), ReadProdInfo 0x3C, CheckSensor 0x36,
// HandShake 0x40, ReadIndexTable 0x1F, Aura LED 0x35 (the manual's example frame), SoftRst 0x3D (0x55 again).
uint8_t r[64];

void sendCmd(const uint8_t *c, uint8_t n) {
  uint16_t sum = 0x01 + 0 + (n + 2);
  const uint8_t h[] = {0xEF, 0x01, 0xFF, 0xFF, 0xFF, 0xFF, 0x01, 0x00, (uint8_t)(n + 2)};
  Serial1.write(h, sizeof(h));
  for (uint8_t i = 0; i < n; i++) { Serial1.write(c[i]); sum += c[i]; }
  Serial1.write(sum >> 8); Serial1.write(sum & 0xFF);
}

// an acknowledge packet: returns the content length (r[0] = confirmation code), -1 on timeout / bad sum
int readAck(unsigned long timeout) {
  uint8_t n = 0;
  uint16_t len = 0;
  unsigned long t0 = millis();
  uint8_t hdr[9];
  while (millis() - t0 < timeout) {
    if (!Serial1.available()) continue;
    uint8_t b = Serial1.read();
    if (n == 0 && b != 0xEF) continue;
    if (n < 9) { hdr[n++] = b; if (n == 9) len = hdr[7] << 8 | hdr[8]; continue; }
    if (n - 9 < (int)sizeof(r)) r[n - 9] = b;
    n++;
    if (n == 9 + len) {
      uint16_t sum = hdr[6] + hdr[7] + hdr[8];
      for (uint16_t i = 0; i < len - 2; i++) sum += r[i];
      if ((r[len - 2] << 8 | r[len - 1]) != sum) return -1;
      return len - 2;
    }
  }
  return -1;
}

int waitByte(unsigned long timeout) {
  unsigned long t0 = millis();
  while (millis() - t0 < timeout) if (Serial1.available()) return Serial1.read();
  return -1;
}

void setup() {
  Serial.begin(115200);
  Serial1.begin(57600);
  Serial.print(F("ready-byte=")); Serial.println(waitByte(300), HEX);
  delay(100);
  const uint8_t sys[] = {0x0F};
  sendCmd(sys, 1);
  if (readAck(500) == 17) {
    Serial.print(F("sysid=")); Serial.print(r[3] << 8 | r[4]);
    Serial.print(F(" capacity=")); Serial.print(r[5] << 8 | r[6]);
    Serial.print(F(" level=")); Serial.print(r[8]);
    Serial.print(F(" packet=")); Serial.print(r[14]);
    Serial.print(F(" baud=")); Serial.println(r[16]);
  } else Serial.println(F("syspara=error"));
  const uint8_t info[] = {0x3C};
  int n = readAck(1);
  sendCmd(info, 1);
  n = readAck(500);
  if (n == 51) {
    char model[17]; memcpy(model, r + 1, 16); model[16] = 0;
    Serial.print(F("prodinfo model=")); Serial.print(model);
    Serial.print(F(" hw=")); Serial.print(r[29]); Serial.print('.'); Serial.print(r[30]);
    Serial.print(F(" sensor=")); Serial.print(r[39] << 8 | r[40]); Serial.print('x'); Serial.print(r[41] << 8 | r[42]);
    Serial.print(F(" tmpl=")); Serial.print(r[43] << 8 | r[44]); Serial.print(F(" total=")); Serial.println(r[45] << 8 | r[46]);
  } else { Serial.print(F("prodinfo=")); Serial.println(n); }
  const uint8_t chk[] = {0x36};
  sendCmd(chk, 1); n = readAck(500); Serial.print(F("checksensor=")); Serial.println(n == 1 ? r[0] : -1);
  const uint8_t hs[] = {0x40};
  sendCmd(hs, 1); n = readAck(500); Serial.print(F("handshake=")); Serial.println(n == 1 ? r[0] : -1);
  const uint8_t idx[] = {0x1F, 0x00};
  sendCmd(idx, 2); n = readAck(500);
  Serial.print(F("index=")); Serial.print(n); Serial.print(F(" byte0=")); Serial.print(r[1], HEX); Serial.print(F(" byte1=")); Serial.println(r[2], HEX);
  // the manual's Aura example: EF 01 FF FF FF FF 01 00 07 35 01 50 06 00 00 94 -> EF 01 FF FF FF FF 07 00 03 00 00 0A
  const uint8_t aura[] = {0x35, 0x01, 0x50, 0x06, 0x00};
  sendCmd(aura, 5); n = readAck(500); Serial.print(F("aura=")); Serial.println(n == 1 ? r[0] : -1);
  const uint8_t rst[] = {0x3D};
  sendCmd(rst, 1); n = readAck(500); Serial.print(F("softrst=")); Serial.print(n == 1 ? r[0] : -1);
  Serial.print(F(" ready-byte=")); Serial.println(waitByte(300), HEX);
  Serial.println(F("R503 DONE"));
}

void loop() {}
