// MS5803-14BA as the SparkFun MS5803-14BA library computes it (library not installed), over SPI (PS low, CSB on D10) or
// I2C (-DUSE_I2C, 0x76): reset, 8 PROM words with the CRC-4 of AN520 in word 7, D1/D2 at OSR 4096 and the data sheet's
// second-order compensation. P in mbar (0.1 mbar per digit).
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <SPI.h>
#include <Wire.h>

uint16_t C[8];

#ifdef USE_I2C
void command(uint8_t c) { Wire.beginTransmission(0x76); Wire.write(c); Wire.endTransmission(); }
uint32_t readBytes(uint8_t c, uint8_t n) {
  command(c);
  Wire.requestFrom((uint8_t)0x76, n);
  uint32_t v = 0; for (uint8_t i = 0; i < n; i++) v = v << 8 | Wire.read();
  return v;
}
#else
void command(uint8_t c) { digitalWrite(10, LOW); SPI.transfer(c); digitalWrite(10, HIGH); }
uint32_t readBytes(uint8_t c, uint8_t n) {
  digitalWrite(10, LOW);
  SPI.transfer(c);
  uint32_t v = 0; for (uint8_t i = 0; i < n; i++) v = v << 8 | SPI.transfer(0);
  digitalWrite(10, HIGH);
  return v;
}
#endif

uint32_t adc(uint8_t cmd) { command(cmd); delay(10); return readBytes(0x00, 3); }

void setup() {
  Serial.begin(115200);
#ifdef USE_I2C
  Wire.begin();
#else
  pinMode(10, OUTPUT); digitalWrite(10, HIGH);
  SPI.begin();
  SPI.beginTransaction(SPISettings(1000000, MSBFIRST, SPI_MODE0));
#endif
  command(0x1E);
  delay(3);
  for (uint8_t i = 0; i < 8; i++) C[i] = readBytes(0xA0 + 2 * i, 2);
  uint16_t n_rem = 0, crc = C[7] & 0x0F;
  uint16_t w[8]; for (uint8_t i = 0; i < 8; i++) w[i] = C[i];
  w[7] &= 0xFF00;
  for (uint8_t cnt = 0; cnt < 16; cnt++) {
    n_rem ^= (cnt & 1) ? (w[cnt >> 1] & 0xFF) : (w[cnt >> 1] >> 8);
    for (uint8_t b = 8; b > 0; b--) n_rem = (n_rem & 0x8000) ? (n_rem << 1) ^ 0x3000 : (n_rem << 1);
  }
  Serial.print(F("crc ")); Serial.println(((n_rem >> 12) & 0xF) == crc ? F("ok") : F("bad"));
}

void loop() {
  int32_t D1 = adc(0x48), D2 = adc(0x58);
  int32_t dT = D2 - ((int32_t)C[5] << 8);
  int32_t TEMP = 2000 + ((int64_t)dT * C[6] >> 23);
  int64_t OFF = ((int64_t)C[2] << 16) + (((int64_t)C[4] * dT) >> 7);
  int64_t SENS = ((int64_t)C[1] << 15) + (((int64_t)C[3] * dT) >> 8);
  int64_t T2, OFF2, SENS2;
  if (TEMP < 2000) {
    T2 = 3 * ((int64_t)dT * dT) >> 33;
    OFF2 = 3 * ((int64_t)(TEMP - 2000) * (TEMP - 2000)) / 2;
    SENS2 = 5 * ((int64_t)(TEMP - 2000) * (TEMP - 2000)) / 8;
    if (TEMP < -1500) {
      OFF2 += 7 * ((int64_t)(TEMP + 1500) * (TEMP + 1500));
      SENS2 += 4 * ((int64_t)(TEMP + 1500) * (TEMP + 1500));
    }
  } else {
    T2 = 7 * ((int64_t)dT * dT) >> 37;
    OFF2 = ((int64_t)(TEMP - 2000) * (TEMP - 2000)) / 16;
    SENS2 = 0;
  }
  TEMP -= T2; OFF -= OFF2; SENS -= SENS2;
  int32_t P = (((D1 * SENS) >> 21) - OFF) >> 15;
  Serial.print(F("pressure ")); Serial.print(P / 10.0, 1);
  Serial.print(F(" mbar temp ")); Serial.println(TEMP / 100.0, 2);
  delay(300);
}
