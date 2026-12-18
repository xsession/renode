// RoboClaw packet serial test written from the RoboClaw user manual (the Basicmicro RoboClaw Arduino library is not
// installed): CRC16 (0x1021), write acknowledge 0xFF, reads with CRC, duty / speed / acceleration commands, encoders.
#define ADDR 0x80
static uint16_t crc;
static void crcAdd(uint8_t b) { crc ^= (uint16_t)b << 8; for (uint8_t i = 0; i < 8; i++) crc = crc & 0x8000 ? (crc << 1) ^ 0x1021 : crc << 1; }
static void put(uint8_t b) { crcAdd(b); Serial1.write(b); }
static void put32(long v) { put(v >> 24); put(v >> 16); put(v >> 8); put(v); }
static bool ack() {
  unsigned long t = millis();
  while (!Serial1.available()) if (millis() - t > 20) return false;
  return Serial1.read() == 0xFF;
}
static void start(uint8_t cmd) { while (Serial1.available()) Serial1.read(); crc = 0; put(ADDR); put(cmd); }
static bool finish() { uint16_t c = crc; Serial1.write(c >> 8); Serial1.write(c & 0xFF); return ack(); }
static int rd() { unsigned long t = millis(); while (!Serial1.available()) if (millis() - t > 20) return -1; int b = Serial1.read(); crcAdd(b); return b; }
static bool crcOk() { uint16_t c = crc; int h = rd(), l = rd(); return h >= 0 && l >= 0 && ((h << 8) | l) == c; }
static long read32(uint8_t cmd, uint8_t *status) {
  start(cmd);
  long v = 0;
  for (uint8_t i = 0; i < 4; i++) v = (v << 8) | rd();
  *status = rd();
  return crcOk() ? v : -999999L;
}
static long read16(uint8_t cmd) {
  start(cmd);
  long v = (rd() << 8); v |= rd();
  return crcOk() ? v : -1;
}
static void show(const char *n, long v) { Serial.print(n); Serial.print('='); Serial.println(v); }

void setup() {
  Serial.begin(115200);
  Serial1.begin(38400);
  // version
  start(21);
  char ver[48]; uint8_t n = 0; int b;
  while ((b = rd()) > 0 && b != 10 && n < 47) ver[n++] = b;   // text, then 10, then 0
  ver[n] = 0;
  show("version-end", b == 10 ? rd() : -1);
  Serial.print("version="); Serial.println(ver);
  Serial.print("version-crc="); Serial.println(crcOk());
  show("battery", read16(24));
  // M1 forward at 0-127 command 64 (duty 64/127), check the acknowledge
  start(0); put(64);
  unsigned long t0 = micros();                 // the packet is complete when its CRC has gone out (2 bytes later)
  show("ack0", finish());
  // a bad CRC: no acknowledge
  start(4); put(100); Serial1.write(0x12); Serial1.write(0x34);
  show("ack-bad", ack());
  delay(1000);
  uint8_t st;
  long s1 = read32(18, &st);
  show("speed-ok", s1 >= 1505 && s1 <= 1515);    // 3000 x 64/127 = 1512 after 10 time constants
  show("dir1", st);
  unsigned long t1 = micros();
  long e1 = read32(16, &st);
  // first-order motor (time constant 0.1 s) from the duty command to the read: 1512 x (t - 0.1 x (1 - e^(-t/0.1)))
  float t = (t1 - t0) / 1e6;
  float expect = 1512.3 * (t - 0.1 * (1 - exp(-t / 0.1)));
  show("enc", e1); show("enc-expect", (long)expect);
  show("enc-ok", e1 >= expect - 3 && e1 <= expect + 3);   // the 2 CRC bytes and the read command: about 1.5 ms
  // M2 backward at duty -16384 (signed 16-bit duty)
  start(33); put(0xC0); put(0x00); show("ack33", finish());
  start(48);
  int p1 = (int)((rd() << 8) | rd()); int p2 = (int)((rd() << 8) | rd());
  show("pwm1", p1); show("pwm2", p2); show("pwm-crc", crcOk());
  // M1 speed 2000 qpps with acceleration 4000 qpps/s: reaches 2000 after (2000 - 1512) / 4000 = 0.122 s
  start(38); put32(4000); put32(2000); show("ack38", finish());
  delay(60);
  long s1b = read32(18, &st);
  show("ramp-ok", s1b > 1600 && s1b < 1900);
  delay(200);
  show("speed2000", read32(18, &st));
  delay(500);
  long s2 = read32(19, &st);
  show("speed2-ok", s2 <= -1495 && s2 >= -1510);   // -3000 x 0.5 = -1500
  show("dir2", st);
  // stop both with 7-bit commands, reset encoders, read them
  start(6); put(64); finish();
  start(7); put(64); finish();
  delay(1000);                                    // let the motors run down (time constant 0.1 s)
  start(20); show("ack20", finish());
  delay(200);
  long e = read32(16, &st);
  show("enc-after-reset-ok", e >= -5 && e <= 5);
  // set encoder 2 to 100000
  start(23); put32(100000); finish();
  show("enc2", read32(17, &st));
  // another address is not answered
  crc = 0; while (Serial1.available()) Serial1.read();
  crcAdd(0x81); Serial1.write(0x81); crcAdd(24); Serial1.write(24);
  delay(20);
  show("other-address", Serial1.available());
  show("temp", read16(82));
  Serial.println("ROBOCLAW-DONE");
}

void loop() {
}
