// DRV8302 pin configuration, gate modes, shunt amplifiers and protection, from the data sheet (SLES267C); own sketch
// (the Simple FOC library drives the PWM inputs only). Pins: see parts/drv8302_uno.repl. Motor phases 2 ohm, PVDD 12 V,
// shunts 2 mOhm, VREF 3.3 V: SO = VREF/2 - G (SN - SP) with SP at the shunt's ground end = 1.65 V + G * 0.002 * i_phase.
// Copyright (c) 2026 embeddyn contributors. MIT License.
const uint8_t INH_A = 3, INL_A = 11, INH_B = 5, INL_B = 6, INH_C = 9, INL_C = 10, EN_GATE = 7, M_PWM = A1, M_OC = A2,
              OC_ADJ = A3, GAIN = 12, DC_CAL = 8, NFAULT = 2, NOCTW = 4;
const uint8_t INS[6] = {INH_A, INL_A, INH_B, INL_B, INH_C, INL_C};

void gates(uint8_t ha, uint8_t la, uint8_t hb, uint8_t lb, uint8_t hc, uint8_t lc) {
  digitalWrite(INH_A, ha); digitalWrite(INL_A, la); digitalWrite(INH_B, hb);
  digitalWrite(INL_B, lb); digitalWrite(INH_C, hc); digitalWrite(INL_C, lc);
}

int avg(uint8_t pin) { long s = 0; for (int i = 0; i < 16; i++) s += analogRead(pin); return (s + 8) / 16; }

void show(const __FlashStringHelper *name, int v, int expect) {
  Serial.print(name); Serial.print('='); Serial.println(v);
  Serial.print(name); Serial.println(abs(v - expect) <= 2 ? F(" OK") : F(" BAD"));
}

void setup() {
  Serial.begin(115200);
  pinMode(NFAULT, INPUT_PULLUP); pinMode(NOCTW, INPUT_PULLUP);
  for (uint8_t i = 0; i < 6; i++) { pinMode(INS[i], OUTPUT); digitalWrite(INS[i], LOW); }
  pinMode(EN_GATE, OUTPUT); pinMode(M_PWM, OUTPUT); pinMode(M_OC, OUTPUT); pinMode(GAIN, OUTPUT); pinMode(DC_CAL, OUTPUT);
  digitalWrite(M_PWM, LOW); digitalWrite(M_OC, LOW); digitalWrite(GAIN, LOW); digitalWrite(DC_CAL, HIGH);
  pinMode(OC_ADJ, OUTPUT); digitalWrite(OC_ADJ, HIGH);   // 5 V: over-current protection off for now
  digitalWrite(EN_GATE, LOW);
  delay(1);
  Serial.print(F("fault while EN-GATE low=")); Serial.println(digitalRead(NFAULT));
  digitalWrite(EN_GATE, HIGH);
  delayMicroseconds(1000);
  Serial.print(F("fault 1 ms after EN-GATE=")); Serial.println(digitalRead(NFAULT));    // start-up 5 ms
  delay(10);
  Serial.print(F("fault when ready=")); Serial.println(digitalRead(NFAULT));
  // DC_CAL high: inputs shorted, SO = VREF/2 = 1.65 V -> 1.65 / 5 * 1024 = 337.9 -> 337
  show(F("so1 dc cal"), avg(A0), 337);
  digitalWrite(DC_CAL, LOW);
  // 6-PWM mode: A high side, B low side on: 12 V / 4 ohm = 3 A into A, out of B (rotor aligns and stops)
  gates(HIGH, LOW, LOW, HIGH, LOW, LOW);
  delay(400);
  show(F("so1 A high side"), avg(A0), 337);          // A's low-side shunt carries nothing
  show(F("so2 B -3A gain 10"), avg(A4), 326);        // 1.65 - 10 * 0.002 * 3 = 1.59 V
  digitalWrite(GAIN, HIGH);
  show(F("so2 B -3A gain 40"), avg(A4), 289);        // 1.65 - 40 * 0.002 * 3 = 1.41 V
  digitalWrite(GAIN, LOW);
  // both inputs of a half-bridge high = both FETs off (6-PWM)
  gates(LOW, LOW, LOW, LOW, LOW, LOW);
  delay(50);
  // 3-PWM mode: GL = not INH, INL ignored: INH_A high, B and C low sides on; 12 V / 3 ohm = 4 A, 2 A out of B
  digitalWrite(M_PWM, HIGH);
  gates(HIGH, HIGH, LOW, LOW, LOW, LOW);
  delay(400);
  show(F("so2 B -2A 3pwm"), avg(A4), 330);           // 1.65 - 10 * 0.002 * 2 = 1.61 V
  digitalWrite(INH_A, LOW);                          // all low sides on
  delay(100);
  digitalWrite(M_PWM, LOW);
  gates(LOW, LOW, LOW, LOW, LOW, LOW);
  delay(50);
  // over-current, cycle-by-cycle (M_OC low): OC_ADJ at 0 V, so any current trips; nOCTW pulses low (64 us)
  digitalWrite(OC_ADJ, LOW);
  gates(HIGH, LOW, LOW, HIGH, LOW, LOW);
  unsigned long t0 = micros();
  bool seen = false;
  while (micros() - t0 < 2000) if (!digitalRead(NOCTW)) seen = true;
  Serial.print(F("octw pulse=")); Serial.println(seen ? F("yes") : F("no"));
  Serial.print(F("fault cbc=")); Serial.println(digitalRead(NFAULT));
  gates(LOW, LOW, LOW, LOW, LOW, LOW);
  delay(5);
  // latch mode (M_OC high): the half-bridge shuts down, nFAULT latched
  digitalWrite(M_OC, HIGH);
  gates(HIGH, LOW, LOW, HIGH, LOW, LOW);
  delay(1);
  Serial.print(F("fault latched=")); Serial.println(digitalRead(NFAULT));
  gates(LOW, LOW, LOW, LOW, LOW, LOW);
  delay(1);
  Serial.print(F("still latched=")); Serial.println(digitalRead(NFAULT));
  // quick reset: EN_GATE low for less than 10 us clears it at once
  digitalWrite(EN_GATE, LOW); delayMicroseconds(4); digitalWrite(EN_GATE, HIGH);
  Serial.print(F("after quick reset=")); Serial.println(digitalRead(NFAULT));
  digitalWrite(OC_ADJ, HIGH);                        // 5 V: protection off
  digitalWrite(M_OC, LOW);
  Serial.println(F("DRV8302 DONE"));
}

void loop() {
  static int lf = -1, lw = -1;
  int f = digitalRead(NFAULT), w = digitalRead(NOCTW);
  if (f != lf) { Serial.print(F("nFAULT=")); Serial.println(f); lf = f; }
  if (w != lw) { Serial.print(F("nOCTW=")); Serial.println(w); lw = w; }
}
