// LX-16A bus servo test written from the Hiwonder bus servo communication protocol (the lx16a-servo library is not
// installed): frames 55 55 ID LEN CMD params CHK on Serial1 at 115200.
uint8_t rxb[16];

static void send(uint8_t id, uint8_t cmd, const uint8_t *p, uint8_t n) {
  uint8_t f[12] = {0x55, 0x55, id, (uint8_t)(n + 3), cmd};
  uint8_t sum = id + n + 3 + cmd;
  for (uint8_t i = 0; i < n; i++) { f[5 + i] = p[i]; sum += p[i]; }
  f[5 + n] = ~sum;
  while (Serial1.available()) Serial1.read();
  Serial1.write(f, 6 + n);
  Serial1.flush();
}
// read a reply frame: returns its parameter count or -1
static int reply(uint8_t cmd) {
  unsigned long t = millis();
  uint8_t n = 0;
  while (millis() - t < 20) {
    if (!Serial1.available()) continue;
    uint8_t b = Serial1.read();
    if (n < 2 && b != 0x55) { n = 0; continue; }
    rxb[n++] = b;
    if (n >= 4 && n == rxb[3] + 3) {
      uint8_t sum = 0;
      for (uint8_t i = 2; i < n - 1; i++) sum += rxb[i];
      if ((uint8_t)~sum != rxb[n - 1] || rxb[4] != cmd) return -1;
      return rxb[3] - 3;
    }
    if (n >= sizeof(rxb)) return -1;
  }
  return -1;
}
static int16_t read16(uint8_t id, uint8_t cmd) {
  send(id, cmd, 0, 0);
  if (reply(cmd) < 2) return -9999;
  return (int16_t)(rxb[5] | rxb[6] << 8);
}
static int read8(uint8_t id, uint8_t cmd) {
  send(id, cmd, 0, 0);
  if (reply(cmd) < 1) return -1;
  return rxb[5];
}
static void move(uint8_t id, uint16_t pos, uint16_t ms) {
  uint8_t p[4] = {(uint8_t)pos, (uint8_t)(pos >> 8), (uint8_t)ms, (uint8_t)(ms >> 8)};
  send(id, 1, p, 4);
}
static void show(const char *n, long v) { Serial.print(n); Serial.print('='); Serial.println(v); }

void setup() {
  Serial.begin(115200);
  Serial1.begin(115200);
  delay(5);
  show("pos1", read16(1, 28));
  show("vin1", read16(1, 27));
  show("temp1", read8(1, 26));
  show("load1", read8(1, 32));
  send(0xFE, 14, 0, 0);                        // ID_READ by broadcast: the only broadcast that answers
  reply(14);                                   // two servos answer: the first one is read
  show("id-bc", rxb[5]);
  // move servo 1 to 800 in 1000 ms; halfway it is near 650
  move(1, 800, 1000);
  delay(500);
  int16_t half = read16(1, 28);
  show("pos1-half", half);
  show("half-ok", half >= 645 && half <= 655);   // uniform speed: 300 units in 1 s, sampled 0.5 s (+ frame times)
  delay(600);
  show("pos1-end", read16(1, 28));
  show("load1-after", read8(1, 32));
  // angle offset adjust +20 on servo 2: the commanded frame does not change
  uint8_t off = 20;
  send(2, 17, &off, 1);
  show("off2", (int8_t)read8(2, 19));
  show("pos2", read16(2, 28));
  // angle limits 100..900, then a move beyond them is clamped
  uint8_t lim[4] = {100, 0, 0x84, 0x03};
  send(2, 20, lim, 4);
  send(2, 21, 0, 0); reply(21);
  show("lim2", (long)(rxb[5] | rxb[6] << 8) * 10000L + (rxb[7] | rxb[8] << 8));
  move(2, 1000, 0);
  delay(800);
  show("pos2-clamped", read16(2, 28));
  // change ID 2 to 5
  uint8_t nid = 5;
  send(2, 13, &nid, 1);
  show("id5", read8(5, 14));
  show("pos-old-id", read16(2, 28));
  // motor mode on servo 1, speed 100: then back to servo mode, stop
  uint8_t mm[4] = {1, 0, 100, 0};
  send(1, 29, mm, 4);
  send(1, 30, 0, 0); reply(30);
  show("mode1", rxb[5] * 10000L + (int16_t)(rxb[7] | rxb[8] << 8));
  // LED off, unload
  uint8_t one = 1;
  send(1, 33, &one, 1);
  show("led1", read8(1, 34));
  uint8_t zero = 0;
  send(1, 31, &zero, 1);
  show("load1-off", read8(1, 32));
  // a frame with a bad checksum is ignored
  uint8_t bad[] = {0x55, 0x55, 1, 3, 28, 0};
  Serial1.write(bad, 6);
  show("bad", reply(28));
  Serial.println("LX16A-DONE");
}

void loop() {
}
