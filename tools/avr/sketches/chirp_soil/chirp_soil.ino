// Chirp! I2C soil moisture sensor, written from the register table of github.com/Miceuz/i2c-moisture-sensor (the
// I2CSoilMoistureSensor library is not installed): version, address, the read-twice rule (each read answers the previous
// measurement and starts a new one; wait for GET_BUSY = 0), temperature, a light measurement, SET_ADDRESS twice.
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <Wire.h>

const byte ADDR = 0x20;

static void cmd(byte reg) { Wire.beginTransmission(ADDR); Wire.write(reg); Wire.endTransmission(); }

static unsigned int read16(byte reg) {
  cmd(reg);
  Wire.requestFrom(ADDR, (byte)2);
  unsigned int v = Wire.read() << 8;
  return v | Wire.read();
}

static byte read8(byte reg) {
  cmd(reg);
  Wire.requestFrom(ADDR, (byte)1);
  return Wire.read();
}

static unsigned long waitIdle() {
  unsigned long t = millis();
  while (read8(0x09) && millis() - t < 3000) {}
  return millis() - t;
}

void setup() {
  Serial.begin(115200);
  Wire.begin();
  cmd(0x06);                                   // RESET
  delay(50);
  Serial.print("version "); Serial.println(read8(0x07), HEX);
  Serial.print("address "); Serial.println(read8(0x02), HEX);
  Serial.print("first cap "); Serial.println(read16(0x00));      // before any measurement: 0
  waitIdle();
  Serial.print("cap "); Serial.println(read16(0x00));
  read16(0x05);
  waitIdle();
  Serial.print("temp "); Serial.println((int)read16(0x05) / 10.0, 1);
  Serial.print("light before "); Serial.println(read16(0x04));
  cmd(0x03);                                   // MEASURE_LIGHT
  Serial.print("busy "); Serial.println(read8(0x09));
  Serial.print("light during "); Serial.println(read16(0x04));
  waitIdle();
  Serial.print("light "); Serial.println(read16(0x04));
  Wire.beginTransmission(ADDR); Wire.write(0x01); Wire.write(0x21); Wire.endTransmission();
  Serial.print("after one "); Serial.println(read8(0x02), HEX);   // the first write alone changes nothing
  Wire.beginTransmission(ADDR); Wire.write(0x01); Wire.write(0x21); Wire.endTransmission();
  Wire.beginTransmission(ADDR); Wire.write(0x01); Wire.write(0x21); Wire.endTransmission();
  Serial.print("after two "); Serial.println(read8(0x02), HEX);
  Serial.println("end");
}

void loop() {}
