// analogWrite() on every PWM pin of the board, duty (pin index % 4 + 1) / 5: checks every timer output.
// Copyright (c) 2026 embeddyn contributors. MIT License.
void setup() {
  Serial.begin(115200);
  for (int p = 0; p < NUM_DIGITAL_PINS; p++) {
    if (digitalPinHasPWM(p)) {
      pinMode(p, OUTPUT);
      analogWrite(p, 51 * (p % 4 + 1));
      Serial.print(p); Serial.print(' ');
    }
  }
  Serial.println(F("PWM ON"));
}
void loop() {}
