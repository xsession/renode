// MaxBotix LV-MaxSonar-EZ1 (MB1010) on an Uno: TX -> D8 (SoftwareSerial with inverse logic: the module's RS232-format
// 0-Vcc serial), PW -> D7 (timed with micros(), 147 us per inch), AN -> A0 ((Vcc/512) per inch: analogRead / 2 = inches); RX open
// (ranging all the time). Own sketch from the data sheet.
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <SoftwareSerial.h>
SoftwareSerial sonar(8, 9, true);   // RX, TX (unused), inverted
char line[8];
int n;
unsigned long last;

void setup() {
  Serial.begin(115200);
  sonar.begin(9600);
  pinMode(7, INPUT);
}

void loop() {
  while (sonar.available()) {
    char c = sonar.read();
    if (c == 'R') { n = 0; continue; }
    if (c != '\r') { if (n < 7) line[n++] = c; continue; }
    line[n] = 0;
    if (millis() - last < 250) continue;
    last = millis();
    // PW by micros() with the software serial receiver off (its interrupt would stretch a pulseIn count)
    sonar.stopListening();
    unsigned long t = millis();
    while (digitalRead(7) && millis() - t < 100) {}
    while (!digitalRead(7) && millis() - t < 100) {}
    unsigned long t0 = micros();
    while (digitalRead(7) && millis() - t < 150) {}
    unsigned long pw = micros() - t0;
    sonar.listen();
    int an = analogRead(A0);
    Serial.print(F("ser=")); Serial.print(atoi(line));
    Serial.print(F(" pw=")); Serial.print((pw + 73) / 147);
    Serial.print(F(" an=")); Serial.print(an);
    Serial.print(F(" in=")); Serial.println(an / 2);
  }
}
