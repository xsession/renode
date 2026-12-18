// WitMotion WT901 on a Mega's Serial1 (9600), own sketch from the Wit standard protocol (no WitMotion library installed):
// 0x55 packets with a sum check, register read (FF AA 27 addr 00 -> 0x55 0x5F), unlock / write / save, output rate and
// content, baud change.
// Copyright (c) 2026 embeddyn contributors. MIT License.
byte p[11];
int counts[16];
float acc[3], gyro[3], ang[3], temp;
int mag[3], regs[4];
bool gotRegs;

int16_t w(int i) { return (int16_t)(p[2 + 2 * i] | (p[3 + 2 * i] << 8)); }

// reads packets for ms milliseconds
void collect(unsigned long ms) {
  memset(counts, 0, sizeof(counts));
  gotRegs = false;
  unsigned long t = millis();
  int n = 0;
  while (millis() - t < ms) {
    if (!Serial1.available()) continue;
    byte c = Serial1.read();
    if (n == 0 && c != 0x55) continue;
    p[n++] = c;
    if (n < 11) continue;
    n = 0;
    byte sum = 0;
    for (int i = 0; i < 10; i++) sum += p[i];
    if (sum != p[10] || p[1] < 0x50 || p[1] > 0x5F) { Serial.println(F("bad packet")); continue; }
    counts[p[1] - 0x50]++;
    switch (p[1]) {
    case 0x51: for (int i = 0; i < 3; i++) acc[i] = w(i) / 32768.0 * 16; temp = w(3) / 100.0; break;
    case 0x52: for (int i = 0; i < 3; i++) gyro[i] = w(i) / 32768.0 * 2000; break;
    case 0x53: for (int i = 0; i < 3; i++) ang[i] = w(i) / 32768.0 * 180; break;
    case 0x54: for (int i = 0; i < 3; i++) mag[i] = w(i); break;
    case 0x5F: for (int i = 0; i < 4; i++) regs[i] = w(i); gotRegs = true; break;
    }
  }
}

void cmd(byte addr, unsigned int v) {
  byte c[] = { 0xFF, 0xAA, addr, (byte)v, (byte)(v >> 8) };
  Serial1.write(c, 5);
  delay(20);
}

void readRegs(const char *tag, byte addr) {
  while (Serial1.available()) Serial1.read();
  cmd(0x27, addr);
  collect(150);
  Serial.print(tag);
  if (!gotRegs) { Serial.println(F(" none")); return; }
  for (int i = 0; i < 4; i++) { Serial.print(' '); Serial.print(regs[i], HEX); }
  Serial.println();
}

void show3(const char *name, float *v, int digits) {
  Serial.print(name); Serial.print('=');
  for (int i = 0; i < 3; i++) { Serial.print(v[i], digits); Serial.print(i < 2 ? "," : " "); }
}

void setup() {
  Serial.begin(115200);
  Serial1.begin(9600);
  collect(1000);
  Serial.print(F("sets 51=")); Serial.print(counts[1]); Serial.print(F(" 52=")); Serial.print(counts[2]);
  Serial.print(F(" 53=")); Serial.print(counts[3]); Serial.print(F(" 54=")); Serial.println(counts[4]);
  show3("acc", acc, 2); Serial.print(F("t=")); Serial.println(temp, 2);
  show3("gyro", gyro, 1); Serial.println();
  show3("angle", ang, 1); Serial.print(F("mag=")); Serial.print(mag[0]); Serial.print(','); Serial.print(mag[1]);
  Serial.print(','); Serial.println(mag[2]);
  readRegs("regs02", 0x02);                 // RSW, RRATE, BAUD, 0x05
  cmd(0x03, 0x0008);                        // locked: ignored
  readRegs("locked", 0x02);
  cmd(0x69, 0xB588);                        // unlock
  cmd(0x02, 0x0008);                        // angle only
  cmd(0x03, 0x0008);                        // 50 Hz
  cmd(0x00, 0x0000);                        // save
  readRegs("unlocked", 0x02);
  collect(500);
  Serial.print(F("fast 53=")); Serial.print(counts[3]); Serial.print(F(" 51=")); Serial.println(counts[1]);
  cmd(0x04, 0x0006);                        // 115200
  Serial1.end();
  Serial1.begin(115200);
  collect(200);
  Serial.print(F("baud115200 53=")); Serial.print(counts[3]); Serial.print(' ');
  show3("angle", ang, 1); Serial.println();
  Serial.println(F("WT901 done"));
}

void loop() {}
