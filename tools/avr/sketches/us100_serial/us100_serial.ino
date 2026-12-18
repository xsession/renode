// US-100 in serial mode (jumper on) on SoftwareSerial (RX D10, TX D11, 9600): 0x55 -> distance in mm (2 bytes, high
// first), 0x50 -> temperature + 45 (1 byte). Every 300 ms prints both.
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <SoftwareSerial.h>

SoftwareSerial us(10, 11);

int ask(byte cmd, int n) {
  while (us.available()) us.read();
  us.write(cmd);
  unsigned long t = millis();
  int v = 0, got = 0;
  while (got < n && millis() - t < 500) {
    if (us.available()) { v = (v << 8) | us.read(); got++; }
  }
  return got == n ? v : -1;
}

void setup() {
  Serial.begin(115200);
  us.begin(9600);
}

void loop() {
  delay(300);
  int mm = ask(0x55, 2);
  int t = ask(0x50, 1);
  Serial.print(F("mm="));
  Serial.print(mm);
  Serial.print(F(" temp="));
  Serial.println(t < 0 ? -999 : t - 45);
}
