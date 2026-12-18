// ADXL362 on SPI (mode 0, CS on D10) with the commands of its data sheet (0x0A write, 0x0B read); the annem ADXL362 library
// is not installed. IDs, soft reset, ±4 g at 100 Hz, DATA_RDY on INT1 (D2, active high), one 12-bit sample and temperature.
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <SPI.h>

void put8(uint8_t reg, uint8_t v) { digitalWrite(10, LOW); SPI.transfer(0x0A); SPI.transfer(reg); SPI.transfer(v); digitalWrite(10, HIGH); }
void getN(uint8_t reg, uint8_t *d, uint8_t n) {
  digitalWrite(10, LOW); SPI.transfer(0x0B); SPI.transfer(reg);
  for (uint8_t i = 0; i < n; i++) d[i] = SPI.transfer(0);
  digitalWrite(10, HIGH);
}

void setup() {
  Serial.begin(115200);
  pinMode(10, OUTPUT); digitalWrite(10, HIGH);
  pinMode(2, INPUT);
  SPI.begin(); SPI.beginTransaction(SPISettings(1000000, MSBFIRST, SPI_MODE0));
  uint8_t id[3];
  getN(0x00, id, 3);
  Serial.print(F("ids ")); Serial.print(id[0], HEX); Serial.print(' '); Serial.print(id[1], HEX); Serial.print(' '); Serial.println(id[2], HEX);
  put8(0x1F, 0x52);                                   // soft reset
  delay(10);
  put8(0x2C, 0x53);                                   // ±4 g, 100 Hz
  put8(0x2A, 0x01);                                   // DATA_RDY on INT1
  put8(0x2D, 0x02);                                   // measure
  while (!digitalRead(2)) {}
  uint8_t d[8];
  getN(0x0E, d, 8);
  int16_t v[4];
  for (uint8_t i = 0; i < 4; i++) v[i] = (int16_t)(d[2 * i + 1] << 8 | d[2 * i]);
  Serial.print(F("accel ")); Serial.print(v[0] * 0.002, 3); Serial.print(' '); Serial.print(v[1] * 0.002, 3);
  Serial.print(' '); Serial.println(v[2] * 0.002, 3);
  Serial.print(F("temp ")); Serial.println((v[3] - 350) * 0.065 + 25, 2);
  uint8_t s; getN(0x0B, &s, 1);
  Serial.print(F("status after read ")); Serial.println(s & 1);
}

void loop() {}
