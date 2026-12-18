// MQ gas sensor modules: analogRead A0..A5 and the MQ-2 board's DO (D7) every 250 ms; the MQ-9 heater (D8) is low
// (the 1.4 V CO phase) from 2.0 s on. Prints the raw codes.
// Copyright (c) 2026 embeddyn contributors. MIT License.
void setup() {
  Serial.begin(115200);
  pinMode(7, INPUT);
  pinMode(8, OUTPUT);
  digitalWrite(8, HIGH);
}

void loop() {
  delay(250);
  if (millis() > 2000) digitalWrite(8, LOW);
  Serial.print(F("mq"));
  for (int i = 0; i < 6; i++) {
    Serial.print(' ');
    Serial.print(analogRead(A0 + i));
  }
  Serial.print(F(" do="));
  Serial.println(digitalRead(7));
}
