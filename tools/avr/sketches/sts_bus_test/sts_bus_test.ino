// Two Feetech STS3215 servos (IDs 1 and 2, 1 Mbps) on Serial1 of an Arduino Mega through an auto-direction
// half-duplex adapter. No Feetech library is installed, so this sketch speaks the SCS/STS protocol itself,
// written from Feetech's protocol description (SCServo SDK: FF FF ID LEN INST PARAM.. ~SUM; INST.h opcodes)
// and the ST servo memory table (Waveshare). Results on Serial, "name=value ok|FAIL".
#define BUS Serial1
const uint8_t INST_PING = 0x01, INST_READ = 0x02, INST_WRITE = 0x03, INST_REG_WRITE = 0x04, INST_ACTION = 0x05,
              INST_SYNC_READ = 0x82, INST_SYNC_WRITE = 0x83, INST_BROADCAST = 0xFE;
int fails = 0;
uint8_t rxbuf[64];
uint8_t lastErr;

void check(const char *name, long got, long want, long tol = 0) {
  Serial.print(name); Serial.print('='); Serial.print(got);
  if (labs(got - want) <= tol) Serial.println(" ok");
  else { Serial.print(" FAIL want "); Serial.println(want); fails++; }
}

void sendPacket(uint8_t id, uint8_t inst, const uint8_t *p, uint8_t n) {
  while (BUS.available()) BUS.read();
  uint8_t sum = id + (n + 2) + inst;
  BUS.write(0xFF); BUS.write(0xFF); BUS.write(id); BUS.write(n + 2); BUS.write(inst);
  for (uint8_t i = 0; i < n; i++) { BUS.write(p[i]); sum += p[i]; }
  BUS.write((uint8_t)~sum);
  BUS.flush();
}

// one status packet: returns its data length, or -1 (timeout / bad checksum)
int readStatus(uint8_t *id, uint8_t *data, uint8_t want, unsigned long timeout = 20) {
  unsigned long t0 = millis();
  uint8_t h[4]; int got = 0;
  while (millis() - t0 < timeout) {
    if (!BUS.available()) continue;
    uint8_t b = BUS.read();
    if (got < 2) { if (b == 0xFF) got++; else got = 0; continue; }
    if (got == 2 && b == 0xFF) continue;
    h[got++] = b;   // h[2]=id h[3]=len
    if (got == 4) break;
  }
  if (got < 4) return -1;
  uint8_t len = h[3];
  uint8_t buf[40];
  if (BUS.readBytes(buf, len) != len) return -1;   // err, data.., checksum
  uint8_t sum = h[2] + len;
  for (uint8_t i = 0; i < len - 1; i++) sum += buf[i];
  if ((uint8_t)~sum != buf[len - 1]) return -1;
  *id = h[2]; lastErr = buf[0];
  for (uint8_t i = 0; i < len - 2 && i < want; i++) data[i] = buf[1 + i];
  return len - 2;
}

long readWord(uint8_t id, uint8_t addr, int signBit = -1) {
  uint8_t p[2] = {addr, 2}, rid, d[2];
  sendPacket(id, INST_READ, p, 2);
  if (readStatus(&rid, d, 2) != 2 || rid != id) return -99999;
  long v = d[0] | (d[1] << 8);
  if (signBit >= 0 && (v & (1L << signBit))) v = -(v & ((1L << signBit) - 1));
  return v;
}

long readByte(uint8_t id, uint8_t addr) {
  uint8_t p[2] = {addr, 1}, rid, d[1];
  sendPacket(id, INST_READ, p, 2);
  if (readStatus(&rid, d, 1) != 1 || rid != id) return -99999;
  return d[0];
}

bool writeBytes(uint8_t id, uint8_t addr, const uint8_t *d, uint8_t n, bool expectReply = true) {
  uint8_t p[16]; p[0] = addr;
  for (uint8_t i = 0; i < n; i++) p[1 + i] = d[i];
  sendPacket(id, INST_WRITE, p, n + 1);
  if (!expectReply) return true;
  uint8_t rid, x;
  return readStatus(&rid, &x, 0) == 0 && rid == id;
}

bool writeByte(uint8_t id, uint8_t addr, uint8_t v) { return writeBytes(id, addr, &v, 1); }

// like SMS_STS::WritePosEx: 7 bytes from 41: acceleration, position, time 0, speed (sign bit 15)
void posEx(uint8_t *d, int pos, int speed, uint8_t acc) {
  if (pos < 0) pos = -pos | 0x8000;
  d[0] = acc; d[1] = pos & 0xFF; d[2] = pos >> 8; d[3] = 0; d[4] = 0; d[5] = speed & 0xFF; d[6] = speed >> 8;
}

void waitStop(uint8_t id, int goal) {
  unsigned long t0 = millis();
  while (millis() - t0 < 4000)
    if (readWord(id, 56) == goal && readByte(id, 66) == 0) return;
}

