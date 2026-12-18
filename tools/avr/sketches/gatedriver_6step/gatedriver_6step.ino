// Three IR2104 half-bridge drivers (IN A/B/C = D9, D10, D11; SD A/B/C = D4, D7, D8) with a BLDC motor whose halls
// go to D3, D5, D6. Part 1 (pins, for the driver's logic): IN high with SD high, IN low, SD low. Part 2: hall-sensored
// 6-step commutation at 20 % PWM (31.4 kHz): in each hall sector the phase with the largest back-EMF sine gets the
// PWM on IN (SD high), the smallest IN low (SD high), the third SD low (floating) - the IR2104 has one input per
// half-bridge, so "floating" needs SD. Copyright (c) 2026 embeddyn contributors. MIT License.
#include <math.h>

const uint8_t IN[3] = {9, 10, 11}, SD[3] = {4, 7, 8}, HALL[3] = {3, 5, 6};
int8_t highOf[8], lowOf[8];
uint8_t duty = 51;

uint8_t hallCode() {
  return (digitalRead(HALL[2]) << 2) | (digitalRead(HALL[1]) << 1) | digitalRead(HALL[0]);
}

void apply(uint8_t code) {
  int8_t h = highOf[code], l = lowOf[code];
  for (uint8_t k = 0; k < 3; k++) {
    if (k == h) { analogWrite(IN[k], duty); digitalWrite(SD[k], HIGH); }
    else if (k == l) { analogWrite(IN[k], 0); digitalWrite(SD[k], HIGH); }
    else { digitalWrite(SD[k], LOW); analogWrite(IN[k], 0); }
  }
}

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
  for (uint8_t k = 0; k < 3; k++) { pinMode(IN[k], OUTPUT); pinMode(SD[k], OUTPUT); pinMode(HALL[k], INPUT); }
  // part 1: phase A high, B low, C off
  digitalWrite(IN[0], HIGH); digitalWrite(SD[0], HIGH);
  digitalWrite(IN[1], LOW); digitalWrite(SD[1], HIGH);
  delay(1);
  digitalWrite(IN[0], LOW); digitalWrite(IN[1], HIGH);
  delay(1);
  digitalWrite(SD[0], LOW); digitalWrite(SD[1], LOW);
  delay(1);
  Serial.println(F("LOGIC DONE"));
  // part 2
  TCCR1B = (TCCR1B & 0xF8) | 0x01;
  TCCR2B = (TCCR2B & 0xF8) | 0x01;
  for (uint8_t s = 0; s < 6; s++) {
    float e = (60.0 * s + 45.0) * M_PI / 180.0, v[3];
    uint8_t code = 0;
    for (uint8_t k = 0; k < 3; k++) { v[k] = sin(e - k * 2.0 * M_PI / 3.0); if (v[k] > 0) code |= 1 << k; }
    int8_t h = 0, l = 0;
    for (uint8_t k = 1; k < 3; k++) { if (v[k] > v[h]) h = k; if (v[k] < v[l]) l = k; }
    highOf[code] = h; lowOf[code] = l;
  }
#ifdef SPIN
  spin(1500);
  long e = spin(1000);
  long rpm = e * 60L / 42;
  Serial.print(F("rpm=")); Serial.println(rpm);
  // the bound of the tree's DRV8313 6-step example for this motor at 20 % of 12 V: 308 rpm (analytic, L neglected) +-5 %
  Serial.println(rpm >= 293 && rpm <= 323 ? F("SPEED OK") : F("SPEED BAD"));
  for (uint8_t k = 0; k < 3; k++) { digitalWrite(SD[k], LOW); analogWrite(IN[k], 0); }
#endif
  Serial.println(F("GATE DONE"));
}

void loop() {}
