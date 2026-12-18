// HLK-LD2420 on a Mega's Serial1 at 115200, without a library: the simple-mode text lines, the configuration commands
// (FD FC FB FA framing), then energy-mode frames (F4 F3 F2 F1, length, presence, distance, 16 gate energies, F8 F7 F6 F5).
// OT2 on D22.
// Copyright (c) 2026 embeddyn contributors. MIT License.
byte buf[80];

int command(unsigned int word, const byte *value, int len) {
  byte head[] = { 0xFD, 0xFC, 0xFB, 0xFA, (byte)(len + 2), 0, (byte)word, (byte)(word >> 8) };
  while (Serial1.available()) Serial1.read();
  Serial1.write(head, 8);
  if (len) Serial1.write(value, len);
  Serial1.write((const byte[]){ 0x04, 0x03, 0x02, 0x01 }, 4);
  unsigned long t = millis();
  int n = 0, size = 0;
  byte hdr[6];
  while (millis() - t < 300) {
    if (!Serial1.available()) continue;
    byte c = Serial1.read();
    if (n < 4) { if (c == (byte[]){0xFD, 0xFC, 0xFB, 0xFA}[n]) hdr[n++] = c; else n = (c == 0xFD); continue; }
    if (n < 6) { hdr[n++] = c; size = hdr[4] | (hdr[5] << 8); continue; }
    if (n - 6 < size && n - 6 < (int)sizeof(buf)) buf[n - 6] = c;
    n++;
    if (n == 6 + size + 4) break;
  }
  if (n < 10 + size || size < 4 || buf[0] != (byte)word || buf[1] != ((word >> 8) | 1)) return -1;
  return size - 4;
}

unsigned long le32(int i) { return (unsigned long)buf[i] | ((unsigned long)buf[i + 1] << 8) | ((unsigned long)buf[i + 2] << 16) | ((unsigned long)buf[i + 3] << 24); }

void setup() {
  Serial.begin(115200);
  Serial1.begin(115200);
  pinMode(22, INPUT);
  // simple mode: print each line that differs from the one before, for 1.5 s
  char line[32], last[32] = "";
  int pos = 0;
  unsigned long t = millis();
  while (millis() - t < 1500) {
    if (!Serial1.available()) continue;
    char c = Serial1.read();
    if (c == '\n') {
      line[pos] = 0;
      if (pos && line[pos - 1] == '\r') line[pos - 1] = 0;
      if (strcmp(line, last)) { Serial.print(F("line ")); Serial.print(line); Serial.print(F(" ot2=")); Serial.println(digitalRead(22)); strcpy(last, line); }
      pos = 0;
    } else if (pos < 31) line[pos++] = c;
  }
  int n = command(0x00FF, (const byte[]){ 2, 0 }, 2);
  Serial.print(F("enable n=")); Serial.print(n); Serial.print(F(" status=")); Serial.print(buf[2]); Serial.print(F(" proto=")); Serial.println(buf[4]);
  n = command(0x0000, NULL, 0);
  buf[6 + buf[4]] = 0;
  Serial.print(F("version ")); Serial.println((char *)buf + 6);
  n = command(0x0008, (const byte[]){ 0, 0, 1, 0, 4, 0, 0x12, 0, 0x22, 0 }, 10);
  Serial.print(F("params n=")); Serial.print(n);
  for (int i = 0; i < n / 4; i++) { Serial.print(' '); Serial.print(le32(4 + 4 * i)); }
  Serial.println();
  // hold time 1 s, gate 2 trigger threshold 6000
  n = command(0x0007, (const byte[]){ 4, 0, 1, 0, 0, 0, 0x12, 0, 0x70, 0x17, 0, 0 }, 12);
  Serial.print(F("write status=")); Serial.println(n < 0 ? -1 : buf[2]);
  n = command(0x0008, (const byte[]){ 4, 0, 0x12, 0 }, 4);
  Serial.print(F("readback ")); Serial.print(le32(4)); Serial.print(' '); Serial.println(le32(8));
  n = command(0x0012, (const byte[]){ 0, 0, 4, 0, 0, 0 }, 6);
  Serial.print(F("energy-mode status=")); Serial.println(n < 0 ? -1 : buf[2]);
  n = command(0x0013, (const byte[]){ 0, 0 }, 2);
  Serial.print(F("sysmode ")); Serial.println(buf[4], HEX);
  n = command(0x0099, NULL, 0);
  Serial.print(F("unknown status=")); Serial.println(n < 0 ? -1 : buf[2]);
  n = command(0x00FE, NULL, 0);
  Serial.print(F("end status=")); Serial.println(n < 0 ? -1 : buf[2]);
  // energy frames for 3 s: print changes
  int lastP = -1, lastD = -1;
  unsigned int lastE = 0xFFFF;
  unsigned long gone = 0;
  t = millis();
  n = 0;
  while (millis() - t < 3000) {
    if (!Serial1.available()) continue;
    byte c = Serial1.read();
    if (n < 4) { if (c == (byte[]){0xF4, 0xF3, 0xF2, 0xF1}[n]) buf[n++] = c; else n = (c == 0xF4); continue; }
    buf[n++] = c;
    if (n < 45) continue;
    n = 0;
    if (buf[4] != 0x23 || buf[41] != 0xF8 || buf[44] != 0xF5) { Serial.println(F("bad frame")); continue; }
    int p = buf[6], d = buf[7] | (buf[8] << 8);
    unsigned int e2 = buf[9 + 4] | (buf[10 + 4] << 8);
    if (e2 == 0 && lastE != 0) gone = millis();
    if (p != lastP || d != lastD || e2 != lastE) {
      Serial.print(F("energy p=")); Serial.print(p); Serial.print(F(" d=")); Serial.print(d); Serial.print(F(" g2=")); Serial.print(e2);
      Serial.print(F(" ot2=")); Serial.print(digitalRead(22));
      if (p == 0 && lastP == 1) { Serial.print(F(" held=")); Serial.print((millis() - gone + 50) / 100); }
      Serial.println();
      lastP = p; lastD = d; lastE = e2;
    }
  }
  Serial.println(F("LD2420 done"));
}

void loop() {}
