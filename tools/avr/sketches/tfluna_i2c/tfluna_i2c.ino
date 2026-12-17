// TF-Luna in I2C mode at 0x10 through Wire (registers of the product manual's appendix III)
#include <Wire.h>

uint8_t rd(uint8_t reg, uint8_t *buf, uint8_t n) {
  Wire.beginTransmission(0x10);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return 0;
  Wire.requestFrom((uint8_t)0x10, n);
  uint8_t i = 0;
  while (Wire.available() && i < n) buf[i++] = Wire.read();
  return i;
}

void wr(uint8_t reg, uint8_t v) {
  Wire.beginTransmission(0x10);
  Wire.write(reg);
  Wire.write(v);
  Wire.endTransmission();
}

void show(const char *what) {
  uint8_t b[6];
  uint8_t n = rd(0x00, b, 6);
  Serial.print(what); Serial.print(" n "); Serial.print(n);
  Serial.print(" dist "); Serial.print(b[0] | (b[1] << 8));
  Serial.print(" amp "); Serial.print(b[2] | (b[3] << 8));
  Serial.print(" temp "); Serial.println((int16_t)(b[4] | (b[5] << 8)));
}

void setup() {
  Serial.begin(9600);
  Wire.begin();
  uint8_t v[3];
  rd(0x0A, v, 3);
  Serial.print("version "); Serial.print(v[2]); Serial.print('.'); Serial.print(v[1]); Serial.print('.'); Serial.println(v[0]);
  uint8_t fps[2];
  rd(0x26, fps, 2);
  Serial.print("fps "); Serial.println(fps[0] | (fps[1] << 8));
  show("cont");
  wr(0x23, 1);                    // trigger mode
  wr(0x24, 1);                    // one shot
  delay(1500);                    // the target moves at 1 s
  show("trig");
  wr(0x24, 1);
  show("trig2");
  Serial.println("done");
}

void loop() {}
