// JSN-SR04T V3.0 / AJ-SR04M serial modes, written from the V3.0 manual (no library): frames FF H L SUM (mm, 9600 8N1),
// sent every 100 ms in the automatic mode or once per 0x55 command in the controlled mode (-DSR_TRIGGER=1).
// SoftwareSerial: D10 = RX (module TX), D11 = TX (module RX). Results on Serial.
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <SoftwareSerial.h>
SoftwareSerial sr(10, 11);

// reads one frame within timeout ms; returns the distance in mm, -1 on timeout, -2 on a bad sum
long readFrame(uint16_t timeout) {
  uint8_t b[4], n = 0;
  unsigned long t0 = millis();
  while (n < 4) {
    if (millis() - t0 > timeout) return -1;
    if (!sr.available()) continue;
    uint8_t c = sr.read();
    if (n == 0 && c != 0xFF) continue;
    b[n++] = c;
  }
  if ((uint8_t)(b[0] + b[1] + b[2]) != b[3]) return -2;
  return ((long)b[1] << 8) | b[2];
}

void report(const char *what, long mm) {
  Serial.print(what); Serial.print(F(" ")); Serial.println(mm);
}

void setup() {
  Serial.begin(115200);
  sr.begin(9600);
#if SR_TRIGGER
  report("silent", readFrame(300));          // nothing without a command
  sr.write(0x55);
  report("first", readFrame(100));
  delay(100);
  sr.write(0x55);
  report("second", readFrame(100));
  sr.write(0x55);                           // right after the last one (less than 60 ms): ignored
  report("too soon", readFrame(40));
  while (millis() < 1100) ;                  // the target moves to 3.21 m at 1.0 s
  sr.write(0x55);
  report("moved", readFrame(100));
  while (millis() < 1600) ;                  // 0.1 m (blind zone) at 1.5 s
  sr.write(0x55);
  report("near", readFrame(100));
  while (millis() < 2100) ;                  // 7 m (out of range) at 2.0 s
  sr.write(0x55);
  report("far", readFrame(100));
#else
  readFrame(200);                           // skip a frame that may have started before begin()
  unsigned long t0 = millis();
  long a = readFrame(200), b = readFrame(200), c = readFrame(200);
  unsigned long dt = millis() - t0;
  report("auto", a);
  Serial.print(F("three frames ")); Serial.println(b == a && c == a ? F("same") : F("differ"));
  Serial.print(F("period ok ")); Serial.println(dt >= 200 && dt <= 330 ? 1 : 0);
  while (millis() < 1100) ;
  while (sr.available()) sr.read();         // the receive buffer still holds frames from before the move
  report("moved", readFrame(200));
#endif
  Serial.println(F("SR04T DONE"));
}

void loop() {
}
