// Cytron MD10C, own sketch from its user's manual Rev 3.0 (the Cytron "CytronMotorDriver" library is not installed):
// PWM D9, DIR D10 (both timer 1, 490 Hz). 0-1 s sign-magnitude: DIR low (forward), PWM 64/255; 1-2 s locked-antiphase:
// PWM high, 64/255 on DIR (25 % reverse, 75 % forward: +50 %); then PWM low (brake).
// Copyright (c) 2026 embeddyn contributors. MIT License.
const int PWM = 9, DIR = 10;

void setup() {
  Serial.begin(115200);
  pinMode(DIR, OUTPUT);
  digitalWrite(DIR, LOW);
  analogWrite(PWM, 64);
  Serial.println(F("SIGN MAGNITUDE"));
  delay(1000);
  digitalWrite(PWM, HIGH);
  analogWrite(DIR, 64);
  Serial.println(F("LOCKED ANTIPHASE"));
  delay(1000);
  digitalWrite(DIR, LOW);
  digitalWrite(PWM, LOW);
  Serial.println(F("BRAKE"));
}

void loop() {}
