// Analog and digital sensor modules: LDR divider on A0, capacitive soil sensor on A1, MQ-2 on A2 with its
// DO on D2, PIR on D3, button (INPUT_PULLUP) on D4. Prints the readings every 200 ms.
// Copyright (c) 2026 embeddyn contributors. MIT License.
void setup() {
  Serial.begin(115200);
  pinMode(2, INPUT);
  pinMode(3, INPUT);
  pinMode(4, INPUT_PULLUP);
}

void loop() {
  Serial.print(F("ldr=")); Serial.print(analogRead(A0));
  Serial.print(F(" soil=")); Serial.print(analogRead(A1));
  Serial.print(F(" mq2=")); Serial.print(analogRead(A2));
  Serial.print(F(" gas=")); Serial.print(digitalRead(2) == LOW ? F("yes") : F("no"));
  Serial.print(F(" pir=")); Serial.print(digitalRead(3));
  Serial.print(F(" button=")); Serial.println(digitalRead(4) == LOW ? F("pressed") : F("released"));
  delay(200);
}
