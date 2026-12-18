// MS5837-30BA / -02BA at 0x76 as the BlueRobotics MS5837 library talks to it (library not installed; the low-temperature limits are the data sheets' TEMP < 20 and < -15 C): reset, PROM with
// its CRC-4, the model from C1, D1/D2 at OSR 8192 and the data sheets' second-order compensation.
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <Wire.h>

const uint8_t ADDR = 0x76;
uint16_t C[8];

uint8_t crc4(uint16_t n_prom[]) {
  uint16_t n_rem = 0;
  n_prom[0] = n_prom[0] & 0x0FFF;
  n_prom[7] = 0;
  for (uint8_t i = 0; i < 16; i++) {
    n_rem ^= (i % 2 == 1) ? (n_prom[i >> 1] & 0x00FF) : (uint16_t)(n_prom[i >> 1] >> 8);
    for (uint8_t b = 8; b > 0; b--) n_rem = (n_rem & 0x8000) ? (n_rem << 1) ^ 0x3000 : (n_rem << 1);
  }
  return (n_rem >> 12) & 0x0F;
}

uint32_t adc(uint8_t cmd) {
  Wire.beginTransmission(ADDR); Wire.write(cmd); Wire.endTransmission();
  delay(20);
  Wire.beginTransmission(ADDR); Wire.write(0x00); Wire.endTransmission();
  Wire.requestFrom(ADDR, (uint8_t)3);
  uint32_t v = Wire.read(); v = v << 8 | Wire.read(); return v << 8 | Wire.read();
}

void setup() {
  Serial.begin(115200);
  Wire.begin();
  Wire.beginTransmission(ADDR); Wire.write(0x1E); Wire.endTransmission();
  delay(10);
  for (uint8_t i = 0; i < 7; i++) {
    Wire.beginTransmission(ADDR); Wire.write(0xA0 + i * 2); Wire.endTransmission();
    Wire.requestFrom(ADDR, (uint8_t)2);
    C[i] = (Wire.read() << 8) | Wire.read();
  }
  uint8_t stored = C[0] >> 12;
  uint16_t copy[8]; for (uint8_t i = 0; i < 8; i++) copy[i] = C[i];
  uint8_t calc = crc4(copy);
  Serial.print(F("crc ")); Serial.println(stored == calc ? F("ok") : F("bad"));
  Serial.print(F("version ")); Serial.println((C[0] >> 5) & 0x7F);
  bool is02 = C[1] > 37000;
  Serial.println(is02 ? F("model 02BA") : F("model 30BA"));
}

void loop() {
  int32_t D1 = adc(0x4A), D2 = adc(0x5A);
  int32_t dT = D2 - uint32_t(C[5]) * 256l;
  int32_t TEMP = 2000l + int64_t(dT) * C[6] / 8388608LL;
  int64_t OFF, SENS, Ti, OFFi, SENSi;
  bool is02 = C[1] > 37000;
  if (is02) {
    OFF = int64_t(C[2]) * 131072l + (int64_t(C[4]) * dT) / 64l;
    SENS = int64_t(C[1]) * 65536l + (int64_t(C[3]) * dT) / 128l;
    if (TEMP < 2000) {
      Ti = (11 * int64_t(dT) * int64_t(dT)) / 34359738368LL;
      OFFi = (31 * (TEMP - 2000) * (TEMP - 2000)) / 8;
      SENSi = (63 * (TEMP - 2000) * (TEMP - 2000)) / 32;
    } else { Ti = OFFi = SENSi = 0; }
  } else {
    OFF = int64_t(C[2]) * 65536l + (int64_t(C[4]) * dT) / 128l;
    SENS = int64_t(C[1]) * 32768l + (int64_t(C[3]) * dT) / 256l;
    if (TEMP < 2000) {
      Ti = (3 * int64_t(dT) * int64_t(dT)) / 8589934592LL;
      OFFi = (3 * (TEMP - 2000) * (TEMP - 2000)) / 2;
      SENSi = (5 * (TEMP - 2000) * (TEMP - 2000)) / 8;
      if (TEMP < -1500) {
        OFFi += 7 * (TEMP + 1500l) * (TEMP + 1500l);
        SENSi += 4 * (TEMP + 1500l) * (TEMP + 1500l);
      }
    } else {
      Ti = 2 * (int64_t(dT) * dT) / 137438953472LL;
      OFFi = (1 * (TEMP - 2000) * (TEMP - 2000)) / 16;
      SENSi = 0;
    }
  }
  int64_t OFF2 = OFF - OFFi, SENS2 = SENS - SENSi;
  TEMP -= Ti;
  int32_t P = is02 ? (((D1 * SENS2) / 2097152l - OFF2) / 32768l) : (((D1 * SENS2) / 2097152l - OFF2) / 8192l);
  Serial.print(F("pressure ")); Serial.print(is02 ? P / 100.0 : P / 10.0, 2);
  Serial.print(F(" mbar temp ")); Serial.println(TEMP / 100.0, 2);
  delay(300);
}
