// AS608 / R307 / ZFM-20 fingerprint module: the Synochip packet protocol written from the ZFM-20 user manual
// (EF01 header, address, PID, length, checksum), no library. Enrolls a finger in two images, stores it, searches,
// matches, moves a template up and down, deletes, reads the system parameters and drives the LED.
// Default: the module on Serial1 of a Mega, results on Serial. -DFP_SOFT=1: SoftwareSerial on D2 (RX) / D3 (TX).
// Copyright (c) 2026 embeddyn contributors. MIT License.
#if FP_SOFT
#include <SoftwareSerial.h>
SoftwareSerial fpSerial(2, 3);
#define FP fpSerial
#else
#define FP Serial1
#endif

uint32_t addr = 0xFFFFFFFF;
uint8_t ack[160];     // content of the last acknowledge packet (ack[0] = confirmation code)
uint16_t ackLen;

void sendPacket(uint8_t pid, const uint8_t *content, uint16_t n) {
  uint16_t len = n + 2;
  uint8_t head[9] = {0xEF, 0x01, (uint8_t)(addr >> 24), (uint8_t)(addr >> 16), (uint8_t)(addr >> 8), (uint8_t)addr,
                     pid, (uint8_t)(len >> 8), (uint8_t)len};
  uint16_t sum = pid + (len >> 8) + (len & 0xFF);
  FP.write(head, 9);
  for (uint16_t i = 0; i < n; i++) { FP.write(content[i]); sum += content[i]; }
  FP.write((uint8_t)(sum >> 8));
  FP.write((uint8_t)sum);
}

// reads one packet; returns its PID, 0 on timeout, 0xFE on a bad packet; content in buf (max cap bytes)
uint8_t readPacket(uint8_t *buf, uint16_t cap, uint16_t *n, uint16_t timeout = 1000) {
  uint8_t h[9];
  uint16_t got = 0;
  unsigned long t0 = millis();
  while (got < 9) {
    if (millis() - t0 > timeout) return 0;
    if (!FP.available()) continue;
    uint8_t b = FP.read();
    if (got == 0 && b != 0xEF) continue;
    if (got == 1 && b != 0x01) { got = 0; continue; }
    h[got++] = b;
  }
  uint16_t len = ((uint16_t)h[7] << 8) | h[8];
  uint16_t sum = h[6] + h[7] + h[8];
  uint16_t i = 0;
  uint8_t c1 = 0, c2 = 0;
  while (i < len) {
    if (millis() - t0 > timeout) return 0;
    if (!FP.available()) continue;
    uint8_t b = FP.read();
    if (i < len - 2) { if (i < cap) buf[i] = b; sum += b; }
    else if (i == len - 2) c1 = b;
    else c2 = b;
    i++;
  }
  *n = len - 2;
  if ((((uint16_t)c1 << 8) | c2) != sum) return 0xFE;
  return h[6];
}

// one command, returns the confirmation code (0xFF: no answer)
uint8_t cmd(const uint8_t *c, uint16_t n, uint16_t timeout = 1000) {
  sendPacket(0x01, c, n);
  uint8_t pid = readPacket(ack, sizeof(ack), &ackLen, timeout);
  if (pid != 0x07) return 0xFF;
  return ack[0];
}

uint8_t cmd1(uint8_t code) { return cmd(&code, 1); }
uint16_t w(uint8_t i) { return ((uint16_t)ack[i] << 8) | ack[i + 1]; }

void show(const __FlashStringHelper *what, uint8_t code) {
  Serial.print(what); Serial.print(F(": ")); Serial.println(code);
}

uint8_t waitFinger(bool present) {      // polls GenImg until a finger is (or is no longer) on the window
  for (int i = 0; i < 100; i++) {
    uint8_t r = cmd1(0x01);
    if (present && r == 0) return 0;
    if (!present && r == 2) return 2;
    delay(20);
  }
  return 0xEE;
}

uint8_t img2tz(uint8_t slot) { uint8_t c[2] = {0x02, slot}; return cmd(c, 2); }
uint8_t store(uint8_t slot, uint16_t page) { uint8_t c[4] = {0x06, slot, (uint8_t)(page >> 8), (uint8_t)page}; return cmd(c, 4); }
uint8_t load(uint8_t slot, uint16_t page) { uint8_t c[4] = {0x07, slot, (uint8_t)(page >> 8), (uint8_t)page}; return cmd(c, 4); }
uint8_t search(uint8_t slot) { uint8_t c[6] = {0x04, slot, 0, 0, 0, 162}; return cmd(c, 6); }
uint8_t count() { return cmd1(0x1D); }

void searchReport(const __FlashStringHelper *what) {
  uint8_t r = search(1);
  Serial.print(what); Serial.print(F(": code ")); Serial.print(r);
  Serial.print(F(" page ")); Serial.print(w(1)); Serial.print(F(" score ")); Serial.println(w(3));
}

