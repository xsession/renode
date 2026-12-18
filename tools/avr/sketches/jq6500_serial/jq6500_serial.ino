// JQ6500 on SoftwareSerial (RX D4, TX D5) at 9600, the frames of the JQ6500_Serial protocol written by hand:
// 7E len cmd args EF. Copyright (c) 2026 embeddyn contributors. MIT License.
#include <SoftwareSerial.h>
SoftwareSerial mp3(4, 5);

void cmd(uint8_t c, int n = 0, uint8_t a1 = 0, uint8_t a2 = 0) {
  mp3.write(0x7E); mp3.write(2 + n); mp3.write(c);
  if(n > 0) mp3.write(a1);
  if(n > 1) mp3.write(a2);
  mp3.write(0xEF);
}

String ask(uint8_t c) {
  while(mp3.available()) mp3.read();
  cmd(c);
  String r;
  unsigned long t0 = millis();
  while(r.length() < 4 && millis() - t0 < 200) if(mp3.available()) r += (char)mp3.read();
  return r;
}

void setup() {
  Serial.begin(115200);
  mp3.begin(9600);
  cmd(0x06, 1, 15);
  delay(20);
  cmd(0x03, 2, 0, 3);
  delay(20);
  Serial.print(F("status=")); Serial.println(ask(0x42));
  Serial.print(F("volume=")); Serial.println(ask(0x43));
  Serial.print(F("file=")); Serial.println(ask(0x4B));
  cmd(0x0E);
  delay(20);
  Serial.print(F("paused=")); Serial.println(ask(0x42));
  Serial.println(F("JQ DONE"));
}

void loop() {}
