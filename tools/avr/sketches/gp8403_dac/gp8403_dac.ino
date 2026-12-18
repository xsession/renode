// GP8403 2-channel 0-10 V DAC at 0x58 (own sketch with the DFRobot_GP8403 register writes: range 0x01, data 0x02 / 0x04,
// code << 4, low byte first). Channel 0 -> A0 through a 1:1 divider. Copyright (c) 2026 embeddyn contributors. MIT License.
#include <Wire.h>
const uint8_t ADDR = 0x58;

void reg(uint8_t r, const uint8_t *d, int n) {
  Wire.beginTransmission(ADDR); Wire.write(r); Wire.write(d, n); Serial.print(F("ack=")); Serial.println(Wire.endTransmission());
}

void setup() {
  Serial.begin(115200);
  Wire.begin();
  uint8_t range10 = 0x11;
  reg(0x01, &range10, 1);
  uint16_t c = 2048 << 4;
  uint8_t d0[] = { (uint8_t)(c & 0xFF), (uint8_t)(c >> 8) };
  reg(0x02, d0, 2);
  delay(1);
  Serial.print(F("A0=")); Serial.println(analogRead(A0));
  uint16_t c1 = 1000 << 4;
  uint8_t d1[] = { (uint8_t)(c1 & 0xFF), (uint8_t)(c1 >> 8) };
  reg(0x04, d1, 2);
  uint8_t range5 = 0x00;
  reg(0x01, &range5, 1);
  delay(1);
  Serial.print(F("A0 5V=")); Serial.println(analogRead(A0));
  uint16_t c2 = 4095 << 4;
  uint8_t both[] = { (uint8_t)(c2 & 0xFF), (uint8_t)(c2 >> 8), (uint8_t)(c2 & 0xFF), (uint8_t)(c2 >> 8) };
  reg(0x02, both, 4);
  Serial.println(F("GP8403 DONE"));
}

void loop() {}
