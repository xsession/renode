// TOF10120 on an Uno: UART on SoftwareSerial (D10 RX <- module TXD, D11 TX -> module RXD, 9600) and I2C at 0x52 at the
// same time; own sketch with the data sheet's commands (rN# reads, sN-x# writes) and the common I2C read (register 0x00,
// two bytes, high byte first).
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <SoftwareSerial.h>
#include <Wire.h>
SoftwareSerial tof(10, 11);
char line[32];

// the next line within ms (empty on timeout)
bool readLine(unsigned long ms) {
  unsigned long t = millis();
  int n = 0;
  while (millis() - t < ms) {
    if (!tof.available()) continue;
    char c = tof.read();
    if (c == '\r') continue;
    if (c == '\n') { if (n == 0) continue; line[n] = 0; return true; }
    if (n < 31) line[n++] = c;
  }
  line[0] = 0;
  return false;
}

void ask(const char *c) {
  delay(150);                   // between active reports
  while (tof.available()) tof.read();
  tof.print(c);
  // skip active distance reports ("...mm") until the answer
  unsigned long t = millis();
  while (millis() - t < 300) {
    if (!readLine(300)) break;
    if (strstr(line, "mm") == NULL) break;
  }
  for (const char *p = c; *p && *p != '#'; p++) Serial.print(*p);  // the command without its end mark
  Serial.print(F(" -> ")); Serial.println(line[0] ? line : "none");
}

int i2cDistance() {
  Wire.beginTransmission(0x52);
  Wire.write(0x00);
  Wire.endTransmission();
  delay(1);
  Wire.requestFrom(0x52, 2);
  int v = Wire.read() << 8;
  v |= Wire.read();
  return v;
}

void active(const char *tag) {
  while (tof.available()) tof.read();
  readLine(300);
  Serial.print(tag); Serial.print(' '); Serial.print(line); Serial.print(F(" i2c=")); Serial.println(i2cDistance());
}

void setup() {
  Serial.begin(115200);
  tof.begin(9600);
  Wire.begin();
  delay(150);
  active("active");
  ask("r2#"); ask("s2-200#"); ask("r2#");
  ask("s1+15#"); ask("r1#");
  active("offset");
  ask("s4-400#"); ask("r4#");
  active("limited");
  ask("s5-1#"); ask("r5#");
  readLine(400);
  Serial.print(F("passive line=")); Serial.println(line[0] ? line : "none");
  ask("r6#");
  ask("r7#"); ask("s9-1#"); ask("s2-5#");
  ask("s4-0#"); ask("s1-0#");
  ask("r6#");
  while (millis() < 4100) {}    // the target leaves the range at 4.0 s
  ask("r6#");
  Serial.print(F("i2c far=")); Serial.println(i2cDistance());
  Serial.println(F("TOF10120 done"));
}

void loop() {}
