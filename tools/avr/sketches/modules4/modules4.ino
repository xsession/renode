// Pin-level modules: A3144 Hall switch on D2 (open collector, low near a magnet), GUVA-S12SD UV module on A0,
// MAX4466 microphone amplifier on A1, PAM8403 amplifier input on D9 playing a 1 kHz tone.
// Prints the analog readings and the Hall switch's history of levels every 100 ms.
// Copyright (c) 2026 embeddyn contributors. MIT License.
char history[16] = "";
int last = -1;

void setup() {
  Serial.begin(115200);
  pinMode(2, INPUT_PULLUP);
  tone(9, 1000);
}

void loop() {
  int hall = digitalRead(2);
  if (hall != last && strlen(history) < sizeof(history) - 1) {
    history[strlen(history)] = '0' + hall;
    last = hall;
  }
  Serial.print(F("uv=")); Serial.print(analogRead(A0));
  Serial.print(F(" mic=")); Serial.print(analogRead(A1));
  Serial.print(F(" hall=")); Serial.print(hall);
  Serial.print(F(" hist=")); Serial.println(history);
  delay(100);
}
