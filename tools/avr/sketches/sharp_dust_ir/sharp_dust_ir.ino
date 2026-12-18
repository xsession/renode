// Sharp GP2Y1010AU0F on A0 (LED on D2, active low) and GP2Y0A02YK0F on A1. Every 100 ms: one LED pulse sampled
// 280 us after the LED is lit (the data sheet's timing, as the common sketches do it), the dust density by the widely used
// 0.17 * V - 0.1 (mg/m3), A0 with the LED dark, and the ranger's analogRead.
// Copyright (c) 2026 embeddyn contributors. MIT License.
const int ledPin = 2;

void setup() {
  Serial.begin(115200);
  pinMode(ledPin, OUTPUT);
  digitalWrite(ledPin, HIGH);
}

void loop() {
  delay(100);
  digitalWrite(ledPin, LOW);
  delayMicroseconds(280);
  int lit = analogRead(A0);
  delayMicroseconds(40);
  digitalWrite(ledPin, HIGH);
  delayMicroseconds(1000);
  int dark = analogRead(A0);
  float volts = lit * (5.0 / 1024.0);
  long ug = (long)((0.17 * volts - 0.1) * 1000.0);
  Serial.print(F("dust="));
  Serial.print(lit);
  Serial.print(F(" ug="));
  Serial.print(ug);
  Serial.print(F(" dark="));
  Serial.print(dark);
  Serial.print(F(" ir="));
  Serial.println(analogRead(A1));
}
