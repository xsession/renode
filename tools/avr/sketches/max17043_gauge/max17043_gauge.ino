// MAX17043 at 0x36 from its data sheet (no library installed; SparkFun's MAX1704x library does the same): version,
// quick-start, cell voltage and state of charge, then an alert threshold of 20 % that a 15 % cell crosses: ALRT in CONFIG
// and the ALRT pin (D2) low, cleared by writing CONFIG.
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <Wire.h>

const uint8_t ADDR = 0x36;

void put16(uint8_t reg, uint16_t v) {
  Wire.beginTransmission(ADDR); Wire.write(reg); Wire.write(v >> 8); Wire.write(v & 0xFF); Wire.endTransmission();
}

uint16_t get16(uint8_t reg) {
  Wire.beginTransmission(ADDR); Wire.write(reg); Wire.endTransmission();
  Wire.requestFrom(ADDR, (uint8_t)2);
  uint16_t v = Wire.read() << 8;
  return v | Wire.read();
}

void show() {
  Serial.print(F("vcell ")); Serial.print((get16(0x02) >> 4) * 1.25e-3, 4); Serial.println(F(" V"));
  uint16_t soc = get16(0x04);
  Serial.print(F("soc ")); Serial.print((soc >> 8) + (soc & 0xFF) / 256.0, 2); Serial.println(F(" %"));
}

void setup() {
  Serial.begin(115200);
  Wire.begin();
  pinMode(2, INPUT_PULLUP);
  Serial.print(F("version ")); Serial.println(get16(0x08));
  Serial.print(F("config 0x")); Serial.println(get16(0x0C), HEX);
  put16(0x06, 0x4000);                                    // quick-start
  delay(200);
  show();
  uint16_t config = get16(0x0C);
  put16(0x0C, (config & 0xFFE0) | (32 - 20));             // alert at 20 %
  Serial.print(F("threshold ")); Serial.println(32 - (get16(0x0C) & 0x1F));
}

void loop() {
  static bool done = false;
  if (done) return;
  if (!digitalRead(2)) {
    show();
    uint16_t config = get16(0x0C);
    Serial.print(F("alert ALRT ")); Serial.println((config >> 5) & 1);
    put16(0x0C, config & ~0x20);
    Serial.print(F("cleared pin ")); Serial.println(digitalRead(2));
    done = true;
  }
}
