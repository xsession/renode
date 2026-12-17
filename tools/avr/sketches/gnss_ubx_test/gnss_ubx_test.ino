// UBX protocol test for u-blox generation 9 receivers (NEO-M9N, ZED-F9P) on SoftwareSerial (RX D4, TX D3) of
// an Arduino Uno. No UBX library is installed, so the frames are built and parsed here from the u-blox interface
// description (sync B5 62, class, id, little-endian length, payload, Fletcher-8 checksum over class..payload).
// Prints "name=value" lines. -DGPS_BAUD=38400 (default), -DHIGH_PRECISION=1 for the ZED-F9P (NAV-HPPOSLLH).
#include <SoftwareSerial.h>

#ifndef GPS_BAUD
#define GPS_BAUD 38400
#endif

SoftwareSerial ss(4, 3);
uint8_t cls, id;
uint16_t len;
uint8_t pl[240];

void sendUbx(uint8_t c, uint8_t i, const uint8_t *p, uint16_t n) {
  uint8_t a = 0, b = 0;
  uint8_t h[4] = {c, i, (uint8_t)n, (uint8_t)(n >> 8)};
  while (ss.available()) ss.read();   // stale (possibly overflowed) input would only confuse the reply parser
  ss.write(0xB5); ss.write(0x62);
  for (uint8_t k = 0; k < 4; k++) { ss.write(h[k]); a += h[k]; b += a; }
  for (uint16_t k = 0; k < n; k++) { ss.write(p[k]); a += p[k]; b += a; }
  ss.write(a); ss.write(b);
}

// wait for a frame of class c / id i (0xFF = any id); false on timeout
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
      case 5: len |= x << 8; a += x; b += a; k = 0; state = len > sizeof(pl) ? 0 : len ? 6 : 7; break;   // no such frame: resync
      case 6: if (k < sizeof(pl)) pl[k] = x; k++; a += x; b += a; if (k == len) state = 7; break;
      case 7: state = x == a ? 8 : 0; break;
      case 8:
        state = 0;
        if (x == b && cls == c && (i == 0xFF || id == i)) return true;
        break;
    }
  }
  return false;
}

int32_t i32(uint16_t o) { return (int32_t)((uint32_t)pl[o] | (uint32_t)pl[o + 1] << 8 | (uint32_t)pl[o + 2] << 16 | (uint32_t)pl[o + 3] << 24); }

bool valset(uint32_t key, uint8_t size, uint32_t value) {
  uint8_t p[12] = {0, 1, 0, 0};   // version 0, RAM layer
  for (uint8_t k = 0; k < 4; k++) p[4 + k] = key >> (8 * k);
  for (uint8_t k = 0; k < size; k++) p[8 + k] = value >> (8 * k);
  sendUbx(0x06, 0x8A, p, 8 + size);
  return readUbx(0x05, 0xFF, 1500) && id == 0x01 && pl[0] == 0x06 && pl[1] == 0x8A;
}

void setup() {
  Serial.begin(115200);
  ss.begin(GPS_BAUD);
  delay(2500);   // past the time to first fix

  // NMEA off on UART1 (CFG-UART1OUTPROT-NMEA), so only UBX comes back; the ACK waits behind NMEA already queued, so allow 1.5 s
  Serial.print(F("valset-ack=")); Serial.println(valset(0x10740002, 1, 0));
  delay(300);
  while (ss.available()) ss.read();

  // MON-VER
  sendUbx(0x0A, 0x04, 0, 0);
  if (readUbx(0x0A, 0x04, 1000)) {
    Serial.print(F("sw=")); Serial.println((char *)pl);
    Serial.print(F("hw=")); Serial.println((char *)pl + 30);
    for (uint16_t o = 40; o + 30 <= len; o += 30) { Serial.print(F("ext=")); Serial.println((char *)pl + o); }
  } else Serial.println(F("monver=timeout"));

  // NAV-PVT poll
  sendUbx(0x01, 0x07, 0, 0);
  if (readUbx(0x01, 0x07, 1000)) {
    Serial.print(F("pvt-len=")); Serial.println(len);
    char buf[40];
    snprintf(buf, sizeof(buf), "%04u-%02u-%02u %02u:%02u", pl[4] | pl[5] << 8, pl[6], pl[7], pl[8], pl[9]);
    Serial.print(F("pvt-utc=")); Serial.println(buf);
    Serial.print(F("pvt-valid=")); Serial.println(pl[11]);
    Serial.print(F("pvt-fixType=")); Serial.println(pl[20]);
    Serial.print(F("pvt-gnssFixOK=")); Serial.println(pl[21] & 1);
    Serial.print(F("pvt-diffSoln=")); Serial.println((pl[21] >> 1) & 1);
    Serial.print(F("pvt-carrSoln=")); Serial.println(pl[21] >> 6);
    Serial.print(F("pvt-numSV=")); Serial.println(pl[23]);
    Serial.print(F("pvt-lon=")); Serial.println(i32(24));
    Serial.print(F("pvt-lat=")); Serial.println(i32(28));
    Serial.print(F("pvt-height=")); Serial.println(i32(32));
    Serial.print(F("pvt-hMSL=")); Serial.println(i32(36));
    Serial.print(F("pvt-hAcc=")); Serial.println(i32(40));
    Serial.print(F("pvt-pDOP=")); Serial.println(pl[76] | pl[77] << 8);
  } else Serial.println(F("pvt=timeout"));

  // CFG-VALGET of CFG-UART1-BAUDRATE
  uint8_t g[8] = {0, 0, 0, 0, 0x01, 0x00, 0x52, 0x40};
  sendUbx(0x06, 0x8B, g, 8);
  if (readUbx(0x06, 0x8B, 1000)) { Serial.print(F("valget-baud=")); Serial.println(i32(8)); }
  else Serial.println(F("valget=timeout"));

  // NAV-HPPOSLLH (ZED-F9P only)
  sendUbx(0x01, 0x14, 0, 0);
  if (readUbx(0x01, 0x14, 600)) {
    Serial.print(F("hp-lat=")); Serial.print(i32(12)); Serial.print(F(" hp-latHp=")); Serial.println((int8_t)pl[25]);
    Serial.print(F("hp-hAcc=")); Serial.println(i32(28));
  } else Serial.println(F("hpposllh=none"));

  // periodic NAV-PVT once per epoch (CFG-MSGOUT-UBX_NAV_PVT_UART1 = 1): count them for 2.5 s
  Serial.print(F("msgout-ack=")); Serial.println(valset(0x20910007, 1, 1));
  // two in a row: one epoch (1000 ms of iTOW) apart
  uint32_t itow1 = 0, itow2 = 0;
  if (readUbx(0x01, 0x07, 1500)) itow1 = i32(0);
  if (readUbx(0x01, 0x07, 1500)) itow2 = i32(0);
  Serial.print(F("periodic-pvt-ms=")); Serial.println((long)(itow2 - itow1));
  Serial.println(F("UBX TEST DONE"));
}

void loop() {}
