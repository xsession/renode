// DRV8301 SPI register access and protections, own sketch from the data sheet SLOS719F (7.5 SPI, 7.6 registers):
// nSCS D8, SPI mode 1 (data taken on the falling edge), 16-bit words; INH_A D3, INL_A D11, INH_B D5, INL_B D6, INH_C D9,
// INL_C D10 as plain outputs (6-PWM mode, no PWM: one A-high / B-low step), EN_GATE D7, nFAULT D2, nOCTW D4 (pull-ups),
// SO1 A0, SO2 A1. The answer to a word comes in the next word.
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <SPI.h>

const int CS = 8, EN_GATE = 7, NFAULT = 2, NOCTW = 4;
const int INH_A = 3, INL_A = 11, INH_B = 5, INL_B = 6, INH_C = 9, INL_C = 10;

uint16_t xfer(uint16_t w) {
  SPI.beginTransaction(SPISettings(1000000, MSBFIRST, SPI_MODE1));
  digitalWrite(CS, LOW);
  uint16_t r = SPI.transfer16(w);
  digitalWrite(CS, HIGH);
  SPI.endTransaction();
  return r;
}

uint16_t readReg(uint8_t a) {
  xfer(0x8000 | (a << 11));
  return xfer(0x8000);           // the answer to the read (this word reads Status 1, answered next time)
}

void writeReg(uint8_t a, uint16_t d) {
  xfer((a << 11) | (d & 0x7FF));
}

void hex(const __FlashStringHelper* name, uint16_t v) {
  Serial.print(name);
  Serial.println(v, HEX);
}

void check(const __FlashStringHelper* name, bool ok) {
  Serial.print(name);
  Serial.println(ok ? F(" OK") : F(" BAD"));
}

void allOff() {
  digitalWrite(INH_A, LOW); digitalWrite(INL_A, LOW);
  digitalWrite(INH_B, LOW); digitalWrite(INL_B, LOW);
  digitalWrite(INH_C, LOW); digitalWrite(INL_C, LOW);
}

