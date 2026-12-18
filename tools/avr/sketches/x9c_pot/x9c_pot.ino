// X9C103 module: INC D2, U/D D3, CS D4; VH 5 V, VL GND, wiper -> A0 (own sketch from FN8222's mode table).
// Copyright (c) 2026 embeddyn contributors. MIT License.
const int INC = 2, UD = 3, CS = 4;
void p(const char *k, long v) { Serial.print(k); Serial.print('='); Serial.println(v); }
void move(bool up, int n) {
  digitalWrite(UD, up ? HIGH : LOW); delayMicroseconds(3);
  for(int i = 0; i < n; i++) { digitalWrite(INC, LOW); delayMicroseconds(1); digitalWrite(INC, HIGH); delayMicroseconds(1); }
}

void setup() {
  Serial.begin(115200);
  digitalWrite(INC, HIGH); pinMode(INC, OUTPUT); pinMode(UD, OUTPUT);
  digitalWrite(CS, HIGH); pinMode(CS, OUTPUT);
  p("A0 start", analogRead(A0));
  digitalWrite(CS, LOW);
  move(true, 50);
  p("A0 up50", analogRead(A0));
  move(true, 80);
  p("A0 top", analogRead(A0));
  move(false, 33);
  p("A0 down33", analogRead(A0));
  digitalWrite(CS, HIGH);                  // INC high: store 66
  delay(20);
  digitalWrite(CS, LOW);
  move(false, 10);
  digitalWrite(INC, LOW); digitalWrite(CS, HIGH); digitalWrite(INC, HIGH);   // INC falls while selected: 55; INC low at the CS rise: no store
  p("A0 55", analogRead(A0));
  move(true, 5);                            // CS high: ignored
  p("A0 deselected", analogRead(A0));
  Serial.println(F("X9C DONE"));
}

void loop() {}
