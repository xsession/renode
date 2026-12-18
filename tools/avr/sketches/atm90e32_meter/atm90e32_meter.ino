// ATM90E32AS on hardware SPI (CS D10, RESET D9), written from the data sheet Atmel-46003B (the CircuitSetup ATM90E32 library
// is not installed): soft reset, CfgRegAccEn, power-on values, Urms/Irms/P/Q/S/PF/angle/frequency/temperature/peak, the
// all-phase sum, a write cut short (no effect), the Ugain scale, LastSPIData, energy only with MeterEn and read-and-clear.
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <SPI.h>

const int CS = 10, RST = 9;

static unsigned int rd(unsigned int reg) {
  SPI.beginTransaction(SPISettings(1000000, MSBFIRST, SPI_MODE0));
  digitalWrite(CS, LOW);
  SPI.transfer(0x80 | (reg >> 8 & 3)); SPI.transfer(reg & 0xFF);
  unsigned int v = SPI.transfer(0) << 8; v |= SPI.transfer(0);
  digitalWrite(CS, HIGH);
  SPI.endTransaction();
  return v;
}

static void wr(unsigned int reg, unsigned int v, int bytes = 4) {
  SPI.beginTransaction(SPISettings(1000000, MSBFIRST, SPI_MODE0));
  digitalWrite(CS, LOW);
  byte b[4] = {(byte)(reg >> 8 & 3), (byte)reg, (byte)(v >> 8), (byte)v};
  for (int i = 0; i < bytes; i++) SPI.transfer(b[i]);
  digitalWrite(CS, HIGH);
  SPI.endTransaction();
}

static long rd32(unsigned int hi, unsigned int lo) { return (long)rd(hi) << 16 | rd(lo); }

void setup() {
  Serial.begin(115200);
  pinMode(CS, OUTPUT); digitalWrite(CS, HIGH);
  pinMode(RST, OUTPUT); digitalWrite(RST, HIGH);
  SPI.begin();
  wr(0x70, 0x789A); delay(6);                                   // SoftReset
  Serial.print("defaults "); Serial.print(rd(0x00), HEX); Serial.print(' '); Serial.print(rd(0x33), HEX);
  Serial.print(' '); Serial.print(rd(0x61), HEX); Serial.print(' '); Serial.print(rd(0x31), HEX); Serial.print(' ');
  Serial.println(rd(0x32), HEX);
  wr(0x7F, 0x55AA);
  Serial.print("access "); Serial.print(rd(0x7F), HEX); Serial.print(" last "); Serial.println(rd(0x78), HEX);

  Serial.print("urms "); Serial.print(rd(0xD9)); Serial.print(" irms "); Serial.print(rd(0xDD));
  Serial.print(" p "); Serial.print(rd32(0xB1, 0xC1)); Serial.print(" q "); Serial.print(rd32(0xB5, 0xC5));
  Serial.print(" s "); Serial.println(rd32(0xB9, 0xC9));
  Serial.print("pf "); Serial.print((int)rd(0xBD)); Serial.print(" angle "); Serial.print(rd(0xF9));
  Serial.print(" freq "); Serial.print(rd(0xF8)); Serial.print(" temp "); Serial.print((int)rd(0xFC));
  Serial.print(" peak "); Serial.println(rd(0xF1));
  Serial.print("phase b "); Serial.print(rd32(0xB2, 0xC2)); Serial.print(" pf "); Serial.print((int)rd(0xBE));
  Serial.print(" total "); Serial.println(rd32(0xB0, 0xC0));

  wr(0x61, 0x4000, 3);                                          // 24 SCLKs: no write
  Serial.print("short "); Serial.print(rd(0x61), HEX);
  wr(0x61, 0x4000);                                             // Ugain A halved
  Serial.print(" ugain "); Serial.print(rd(0x61), HEX); Serial.print(" urms "); Serial.println(rd(0xD9));
  wr(0x61, 0x8000);

  delay(1000);
  Serial.print("metering off "); Serial.println(rd(0x81));
  wr(0x00, 0x0001);                                             // MeterEn
  delay(1000);
  unsigned int fa = rd(0x81), rb = rd(0x86), again = rd(0x81);
  Serial.print("energy "); Serial.print(fa >= 39 && fa <= 42 ? "ok" : "bad"); Serial.print(' ');
  Serial.print(rb >= 4 && rb <= 6 ? "ok" : "bad"); Serial.print(" cleared "); Serial.println(again <= 1 ? "ok" : "bad");
  wr(0x7F, 0x0000);
  digitalWrite(RST, LOW); delay(1); digitalWrite(RST, HIGH);
  Serial.print("reset "); Serial.print(rd(0x00)); Serial.print(' '); Serial.println(rd(0x7F), HEX);
  Serial.println("end");
}

void loop() {}
