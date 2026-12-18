// FT6206 read as Adafruit_FT6206 does it (that library is not installed): vendor ID A8 = 11, chip ID A3, threshold
// 80 = 128, then TD_STATUS 02 and the two point records from 03. -DPOLL=1 sets G_MODE A4 = 0 (INT low while touched; printed as INT= with each change).
#include <Wire.h>

static uint8_t rd(uint8_t reg) {
  Wire.beginTransmission(0x38);
  Wire.write(reg);
  Wire.endTransmission();
  Wire.requestFrom(0x38, 1);
  return Wire.read();
}

static void wr(uint8_t reg, uint8_t v) {
  Wire.beginTransmission(0x38);
  Wire.write(reg);
  Wire.write(v);
  Wire.endTransmission();
}

uint8_t last = 0;

void setup() {
  Serial.begin(115200);
  Wire.begin();
  Serial.print("VEND=");
  Serial.print(rd(0xA8), HEX);
  Serial.print(" CHIP=");
  Serial.println(rd(0xA3), HEX);
  wr(0x80, 128);
#if POLL
  wr(0xA4, 0);
#endif
  Serial.print("TH=");
  Serial.println(rd(0x80));
}

void loop() {
  uint8_t d[16];
  Wire.beginTransmission(0x38);
  Wire.write((uint8_t)0);
  Wire.endTransmission();
  Wire.requestFrom(0x38, 16);
  for (uint8_t i = 0; i < 16; i++) d[i] = Wire.read();
  uint8_t n = d[2] & 0x0F;
  if (n != last) {
    Serial.print("N=");
    Serial.print(n);
    for (uint8_t i = 0; i < n; i++) {
      uint8_t *p = d + 3 + 6 * i;
      Serial.print(" E"); Serial.print(p[0] >> 6);
      Serial.print(" ID"); Serial.print(p[2] >> 4);
      Serial.print(" "); Serial.print(((p[0] & 0x0F) << 8) | p[1]);
      Serial.print(","); Serial.print(((p[2] & 0x0F) << 8) | p[3]);
    }
    if (n == 0) { Serial.print(" E"); Serial.print(d[3] >> 6); }
#if POLL
    Serial.print(" INT="); Serial.print(digitalRead(2));   // polling mode: INT is low while a finger is down
#endif
    Serial.println();
    last = n;
  }
  delay(20);
}
