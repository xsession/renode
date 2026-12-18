// Energy metering chips on the Mega's UARTs, without libraries: BL0942 on Serial1 (4800 8N1; request 0x58 0xAA, 23-byte
// answer, values with the 1 mOhm / 5 x 390k:510R front end's scales), CSE7766 on Serial2 (4800 8E1; 24-byte frames
// 0x55 0x5A ..., value = coefficient / cycle) and on Serial3 opened as 8N1 (nothing must arrive).
// Copyright (c) 2026 embeddyn contributors. MIT License.
byte b[32];

unsigned long le24(int i) { return (unsigned long)b[i] | ((unsigned long)b[i + 1] << 8) | ((unsigned long)b[i + 2] << 16); }
unsigned long be24(int i) { return ((unsigned long)b[i] << 16) | ((unsigned long)b[i + 1] << 8) | b[i + 2]; }

void bl0942() {
  while (Serial1.available()) Serial1.read();
  Serial1.write(0x58);
  Serial1.write(0xAA);
  int n = 0;
  unsigned long t = millis();
  while (n < 23 && millis() - t < 100) if (Serial1.available()) b[n++] = Serial1.read();
  if (n < 23) { Serial.println(F("bl timeout")); return; }
  byte sum = 0x58;
  for (int i = 0; i < 22; i++) sum += b[i];
  if ((byte)(sum ^ 0xFF) != b[22]) { Serial.println(F("bl checksum")); return; }
  long watt = le24(10);
  if (watt & 0x800000) watt -= 0x1000000L;
  unsigned int freq = b[16] | (b[17] << 8);
  Serial.print(F("bl head=")); Serial.print(b[0], HEX);
  Serial.print(F(" V=")); Serial.print(le24(4) / 15883.34116, 1);
  Serial.print(F(" I=")); Serial.print(le24(1) / 251065.6814, 3);
  Serial.print(F(" P=")); Serial.print(watt / 623.0270705, 1);
  Serial.print(F(" Wh=")); Serial.print((long)(le24(13) / 5347.484240 * 1000.0));
  Serial.print(F(" f=")); Serial.println(1000000.0 / freq, 2);
}

void cse7766(HardwareSerial &port, const char *name) {
  // wait for a frame: state byte, 0x5A, 21 bytes, checksum
  int n = 0;
  unsigned long t = millis();
  while (n < 24 && millis() - t < 200) {
    if (!port.available()) continue;
    byte c = port.read();
    if (n == 1 && c != 0x5A) n = 0;
    if (n == 0 && !(c == 0x55 || c == 0xAA || (c & 0xF0) == 0xF0)) continue;
    b[n++] = c;
  }
  Serial.print(name);
  if (n < 24) { Serial.println(F(" nothing")); return; }
  byte sum = 0;
  for (int i = 2; i <= 22; i++) sum += b[i];
  if (sum != b[23]) { Serial.println(F(" checksum")); return; }
  Serial.print(F(" state=")); Serial.print(b[0], HEX);
  Serial.print(F(" adj=")); Serial.print(b[20], HEX);
  Serial.print(F(" V=")); Serial.print((float)be24(2) / be24(5), 1);
  Serial.print(F(" I=")); Serial.print((b[20] & 0x20) ? (float)be24(8) / be24(11) : 0.0, 3);
  Serial.print(F(" P=")); Serial.print((b[0] & 0x02) && b[0] != 0x55 ? 0.0 : (float)be24(14) / be24(17), 1);
  Serial.print(F(" cf=")); Serial.println((unsigned int)(b[21] << 8 | b[22]));
}

void setup() {
  Serial.begin(115200);
  Serial1.begin(4800);
  Serial2.begin(4800, SERIAL_8E1);
  Serial3.begin(4800);
}

void loop() {
  bl0942();
  while (Serial2.available()) Serial2.read();
  cse7766(Serial2, "cse");
  while (Serial3.available()) Serial3.read();
  cse7766(Serial3, "cse8n1");
  delay(200);
}
