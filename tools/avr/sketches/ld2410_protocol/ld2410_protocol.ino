// HLK-LD2410(B/C) 24 GHz presence radar: the serial protocol written from Hi-Link's "LD2410B serial communication
// protocol" (report frames F4F3F2F1 .. F8F7F6F5, command frames FDFCFBFA .. 04030201), no library.
// The radar on a Mega's Serial1 at 256000 baud, its OUT pin on D22, results on Serial.
// Copyright (c) 2026 embeddyn contributors. MIT License.
#define RADAR Serial1
const uint8_t OUT_PIN = 22;

uint8_t f[80];     // intra-frame data of the last frame
uint16_t fLen;

// reads one frame; kind 1 = report, 2 = ACK; returns 0 on timeout
uint8_t readFrame(uint16_t timeout) {
  static const uint8_t rep[4] = {0xF4, 0xF3, 0xF2, 0xF1}, cmd[4] = {0xFD, 0xFC, 0xFB, 0xFA};
  unsigned long t0 = millis();
  uint8_t h = 0, kind = 0;
  while (true) {
    if (millis() - t0 > timeout) return 0;
    if (!RADAR.available()) continue;
    uint8_t b = RADAR.read();
    if (h == 0) { kind = b == rep[0] ? 1 : b == cmd[0] ? 2 : 0; if (kind) h = 1; continue; }
    if (b != (kind == 1 ? rep : cmd)[h]) { h = 0; continue; }
    if (++h == 4) break;
  }
  uint8_t l[2];
  for (uint8_t i = 0; i < 2;) { if (millis() - t0 > timeout) return 0; if (RADAR.available()) l[i++] = RADAR.read(); }
  fLen = l[0] | (l[1] << 8);
  for (uint16_t i = 0; i < fLen + 4;) {
    if (millis() - t0 > timeout) return 0;
    if (!RADAR.available()) continue;
    uint8_t b = RADAR.read();
    if (i < sizeof(f)) f[i] = b;
    i++;
  }
  // f[fLen..fLen+3] holds the end of the frame
  bool end = kind == 1 ? (f[fLen] == 0xF8 && f[fLen + 3] == 0xF5) : (f[fLen] == 0x04 && f[fLen + 3] == 0x01);
  return end ? kind : 0;
}

uint8_t readReport(uint16_t timeout = 500) {
  unsigned long t0 = millis();
  while (millis() - t0 < timeout) {
    uint8_t k = readFrame(timeout);
    if (k == 1) return 1;
  }
  return 0;
}

void send(uint16_t word, const uint8_t *value, uint8_t n) {
  uint8_t h[8] = {0xFD, 0xFC, 0xFB, 0xFA, (uint8_t)(n + 2), 0, (uint8_t)word, (uint8_t)(word >> 8)};
  RADAR.write(h, 8);
  if (n) RADAR.write(value, n);
  uint8_t e[4] = {0x04, 0x03, 0x02, 0x01};
  RADAR.write(e, 4);
}

// command and ACK: returns the ACK status (0 ok, 1 failure), 0xFF without an ACK
uint8_t command(uint16_t word, const uint8_t *value = 0, uint8_t n = 0, uint16_t timeout = 300) {
  send(word, value, n);
  unsigned long t0 = millis();
  while (millis() - t0 < timeout) {
    uint8_t k = readFrame(timeout);
    if (k == 2 && f[0] == (uint8_t)word && f[1] == (uint8_t)((word >> 8) | 1)) return f[2];
  }
  return 0xFF;
}

uint16_t le16(uint8_t i) { return f[i] | (f[i + 1] << 8); }

void printReport(const __FlashStringHelper *what) {
  Serial.print(what);
  Serial.print(F(" type ")); Serial.print(f[0]);
  Serial.print(F(" state ")); Serial.print(f[2]);
  Serial.print(F(" move ")); Serial.print(le16(3)); Serial.print(' '); Serial.print(f[5]);
  Serial.print(F(" still ")); Serial.print(le16(6)); Serial.print(' '); Serial.print(f[8]);
  Serial.print(F(" det ")); Serial.print(le16(9));
  Serial.print(F(" out ")); Serial.println(digitalRead(OUT_PIN));
}

void param(uint8_t *p, uint16_t word, uint32_t v) {
  p[0] = word; p[1] = word >> 8; p[2] = v; p[3] = v >> 8; p[4] = v >> 16; p[5] = v >> 24;
}

