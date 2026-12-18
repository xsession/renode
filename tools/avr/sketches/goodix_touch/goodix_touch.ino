// Goodix GT911 / GT9271 / GT1151 read with Wire from the registers of the GT1151Q programming guide and the Linux goodix
// driver: product ID 0x8140 (4 ASCII bytes), status 0x814E (bit 7 ready, bits 3-0 points), 8-byte records from 0x814F,
// then (GT1151, -DCHECKSUM=1) the key value and a checksum byte; the host writes 0 to 0x814E. Address ADDR (0x5D default).
#include <Wire.h>
#ifndef ADDR
#define ADDR 0x5D
#endif

static void reg_read(uint16_t reg, uint8_t *buf, uint8_t n) {
  Wire.beginTransmission(ADDR);
  Wire.write(reg >> 8);
  Wire.write(reg & 0xFF);
  Wire.endTransmission();
  Wire.requestFrom((uint8_t)ADDR, n);
  for (uint8_t i = 0; i < n; i++) buf[i] = Wire.read();
}

static void reg_write(uint16_t reg, uint8_t v) {
  Wire.beginTransmission(ADDR);
  Wire.write(reg >> 8);
  Wire.write(reg & 0xFF);
  Wire.write(v);
  Wire.endTransmission();
}

void setup() {
  Serial.begin(115200);
  Wire.begin();
  uint8_t id[5] = {0};
  reg_read(0x8140, id, 4);
  Serial.print("ID=");
  Serial.println((char *)id);
}

void loop() {
  uint8_t status;
  reg_read(0x814E, &status, 1);
  if (status & 0x80) {
    uint8_t n = status & 0x0F;
    uint8_t sum = status;
    Serial.print("N=");
    Serial.print(n);
    for (uint8_t i = 0; i < n; i++) {
      uint8_t p[8];
      reg_read(0x814F + 8 * i, p, 8);
      for (uint8_t k = 0; k < 8; k++) sum += p[k];
      if (i == 0 || i == n - 1) {
        Serial.print(" P"); Serial.print(i); Serial.print("=");
        Serial.print(p[1] | (p[2] << 8)); Serial.print(",");
        Serial.print(p[3] | (p[4] << 8));
      }
    }
#if CHECKSUM
    uint8_t tail[2];
    reg_read(0x814F + 8 * n, tail, 2);
    sum += tail[0] + tail[1];
    Serial.print(sum == 0 ? " CK=ok" : " CK=bad");
#endif
    Serial.println();
    reg_write(0x814E, 0);
  }
  delay(30);
}
