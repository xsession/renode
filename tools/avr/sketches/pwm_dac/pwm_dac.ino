// analogWrite on a PWM pin (PWM_PIN, 25 % at 8 bits) and, where the board has one, on the DAC pin (DAC_PIN, half
// scale at 10 bits). Prints what it set so a test can compare it with the pin's duty and the DAC voltage.
// Copyright (c) 2026 embeddyn contributors. MIT License.
#ifdef SELFTEST_SERIAL1
#undef Serial
#define Serial Serial1
#endif

#ifndef PWM_PIN
#define PWM_PIN 5
#endif

void setup() {
  Serial.begin(115200);
  analogWrite(PWM_PIN, 64);
  Serial.print(F("pwm")); Serial.print(PWM_PIN); Serial.println(F("=64"));
#ifdef DAC_PIN
  analogWriteResolution(10);
  analogWrite(DAC_PIN, 512);
  Serial.println(F("dac=512"));
#endif
  Serial.println(F("PWM DONE"));
}

void loop() {}