void setup() {
  Serial.begin(115200);
  FP.begin(57600);
  delay(600);                       // the module initialises for about 0.5 s
  uint8_t pw[5] = {0x13, 0, 0, 0, 0};
  show(F("verify"), cmd(pw, 5));
  uint8_t pw2[5] = {0x13, 0, 0, 0, 1};
  show(F("wrong password"), cmd(pw2, 5));
  uint8_t r = cmd1(0x0F);
  Serial.print(F("params ")); Serial.print(r);
  Serial.print(F(" id ")); Serial.print(w(3));
  Serial.print(F(" capacity ")); Serial.print(w(5));
  Serial.print(F(" level ")); Serial.print(w(7));
  Serial.print(F(" packet ")); Serial.print(w(13));
  Serial.print(F(" baud ")); Serial.println((uint32_t)w(15) * 9600);
  show(F("empty"), cmd1(0x0D));
  r = count(); Serial.print(F("templates ")); Serial.println(w(1));
  show(F("no finger"), cmd1(0x01));
  show(F("img2tz without image"), img2tz(1));

  // enrolment: two images of the same finger
  show(F("finger1"), waitFinger(true));
  show(F("tz1"), img2tz(1));
  show(F("removed"), waitFinger(false));
  show(F("finger2"), waitFinger(true));
  show(F("tz2"), img2tz(2));
  show(F("model"), cmd1(0x05));
  show(F("store5"), store(1, 5));
  show(F("store beyond"), store(1, 500));
  r = count(); Serial.print(F("templates ")); Serial.println(w(1));

  // identification
  waitFinger(false);
  waitFinger(true);
  img2tz(1);
  searchReport(F("search same"));
  waitFinger(false);
  waitFinger(true);               // another finger now
  img2tz(1);
  searchReport(F("search other"));
  // a different finger in buffer 1 and the stored one in buffer 2: no model, no match
  show(F("load5"), load(2, 5));
  show(F("load empty"), load(2, 6));
  show(F("model mismatch"), cmd1(0x05));
  r = cmd1(0x03); Serial.print(F("match other ")); Serial.print(r); Serial.print(F(" score ")); Serial.println(w(1));
  load(1, 5);
  r = cmd1(0x03); Serial.print(F("match same ")); Serial.print(r); Serial.print(F(" score ")); Serial.println(w(1));

  // template upload (UpChar) and download (DownChar) to another page
  uint8_t up[2] = {0x08, 1};
  r = cmd(up, 2);
  uint16_t total = 0, n;
  uint8_t pid, packets = 0;
  static uint8_t tpl[512];
  static uint8_t buf[260];
  do {
    pid = readPacket(buf, sizeof(buf), &n);
    if (pid == 0x02 || pid == 0x08) {
      for (uint16_t i = 0; i < n && total + i < 512; i++) tpl[total + i] = buf[i];
      total += n; packets++;
    }
  } while (pid == 0x02);
  Serial.print(F("upchar ")); Serial.print(r); Serial.print(F(" bytes ")); Serial.print(total);
  Serial.print(F(" packets ")); Serial.println(packets);
  uint8_t down[2] = {0x09, 2};
  show(F("downchar"), cmd(down, 2));
  for (uint16_t i = 0; i < 512; i += 128) sendPacket(i + 128 >= 512 ? 0x08 : 0x02, tpl + i, 128);
  delay(50);
  show(F("store9"), store(2, 9));
  uint8_t del[5] = {0x0C, 0, 5, 0, 1};
  show(F("delete5"), cmd(del, 5));
  searchReport(F("search moved"));     // buffer 1 still holds the enrolled finger
  r = count(); Serial.print(F("templates ")); Serial.println(w(1));

  // LED, a bad checksum, a packet for another address
  show(F("led on"), cmd1(0x50));
  show(F("led off"), cmd1(0x51));
  uint8_t aura[5] = {0x35, 0x01, 0x80, 0x02, 0x00};
  show(F("aura"), cmd(aura, 5));
  uint8_t bad[12] = {0xEF, 0x01, 0xFF, 0xFF, 0xFF, 0xFF, 0x01, 0x00, 0x03, 0x1D, 0x00, 0x22};
  FP.write(bad, 12);
  pid = readPacket(ack, sizeof(ack), &ackLen);
  Serial.print(F("bad checksum ")); Serial.println(ack[0]);
  addr = 0x12345678;
  show(F("other address"), cmd1(0x1D));
  addr = 0xFFFFFFFF;
  show(F("empty again"), cmd1(0x0D));
  r = count(); Serial.print(F("templates ")); Serial.println(w(1));
  Serial.println(F("AS608 DONE"));
}

void loop() {
}
