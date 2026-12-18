// TPA3116D2 board: a 1 kHz tone() on D8 into the left input (through the board's volume pot and input capacitor),
// SDZ on D7, FAULTZ on D2 (open drain, pull-up). With -DDC the pin is held high instead (a DC input). FAULTZ is printed
// at 150, 350, 400 and 460 ms; SDZ goes low at 200 ms and high again at 210 ms (not with -DDC). Own sketch.
// Copyright (c) 2026 embeddyn contributors. MIT License.
const int IN = 8, SDZ = 7, FAULTZ = 2;

void at(unsigned long ms) { while(millis() < ms) {} }
void faultz(unsigned long ms) {
  at(ms);
  Serial.print(F("FAULTZ ")); Serial.print(ms); Serial.print(F("=")); Serial.println(digitalRead(FAULTZ));
}

void setup() {
  Serial.begin(115200);
  digitalWrite(SDZ, HIGH);
  pinMode(SDZ, OUTPUT);
  pinMode(FAULTZ, INPUT_PULLUP);
#ifdef DC
  pinMode(IN, OUTPUT);
  digitalWrite(IN, HIGH);
  Serial.println(F("DC ON"));
#else
  tone(IN, 1000);
  Serial.println(F("TONE ON"));
#endif
  faultz(150);
#ifndef DC
  at(200);
  digitalWrite(SDZ, LOW);
  at(210);
  digitalWrite(SDZ, HIGH);
#endif
  faultz(350);
  faultz(400);
  faultz(460);
}

void loop() {}
