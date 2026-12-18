// RDM6300 reader on SoftwareSerial (RX D2) without a library (the rdm6300 library is not installed): frames are 0x02,
// 10 ASCII hex digits (version byte + 32-bit tag), 2 ASCII hex digits of checksum (XOR of the 5 bytes), 0x03. Prints a tag
// once when it arrives ("tag ... id ... frames"), and "gone" when no valid frame came for 300 ms (the library's default
// tag timeout); counts frames with a bad checksum.
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <SoftwareSerial.h>

SoftwareSerial rfid(2, 3);
char buf[14];
int pos = 0;
unsigned long lastFrame = 0, current = 0;
int frames = 0, bad = 0;
bool near = false;

int hexval(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  return -1;
}

void frame() {
  byte b[6];
  for (int i = 0; i < 6; i++) {
    int h = hexval(buf[1 + 2 * i]), l = hexval(buf[2 + 2 * i]);
    if (h < 0 || l < 0) { bad++; return; }
    b[i] = h * 16 + l;
  }
  if ((b[0] ^ b[1] ^ b[2] ^ b[3] ^ b[4]) != b[5]) { bad++; return; }
  unsigned long id = ((unsigned long)b[1] << 24) | ((unsigned long)b[2] << 16) | ((unsigned long)b[3] << 8) | b[4];
  frames++;
  lastFrame = millis();
  if (!near || id != current) {
    near = true;
    current = id;
    Serial.print(F("tag ver="));
    Serial.print(b[0], HEX);
    Serial.print(F(" id="));
    Serial.println(id);
  }
}

void setup() {
  Serial.begin(115200);
  rfid.begin(9600);
  Serial.println(F("rdm6300 ready"));
}

void loop() {
  while (rfid.available()) {
    char c = rfid.read();
    if (c == 0x02) pos = 0;
    if (pos < 14) buf[pos++] = c;
    if (pos == 14) {
      if (buf[0] == 0x02 && buf[13] == 0x03) frame();
      pos = 15;
    }
  }
  if (near && millis() - lastFrame > 300) {
    near = false;
    Serial.print(F("gone frames="));
    Serial.print(frames);
    Serial.print(F(" bad="));
    Serial.println(bad);
    frames = 0;
  }
}
