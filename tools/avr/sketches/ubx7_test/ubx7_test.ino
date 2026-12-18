// UBX protocol 14 test for a u-blox 7 receiver (NEO-7M) on SoftwareSerial (RX D4, TX D3) of an Arduino Uno, with the
// legacy configuration messages (CFG-PRT, CFG-MSG, CFG-NMEA, CFG-GNSS) of the u-blox 7 receiver description. No UBX
// library is installed: frames are built and parsed here (B5 62, class, id, length, payload, Fletcher-8).
#include <SoftwareSerial.h>

SoftwareSerial ss(4, 3);
uint8_t cls, id;
uint16_t len;
uint8_t pl[120];

void sendUbx(uint8_t c, uint8_t i, const uint8_t *p, uint16_t n) {
  uint8_t a = 0, b = 0;
  uint8_t h[4] = {c, i, (uint8_t)n, (uint8_t)(n >> 8)};
  while (ss.available()) ss.read();
  ss.write(0xB5); ss.write(0x62);
  for (uint8_t k = 0; k < 4; k++) { ss.write(h[k]); a += h[k]; b += a; }
  for (uint16_t k = 0; k < n; k++) { ss.write(p[k]); a += p[k]; b += a; }
  ss.write(a); ss.write(b);
}

bool readUbx(uint8_t c, uint8_t i, unsigned long timeout) {
  unsigned long t0 = millis();
  uint8_t state = 0, a = 0, b = 0;
  uint16_t k = 0;
  while (millis() - t0 < timeout) {
    if (!ss.available()) continue;
    uint8_t x = ss.read();
    switch (state) {
      case 0: if (x == 0xB5) state = 1; break;
      case 1: state = x == 0x62 ? 2 : 0; break;
      case 2: cls = x; a = x; b = a; state = 3; break;
      case 3: id = x; a += x; b += a; state = 4; break;
      case 4: len = x; a += x; b += a; state = 5; break;
      case 5: len |= x << 8; a += x; b += a; k = 0; state = len > sizeof(pl) ? 0 : len ? 6 : 7; break;
      case 6: pl[k++] = x; a += x; b += a; if (k == len) state = 7; break;
      case 7: state = x == a ? 8 : 0; break;
      case 8: state = 0; if (x == b && cls == c && (i == 0xFF || id == i)) return true; break;
    }
  }
  return false;
}

int32_t i32(uint16_t o) { return (int32_t)((uint32_t)pl[o] | (uint32_t)pl[o + 1] << 8 | (uint32_t)pl[o + 2] << 16 | (uint32_t)pl[o + 3] << 24); }

// 1 = ACK-ACK, 0 = ACK-NAK, -1 = nothing
int ack(uint8_t c, uint8_t i) {
  if (!readUbx(0x05, 0xFF, 1500)) return -1;
  if (pl[0] != c || pl[1] != i) return -1;
  return id == 0x01 ? 1 : 0;
}

void cfgPrt(uint32_t baud, uint8_t outMask) {
  uint8_t p[20] = {1, 0, 0, 0, 0xD0, 0x08, 0, 0};
  for (uint8_t k = 0; k < 4; k++) p[8 + k] = baud >> (8 * k);
  p[12] = 0x07; p[14] = outMask;
  sendUbx(0x06, 0x00, p, 20);
}

void cfgGnss(bool gps, bool glo) {
  uint8_t p[4 + 16] = {0, 0, 0xFF, 2};
  p[4] = 0; p[5] = 4; p[6] = 255; p[8] = gps; p[10] = 1;    // GPS block
  p[12] = 6; p[13] = 8; p[14] = 255; p[16] = glo; p[18] = 1; // GLONASS block
  sendUbx(0x06, 0x3E, p, sizeof(p));
}

