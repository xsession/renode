// SPS30 at 0x69 (SEL to GND) from its data sheet (no library installed): serial number and product type, then measuring
// with 16-bit integer output (the float output does not fit the AVR Wire buffer of 32 bytes, as Sensirion's library says):
// data-ready flag, the ten values with their CRCs checked, stop.
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <Wire.h>

const uint8_t ADDR = 0x69;

uint8_t crc8(uint8_t a, uint8_t b) {
  uint8_t c = 0xFF, d[2] = {a, b};
  for (uint8_t i = 0; i < 2; i++) {
    c ^= d[i];
    for (uint8_t k = 0; k < 8; k++) c = (c & 0x80) ? (c << 1) ^ 0x31 : c << 1;
  }
  return c;
}

void command(uint16_t cmd, int16_t arg = -1) {
  Wire.beginTransmission(ADDR); Wire.write(cmd >> 8); Wire.write(cmd & 0xFF);
  if (arg >= 0) { Wire.write(arg >> 8); Wire.write(arg & 0xFF); Wire.write(crc8(arg >> 8, arg & 0xFF)); }
  Wire.endTransmission();
}

bool words(uint16_t *w, uint8_t n) {
  Wire.requestFrom(ADDR, (uint8_t)(3 * n));
  bool ok = true;
  for (uint8_t i = 0; i < n; i++) {
    uint8_t h = Wire.read(), l = Wire.read(), c = Wire.read();
    if (crc8(h, l) != c) ok = false;
    w[i] = h << 8 | l;
  }
  return ok;
}

void text(uint16_t cmd, uint8_t n) {
  uint16_t w[10];
  command(cmd);
  bool ok = words(w, n);
  for (uint8_t i = 0; i < n; i++) {
    if (w[i] >> 8) Serial.write(w[i] >> 8);
    if (w[i] & 0xFF) Serial.write(w[i] & 0xFF);
  }
  Serial.println(ok ? F(" crc ok") : F(" crc bad"));
}

void setup() {
  Serial.begin(115200);
  Wire.begin();
  command(0xD304);                                        // reset
  delay(100);
  Serial.print(F("serial ")); text(0xD033, 8);
  Serial.print(F("type ")); text(0xD002, 4);
  uint16_t w[10];
  command(0xD100); words(w, 1);
  Serial.print(F("firmware ")); Serial.print(w[0] >> 8); Serial.print('.'); Serial.println(w[0] & 0xFF);
  command(0x0010, 0x0500);                                // start, 16-bit integers
  delay(20);
}

void loop() {
  static uint8_t n = 0;
  uint16_t w[10];
  command(0x0202); words(w, 1);
  if (!w[0]) { delay(100); return; }
  command(0x0300);
  bool ok = words(w, 10);
  Serial.print(F("PM1.0 ")); Serial.print(w[0]); Serial.print(F(" PM2.5 ")); Serial.print(w[1]);
  Serial.print(F(" PM4.0 ")); Serial.print(w[2]); Serial.print(F(" PM10 ")); Serial.print(w[3]); Serial.println(F(" ug/m3"));
  Serial.print(F("NC0.5 ")); Serial.print(w[4]); Serial.print(F(" NC10 ")); Serial.print(w[8]);
  Serial.print(F(" #/cm3 size ")); Serial.print(w[9]); Serial.print(F(" nm")); Serial.println(ok ? F(" crc ok") : F(" crc bad"));
  command(0x0202); words(w, 1);
  Serial.print(F("ready after read ")); Serial.println(w[0]);
  if (++n == 2) {
    command(0x0104);
    Serial.println(F("stopped"));
    while (1);
  }
}