void readParams() {
  uint8_t s = command(0x0061);
  Serial.print(F("params ")); Serial.print(s);
  Serial.print(F(" head ")); Serial.print(f[4], HEX);
  Serial.print(F(" max ")); Serial.print(f[5]); Serial.print(' '); Serial.print(f[6]); Serial.print(' '); Serial.print(f[7]);
  Serial.print(F(" motion"));
  for (uint8_t g = 0; g < 9; g++) { Serial.print(' '); Serial.print(f[8 + g]); }
  Serial.print(F(" rest"));
  for (uint8_t g = 0; g < 9; g++) { Serial.print(' '); Serial.print(f[17 + g]); }
  Serial.print(F(" idle ")); Serial.println(le16(26));
}

void setup() {
  Serial.begin(115200);
  pinMode(OUT_PIN, INPUT);
  RADAR.begin(256000);
  Serial.print(F("basic ")); Serial.println(readReport(1000));
  printReport(F("report"));

  Serial.print(F("noconfig ")); Serial.println(command(0x00A0));      // not in configuration mode: no ACK
  uint8_t one[2] = {0x01, 0x00};
  uint8_t s = command(0x00FF, one, 2);
  Serial.print(F("config ")); Serial.print(s);
  Serial.print(F(" proto ")); Serial.print(le16(4)); Serial.print(F(" buf ")); Serial.println(le16(6));
  s = command(0x00A0);
  Serial.print(F("fw ")); Serial.print(s); Serial.print(F(" V"));
  Serial.print(f[7], HEX); Serial.print('.'); if (f[6] < 0x10) Serial.print('0'); Serial.print(f[6], HEX); Serial.print('.');
  for (int8_t i = 11; i >= 8; i--) { if (f[i] < 0x10) Serial.print('0'); Serial.print(f[i], HEX); }
  Serial.println();
  readParams();

  uint8_t p[18];
  param(p, 0, 2); param(p + 6, 1, 3); param(p + 12, 2, 1);
  Serial.print(F("maxgates ")); Serial.println(command(0x0060, p, 18));
  param(p, 0, 9);
  Serial.print(F("maxgates bad ")); Serial.println(command(0x0060, p, 18));
  param(p, 0, 2); param(p + 6, 1, 70); param(p + 12, 2, 35);
  Serial.print(F("gatesens ")); Serial.println(command(0x0064, p, 18));
  readParams();
  s = command(0x00AB);
  Serial.print(F("resolution ")); Serial.print(s); Serial.print(' '); Serial.println(le16(4));
  s = command(0x00A5, one, 2);
  Serial.print(F("mac ")); Serial.print(s);
  for (uint8_t i = 4; i < 10; i++) { Serial.print(' '); Serial.print(f[i], HEX); }
  Serial.println();
  Serial.print(F("eng on ")); Serial.println(command(0x0062));
  Serial.print(F("end ")); Serial.println(command(0x00FE));

  // engineering report: someone standing still at 2 m (gate 2)
  readReport();
  printReport(F("eng"));
  Serial.print(F("gates max ")); Serial.print(f[11]); Serial.print(' '); Serial.print(f[12]);
  Serial.print(F(" move"));
  for (uint8_t g = 0; g < 9; g++) { Serial.print(' '); Serial.print(f[13 + g]); }
  Serial.print(F(" still"));
  for (uint8_t g = 0; g < 9; g++) { Serial.print(' '); Serial.print(f[22 + g]); }
  Serial.print(F(" light ")); Serial.print(f[31]); Serial.print(F(" outbyte ")); Serial.println(f[32]);

  // the person leaves (at 3.0 s): reported for the no-one duration (1 s), then gone
  while (millis() < 3300) readReport();
  readReport(); printReport(F("held"));
  while (millis() < 4300) readReport();
  readReport(); printReport(F("gone"));

  // 115200 baud, used after a restart; engineering mode is not kept
  command(0x00FF, one, 2);
  uint8_t idx[2] = {0x05, 0x00};
  Serial.print(F("baud ")); Serial.println(command(0x00A1, idx, 2));
  Serial.print(F("restart ")); Serial.println(command(0x00A3));
  RADAR.end();
  RADAR.begin(115200);
  Serial.print(F("after restart ")); Serial.println(readReport(1500));
  printReport(F("new"));
  Serial.println(F("LD2410 DONE"));
}

void loop() {
}
