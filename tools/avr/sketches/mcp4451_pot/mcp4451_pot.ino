// MCP4451 quad digital pot at 0x2C (own sketch from the command byte format of the family data sheet DS22265A): wiper 0
// -> A0, wiper 1 -> A1 (each pot between 5 V and GND). Copyright (c) 2026 embeddyn contributors. MIT License.
#include <Wire.h>
const uint8_t ADDR = 0x2C;

uint16_t readReg(uint8_t a) {
  Wire.beginTransmission(ADDR); Wire.write((a << 4) | 0x0C); Wire.endTransmission(false);
  Wire.requestFrom(ADDR, (uint8_t)2);
  uint16_t hi = Wire.read(), lo = Wire.read();
  return (hi << 8) | lo;
}
void writeReg(uint8_t a, uint16_t v) {
  Wire.beginTransmission(ADDR); Wire.write((a << 4) | ((v >> 8) & 3)); Wire.write(v & 0xFF); Wire.endTransmission();
}
void incdec(uint8_t a, bool inc, int n) {
  Wire.beginTransmission(ADDR);
  for(int i = 0; i < n; i++) Wire.write((a << 4) | (inc ? 0x04 : 0x08));     // continuous increments
  Wire.endTransmission();
}
void p(const char *k, long v) { Serial.print(k); Serial.print('='); Serial.println(v); }

void setup() {
  Serial.begin(115200);
  Wire.begin();
  p("w0 por", readReg(0x00)); p("tcon0 por", readReg(0x04)); p("A0 por", analogRead(A0));
  writeReg(0x00, 200); p("w0", readReg(0x00)); p("A0", analogRead(A0));
  writeReg(0x00, 256); p("w0 full", readReg(0x00)); p("A0 full", analogRead(A0));
  incdec(0x00, true, 3); p("w0 inc at full", readReg(0x00));
  incdec(0x01, true, 3); p("w1 inc3", readReg(0x01));
  incdec(0x06, false, 5); p("w2 dec5", readReg(0x06));
  writeReg(0x07, 0); incdec(0x07, false, 1); p("w3 dec at 0", readReg(0x07));
  writeReg(0x04, 0xFB); p("tcon0", readReg(0x04)); p("A0 a open", analogRead(A0));    // R0A = 0
  writeReg(0x04, 0xFF); p("A1", analogRead(A1));
  Serial.println(F("POT DONE"));
}

void loop() {}
