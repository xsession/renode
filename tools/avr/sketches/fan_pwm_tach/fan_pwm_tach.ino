// 4-wire PWM fan: 25 kHz PWM on D9 (timer 1, phase correct, TOP = ICR1 = 320: 16 MHz / 640), tach on D2 (INT0, falling
// edges, 2 pulses per revolution, Intel 4-wire fan spec rev 1.2 section 2.3/2.4). Written from the spec, no library.
// The fan of parts/fan4pin_d9_d2.repl: 2000 rpm at 100 %, minimum 400 rpm at 20 %, type B, spin-up time constant 0.5 s.
// Copyright (c) 2026 embeddyn contributors. MIT License.
volatile unsigned long pulses = 0, lastEdge = 0;

void tach() { pulses++; lastEdge = micros(); }

// 0 % and 100 % as a plain pin level, the way analogWrite() does it (OC1A disconnected)
void setDuty(uint16_t permille) {
  if (permille == 0 || permille >= 1000) {
    TCCR1A &= ~_BV(COM1A1);
    digitalWrite(9, permille ? HIGH : LOW);
    return;
  }
  OCR1A = (uint32_t)ICR1 * permille / 1000;
  TCCR1A |= _BV(COM1A1);
}

// rpm from the time of 40 tach periods (20 revolutions)
long measureRpm() {
  noInterrupts(); unsigned long p0 = pulses; interrupts();
  unsigned long t0 = 0, start = millis();
  while (true) {
    noInterrupts(); unsigned long p = pulses, e = lastEdge; interrupts();
    if (p > p0 && t0 == 0) { t0 = e; p0 = p; }
    if (t0 && p >= p0 + 40) return (long)(60.0e6 * 20 / (e - t0) + 0.5);
    if (millis() - start > 6000) return 0;
  }
}

void report(const __FlashStringHelper *name, long rpm, long expect, long tol) {
  Serial.print(name); Serial.print('='); Serial.println(rpm);
  Serial.print(name); Serial.println(labs(rpm - expect) <= tol ? F(" OK") : F(" BAD"));
}

void setup() {
  Serial.begin(115200);
  pinMode(2, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(2), tach, FALLING);
  // timer 1: mode 10 (phase-correct PWM, TOP = ICR1), OC1A non-inverting, prescaler 1
  TCCR1A = _BV(COM1A1) | _BV(WGM11);
  TCCR1B = _BV(WGM13) | _BV(CS10);
  ICR1 = 320;
  setDuty(0);
  pinMode(9, OUTPUT);
  delay(300);
  noInterrupts(); unsigned long p0 = pulses; interrupts();
  Serial.print(F("pulses at 0%=")); Serial.println(p0);
  // spin-up from rest at 100 %: in the first time constant (0.5 s) the fan turns 2000/60 * 0.5 * e^-1 = 6.13 turns
  setDuty(1000);
  delay(500);
  noInterrupts(); unsigned long p1 = pulses - p0; interrupts();
  Serial.print(F("spinup pulses=")); Serial.print(p1);
  Serial.println(p1 >= 11 && p1 <= 13 ? F(" OK") : F(" BAD"));
  delay(3000);
  report(F("rpm 100%"), measureRpm(), 2000, 20);
  setDuty(500);
  delay(3500);
  report(F("rpm 50%"), measureRpm(), 1000, 10);
  setDuty(100);                                    // below the minimum duty: type B stays at the minimum speed
  delay(3500);
  report(F("rpm 10%"), measureRpm(), 400, 4);
  setDuty(0);                                      // type B: off at 0 %
  delay(4000);
  noInterrupts(); unsigned long p2 = pulses; interrupts();
  delay(1000);
  noInterrupts(); unsigned long p3 = pulses; interrupts();
  Serial.print(F("pulses in 1 s at 0%=")); Serial.println(p3 - p2);
  Serial.println(F("FAN DONE"));
}

void loop() {}
