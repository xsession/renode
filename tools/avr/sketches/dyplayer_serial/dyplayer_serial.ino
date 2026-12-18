// DY-SV5W in UART mode on SoftwareSerial (RX D4, TX D5) at 9600: AA cmd len data sum frames written by hand.
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <SoftwareSerial.h>
SoftwareSerial dy(4, 5);

void cmd(uint8_t c, uint8_t n = 0, uint8_t d1 = 0, uint8_t d2 = 0) {
  uint8_t f[6] = { 0xAA, c, n, d1, d2, 0 };
  uint8_t sum = 0;
  for(int i = 0; i < 3 + n; i++) sum += f[i];
  for(int i = 0; i < 3 + n; i++) dy.write(f[i]);
  dy.write(sum);
}

void ask(const char *name, uint8_t c, int len) {
  while(dy.available()) dy.read();
  cmd(c);
  uint8_t r[8]; int n = 0;
  unsigned long t0 = millis();
  while(n < len && millis() - t0 < 200) if(dy.available()) r[n++] = dy.read();
  Serial.print(name); Serial.print('=');
  for(int i = 0; i < n; i++) { if(r[i] < 16) Serial.print('0'); Serial.print(r[i], HEX); }
  Serial.println();
}

void setup() {
  Serial.begin(115200);
  dy.begin(9600);
  cmd(0x13, 1, 25);
  delay(20);
  cmd(0x07, 2, 0, 4);
  delay(20);
  ask("state", 0x01, 5);
  ask("count", 0x0C, 6);
  ask("playing", 0x0D, 6);
  cmd(0x04);
  delay(20);
  ask("stopped", 0x01, 5);
  dy.write((uint8_t)0xAA); dy.write((uint8_t)0x02); dy.write((uint8_t)0x00); dy.write((uint8_t)0x00);   // bad checksum: ignored
  delay(20);
  ask("still", 0x01, 5);
  Serial.println(F("DY DONE"));
}

void loop() {}
