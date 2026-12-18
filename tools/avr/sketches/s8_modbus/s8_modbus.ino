// Senseair S8 over Modbus RTU on SoftwareSerial (RX D2 <- S8 TX, TX D3 -> S8 RX) of an Arduino Uno, the requests the
// S8_UART library (Josep Comas) sends, written from "Modbus on Senseair S8" (TDE2067): function 04 reads of IR29
// (firmware), IR26/IR27 (type ID), IR30/IR31 (sensor ID), IR4 (CO2), IR1 (status), IR22 (PWM); 03 read of HR32 (ABC
// period); 06 writes (echoed); background calibration (HR1 = 0, HR2 = 0x7C06, HR1 bit 5); exceptions.
#include <SoftwareSerial.h>

SoftwareSerial s8(2, 3);
uint8_t buf[16];

uint16_t crc16(const uint8_t *p, uint8_t n) {
  uint16_t c = 0xFFFF;
  for (uint8_t i = 0; i < n; i++) {
    c ^= p[i];
    for (uint8_t k = 0; k < 8; k++) c = (c & 1) ? (c >> 1) ^ 0xA001 : c >> 1;
  }
  return c;
}

// send a 6-byte PDU (+ CRC); returns the number of reply bytes (0 = nothing in 300 ms)
uint8_t xfer(uint8_t addr, uint8_t fc, uint16_t reg, uint16_t val, bool badCrc = false) {
  uint8_t q[8] = {addr, fc, (uint8_t)(reg >> 8), (uint8_t)reg, (uint8_t)(val >> 8), (uint8_t)val};
  uint16_t c = crc16(q, 6) ^ (badCrc ? 1 : 0);
  q[6] = c; q[7] = c >> 8;
  while (s8.available()) s8.read();
  s8.write(q, 8);
  uint8_t n = 0;
  unsigned long t0 = millis(), last = 0;
  while (millis() - t0 < 300) {
    if (s8.available()) { if (n < sizeof(buf)) buf[n++] = s8.read(); last = millis(); }
    else if (n && millis() - last > 10) break;
  }
  if (n >= 5 && crc16(buf, n - 2) != (buf[n - 2] | buf[n - 1] << 8)) return 0xFF;   // CRC error
  return n;
}

// one register (S8_UART style: quantity 1, 7-byte answer); -1 on error, -(0x100 + code) on an exception
long reg1(uint8_t fc, uint16_t reg) {
  uint8_t n = xfer(0xFE, fc, reg, 1);
  if (n == 5 && buf[1] == (fc | 0x80)) return -(0x100 + buf[2]);
  if (n != 7 || buf[0] != 0xFE || buf[1] != fc || buf[2] != 2) return -1;
  return (uint16_t)(buf[3] << 8 | buf[4]);
}

bool write1(uint16_t reg, uint16_t val) {
  uint8_t n = xfer(0xFE, 0x06, reg, val);
  uint8_t q[6] = {0xFE, 0x06, (uint8_t)(reg >> 8), (uint8_t)reg, (uint8_t)(val >> 8), (uint8_t)val};
  return n == 8 && memcmp(buf, q, 6) == 0;
}

void setup() {
  Serial.begin(115200);
  s8.begin(9600);
  delay(200);
  long fw = reg1(0x04, 0x1C);
  Serial.print(F("firmware=")); Serial.print(fw >> 8); Serial.print('.'); Serial.println(fw & 0xFF);
  long t1 = reg1(0x04, 0x19), t2 = reg1(0x04, 0x1A);
  Serial.print(F("type=")); Serial.println(((t1 & 0xFF) << 16) | t2, HEX);
  long i1 = reg1(0x04, 0x1D), i2 = reg1(0x04, 0x1E);
  Serial.print(F("id=")); Serial.println((i1 << 16) | i2, HEX);
  Serial.print(F("co2=")); Serial.println(reg1(0x04, 0x03));
  Serial.print(F("status=")); Serial.println(reg1(0x04, 0x00));
  Serial.print(F("pwm=")); Serial.println(reg1(0x04, 0x15));
  Serial.print(F("abc=")); Serial.println(reg1(0x03, 0x1F));
  Serial.print(F("abc-write=")); Serial.print(write1(0x1F, 0)); Serial.print(F(" abc=")); Serial.println(reg1(0x03, 0x1F));
  // the manual's example frame: FE 04 00 03 00 01 D5 C5
  uint8_t n = xfer(0xFE, 0x04, 0x03, 1);
  Serial.print(F("raw=")); for (uint8_t i = 0; i < n; i++) { if (buf[i] < 16) Serial.print('0'); Serial.print(buf[i], HEX); } Serial.println();
  // exceptions: reserved IR5, quantity 9, function 0x10 (not implemented), another address, wrong CRC
  Serial.print(F("reserved=")); Serial.println(-reg1(0x04, 0x04) - 0x100);
  n = xfer(0xFE, 0x04, 0x00, 9); Serial.print(F("qty9=")); Serial.print(buf[1], HEX); Serial.print(' '); Serial.println(buf[2]);
  n = xfer(0xFE, 0x10, 0x00, 1); Serial.print(F("fc10=")); Serial.print(buf[1], HEX); Serial.print(' '); Serial.println(buf[2]);
  Serial.print(F("addr5=")); Serial.println(xfer(0x05, 0x04, 0x03, 1));
  Serial.print(F("addr1=")); Serial.println(xfer(0x01, 0x04, 0x03, 1));
  Serial.print(F("badcrc=")); Serial.println(xfer(0xFE, 0x04, 0x03, 1, true));
  // background calibration (S8_UART manual_calibration): HR1 = 0, HR2 = 0x7C06; after 2.5 s HR1 bit 5
  Serial.print(F("cal=")); Serial.print(write1(0x00, 0)); Serial.println(write1(0x01, 0x7C06));
  Serial.print(F("ack-early=")); Serial.println(reg1(0x03, 0x00), HEX);
  delay(2500);
  Serial.print(F("ack=")); Serial.println(reg1(0x03, 0x00), HEX);
  Serial.print(F("co2-after=")); Serial.println(reg1(0x04, 0x03));
  Serial.println(F("S8 DONE"));
}

void loop() {}
