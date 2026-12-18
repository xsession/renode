// MAX14870 (Pololu carrier) DIR/PWM/nEN drive, own sketch from the data sheet 19-7062 function table (the Pololu
// MAX14870 shield library is for the shield's pins): DIR D7, PWM D9, nEN D8, nFAULT D2 (open drain, pull-up here).
// Full forward; nFAULT is printed at 4.0, 4.2 and 4.6 s; nEN high (coast) at 5 s.
// Copyright (c) 2026 embeddyn contributors. MIT License.
const int DIR = 7, PWM = 9, NEN = 8, NFAULT = 2;

void setup() {
  Serial.begin(115200);
  pinMode(DIR, OUTPUT);
  pinMode(PWM, OUTPUT);
  pinMode(NEN, OUTPUT);
  pinMode(NFAULT, INPUT_PULLUP);
  digitalWrite(NEN, LOW);
  digitalWrite(DIR, HIGH);
  digitalWrite(PWM, HIGH);
  Serial.println(F("FORWARD"));
  delay(4000);
  Serial.print(F("NFAULT 4.0 S="));
  Serial.println(digitalRead(NFAULT));
  delay(200);
  Serial.print(F("NFAULT 4.2 S="));
  Serial.println(digitalRead(NFAULT));
  delay(400);
  Serial.print(F("NFAULT 4.6 S="));
  Serial.println(digitalRead(NFAULT));
  delay(400);
  digitalWrite(NEN, HIGH);
  Serial.println(F("DISABLED"));
}

void loop() {}