void setup() {
  Serial.begin(115200);
  BUS.begin(1000000);
  BUS.setTimeout(5);
  uint8_t rid, d[8];

  // INST_PING both; broadcast INST_PING answered by both, in ID order
  sendPacket(1, INST_PING, 0, 0);
  check("ping1", readStatus(&rid, d, 0) == 0 && rid == 1, 1);
  sendPacket(3, INST_PING, 0, 0);
  check("ping3_absent", readStatus(&rid, d, 0), -1);
  sendPacket(INST_BROADCAST, INST_PING, 0, 0);
  int a = readStatus(&rid, d, 0) == 0 ? rid : -1;
  int b = readStatus(&rid, d, 0) == 0 ? rid : -1;
  check("bping_first", a, 1);
  check("bping_second", b, 2);

  // memory table defaults
  check("model", readWord(1, 3), 777);
  check("id", readByte(2, 5), 2);
  check("baud_index", readByte(1, 6), 0);
  check("return_delay", readByte(1, 7), 250);
  check("response_level", readByte(1, 8), 1);
  check("min_angle", readWord(1, 9), 0);
  check("max_angle", readWord(1, 11), 4095);
  check("max_temp", readByte(1, 13), 70);
  check("max_torque", readWord(1, 16), 1000);
  check("mode", readByte(1, 33), 0);
  check("lock", readByte(1, 55), 1);
  check("present_pos", readWord(1, 56, 15), 2048);
  check("voltage", readByte(1, 62), 120);
  check("torque_off", readByte(1, 40), 0);

  // position move: 2048 -> 3048 at 1000 step/s, acceleration 50 (5000 step/s^2): 0.2 s ramps, T = 1.2 s
  writeByte(1, 40, 1);
  posEx(d, 3048, 1000, 50);
  unsigned long t0 = millis();
  writeBytes(1, 41, d, 7);
  delay(600);
  check("cruise_speed", readWord(1, 58, 15), 1000);
  check("moving", readByte(1, 66), 1);
  waitStop(1, 3048);
  check("move_ms", millis() - t0, 1200, 25);
  check("goal_readback", readWord(1, 42, 15), 3048);

  // INST_SYNC_WRITE both goals (7-byte blocks from 41), then INST_SYNC_READ positions (2 bytes from 56)
  uint8_t sw[2 + 2 * 8];
  sw[0] = 41; sw[1] = 7;
  sw[2] = 1; posEx(sw + 3, 1000, 0, 0);
  sw[10] = 2; posEx(sw + 11, 3000, 0, 0);
  writeByte(2, 40, 1);
  sendPacket(INST_BROADCAST, INST_SYNC_WRITE, sw, sizeof(sw));
  delay(1000);   // 2048 steps at 45 rpm (3072 step/s) = 0.67 s
  uint8_t sr[4] = {56, 2, 1, 2};
  sendPacket(INST_BROADCAST, INST_SYNC_READ, sr, 4);
  uint8_t d1[2], d2[2], id1 = 0, id2 = 0;
  int n1 = readStatus(&id1, d1, 2), n2 = readStatus(&id2, d2, 2);
  check("sync_read_ids", (n1 == 2 && n2 == 2) ? id1 * 10 + id2 : -1, 12);
  check("sync_pos1", d1[0] | d1[1] << 8, 1000);
  check("sync_pos2", d2[0] | d2[1] << 8, 3000);

  // INST_REG_WRITE then INST_ACTION (broadcast)
  uint8_t rw[3] = {42, 0xD0, 0x07};   // 2000
  sendPacket(1, INST_REG_WRITE, rw, 3); readStatus(&rid, d, 0);
  check("async_flag", readByte(1, 64), 1);
  delay(50);
  check("reg_not_moved", readWord(1, 56), 1000);
  sendPacket(INST_BROADCAST, INST_ACTION, 0, 0);
  delay(600);
  check("action_pos", readWord(1, 56), 2000);

  // constant-speed (wheel) mode, speed -500 (sign bit 15)
  writeByte(2, 33, 1);
  uint8_t sp[2] = {0xF4, 0x81};   // 500 | 0x8000
  writeBytes(2, 46, sp, 2);
  delay(300);
  check("wheel_speed", readWord(2, 58, 15), -500);
  writeByte(2, 33, 0);

  // middle calibration: torque switch 128 makes the present position 2048
  writeByte(1, 40, 0);
  writeByte(1, 40, 128);
  check("calibrated", readWord(1, 56, 15), 2048);
  check("offset", readWord(1, 31, 11), -48);

  // bad checksum: no reply
  BUS.write(0xFF); BUS.write(0xFF); BUS.write(1); BUS.write(2); BUS.write(INST_PING); BUS.write(0x00); BUS.flush();
  check("bad_checksum", readStatus(&rid, d, 0), -1);

  // response level 0: INST_WRITE gets no status, INST_READ still does
  writeByte(2, 8, 0);
  uint8_t one = 1;
  writeBytes(2, 41, &one, 1, false);
  check("level0_write_silent", readStatus(&rid, d, 0), -1);
  check("level0_read", readByte(2, 8), 0);

  Serial.print("STS TEST DONE fails=");
  Serial.println(fails);
}

void loop() {}
