// DRV8323S SPI registers, PWM modes and fault handling, own sketch from the data sheet SLVSDJ3D (8.5.1 SPI, 8.6
// registers, tables 8-2 to 8-7): nSCS D8, SPI mode 1, 16-bit words answered in the same word; INHA D3, INLA D11,
// INHB D5, INLB D6, INHC D9, INLC D10 as plain outputs, ENABLE D7, nFAULT D2 (pull-up), SOA A0, SOB A1. Each PWM mode
// gets inputs for "A high side, B low side" (2.9 A from A to B); SOB shows the B low-side current, SOA stays at
// VREF/2. Ends in 1x mode with INLC low (brake: all low sides on).
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <SPI.h>

const int CS = 8, ENABLE = 7, NFAULT = 2;
const int INHA = 3, INLA = 11, INHB = 5, INLB = 6, INHC = 9, INLC = 10;

uint16_t xfer(uint16_t w) {
  SPI.beginTransaction(SPISettings(1000000, MSBFIRST, SPI_MODE1));
  digitalWrite(CS, LOW);
  uint16_t r = SPI.transfer16(w);
  digitalWrite(CS, HIGH);
  SPI.endTransaction();
  return r;
}
uint16_t readReg(uint8_t a) { return xfer(0x8000 | (a << 11)) & 0x7FF; }
uint16_t writeReg(uint8_t a, uint16_t d) { return xfer((a << 11) | (d & 0x7FF)) & 0x7FF; }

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
  pinMode(ENABLE, OUTPUT); digitalWrite(ENABLE, LOW);
  pinMode(NFAULT, INPUT_PULLUP);
  int outs[] = { INHA, INLA, INHB, INLB, INHC, INLC };
  for(int i = 0; i < 6; i++) pinMode(outs[i], OUTPUT);
  inputs(0, 0, 0, 0, 0, 0);
  SPI.begin();

  hex(F("asleep="), xfer(0x8000 | (5 << 11)));
  digitalWrite(ENABLE, HIGH);
  delayMicroseconds(500);
  Serial.print(F("nfault waking=")); Serial.println(digitalRead(NFAULT));
  delay(2);
  Serial.print(F("nfault awake=")); Serial.println(digitalRead(NFAULT));
  for(uint8_t a = 0; a <= 6; a++) { Serial.print(F("reg")); Serial.print(a); hex(F("="), readReg(a)); }

  // a write answers with the old content
  hex(F("old ocp="), writeReg(5, 0x1AB));
  hex(F("new ocp="), readReg(5));
  // LOCK = 110b: other writes are ignored; 011b unlocks
  writeReg(3, 0x6FF);
  writeReg(5, 0x159);
  writeReg(6, 0x000);
  hex(F("locked hs="), readReg(3));
  hex(F("locked ocp="), readReg(5));
  hex(F("locked csa="), readReg(6));
  writeReg(3, 0x3FF);
  writeReg(5, 0x159);
  hex(F("unlocked ocp="), readReg(5));
  // 8 clocks: ignored
  SPI.beginTransaction(SPISettings(1000000, MSBFIRST, SPI_MODE1));
  digitalWrite(CS, LOW); SPI.transfer(0x28); digitalWrite(CS, HIGH);
  SPI.endTransaction();
  hex(F("after short frame ocp="), readReg(5));

  // OCP off for the current measurements; CSA gain 20 (default)
  writeReg(5, 0x1D9);                                   // OCP_MODE 11b
  writeReg(2, 0 << 5);  inputs(1, 0, 0, 1, 0, 0); measure(F("6x"));
  writeReg(2, 1 << 5);  inputs(1, 1, 0, 1, 0, 0); measure(F("3x"));
  writeReg(2, 3 << 5);  inputs(1, 0, 0, 1, 0, 0); measure(F("independent"));
  // 1x: INHA = PWM (held high), INLA INHB INLB = 101 (state 3: A to B), INHC = 0, INLC = 1 (no brake)
  writeReg(2, 2 << 5);  inputs(1, 1, 0, 1, 0, 1); measure(F("1x state3"));
  // INHC = 1 inverts the state code: 010 = state 6, B to A: SOA shows the current now
  inputs(1, 1, 0, 1, 1, 1); measure(F("1x state3 dir"));
  // 1PWM_DIR bit does the same as INHC
  writeReg(2, (2 << 5) | 8); inputs(1, 1, 0, 1, 0, 1); measure(F("1x dir bit"));
  // CSA gain 40, then CSA_CAL_B (inputs shorted: VREF/2)
  writeReg(2, 0);
  writeReg(6, 0x2C3); inputs(1, 0, 0, 1, 0, 0); measure(F("gain40"));
  writeReg(6, 0x2C3 | 0x08); inputs(1, 0, 0, 1, 0, 0); measure(F("cal b"));
  writeReg(6, 0x283);

  // VDS over-current, latched (OCP_MODE 00b, VDS_LVL 0.13 V: 2.6 A through 50 mOhm)
  writeReg(5, 0x111);
  inputs(1, 0, 0, 1, 0, 0);
  delay(1);
  Serial.print(F("nfault ocp=")); Serial.println(digitalRead(NFAULT));
  hex(F("fault1 ocp="), readReg(0));
  inputs(0, 0, 0, 0, 0, 0);
  delay(1);
  Serial.print(F("nfault still=")); Serial.println(digitalRead(NFAULT));
  writeReg(2, 1);                                       // CLR_FLT
  Serial.print(F("nfault clrflt=")); Serial.println(digitalRead(NFAULT));
  hex(F("fault1 clrflt="), readReg(0));
  hex(F("driver ctrl after clrflt="), readReg(2));
  // again, cleared by an ENABLE reset pulse (8 to 40 us): registers kept
  inputs(1, 0, 0, 1, 0, 0);
  delay(1);
  inputs(0, 0, 0, 0, 0, 0);
  Serial.print(F("nfault ocp2=")); Serial.println(digitalRead(NFAULT));
  noInterrupts(); digitalWrite(ENABLE, LOW); delayMicroseconds(20); digitalWrite(ENABLE, HIGH); interrupts();
  Serial.print(F("nfault pulse=")); Serial.println(digitalRead(NFAULT));
  hex(F("ocp after pulse="), readReg(5));
  // sleep (ENABLE low for 1 ms): registers back to their defaults
  digitalWrite(ENABLE, LOW); delay(1); digitalWrite(ENABLE, HIGH); delay(2);
  hex(F("ocp after sleep="), readReg(5));

  // 1x brake to finish
  writeReg(2, 2 << 5);
  inputs(1, 1, 0, 1, 0, 0);
  Serial.println(F("DRV8323 DONE"));
}

void loop() {}
