// TMP1075 at 0x48 from its data sheet (no TMP1075 library installed): DIEID, the power-on configuration and limits, a
// temperature, then HLIM 30 C / LLIM 28 C in comparator mode: ALERT (D2) low above HLIM, high again below LLIM; then
// interrupt mode, where a read releases it; then shutdown with a one-shot conversion.
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <Wire.h>

const uint8_t ADDR = 0x48;

uint16_t get16(uint8_t reg) {
  Wire.beginTransmission(ADDR); Wire.write(reg); Wire.endTransmission();
  Wire.requestFrom(ADDR, (uint8_t)2);
  uint16_t v = Wire.read() << 8;
  return v | Wire.read();
}

void put16(uint8_t reg, uint16_t v) {
  Wire.beginTransmission(ADDR); Wire.write(reg); Wire.write(v >> 8); Wire.write(v & 0xFF); Wire.endTransmission();
}

float temp() { return ((int16_t)get16(0x00) >> 4) * 0.0625; }

void setup() {
  Serial.begin(115200);
  Wire.begin();
  pinMode(2, INPUT_PULLUP);
  Serial.print(F("before first ")); Serial.println(temp(), 4);
  delay(40);
  Serial.print(F("die 0x")); Serial.println(get16(0x0F), HEX);
  Serial.print(F("cfg 0x")); Serial.println(get16(0x01), HEX);
  Serial.print(F("llim 0x")); Serial.print(get16(0x02), HEX); Serial.print(F(" hlim 0x")); Serial.println(get16(0x03), HEX);
  Serial.print(F("temp ")); Serial.println(temp(), 4);
  put16(0x03, 30 * 256);
  put16(0x02, 28 * 256);
  put16(0x01, 0x00FF);                                 // comparator, active low, one fault, 27.5 ms
}

void loop() {
  static int last = -1;
  static unsigned long t0 = millis();
  int pin = digitalRead(2);
  if (pin != last) {
    last = pin;
    Serial.print(F("alert ")); Serial.print(pin); Serial.print(F(" at ")); Serial.println(temp(), 4);
  }
  if (millis() - t0 > 2200) {
    put16(0x01, 0x02FF);                               // interrupt mode
    Serial.println(F("interrupt mode"));
    while (digitalRead(2)) {}
    Serial.print(F("int at ")); Serial.println(temp(), 4);
    Serial.print(F("after read ")); Serial.println(digitalRead(2));
    put16(0x01, 0x01FF);                               // shutdown
    delay(100);
    float before = temp();
    put16(0x01, 0x81FF);                               // one-shot
    delay(10);
    Serial.print(F("shutdown ")); Serial.print(before, 4); Serial.print(F(" one-shot ")); Serial.println(temp(), 4);
    Serial.println(F("TMP1075 DONE"));
    while (1);
  }
}
