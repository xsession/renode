// PT4115 LED driver module, DIM on D9 (PB1, timer 1 PWM, 490 Hz): full on, analogWrite 64/128, off; prints a mark
// after each step. Copyright (c) 2026 embeddyn contributors. MIT License.
void setup() {
  Serial.begin(115200);
  pinMode(9, OUTPUT);
  digitalWrite(9, HIGH);
  delay(50);
  Serial.println(F("FULL"));
  analogWrite(9, 64);
  delay(50);
  Serial.println(F("PWM64"));
#ifdef HALF
  analogWrite(9, 128);
  delay(50);
  Serial.println(F("PWM128"));
#endif
#ifdef OFF
  digitalWrite(9, LOW);
  delay(50);
  Serial.println(F("OFF"));
#endif
}

void loop() {}
