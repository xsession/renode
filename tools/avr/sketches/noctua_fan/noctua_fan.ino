// Noctua NF-A4x10 5V PWM on an Uno: PWM (25 kHz, timer 1 OC1A) on D9, tach on D2 (INPUT_PULLUP, INT0 falling).
// Steps 100 %, 50 %, 20 %, 0 %; after 3 s at each step the tach pulses of one second are printed (2 per turn).
// Copyright (c) 2026 embeddyn contributors. MIT License.
volatile unsigned long pulses = 0;
void tach() { pulses++; }

void setDuty(float d) {
  OCR1A = (uint16_t)(d * ICR1 + 0.5);
}

void step(const char *name, float d) {
  setDuty(d);
  delay(3000);
  noInterrupts(); pulses = 0; interrupts();
  delay(1000);
  noInterrupts(); unsigned long n = pulses; interrupts();
  Serial.print(name); Serial.print(F(" pulses=")); Serial.println(n);
}

void setup() {
  Serial.begin(115200);
  pinMode(9, OUTPUT);
  pinMode(2, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(2), tach, FALLING);
  // 25 kHz: fast PWM, TOP = ICR1 = 639 (16 MHz / 640), non-inverting on OC1A
  TCCR1A = _BV(COM1A1) | _BV(WGM11);
  TCCR1B = _BV(WGM13) | _BV(WGM12) | _BV(CS10);
  ICR1 = 639;
  step("p100", 1.0);
  step("p50", 0.5);
  step("p20", 0.2);
  step("p0", 0.0);
  Serial.println(F("FAN DONE"));
}

void loop() {}
