// Telaire T6713 CO2 module on a Mega's Serial1 (Modbus RTU, slave 0x15, 19200 8E1), output on Serial:
// read gas ppm (15 04 13 8B 00 01 46 70 -> 15 04 02 MSB LSB CRC), firmware, status; ABC off (coil 03EE);
// change the slave address to 0x20 (holding 0FA5) and reset (coil 03E8): it answers at 0x20 afterwards.
uint8_t buf[12];

uint16_t crc16(const uint8_t *p, uint8_t n) {
  uint16_t c = 0xFFFF;
  for (uint8_t i = 0; i < n; i++) { c ^= p[i]; for (uint8_t k = 0; k < 8; k++) c = (c & 1) ? (c >> 1) ^ 0xA001 : c >> 1; }
  return c;
}

uint8_t xfer(uint8_t a, uint8_t fc, uint16_t reg, uint16_t val) {
  uint8_t q[8] = {a, fc, (uint8_t)(reg >> 8), (uint8_t)reg, (uint8_t)(val >> 8), (uint8_t)val};
  uint16_t c = crc16(q, 6);
  q[6] = c; q[7] = c >> 8;
  while (Serial1.available()) Serial1.read();
  Serial1.write(q, 8);
  delay(50);   // the manual's UART example waits 50 ms
  uint8_t n = 0;
  while (Serial1.available() && n < sizeof(buf)) buf[n++] = Serial1.read();
  if (n >= 5 && crc16(buf, n - 2) != (buf[n - 2] | buf[n - 1] << 8)) return 0xFF;
  return n;
}

void hex(uint8_t n) { for (uint8_t i = 0; i < n; i++) { if (buf[i] < 16) Serial.print('0'); Serial.print(buf[i], HEX); } Serial.println(); }

void setup() {
  Serial.begin(115200);
  Serial1.begin(19200, SERIAL_8E1);
  delay(100);
  uint8_t n = xfer(0x15, 0x04, 0x138B, 1); Serial.print(F("ppm-frame=")); hex(n);
  Serial.print(F("ppm=")); Serial.println(buf[3] << 8 | buf[4]);
  n = xfer(0x15, 0x04, 0x1389, 1); Serial.print(F("firmware=")); Serial.println(buf[3] << 8 | buf[4], HEX);
  n = xfer(0x15, 0x05, 0x03EE, 0x0000); Serial.print(F("abc-off=")); hex(n);
  n = xfer(0x15, 0x06, 0x0FA5, 0x0020); Serial.print(F("addr-write=")); hex(n);
  n = xfer(0x15, 0x05, 0x03E8, 0xFF00); Serial.print(F("reset-answer=")); Serial.println(n);
  n = xfer(0x15, 0x04, 0x138B, 1); Serial.print(F("old-addr=")); Serial.println(n);
  n = xfer(0x20, 0x04, 0x138B, 1); Serial.print(F("new-addr=")); Serial.print(n); Serial.print(' '); Serial.println(buf[3] << 8 | buf[4]);
  Serial.println(F("T6713 DONE"));
}

void loop() {}
