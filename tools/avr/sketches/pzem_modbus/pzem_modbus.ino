// PZEM-004T v3.0 over Modbus RTU on SoftwareSerial (RX D2, TX D3, 9600), without a library (PZEM004Tv30 is not
// installed): requests built from the manual's register map with the Modbus CRC-16.
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <SoftwareSerial.h>

SoftwareSerial pzem(2, 3);
byte rx[32];

unsigned int crc16(const byte *d, int n) {
  unsigned int crc = 0xFFFF;
  for (int i = 0; i < n; i++) {
    crc ^= d[i];
    for (int b = 0; b < 8; b++) crc = (crc & 1) ? (crc >> 1) ^ 0xA001 : crc >> 1;
  }
  return crc;
}

// sends n bytes (+ CRC), returns the number of bytes answered within 200 ms (-1: bad CRC)
int request(byte *q, int n) {
  unsigned int c = crc16(q, n);
  q[n] = c & 0xFF;
  q[n + 1] = c >> 8;
  while (pzem.available()) pzem.read();
  pzem.write(q, n + 2);
  int got = 0;
  unsigned long t = millis();
  while (millis() - t < 200) {
    while (pzem.available() && got < 32) { rx[got++] = pzem.read(); t = millis() - 180; }
  }
  if (got >= 4 && crc16(rx, got - 2) != (rx[got - 2] | (rx[got - 1] << 8))) return -1;
  return got;
}

unsigned long reg32(int i) {  // low word first, each word big-endian
  return ((unsigned long)rx[i] << 8 | rx[i + 1]) | ((unsigned long)rx[i + 2] << 24) | ((unsigned long)rx[i + 3] << 16);
}

void readAll(byte addr) {
  byte q[8] = { addr, 0x04, 0x00, 0x00, 0x00, 0x0A };
  int n = request(q, 6);
  if (n != 25 || rx[1] != 0x04 || rx[2] != 20) {
    Serial.print(F("read failed n="));
    Serial.println(n);
    return;
  }
  Serial.print(F("addr=")); Serial.print(rx[0]);
  Serial.print(F(" V=")); Serial.print((rx[3] << 8 | rx[4]) / 10.0, 1);
  Serial.print(F(" I=")); Serial.print(reg32(5) / 1000.0, 3);
  Serial.print(F(" P=")); Serial.print(reg32(9) / 10.0, 1);
  Serial.print(F(" E=")); Serial.print(reg32(13));
  Serial.print(F(" F=")); Serial.print((rx[17] << 8 | rx[18]) / 10.0, 1);
  Serial.print(F(" PF=")); Serial.print((rx[19] << 8 | rx[20]) / 100.0, 2);
  Serial.print(F(" alarm=")); Serial.println((rx[21] << 8 | rx[22]) == 0xFFFF ? 1 : 0);
}

void setup() {
  Serial.begin(115200);
  pzem.begin(9600);
  delay(100);
  readAll(0xF8);
  // threshold 900 W (holding register 1), read it back
  byte w[8] = { 0xF8, 0x06, 0x00, 0x01, 0x03, 0x84 };
  int n = request(w, 6);
  Serial.print(F("write-thr n=")); Serial.print(n); Serial.print(F(" echo=")); Serial.println(n == 8 && rx[4] == 0x03 && rx[5] == 0x84);
  byte r[8] = { 0xF8, 0x03, 0x00, 0x01, 0x00, 0x02 };
  n = request(r, 6);
  Serial.print(F("holding thr=")); Serial.print(rx[3] << 8 | rx[4]); Serial.print(F(" addr=")); Serial.println(rx[5] << 8 | rx[6]);
  readAll(0xF8);
  // a register range past 0x0009: exception
  byte bad[8] = { 0xF8, 0x04, 0x00, 0x08, 0x00, 0x05 };
  n = request(bad, 6);
  Serial.print(F("error n=")); Serial.print(n); Serial.print(F(" fn=")); Serial.print(rx[1], HEX); Serial.print(F(" code=")); Serial.println(rx[2]);
  // new address 0x05: the old one no longer answers
  byte a[8] = { 0xF8, 0x06, 0x00, 0x02, 0x00, 0x05 };
  request(a, 6);
  byte q1[8] = { 0x01, 0x04, 0x00, 0x00, 0x00, 0x01 };
  Serial.print(F("old-addr n=")); Serial.println(request(q1, 6));
  readAll(0x05);
  // reset energy
  byte e[4] = { 0x05, 0x42 };
  n = request(e, 2);
  Serial.print(F("reset n=")); Serial.print(n); Serial.print(F(" fn=")); Serial.println(rx[1], HEX);
  readAll(0x05);
  Serial.println(F("PZEM done"));
}

void loop() {}
