// AD7705 on hardware SPI (CS D10, DRDY D2), written from the AD7705/AD7706 data sheet (no AD770X library installed):
// reset (32 ones), power-on register values, clock register for a 4.9152 MHz crystal (CLKDIV = 1, CLK = 1, 50 Hz),
// self-calibration of both channels, bipolar and unipolar readings, the DRDY bit of the communications register, a zero-scale
// system calibration and standby. Copyright (c) 2026 embeddyn contributors. MIT License.
#include <SPI.h>

const int CS = 10, DRDY = 2;

static void select(bool on) { digitalWrite(CS, on ? LOW : HIGH); }

static void writeBytes(const byte *b, int n) {
  SPI.beginTransaction(SPISettings(1000000, MSBFIRST, SPI_MODE3));
  select(true);
  for (int i = 0; i < n; i++) SPI.transfer(b[i]);
  select(false);
  SPI.endTransaction();
}

static unsigned long readReg(byte comm, int bytes) {   // comm: 0 RS2 RS1 RS0 1 STBY CH1 CH0
  SPI.beginTransaction(SPISettings(1000000, MSBFIRST, SPI_MODE3));
  select(true);
  SPI.transfer(comm);
  unsigned long v = 0;
  for (int i = 0; i < bytes; i++) v = v << 8 | SPI.transfer(0x00);
  select(false);
  SPI.endTransaction();
  return v;
}

static void writeReg(byte comm, byte value) {
  byte b[2] = {comm, value};
  writeBytes(b, 2);
}

static unsigned long waitDrdy(unsigned long limit) {
  unsigned long t = millis();
  while (digitalRead(DRDY) == HIGH && millis() - t < limit) {}
  return millis() - t;
}

static void hex(const char *name, unsigned long v) {
  Serial.print(name); Serial.print(' '); Serial.println(v, HEX);
}

void setup() {
  Serial.begin(115200);
  pinMode(CS, OUTPUT);
  select(false);
  pinMode(DRDY, INPUT);
  SPI.begin();

  const byte ones[4] = {0xFF, 0xFF, 0xFF, 0xFF};
  writeBytes(ones, 4);                                  // reset
  hex("setup", readReg(0x18, 1));                       // RS = 1, read: 01h
  hex("clock", readReg(0x28, 1));                       // RS = 2, read: 05h
  hex("offset", readReg(0x68, 3));                      // RS = 6: 1F4000h
  hex("gain", readReg(0x78, 3));                        // RS = 7: 5761ABh
  Serial.print("drdy idle "); Serial.println(digitalRead(DRDY));   // FSYNC = 1 at power-on: no conversions

  writeReg(0x20, 0x0C);                                 // clock: CLKDIV = 1, CLK = 1, FS = 00 -> 50 Hz
  hex("clock now", readReg(0x28, 1));

  writeReg(0x10, 0x40);                                 // CH 00: self-calibration, gain 1, bipolar, FSYNC = 0
  unsigned long t = waitDrdy(1000);                     // 9 output periods = 180 ms
  Serial.print("selfcal "); Serial.println(t >= 175 && t <= 190 ? "ok" : "bad");
  Serial.print("ch1 "); Serial.println(readReg(0x38, 2));
  Serial.print("comm after read "); Serial.println(readReg(0x08, 1), HEX);  // DRDY bit 1, R/W 1, CH 00

  writeReg(0x11, 0x4C);                                 // CH 01: self-calibration, gain 2, unipolar
  waitDrdy(1000);
  Serial.print("ch2 "); Serial.println(readReg(0x39, 2));
  t = millis();
  waitDrdy(100);                                        // the next word: one period (20 ms)
  unsigned long p = millis() - t;
  Serial.print("period "); Serial.println(p >= 18 && p <= 22 ? "ok" : "bad");
  Serial.print("comm ready "); Serial.println(readReg(0x09, 1), HEX);       // DRDY bit 0

  writeReg(0x10, 0x80);                                 // CH 00: zero-scale system calibration at the input of now
  t = waitDrdy(1000);                                   // 4 periods = 80 ms
  Serial.print("zscal "); Serial.println(t >= 75 && t <= 85 ? "ok" : "bad");
  Serial.print("ch1 zeroed "); Serial.println(readReg(0x38, 2));

  readReg(0x38, 2);
  const byte standby[1] = {0x04};                       // RS = 0, write, STBY = 1
  writeBytes(standby, 1);
  t = waitDrdy(200);
  Serial.print("standby "); Serial.println(t >= 200 ? "quiet" : "busy");
  Serial.println("end");
}

void loop() {}
