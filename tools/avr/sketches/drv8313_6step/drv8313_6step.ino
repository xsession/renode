// DRV8313 triple half-bridge with a BLDC motor: hall-sensored 6-step commutation, then the data sheet's faults.
// IN1..3 = D9, D10, D11 (analogWrite PWM at 31.4 kHz), EN1..3 = D4, D7, D8, nSLEEP = D12, nRESET = D13, nFAULT -> D2,
// halls A/B/C -> D3, D5, D6. Written from the DRV8313 data sheet (SLVSBA5D) table 1: ENx low = Hi-Z, ENx high = OUTx
// follows INx. Commutation: in each 60-degree hall sector the phase with the largest back-EMF sine is PWM'd high, the
// smallest is held low and the third floats (EN low).
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <math.h>

const uint8_t IN[3] = {9, 10, 11}, EN[3] = {4, 7, 8}, HALL[3] = {3, 5, 6};
const uint8_t NSLEEP = 12, NRESET = 13, NFAULT = 2;
int8_t highOf[8], lowOf[8];             // by hall code C*4 + B*2 + A
uint8_t duty = 51;                       // 20 %
long edges = 0;

uint8_t hallCode() {
  return (digitalRead(HALL[2]) << 2) | (digitalRead(HALL[1]) << 1) | digitalRead(HALL[0]);
}

void apply(uint8_t code) {
  int8_t h = highOf[code], l = lowOf[code];
  for (uint8_t k = 0; k < 3; k++) {
    if (k == h) { analogWrite(IN[k], duty); digitalWrite(EN[k], HIGH); }
    else if (k == l) { analogWrite(IN[k], 0); digitalWrite(EN[k], HIGH); }
    else { digitalWrite(EN[k], LOW); analogWrite(IN[k], 0); }
  }
}

void allOff() {
  for (uint8_t k = 0; k < 3; k++) { digitalWrite(EN[k], LOW); analogWrite(IN[k], 0); }
}

// commutate on every hall change for ms milliseconds; returns the hall edges seen
long spin(unsigned long ms) {
  long n = 0;
  uint8_t last = hallCode();
  apply(last);
  unsigned long t0 = millis();
  while (millis() - t0 < ms) {
    uint8_t c = hallCode();
    if (c != last) { last = c; apply(c); n++; }
  }
  return n;
}

void setup() {
  Serial.begin(115200);
  pinMode(NFAULT, INPUT_PULLUP);
  for (uint8_t k = 0; k < 3; k++) { pinMode(IN[k], OUTPUT); pinMode(EN[k], OUTPUT); pinMode(HALL[k], INPUT); }
  pinMode(NSLEEP, OUTPUT); pinMode(NRESET, OUTPUT);
  // 31.4 kHz phase-correct PWM on D9/D10 (timer 1) and D11 (timer 2), as SimpleFOC sets an Uno up: prescaler 1
  TCCR1B = (TCCR1B & 0xF8) | 0x01;
  TCCR2B = (TCCR2B & 0xF8) | 0x01;
  digitalWrite(NRESET, HIGH);
  digitalWrite(NSLEEP, HIGH);
  // the commutation table from the hall definition: hall k high while sin(e - k*120) > 0; sample each sector at 45 deg
  for (uint8_t s = 0; s < 6; s++) {
    float e = (60.0 * s + 45.0) * M_PI / 180.0, v[3];
    uint8_t code = 0;
    for (uint8_t k = 0; k < 3; k++) { v[k] = sin(e - k * 2.0 * M_PI / 3.0); if (v[k] > 0) code |= 1 << k; }
    int8_t h = 0, l = 0;
    for (uint8_t k = 1; k < 3; k++) { if (v[k] > v[h]) h = k; if (v[k] < v[l]) l = k; }
    highOf[code] = h; lowOf[code] = l;
  }
  delay(5);                                       // wake-up (about 1 ms)
  Serial.print(F("fault at start=")); Serial.println(digitalRead(NFAULT));
  // 1. spin up, then measure the speed from the hall edges (6 per electrical turn, 7 pole pairs)
  spin(1500);
  long e = spin(1000);
  long rpm = e * 60L / 42;                        // edges in 1 s
  Serial.print(F("rpm=")); Serial.println(rpm);
  // analytic steady state of this motor at 20 % of 12 V with L neglected: 308 rpm (see integrate.md); within 5 %
  Serial.println(rpm >= 293 && rpm <= 323 ? F("SPEED OK") : F("SPEED BAD"));
  Serial.print(F("fault while spinning=")); Serial.println(digitalRead(NFAULT));
  // 2. over-current: a held step at 100 % (stall current 6 A > IOCP 3 A); i reaches 3 A after tau*ln2 = 69 us
  // (tau = 2L/2R = 0.1 ms), plus tOCP 5 us
  // brake first (all low sides on, peak current = back-EMF / 2R, about 1.2 A) so the rotor is at rest
  for (uint8_t k = 0; k < 3; k++) { analogWrite(IN[k], 0); digitalWrite(EN[k], HIGH); }
  delay(300);
  allOff();
  delay(5);
  digitalWrite(IN[0], HIGH); digitalWrite(IN[1], LOW);
  unsigned long t0 = micros();
  digitalWrite(EN[0], HIGH); digitalWrite(EN[1], HIGH);
  while (digitalRead(NFAULT) && micros() - t0 < 20000) {}
  unsigned long dt = micros() - t0;
  Serial.print(F("ocp us=")); Serial.println(dt);
  Serial.print(F("ocp fault=")); Serial.println(digitalRead(NFAULT) ? F("no") : F("yes"));
  Serial.println(dt > 60 && dt < 150 ? F("OCP TIME OK") : F("OCP TIME BAD"));
  delay(5);
  Serial.print(F("still latched=")); Serial.println(digitalRead(NFAULT));
  allOff();
  digitalWrite(NRESET, LOW); delayMicroseconds(20); digitalWrite(NRESET, HIGH);
  Serial.print(F("after reset=")); Serial.println(digitalRead(NFAULT));
  // 3. sleep: outputs off, faults reset, nFAULT released
  digitalWrite(NSLEEP, LOW);
  delay(2);
  Serial.print(F("in sleep=")); Serial.println(digitalRead(NFAULT));
  digitalWrite(NSLEEP, HIGH);
  delay(2);
  Serial.println(F("DRV8313 DONE"));
}

void loop() {
  // report nFAULT changes caused from outside (supply, temperature)
  static int last = -1;
  int f = digitalRead(NFAULT);
  if (f != last) { Serial.print(F("nFAULT=")); Serial.print(f); Serial.println(); last = f; }
}
