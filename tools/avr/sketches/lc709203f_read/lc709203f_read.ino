// LC709203F at 0x0B from its data sheet, with the writes the Adafruit LC709203F library's begin() makes (library not
// installed): every word with its CRC-8 (poly 0x07), operational mode, APA, parameter 1, thermistor mode; then voltage,
// RSOC, ITE, temperature, the alarm on ALARMB (D2) and a write with a wrong CRC that must be ignored.
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <Wire.h>

const uint8_t ADDR = 0x0B;

uint8_t crc8(const uint8_t *d, uint8_t n) {
  uint8_t c = 0;
  while (n--) { c ^= *d++; for (uint8_t b = 0; b < 8; b++) c = c & 0x80 ? (c << 1) ^ 0x07 : c << 1; }
  return c;
}
void put16(uint8_t cmd, uint16_t v, bool good = true) {
  uint8_t f[4] = {0x16, cmd, (uint8_t)v, (uint8_t)(v >> 8)};
  Wire.beginTransmission(ADDR); Wire.write(cmd); Wire.write(f[2]); Wire.write(f[3]); Wire.write(crc8(f, 4) ^ (good ? 0 : 0xFF));
  Wire.endTransmission();
}
int32_t get16(uint8_t cmd) {
  Wire.beginTransmission(ADDR); Wire.write(cmd); Wire.endTransmission(false);
  Wire.requestFrom(ADDR, (uint8_t)3);
  uint8_t f[5] = {0x16, cmd, 0x17, (uint8_t)Wire.read(), (uint8_t)Wire.read()};
  uint8_t crc = Wire.read();
  if (crc8(f, 5) != crc) return -1;
  return f[3] | f[4] << 8;
}

void setup() {
  Serial.begin(115200);
  Wire.begin();
  pinMode(2, INPUT_PULLUP);
  Serial.print(F("param 0x")); Serial.println(get16(0x1A), HEX);
  Serial.print(F("thermistor b 0x")); Serial.println(get16(0x06), HEX);
  put16(0x15, 1);
  put16(0x0B, 0x10);
  put16(0x12, 1);
  put16(0x16, 1);
  Serial.print(F("mode ")); Serial.println(get16(0x15));
  Serial.print(F("voltage ")); Serial.println(get16(0x09));
  Serial.print(F("rsoc ")); Serial.println(get16(0x0D));
  Serial.print(F("ite ")); Serial.println(get16(0x0F) / 10.0, 1);
  Serial.print(F("temp ")); Serial.println(get16(0x08) / 10.0 - 273.15, 2);
  Serial.print(F("alarm pin ")); Serial.println(digitalRead(2));
  put16(0x13, 70);                                    // alarm at RSOC 70 %
  Serial.print(F("alarm 70 pin ")); Serial.println(digitalRead(2));
  put16(0x13, 10, false);                             // wrong CRC: ignored
  Serial.print(F("alarm level ")); Serial.println(get16(0x13));
}

void loop() {}
