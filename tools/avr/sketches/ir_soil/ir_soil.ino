// Sharp GP2Y0A21YK0F on A0, FC-28/YL-69 soil probe board on A1 (AO) and D7 (DO). Prints analogRead of both and the DO level
// every 100 ms.
// Copyright (c) 2026 embeddyn contributors. MIT License.
void setup() {
  Serial.begin(115200);
  pinMode(7, INPUT);
}

void loop() {
  delay(100);
  Serial.print(F("ir="));
  Serial.print(analogRead(A0));
  Serial.print(F(" soil="));
  Serial.print(analogRead(A1));
  Serial.print(F(" do="));
  Serial.println(digitalRead(7));
}
