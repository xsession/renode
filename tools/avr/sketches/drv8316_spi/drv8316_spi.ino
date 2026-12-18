// DRV8316R SPI registers, PWM modes and faults, own sketch from the data sheet SLVSF16B (8.5.1 SPI: W0, A5..A0,
// even parity, D7..D0, answered in the same word with the status byte and the data; 8.6 registers): nSCS D8, SPI
// mode 1; INHA D3, INLA D11, INHB D5, INLB D6, INHC D9, INLC D10 as plain outputs, nSLEEP D7, nFAULT D2 (pull-up),
// SOA A0, SOB A1. "A high side, B low side" (2.9 A from A to B) in 6x and 3x mode: SOB = VREF/2 + G * i.
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <SPI.h>

const int CS = 8, NSLEEP = 7, NFAULT = 2;
const int INHA = 3, INLA = 11, INHB = 5, INLB = 6, INHC = 9, INLC = 10;

uint16_t word16(bool read, uint8_t a, uint8_t d) {
  uint16_t w = (read ? 0x8000 : 0) | ((uint16_t)(a & 0x3F) << 9) | d;
  uint8_t ones = 0;
  for(uint16_t x = w; x; x >>= 1) ones += x & 1;
  return (ones & 1) ? (w | 0x100) : w;                  // even parity
}

uint16_t xfer(uint16_t w) {
  SPI.beginTransaction(SPISettings(1000000, MSBFIRST, SPI_MODE1));
  digitalWrite(CS, LOW);
  uint16_t r = SPI.transfer16(w);
  digitalWrite(CS, HIGH);
  SPI.endTransaction();
  return r;
}
uint16_t readReg(uint8_t a) { return xfer(word16(true, a, 0)); }
uint16_t writeReg(uint8_t a, uint8_t d) { return xfer(word16(false, a, d)); }

void hex(const __FlashStringHelper* name, uint16_t v) { Serial.print(name); Serial.println(v, HEX); }

void inputs(int ha, int la, int hb, int lb, int hc, int lc) {
  digitalWrite(INHA, ha); digitalWrite(INLA, la); digitalWrite(INHB, hb);
  digitalWrite(INLB, lb); digitalWrite(INHC, hc); digitalWrite(INLC, lc);
}

void measure(const __FlashStringHelper* name) {
  delay(2);
  int a = analogRead(A0), b = analogRead(A1);
  inputs(0, 0, 0, 0, 0, 0);
  Serial.print(name); Serial.print(F(" soa=")); Serial.print(a); Serial.print(F(" sob=")); Serial.println(b);
  delay(5);
}

void setup() {
  Serial.begin(115200);
  pinMode(CS, OUTPUT); digitalWrite(CS, HIGH);
  pinMode(NSLEEP, OUTPUT); digitalWrite(NSLEEP, LOW);
  pinMode(NFAULT, INPUT_PULLUP);
  int outs[] = { INHA, INLA, INHB, INLB, INHC, INLC };
  for(int i = 0; i < 6; i++) pinMode(outs[i], OUTPUT);
  inputs(0, 0, 0, 0, 0, 0);
  SPI.begin();

  hex(F("asleep="), readReg(4));
  digitalWrite(NSLEEP, HIGH);
  delay(2);
  Serial.print(F("nfault awake=")); Serial.println(digitalRead(NFAULT));
  // status byte in the high half: NPOR = 0 after the wake-up
  for(uint8_t a = 0; a <= 8; a++) { Serial.print(F("reg")); Serial.print(a); hex(F("="), readReg(a)); }
  writeReg(4, 0x61);                                     // CLR_FLT
  hex(F("ic status after clrflt="), readReg(0));
  hex(F("old ctrl5="), writeReg(7, 0x02));               // a write answers with the old data; CSA_GAIN 0.6 V/A
  hex(F("new ctrl5="), readReg(7));

  // parity error: ignored, SPI_PARITY set
  xfer(word16(false, 7, 0x03) ^ 0x100);
  hex(F("ctrl5 after parity error="), readReg(7));
  hex(F("status2 parity="), readReg(2));
  // address 0x20: SPI_ADDR_FLT, SPI_FLT, nFAULT low
  readReg(0x20);
  hex(F("status2 addr="), readReg(2));
  Serial.print(F("nfault spi=")); Serial.println(digitalRead(NFAULT));
  writeReg(4, 0x61);
  Serial.print(F("nfault cleared=")); Serial.println(digitalRead(NFAULT));
  // REG_LOCK
  writeReg(3, 0x06);
  writeReg(7, 0x00);
  hex(F("locked ctrl5="), readReg(7));
  writeReg(3, 0x03);
  writeReg(7, 0x00);
  hex(F("unlocked ctrl5="), readReg(7));

  // 6x and 3x modes, CSA gain 0.15 V/A then 1.2 V/A
  writeReg(4, 0x60);       inputs(1, 0, 0, 1, 0, 0); measure(F("6x"));
  writeReg(4, 0x60 | 4);   inputs(1, 1, 0, 1, 0, 0); measure(F("3x"));
  writeReg(7, 0x03);       inputs(1, 1, 0, 1, 0, 0); measure(F("3x gain1.2"));
  writeReg(4, 0x60);       inputs(1, 1, 1, 1, 0, 0); measure(F("6x both"));
  // DRV_OFF bit: all off
  writeReg(6, 0x90);       inputs(1, 0, 0, 1, 0, 0); measure(F("drvoff"));
  writeReg(6, 0x10);
  // a reset pulse on nSLEEP (30 us) keeps the registers; a longer low time is sleep and resets them
  noInterrupts(); digitalWrite(NSLEEP, LOW); delayMicroseconds(30); digitalWrite(NSLEEP, HIGH); interrupts();
  hex(F("ctrl5 after pulse="), readReg(7));
  digitalWrite(NSLEEP, LOW); delay(1); digitalWrite(NSLEEP, HIGH); delay(2);
  hex(F("ctrl5 after sleep="), readReg(7));
  Serial.println(F("DRV8316 DONE"));
}

void loop() {}
