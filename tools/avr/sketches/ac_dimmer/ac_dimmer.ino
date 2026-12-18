// AC dimmer module: zero-cross on D2 (INT0, rising), gate on D3. Each crossing starts a delay of DELAY_US, then a
// 100 us gate pulse (timer-free: micros() polling). Copyright (c) 2026 embeddyn contributors. MIT License.
#ifndef DELAY_US
#define DELAY_US 5000
#endif
volatile unsigned long zc = 0;
volatile bool armed = false;
void onZero() { zc = micros(); armed = true; }
void setup() {
  Serial.begin(115200);
  pinMode(3, OUTPUT);
  attachInterrupt(digitalPinToInterrupt(2), onZero, RISING);
  Serial.println(F("DIMMER ON"));
}
void loop() {
  noInterrupts();
  bool a = armed; unsigned long t = zc;
  interrupts();
  if(a && micros() - t >= DELAY_US) {
    digitalWrite(3, HIGH); delayMicroseconds(100); digitalWrite(3, LOW);
    noInterrupts(); armed = false; interrupts();
  }
}