void printPvt(const __FlashStringHelper *tag) {
  sendUbx(0x01, 0x07, 0, 0);
  if (readUbx(0x01, 0x07, 1000)) {
    Serial.print(tag); Serial.print(F("len=")); Serial.print(len);
    Serial.print(F(" fixType=")); Serial.print(pl[20]);
    Serial.print(F(" numSV=")); Serial.print(pl[23]);
    Serial.print(F(" lat=")); Serial.print(i32(28));
    Serial.print(F(" lon=")); Serial.print(i32(24));
    Serial.print(F(" hMSL=")); Serial.println(i32(36));
  } else { Serial.print(tag); Serial.println(F("timeout")); }
}

void setup() {
  Serial.begin(115200);
  ss.begin(9600);
  delay(2500);

  // UBX out only on UART1 (CFG-PRT, still 9600)
  cfgPrt(9600, 1);
  Serial.print(F("prt-ack=")); Serial.println(ack(0x06, 0x00));
  delay(300);

  sendUbx(0x0A, 0x04, 0, 0);
  if (readUbx(0x0A, 0x04, 1000)) {
    Serial.print(F("sw=")); Serial.println((char *)pl);
    Serial.print(F("hw=")); Serial.println((char *)pl + 30);
    for (uint16_t o = 40; o + 30 <= len; o += 30) { Serial.print(F("ext=")); Serial.println((char *)pl + o); }
  } else Serial.println(F("monver=timeout"));

  printPvt(F("pvt "));
  sendUbx(0x01, 0x06, 0, 0);
  if (readUbx(0x01, 0x06, 1000)) { Serial.print(F("sol len=")); Serial.print(len); Serial.print(F(" gpsFix=")); Serial.print(pl[10]); Serial.print(F(" numSV=")); Serial.println(pl[47]); }
  else Serial.println(F("sol=timeout"));

  sendUbx(0x06, 0x17, 0, 0);
  if (readUbx(0x06, 0x17, 1000)) { Serial.print(F("nmea-version=")); Serial.println(pl[1], HEX); }
  else Serial.println(F("nmea=timeout"));

  // a generation 9 message (CFG-VALSET) is not known here
  uint8_t v[9] = {0, 1, 0, 0, 0x02, 0x00, 0x74, 0x10, 0};
  sendUbx(0x06, 0x8A, v, 9);
  Serial.print(F("valset=")); Serial.println(ack(0x06, 0x8A));

  // GPS and GLONASS together: refused; GLONASS alone: accepted, fix again after the restart
  cfgGnss(true, true);
  Serial.print(F("gnss-both=")); Serial.println(ack(0x06, 0x3E));
  cfgGnss(false, true);
  Serial.print(F("gnss-glo=")); Serial.println(ack(0x06, 0x3E));
  printPvt(F("glo-early "));
  delay(2500);
  printPvt(F("glo "));

  // periodic NAV-PVT (CFG-MSG 01 07 rate 1): one epoch apart
  uint8_t m[3] = {0x01, 0x07, 1};
  sendUbx(0x06, 0x01, m, 3);
  Serial.print(F("msg-ack=")); Serial.println(ack(0x06, 0x01));
  uint32_t t1 = 0, t2 = 0;
  if (readUbx(0x01, 0x07, 1500)) t1 = i32(0);
  if (readUbx(0x01, 0x07, 1500)) t2 = i32(0);
  Serial.print(F("periodic-ms=")); Serial.println((long)(t2 - t1));
  m[2] = 0;
  sendUbx(0x06, 0x01, m, 3);
  ack(0x06, 0x01);

  // 38400 bps: the ACK still comes at 9600, then the port changes
  cfgPrt(38400, 1);
  Serial.print(F("baud-ack=")); Serial.println(ack(0x06, 0x00));
  delay(400);
  ss.begin(38400);
  sendUbx(0x06, 0x00, 0, 0);
  if (readUbx(0x06, 0x00, 1000)) { Serial.print(F("prt-baud=")); Serial.println(i32(8)); }
  else Serial.println(F("prt=timeout"));
  Serial.println(F("UBX7 DONE"));
}

void loop() {}
