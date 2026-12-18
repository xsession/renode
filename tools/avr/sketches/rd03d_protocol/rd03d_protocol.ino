// Ai-Thinker RD-03D on a Mega's Serial1 at 256000, own sketch written from the protocol as ESPHome's rd03d and the
// Arduino_RD-03D library use it (that library is ESP32-only and not installed): report frames AA FF 03 00, 3 x 8 bytes,
// 55 CC (sign-and-magnitude), the tracking-mode commands sent alone (FD FC FB FA, 02 00, 80|90 00, 04 03 02 01) and
// answered, other commands only inside configuration mode.
// Copyright (c) 2026 embeddyn contributors. MIT License.
byte buf[64];

int sm16(const byte *p) {  // bit 15 set: positive
  int m = (p[0] | (p[1] << 8)) & 0x7FFF;
  return (p[1] & 0x80) ? m : -m;
}

// waits for a report frame (up to 500 ms) and prints it
void report(const char *tag) {
  unsigned long t = millis();
  int n = 0;
  while (millis() - t < 500) {
    if (!Serial1.available()) continue;
    byte c = Serial1.read();
    if (n < 4 && c != (byte[]){0xAA, 0xFF, 0x03, 0x00}[n]) { n = (c == 0xAA); if (n) buf[0] = c; continue; }
    buf[n++] = c;
    if (n == 30) break;
  }
  if (n < 30 || buf[28] != 0x55 || buf[29] != 0xCC) { Serial.print(tag); Serial.println(F(" no report")); return; }
  Serial.print(tag);
  for (int i = 0; i < 3; i++) {
    const byte *p = buf + 4 + 8 * i;
    unsigned int res = p[6] | (p[7] << 8);
    Serial.print(F(" t")); Serial.print(i + 1);
    if (res == 0 && sm16(p) == 0 && sm16(p + 2) == 0) { Serial.print(F("=none")); continue; }
    Serial.print(F("=")); Serial.print(sm16(p)); Serial.print(','); Serial.print(sm16(p + 2));
    Serial.print(','); Serial.print(sm16(p + 4)); Serial.print('/'); Serial.print(res);
  }
  Serial.println();
}

// sends a command, returns the ACK's data length (-1: no ACK); ACK body in buf (buf[0..1] word, [2..3] status, data from 4)
int command(unsigned int word, const byte *value, int len) {
  byte head[] = { 0xFD, 0xFC, 0xFB, 0xFA, (byte)(len + 2), 0, (byte)word, (byte)(word >> 8) };
  while (Serial1.available()) Serial1.read();
  Serial1.write(head, 8);
  Serial1.write(value, len);
  Serial1.write((const byte[]){ 0x04, 0x03, 0x02, 0x01 }, 4);
  unsigned long t = millis();
  int n = 0, size = 0;
  byte hdr[6];
  while (millis() - t < 200) {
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

void ack(const char *name, int n) {
  Serial.print(name); Serial.print(F(" status=")); Serial.print(n < 0 ? -1 : buf[2]);
  Serial.print(F(" data="));
  for (int i = 0; i < n; i++) { Serial.print(buf[4 + i], HEX); Serial.print(i + 1 < n ? "," : ""); }
  Serial.println();
}

void setup() {
  Serial.begin(115200);
  Serial1.begin(256000);
  delay(700);
  report("default");
  ack("multi", command(0x0090, NULL, 0));
  delay(150);
  report("multi");
  ack("firmware", command(0x00A0, NULL, 0));
  ack("enable", command(0x00FF, (const byte[]){ 1, 0 }, 2));
  ack("firmware", command(0x00A0, NULL, 0));
  ack("single", command(0x0080, NULL, 0));
  ack("end", command(0x00FE, NULL, 0));
  delay(150);
  report("single");
  Serial.println(F("RD03D done"));
}

void loop() {}
