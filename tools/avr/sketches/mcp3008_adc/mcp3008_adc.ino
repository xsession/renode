// MCP3008 on hardware SPI (CS on D10), written from the data sheet's section 6.1 (no library): the start bit in bit 0 of the
// first byte, SGL/DIFF and D2..D0 in bits 7..4 of the second, the result in the low 2 bits of the second answer byte and the
// third. A fourth byte (CS still low) carries the low-bit-first copy, B1..B8, which the sketch compares.
// Prints the eight single-ended codes, two pseudo-differential ones (CH0-CH1 and CH1-CH0) and whether the copies agree.
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <SPI.h>

const int CS = 10;

int convert(byte sglDiff, byte channel, bool *copyOk) {
  SPI.beginTransaction(SPISettings(1000000, MSBFIRST, SPI_MODE0));
  digitalWrite(CS, LOW);
  SPI.transfer(0x01);                                         // 7 leading zeros, the start bit
  byte high = SPI.transfer((sglDiff << 3 | channel) << 4);    // SGL/DIFF D2 D1 D0, then the sample clock, the null bit, B9 B8
  byte low = SPI.transfer(0x00);                              // B7..B0
  byte copy = SPI.transfer(0x00);                             // B1..B8, low bit first
  digitalWrite(CS, HIGH);
  SPI.endTransaction();
  int code = (high & 0x03) << 8 | low;
  if (copyOk) {
    int back = 0;                                             // the copy holds B1 (bit 7) .. B8 (bit 0)
    for (int i = 0; i < 8; i++) back |= ((copy >> (7 - i)) & 1) << (1 + i);
    *copyOk = (back & 0x1FE) == (code & 0x1FE);
  }
  if (high & 0x04) code = -1;                                 // the null bit must be 0
  return code;
}

void setup() {
  Serial.begin(115200);
  pinMode(CS, OUTPUT);
  digitalWrite(CS, HIGH);
  SPI.begin();
}

void loop() {
  bool ok = true, one;
  Serial.print(F("single"));
  for (byte ch = 0; ch < 8; ch++) {
    Serial.print(' ');
    Serial.print(convert(1, ch, &one));
    ok = ok && one;
  }
  Serial.print(F(" diff01=")); Serial.print(convert(0, 0, 0));
  Serial.print(F(" diff10=")); Serial.print(convert(0, 1, 0));
  Serial.print(F(" copy=")); Serial.println(ok ? F("ok") : F("bad"));
  delay(200);
}
