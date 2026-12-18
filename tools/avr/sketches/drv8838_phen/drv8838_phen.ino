// DRV8838 (Pololu carrier) PH/EN drive, own sketch from the data sheet SLVSBA4F table 7-2 (no Arduino library is used
// for this chip): PH D7, EN D9 (PWM, 490 Hz), nSLEEP D8. 0-1 s forward at 50 %, 1-2 s reverse at 100 %, 2-2.5 s brake
// (EN low), 2.5-3 s forward 100 %, then sleep (coast).
// Copyright (c) 2026 embeddyn contributors. MIT License.
const int PH = 7, EN = 9, NSLEEP = 8;

void setup() {
  Serial.begin(115200);
  pinMode(PH, OUTPUT);
  pinMode(NSLEEP, OUTPUT);
  digitalWrite(NSLEEP, HIGH);
  digitalWrite(PH, LOW);
  analogWrite(EN, 128);
  Serial.println(F("FWD50"));
  delay(1000);
  digitalWrite(PH, HIGH);
  analogWrite(EN, 255);
  Serial.println(F("REV100"));
  delay(1000);
  analogWrite(EN, 0);
  Serial.println(F("BRAKE"));
  delay(500);
  digitalWrite(PH, LOW);
  analogWrite(EN, 255);
  delay(500);
  digitalWrite(NSLEEP, LOW);
  Serial.println(F("SLEEP"));
}

void loop() {}
