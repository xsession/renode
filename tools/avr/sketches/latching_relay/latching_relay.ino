// Latching relay module, trigger A on D6, B on D7; the COM-A contact state read back on D2 (the model's Output wired
// to the pin for the test). A 1 ms pulse (too short), then 5 ms pulses.
// Copyright (c) 2026 embeddyn contributors. MIT License.
const int A = 6, B = 7, STATE = 2;
void pulse(int pin, int ms) { digitalWrite(pin, HIGH); delay(ms); digitalWrite(pin, LOW); delay(20); }
void show(const char *w) { Serial.print(w); Serial.print('='); Serial.println(digitalRead(STATE)); }
void setup() {
  Serial.begin(115200);
  pinMode(A, OUTPUT); pinMode(B, OUTPUT); pinMode(STATE, INPUT);
  show("start");
  pulse(A, 1);
  show("short a");
  pulse(A, 5);
  show("set");
  pulse(A, 5);
  show("set again");
  pulse(B, 5);
  show("reset");
  Serial.println(F("LATCH DONE"));
}
void loop() {}
