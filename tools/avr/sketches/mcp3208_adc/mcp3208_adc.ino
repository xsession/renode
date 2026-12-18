// MCP3208 / MCP3204 on hardware SPI (CS on D10), written from the data sheet DS21298E (no MCP3208 library installed):
// figure 6-1: five leading zeros and the start bit, SGL/DIFF and D2 in the first byte, D1 D0 in bits 7..6 of the second;
// the second answer byte holds the null bit (bit 4) and B11..B8, the third B7..B0. Two more bytes (CS still low) carry the
// low-bit-first copy B1..B11 and then zeros, which the sketch compares. Prints the single-ended codes, two pseudo-differential
// ones (CH0-CH1 and CH1-CH0) and whether the copies agree. INPUTS=4 for the MCP3204 (D2 is "don't care" there).
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <SPI.h>

#ifndef INPUTS
#define INPUTS 8
#endif

const int CS = 10;

int convert(byte sglDiff, byte channel, bool *copyOk) {
  SPI.beginTransaction(SPISettings(1000000, MSBFIRST, SPI_MODE0));
  digitalWrite(CS, LOW);
  byte a = SPI.transfer(0x04 | sglDiff << 1 | (channel >> 2 & 1));  // 00000, start, SGL/DIFF, D2
  byte b = SPI.transfer(channel << 6);                              // D1 D0; ?, ?, ?, null, B11..B8
  byte c = SPI.transfer(0x00);                                      // B7..B0
  byte d = SPI.transfer(0x00);                                      // B1..B8, low bit first
  byte e = SPI.transfer(0x00);                                      // B9 B10 B11, then zeros
  digitalWrite(CS, HIGH);
  SPI.endTransaction();
  (void)a;
  int code = (b & 0x0F) << 8 | c;
  if (copyOk) {
    unsigned int back = 0;
    for (int i = 0; i < 8; i++) back |= (unsigned int)((d >> (7 - i)) & 1) << (1 + i);
    for (int i = 0; i < 3; i++) back |= (unsigned int)((e >> (7 - i)) & 1) << (9 + i);
    *copyOk = back == (unsigned int)(code & 0xFFE) && (e & 0x1F) == 0;
  }
  if (b & 0x10) code = -1;                                          // the null bit must be 0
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
  for (byte ch = 0; ch < INPUTS; ch++) {
    Serial.print(' ');
    Serial.print(convert(1, ch, &one));
    ok = ok && one;
  }
  Serial.print(F(" diff01=")); Serial.print(convert(0, 0, 0));
  Serial.print(F(" diff10=")); Serial.print(convert(0, 1, 0));
  Serial.print(F(" copy=")); Serial.println(ok ? F("ok") : F("bad"));
  delay(200);
}