void setup() {
  Serial.begin(115200);
  pinMode(CS, OUTPUT); digitalWrite(CS, HIGH);
  pinMode(EN_GATE, OUTPUT); digitalWrite(EN_GATE, LOW);
  pinMode(NFAULT, INPUT_PULLUP); pinMode(NOCTW, INPUT_PULLUP);
  int outs[] = { INH_A, INL_A, INH_B, INL_B, INH_C, INL_C };
  for(int i = 0; i < 6; i++) pinMode(outs[i], OUTPUT);
  allOff();
  SPI.begin();

  // EN_GATE low: no SPI, nFAULT low
  check(F("spi off"), xfer(0x8000 | (2 << 11)) == 0 && xfer(0x8000) == 0);
  Serial.print(F("nfault en low=")); Serial.println(digitalRead(NFAULT));
  digitalWrite(EN_GATE, HIGH);
  delay(1);
  Serial.print(F("nfault 1 ms=")); Serial.println(digitalRead(NFAULT));
  delay(10);
  Serial.print(F("nfault ready=")); Serial.println(digitalRead(NFAULT));

  hex(F("status1="), readReg(0));
  hex(F("status2="), readReg(1));
  // Control 1: OC_ADJ_SET 12 (0.250 V), OCP_MODE 01 (latch), GATE_CURRENT 01 (0.7 A)
  writeReg(2, (12 << 6) | (1 << 4) | 1);
  hex(F("write answer="), xfer(0x8000 | (2 << 11)));      // Status Register 1 answers the write
  hex(F("control1="), xfer(0x8000));
  // Control 2: GAIN 40 (10b), OCTW_MODE 00
  writeReg(3, 2 << 2);
  hex(F("control2="), readReg(3));

  // a frame of 8 clocks: ignored, the next answer is F = 1
  SPI.beginTransaction(SPISettings(1000000, MSBFIRST, SPI_MODE1));
  digitalWrite(CS, LOW); SPI.transfer(0x98); digitalWrite(CS, HIGH);
  SPI.endTransaction();
  hex(F("after frame error="), xfer(0x8000 | (3 << 11)));
  hex(F("then="), xfer(0x8000));

  // quick EN_GATE reset (under 10 us): registers kept
  noInterrupts(); digitalWrite(EN_GATE, LOW); delayMicroseconds(4); digitalWrite(EN_GATE, HIGH); interrupts();
  hex(F("control1 after quick reset="), readReg(2));
  // full reset (over 20 us): defaults, ready again 5 ms later
  digitalWrite(EN_GATE, LOW); delay(1); digitalWrite(EN_GATE, HIGH);
  delay(10);
  hex(F("control1 after full reset="), readReg(2));

  // sense amplifiers: OCP disabled, A high side + B low side on (about 2.9 A from A to B)
  writeReg(2, 3 << 4);
  writeReg(3, 0);                                           // gain 10
  digitalWrite(INH_A, HIGH); digitalWrite(INL_B, HIGH);
  delay(2);
  int so1 = analogRead(A0), so2 = analogRead(A1);
  writeReg(3, 2 << 2);                                      // gain 40
  delayMicroseconds(200);
  int so2g40 = analogRead(A1);
  writeReg(3, (2 << 2) | 0x20);                             // DC_CAL_CH2
  delayMicroseconds(200);
  int so2cal = analogRead(A1);
  allOff();
  Serial.print(F("so1=")); Serial.print(so1);
  Serial.print(F(" so2 g10=")); Serial.print(so2);
  Serial.print(F(" so2 g40=")); Serial.print(so2g40);
  Serial.print(F(" so2 cal=")); Serial.println(so2cal);
  writeReg(3, 0);
  delay(5);

  // over-current, latch mode: OC_ADJ_SET 5 (0.109 V)
  writeReg(2, (5 << 6) | (1 << 4));
  readReg(0);
  digitalWrite(INH_A, HIGH); digitalWrite(INL_B, HIGH);
  delay(1);
  Serial.print(F("nfault latched=")); Serial.println(digitalRead(NFAULT));
  hex(F("status1 latched="), readReg(0));
  allOff();
  delay(1);
  Serial.print(F("nfault still=")); Serial.println(digitalRead(NFAULT));
  writeReg(2, (5 << 6) | (1 << 4) | 4);                     // GATE_RESET
  Serial.print(F("nfault after gate reset=")); Serial.println(digitalRead(NFAULT));
  hex(F("control1 gate reset back to="), readReg(2));
  delay(5);

  // current-limit mode (00): the FET goes off until the next PWM edge, nOCTW pulses for 64 us, nFAULT stays high
  writeReg(2, 5 << 6);
  readReg(0);
  digitalWrite(INH_A, HIGH); digitalWrite(INL_B, HIGH);
  bool pulse = false;
  for(int i = 0; i < 200 && !pulse; i++) pulse = digitalRead(NOCTW) == 0;
  delay(1);
  Serial.print(F("octw pulse=")); Serial.println(pulse ? F("yes") : F("no"));
  Serial.print(F("nfault cbc=")); Serial.println(digitalRead(NFAULT));
  hex(F("status1 cbc="), readReg(0));
  hex(F("status1 cleared by read="), readReg(0));
  allOff();
  Serial.println(F("SPI DONE"));
}

void loop() {
  // over-temperature warning set by the test (140 C at 0.5 s, 25 C at 0.7 s)
  static bool a = false, b = false;
  if(!a && millis() >= 600) {
    a = true;
    hex(F("status1 hot="), readReg(0));
    Serial.print(F("noctw hot=")); Serial.println(digitalRead(NOCTW));
  }
  if(!b && millis() >= 800) {
    b = true;
    hex(F("status1 cool="), readReg(0));
    Serial.print(F("noctw cool=")); Serial.println(digitalRead(NOCTW));
  }
}
