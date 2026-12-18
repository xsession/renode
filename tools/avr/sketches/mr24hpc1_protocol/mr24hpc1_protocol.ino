// Seeed MR24HPC1 (24 GHz human static presence lite) on a Mega's Serial1 at 115200, own sketch written from the frame
// format as Seeed's humanstaticLite library and ESPHome's seeed_mr24hpc1 use it (the library is not installed):
// 53 59, control, command, length (big-endian), data, sum, 54 43; queries are the command word | 0x80 with data 0x0F.
// Copyright (c) 2026 embeddyn contributors. MIT License.
byte d[40];
int dlen;

void sendFrame(byte ctl, byte cmd, const byte *data, int len, bool badSum = false) {
  byte h[] = { 0x53, 0x59, ctl, cmd, (byte)(len >> 8), (byte)len };
  byte sum = 0;
  for (byte b : h) sum += b;
  for (int i = 0; i < len; i++) sum += data[i];
  if (badSum) sum++;
  Serial1.write(h, 6);
  Serial1.write(data, len);
  Serial1.write(sum);
  Serial1.write(0x54);
  Serial1.write(0x43);
}

// reads frames until one with this control/command word arrives (data in d, length in dlen); false on timeout
bool waitFor(byte ctl, byte cmd, unsigned long ms) {
  unsigned long t = millis();
  byte f[48];
  int n = 0;
  while (millis() - t < ms) {
    if (!Serial1.available()) continue;
    byte c = Serial1.read();
    if (n == 0 && c != 0x53) continue;
    if (n == 1 && c != 0x59) { n = (c == 0x53); continue; }
    f[n++] = c;
    if (n < 6) continue;
    int len = (f[4] << 8) | f[5];
    if (len > 38) { n = 0; continue; }
    if (n < 9 + len) continue;
    n = 0;
    byte sum = 0;
    for (int i = 0; i < 6 + len; i++) sum += f[i];
    if (f[6 + len] != sum || f[7 + len] != 0x54 || f[8 + len] != 0x43) { Serial.println(F("bad frame")); continue; }
    if (f[2] != ctl || f[3] != cmd) continue;
    dlen = len;
    memcpy(d, f + 6, len);
    return true;
  }
  return false;
}

bool query(byte ctl, byte cmd) {
  byte q = 0x0F;
  while (Serial1.available()) Serial1.read();
  sendFrame(ctl, cmd, &q, 1);
  return waitFor(ctl, cmd, 200);
}

void show(const char *name, bool ok) {
  Serial.print(name);
  Serial.print('=');
  if (!ok) { Serial.println(F("none")); return; }
  Serial.print(d[0]);
  Serial.print(F(" s1=")); Serial.print(digitalRead(22));
  Serial.print(F(" s2=")); Serial.println(digitalRead(23));
}

float half(byte raw) { return raw * 0.5; }
float speedOf(byte raw) { return (raw - 10) * 0.5; }   // ESPHome's decoding

void setup() {
  Serial.begin(115200);
  Serial1.begin(115200);
  show("init", waitFor(0x05, 0x01, 1500));
  show("presence", waitFor(0x80, 0x01, 100));
  show("motion", waitFor(0x80, 0x02, 100));
  show("heartbeat", query(0x01, 0x01));
  if (query(0x02, 0xA4)) { d[dlen] = 0; Serial.print(F("firmware=")); Serial.println((char *)d); }
  byte v = 3;
  sendFrame(0x05, 0x07, &v, 1);
  show("scene", waitFor(0x05, 0x07, 200));
  show("scene-q", query(0x05, 0x87));
  show("sens-q", query(0x05, 0x88));
  while (Serial1.available()) Serial1.read();
  byte q = 0x0F;
  sendFrame(0x80, 0x81, &q, 1, true);
  show("badsum", waitFor(0x80, 0x81, 200));
  // someone walks in at 1.0 s
  show("presence", waitFor(0x80, 0x01, 1500));
  show("motion", waitFor(0x80, 0x02, 100));
  show("body", waitFor(0x80, 0x03, 1200));
  v = 1;
  sendFrame(0x08, 0x00, &v, 1);
  show("underlying", waitFor(0x08, 0x00, 200));
  if (waitFor(0x08, 0x01, 1000)) {
    Serial.print(F("u static=")); Serial.print(d[0]);
    Serial.print(F(" sd=")); Serial.print(half(d[1]), 1);
    Serial.print(F(" move=")); Serial.print(d[2]);
    Serial.print(F(" md=")); Serial.print(half(d[3]), 1);
    Serial.print(F(" speed=")); Serial.println(speedOf(d[4]), 1);
  }
  show("q-presence", query(0x80, 0x81));
  if (query(0x08, 0x84)) { Serial.print(F("q-md=")); Serial.println(half(d[0]), 1); }
  // gone at 3.0 s
  show("presence", waitFor(0x80, 0x01, 2000));
  show("motion", waitFor(0x80, 0x02, 100));
  Serial.println(F("MR24HPC1 done"));
}

void loop() {}
