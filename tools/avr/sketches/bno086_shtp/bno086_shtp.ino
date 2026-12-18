// BNO086 at 0x4A over SHTP (CEVA SH-2 reference; no BNO08x library installed): soft reset, wait for H_INTN (D2, low), read the
// advertisement and the reset-complete packets, send a product ID request (0xF9) on channel 2, print the 0xF8 response,
// then enable the rotation vector (Set Feature 0xFD) and print one report's report ID.
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <Wire.h>

const uint8_t ADDR = 0x4A;
uint8_t seq[6];
uint8_t buf[32];

// Reads one cargo; returns its channel and keeps up to 32 bytes of it.
int readPacket(uint16_t *length) {
  Wire.requestFrom(ADDR, (uint8_t)4);
  uint8_t h[4];
  for (uint8_t i = 0; i < 4; i++) h[i] = Wire.read();
  uint16_t len = (h[0] | h[1] << 8) & 0x7FFF;
  *length = len;
  if (len <= 4) return -1;
  uint16_t want = len > 32 ? 32 : len;
  Wire.requestFrom(ADDR, (uint8_t)want);
  for (uint8_t i = 0; i < want; i++) buf[i] = Wire.read();
  return h[2];
}

void send(uint8_t channel, const uint8_t *d, uint8_t n) {
  Wire.beginTransmission(ADDR);
  Wire.write(n + 4); Wire.write(0); Wire.write(channel); Wire.write(seq[channel]++);
  for (uint8_t i = 0; i < n; i++) Wire.write(d[i]);
  Wire.endTransmission();
}

void setup() {
  Serial.begin(115200);
  Wire.begin();
  pinMode(2, INPUT_PULLUP);
  const uint8_t reset[] = {1};
  send(1, reset, 1);                                   // soft reset on the executable channel, as the libraries do
  while (digitalRead(2)) {}
  uint16_t len;
  int ch;
  for (uint8_t i = 0; i < 10; i++) {                   // the advertisement (in pieces), reset complete, 0xF1
    ch = readPacket(&len);
    Serial.print(F("packet channel ")); Serial.print(ch); Serial.print(F(" length ")); Serial.println(len);
    if (ch == 2) break;
  }
  const uint8_t ask[] = {0xF9, 0x00};
  send(2, ask, 2);
  delay(10);
  do { ch = readPacket(&len); } while (ch != 2 || buf[4] != 0xF8);
  Serial.print(F("product id 0x")); Serial.print(buf[4], HEX); Serial.print(F(" part "));
  Serial.println((uint32_t)buf[8] | (uint32_t)buf[9] << 8 | (uint32_t)buf[10] << 16 | (uint32_t)buf[11] << 24);
  const uint8_t feature[] = {0xFD, 0x05, 0, 0, 0, 0x10, 0x27, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};   // 10 ms
  send(2, feature, sizeof feature);
  for (uint8_t tries = 0; tries < 20; tries++) {
    delay(20);
    ch = readPacket(&len);
    if (ch == 3) {
      Serial.print(F("report 0x")); Serial.print(buf[4], HEX); Serial.print(F(" then 0x")); Serial.println(buf[9], HEX);
      break;
    }
  }
}

void loop() {}
