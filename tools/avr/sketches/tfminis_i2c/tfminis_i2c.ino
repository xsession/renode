// TFmini-S in I2C mode at 0x10 through Wire: the UART command frames written over I2C, answers read back
#include <Wire.h>

uint8_t cmd(const uint8_t *c, uint8_t n, uint8_t *ans, uint8_t m, uint16_t wait) {
  Wire.beginTransmission(0x10);
  Wire.write(c, n);
  Wire.endTransmission();
  delay(wait);
  Wire.requestFrom((uint8_t)0x10, m);
  uint8_t i = 0;
  while (Wire.available() && i < m) ans[i++] = Wire.read();
  return i;
}

void frame(const char *what, const uint8_t *c) {
  uint8_t b[9];
  cmd(c, 5, b, 9, 1);
  uint8_t s = 0;
  for (uint8_t i = 0; i < 8; i++) s += b[i];
  Serial.print(what); Serial.print(b[0] == 0x59 && b[1] == 0x59 && s == b[8] ? " ok" : " bad");
  Serial.print(" dist "); Serial.print((int16_t)(b[2] | (b[3] << 8)));
  Serial.print(" strength "); Serial.print(b[4] | (b[5] << 8));
  Serial.print(" temp "); Serial.println((b[6] | (b[7] << 8)) / 8 - 256);
}

void setup() {
  Serial.begin(9600);
  Wire.begin();
  const uint8_t ver[] = {0x5A, 0x04, 0x01, 0x5F};
  uint8_t a[7];
  cmd(ver, 4, a, 7, 100);
  Serial.print("version "); Serial.print(a[5]); Serial.print('.'); Serial.print(a[4]); Serial.print('.'); Serial.println(a[3]);
  const uint8_t cm[] = {0x5A, 0x05, 0x00, 0x01, 0x60};
  const uint8_t mm[] = {0x5A, 0x05, 0x00, 0x06, 0x65};
  frame("cm", cm);
  frame("mm", mm);
  delay(1500);                    // the strength saturates at 1 s
  frame("sat", cm);
  Serial.println("done");
}

void loop() {}
