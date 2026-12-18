// ADS1220 on hardware SPI mode 1 (CS D10, DRDY D2), written from the data sheet SBAS501D (Protocentral_ADS1220 and ADS1220_WE
// are not installed): RESET, RREG/WREG, continuous conversions read without a command (the data buffer comes out first),
// the conversion period, single-shot by a register write, the temperature sensor, the AVDD/4 monitor, clipping, POWERDOWN.
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <SPI.h>

const int CS = 10, DRDY = 2;

static void begin() { SPI.beginTransaction(SPISettings(1000000, MSBFIRST, SPI_MODE1)); digitalWrite(CS, LOW); }
static void end() { digitalWrite(CS, HIGH); SPI.endTransaction(); }

static void command(byte c) { begin(); SPI.transfer(c); end(); }

static void writeRegs(byte r0, byte r1, byte r2, byte r3) {
  begin(); SPI.transfer(0x43); SPI.transfer(r0); SPI.transfer(r1); SPI.transfer(r2); SPI.transfer(r3); end();  // WREG 0, 4
}

static void printRegs() {
  begin(); SPI.transfer(0x23);                               // RREG 0, 4
  Serial.print("regs");
  for (int i = 0; i < 4; i++) { Serial.print(' '); Serial.print(SPI.transfer(0x00), HEX); }
  end();
  Serial.println();
}

static long readData(bool rdata) {
  begin();
  if (rdata) SPI.transfer(0x10);
  long v = 0;
  for (int i = 0; i < 3; i++) v = v << 8 | SPI.transfer(0x00);
  end();
  if (v & 0x800000) v |= 0xFF000000;
  return v;
}

static unsigned long waitDrdy(unsigned long limit) {
  unsigned long t = millis();
  while (digitalRead(DRDY) == HIGH && millis() - t < limit) {}
  return millis() - t;
}

void setup() {
  Serial.begin(115200);
  pinMode(CS, OUTPUT); digitalWrite(CS, HIGH);
  pinMode(DRDY, INPUT);
  SPI.begin();
  delay(100);
  Serial.print("powerup drdy "); Serial.println(digitalRead(DRDY));   // the power-up conversion is done: low

  command(0x06);                                             // RESET
  delayMicroseconds(100);
  printRegs();
  writeRegs(0x06, 0x04, 0x00, 0x00);                         // AIN0-AIN1, gain 8, PGA on; 20 SPS normal, continuous; internal ref
  printRegs();
  command(0x08);                                             // START/SYNC
  unsigned long t = waitDrdy(200);
  Serial.print("first "); Serial.println(t >= 49 && t <= 51 ? "ok" : "bad");
  Serial.print("diff "); Serial.println(readData(false));    // read directly, DIN low
  t = millis();
  waitDrdy(200);
  t = millis() - t;
  Serial.print("period "); Serial.println(t >= 48 && t <= 51 ? "ok" : "bad");
  Serial.print("rdata "); Serial.println(readData(true));

  writeRegs(0x06, 0x02, 0x00, 0x00);                         // single-shot, temperature sensor: the write starts a conversion
  waitDrdy(200);
  long tc = readData(false) >> 10;                           // 14 bits, left-justified
  Serial.print("temp "); Serial.println(tc * 0.03125, 3);

  writeRegs(0xD0, 0x00, 0x00, 0x00);                         // (AVDD - AVSS) / 4 monitor, single-shot
  waitDrdy(200);
  Serial.print("avdd4 "); Serial.println(readData(false));

  writeRegs(0x86, 0xC0, 0x00, 0x00);                         // AIN0 - AVSS, gain 8 (PGA on), 1000 SPS single-shot: clips
  waitDrdy(20);
  Serial.print("clip "); Serial.println(readData(false));

  writeRegs(0x06, 0xC4, 0x00, 0x00);                         // 1000 SPS continuous
  command(0x08);
  waitDrdy(20);
  readData(false);
  command(0x02);                                             // POWERDOWN: after the conversion that runs, no more
  waitDrdy(20);
  readData(false);
  t = waitDrdy(50);
  Serial.print("powerdown "); Serial.println(t >= 50 ? "quiet" : "busy");
  Serial.println("end");
}

void loop() {}
