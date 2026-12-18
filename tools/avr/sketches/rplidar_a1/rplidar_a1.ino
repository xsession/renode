// Slamtec RPLIDAR A1 on a Mega's Serial1 at 115200, MOTOCTL on D3 (PWM), own sketch following the RPLidar Arduino
// driver (robopeak/rplidar_arduino, not installed): A5 cmd requests, A5 5A answer descriptors, health, device info,
// sample rate, scan nodes (sync bits, check bit, angle_q6, distance_q2), stop.
// Copyright (c) 2026 embeddyn contributors. MIT License.
byte d[24];
unsigned long dsize;
byte dtype;

void request(byte cmd) { Serial1.write(0xA5); Serial1.write(cmd); }

bool header(unsigned long ms) {
  unsigned long t = millis();
  byte h[7];
  int n = 0;
  while (millis() - t < ms) {
    if (!Serial1.available()) continue;
    byte c = Serial1.read();
    if (n == 0 && c != 0xA5) continue;
    if (n == 1 && c != 0x5A) { n = (c == 0xA5); continue; }
    h[n++] = c;
    if (n == 7) {
      unsigned long w = h[2] | ((unsigned long)h[3] << 8) | ((unsigned long)h[4] << 16) | ((unsigned long)h[5] << 24);
      dsize = w & 0x3FFFFFFF;
      dtype = h[6];
      Serial.print(F("mode=")); Serial.print(w >> 30); Serial.print(' ');
      return true;
    }
  }
  return false;
}

bool answer(byte cmd, int n) {
  while (Serial1.available()) Serial1.read();
  request(cmd);
  if (!header(500)) return false;
  unsigned long t = millis();
  int i = 0;
  while (i < n && millis() - t < 500) if (Serial1.available()) d[i++] = Serial1.read();
  return i == n;
}

// one revolution: from a node with the start bit to the next one
void revolution(const char *tag) {
  unsigned long t = millis();
  byte nd[5];
  int n = 0;
  long nodes = 0, started = 0, at90 = -1, quality = 0;
  float lastAngle = 0;
  while (millis() - t < 600) {
    if (!Serial1.available()) continue;
    byte c = Serial1.read();
    if (n == 0 && (((c >> 1) ^ c) & 1) == 0) continue;     // S and !S must differ
    if (n == 1 && (c & 1) == 0) { n = 0; continue; }       // check bit
    nd[n++] = c;
    if (n < 5) continue;
    n = 0;
    bool s = nd[0] & 1;
    float angle = ((unsigned int)(nd[1] | (nd[2] << 8)) >> 1) / 64.0;
    float dist = (nd[3] | (nd[4] << 8)) / 4.0;
    if (s) { if (started) break; started = 1; }
    if (!started) continue;
    nodes++;
    quality = nd[0] >> 2;
    if (at90 < 0 && angle >= 90) at90 = (long)dist;
    lastAngle = angle;
  }
  Serial.print(tag); Serial.print(F(" nodes=")); Serial.print(nodes); Serial.print(F(" d90=")); Serial.print(at90);
  Serial.print(F(" q=")); Serial.print(quality); Serial.print(F(" last=")); Serial.println((int)lastAngle);
}

void setup() {
  Serial.begin(115200);
  Serial1.begin(115200);
  pinMode(3, OUTPUT);
  delay(100);
  if (answer(0x52, 3)) { Serial.print(F("health type=")); Serial.print(dtype, HEX); Serial.print(F(" status=")); Serial.println(d[0]); }
  if (answer(0x50, 20)) {
    Serial.print(F("info size=")); Serial.print(dsize); Serial.print(F(" model=")); Serial.print(d[0], HEX);
    Serial.print(F(" fw=")); Serial.print(d[2]); Serial.print('.'); Serial.print(d[1]); Serial.print(F(" hw=")); Serial.println(d[3]);
  }
  if (answer(0x59, 4)) { Serial.print(F("rate std=")); Serial.println(d[0] | (d[1] << 8)); }
  request(0x25);                       // stop, then scan (the driver's startScan)
  request(0x20);
  if (header(500)) { Serial.print(F("scan size=")); Serial.print(dsize); Serial.print(F(" type=")); Serial.println(dtype, HEX); }
  revolution("motoroff");
  analogWrite(3, 255);
  revolution("first");
  revolution("rev");
  request(0x25);
  delay(5);
  while (Serial1.available()) Serial1.read();
  delay(50);
  Serial.print(F("after stop bytes=")); Serial.println(Serial1.available());
  Serial.println(F("RPLIDAR done"));
}

void loop() {}
