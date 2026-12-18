// Pololu Maestro test written from the Maestro user's guide serial command sections (the PololuMaestro library is
// not installed): baud detection, compact / Pololu / Mini SSC protocols, speed and acceleration limits, Get Position,
// Get Moving State, Get Errors.
static void target(uint8_t ch, uint16_t q) { uint8_t c[] = {0x84, ch, (uint8_t)(q & 0x7F), (uint8_t)(q >> 7)}; Serial1.write(c, 4); }
static void cmd3(uint8_t op, uint8_t ch, uint16_t v) { uint8_t c[] = {op, ch, (uint8_t)(v & 0x7F), (uint8_t)(v >> 7)}; Serial1.write(c, 4); }
static int get2(const uint8_t *c, uint8_t n) {
  while (Serial1.available()) Serial1.read();
  Serial1.write(c, n);
  unsigned long t = millis();
  while (Serial1.available() < 2) if (millis() - t > 20) return -1;
  int lo = Serial1.read();
  return lo | (Serial1.read() << 8);
}
static int position(uint8_t ch) { uint8_t c[] = {0x90, ch}; return get2(c, 2); }
static int errors() { uint8_t c[] = {0xA1}; return get2(c, 1); }
static int moving() {
  while (Serial1.available()) Serial1.read();
  Serial1.write(0x93);
  unsigned long t = millis();
  while (!Serial1.available()) if (millis() - t > 20) return -1;
  return Serial1.read();
}
static void show(const char *n, long v) { Serial.print(n); Serial.print('='); Serial.println(v); }

void setup() {
  Serial.begin(115200);
  Serial1.begin(57600);
  target(0, 6000);                     // before baud detection: ignored
  delay(30);
  show("pos-undetected", position(0)); // no answer yet (-1)
  Serial1.write(0xAA);                 // baud detection byte
  delay(2);
  show("pos-off", position(0));
  target(0, 6000);                     // 1500 us
  target(1, 4000);                     // 1000 us
  delay(100);
  show("pos0", position(0));
  // speed limit on channel 1: 40 (0.25 us / 10 ms) -> 1000 us in 1 s
  cmd3(0x87, 1, 40);
  target(1, 8000);
  delay(500);
  int p = position(1);
  show("pos1-half", p);
  show("half-ok", p >= 5900 && p <= 6100);
  show("moving", moving());
  delay(600);
  show("pos1-end", position(1));
  show("moving-end", moving());
  // limits: a target above the maximum is clipped to 2000 us
  target(0, 9000);
  delay(50);
  show("pos0-max", position(0));
  // Pololu protocol: device 12 sets channel 0 to 1200 us, device 13 is somebody else
  uint8_t pp[] = {0xAA, 12, 0x04, 0, (4800 & 0x7F), (4800 >> 7)};
  Serial1.write(pp, 6);
  uint8_t other[] = {0xAA, 13, 0x04, 0, (7000 & 0x7F), (7000 >> 7)};
  Serial1.write(other, 6);
  delay(50);
  uint8_t pg[] = {0xAA, 12, 0x10, 0};
  show("pos0-pololu", get2(pg, 4));
  // Mini SSC: 0xFF ch 254 = neutral + range
  uint8_t ssc[] = {0xFF, 0, 254};
  Serial1.write(ssc, 3);
  delay(50);
  show("pos0-ssc", position(0));
  show("errors-none", errors());
  // a channel that does not exist: protocol error (bit 4), red LED, channels go home (off)
  target(20, 6000);
  delay(30);
  show("pos0-after-error", position(0));
  show("errors", errors());
  show("errors-cleared", errors());
  // acceleration on channel 1: 1000 us -> 2000 us takes longer than with speed alone
  target(1, 4000);
  delay(1200);
  cmd3(0x89, 1, 4);
  target(1, 8000);
  delay(1050);
  show("accel-not-there", position(1) < 8000);
  Serial.println("MAESTRO-DONE");
}

void loop() {
}
