// LDROBOT LD19 / LD06 lidar on a Mega's Serial1 at 230400 (the Mega's USART: 16 MHz / 8 / 9 = 222222 baud, -3.5 %),
// own sketch from the LD19 development manual's packet format (0x54 0x2C, speed, start angle, 12 x (distance,
// intensity), end angle, timestamp, CRC-8 poly 0x4D). Reads 376 packets (one second plus one) and sums them up.
// Copyright (c) 2026 embeddyn contributors. MIT License.
byte crcTable[256];
byte pk[47];

void setup() {
  Serial.begin(115200);
  for (int i = 0; i < 256; i++) {
    byte c = i;
    for (int b = 0; b < 8; b++) c = (c & 0x80) ? (c << 1) ^ 0x4D : c << 1;
    crcTable[i] = c;
  }
  Serial1.begin(230400);
  unsigned int packets = 0, bad = 0, wraps = 0, points = 0, speed = 0, span = 0, minNear90 = 65535, maxDist = 0;
  unsigned int lastStart = 0, lastTs = 0, minStep = 65535, maxStep = 0, intensity = 0;
  int n = 0;
  unsigned long t = millis();
  while (packets < 376 && millis() - t < 4000) {
    if (!Serial1.available()) continue;
    byte c = Serial1.read();
    if (n == 0 && c != 0x54) continue;
    if (n == 1 && c != 0x2C) { n = (c == 0x54); continue; }
    pk[n++] = c;
    if (n < 47) continue;
    n = 0;
    byte crc = 0;
    for (int i = 0; i < 46; i++) crc = crcTable[crc ^ pk[i]];
    if (crc != pk[46]) { bad++; continue; }
    speed = pk[2] | (pk[3] << 8);
    unsigned int start = pk[4] | (pk[5] << 8);
    unsigned int end = pk[42] | (pk[43] << 8);
    unsigned int ts = pk[44] | (pk[45] << 8);
    unsigned int diff = (end + 36000 - start) % 36000;
    span = diff;
    if (packets > 0) {
      if (start < lastStart) wraps++;
      unsigned int step = (ts + 30000 - lastTs) % 30000;
      if (step < minStep) minStep = step;
      if (step > maxStep) maxStep = step;
    }
    lastStart = start;
    lastTs = ts;
    for (int i = 0; i < 12; i++) {
      unsigned int d = pk[6 + 3 * i] | (pk[7 + 3 * i] << 8);
      intensity = pk[8 + 3 * i];
      float a = start / 100.0 + i * (diff / 11) / 100.0;   // the LDROBOT driver's interpolation
      if (a >= 360) a -= 360;
      if (a > 85 && a < 95 && d < minNear90) minNear90 = d;
      if (d > maxDist) maxDist = d;
      points++;
    }
    packets++;
  }
  Serial.print(F("packets=")); Serial.print(packets); Serial.print(F(" bad=")); Serial.print(bad);
  Serial.print(F(" speed=")); Serial.print(speed); Serial.print(F(" span=")); Serial.println(span);
  Serial.print(F("revs=")); Serial.print(wraps); Serial.print(F(" ts-step=")); Serial.print(minStep); Serial.print('-');
  Serial.println(maxStep);
  Serial.print(F("near90=")); Serial.print(minNear90); Serial.print(F(" far=")); Serial.print(maxDist);
  Serial.print(F(" points=")); Serial.print(points); Serial.print(F(" intensity=")); Serial.println(intensity);
  Serial.println(F("LD19 done"));
}

void loop() {}
