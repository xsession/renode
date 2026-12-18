// ADS1256 on hardware SPI mode 1 (CS D10, DRDY D2), written from the data sheet SBAS288K (the ADS1256 library by
// CuriousScientist is not installed): RESET, register reset values, WREG, SELFCAL time (table 21), RDATA, input
// multiplexer cycling with SYNC + WAKEUP (t18 of table 13), PGA 64, RDATAC/SDATAC, STANDBY and a system offset calibration.
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <SPI.h>

const int CS = 10, DRDY = 2;

static void begin() { SPI.beginTransaction(SPISettings(1000000, MSBFIRST, SPI_MODE1)); digitalWrite(CS, LOW); }
static void end() { digitalWrite(CS, HIGH); SPI.endTransaction(); }
static void command(byte c) { begin(); SPI.transfer(c); end(); }

static void wreg(byte reg, const byte *v, byte n) {
  begin(); SPI.transfer(0x50 | reg); SPI.transfer(n - 1);
  for (byte i = 0; i < n; i++) SPI.transfer(v[i]);
  end();
}

static void rreg(byte reg, byte *v, byte n) {
  begin(); SPI.transfer(0x10 | reg); SPI.transfer(n - 1);
  delayMicroseconds(7);                                       // t6: 50 tCLKIN
  for (byte i = 0; i < n; i++) v[i] = SPI.transfer(0x00);
  end();
}

static long data24(bool command) {
  if (command) { SPI.transfer(0x01); delayMicroseconds(7); }
  long v = 0;
  for (int i = 0; i < 3; i++) v = v << 8 | SPI.transfer(0x00);
  if (v & 0x800000) v |= 0xFF000000;
  return v;
}

static long rdata() { begin(); long v = data24(true); end(); return v; }

static unsigned long waitDrdy(unsigned long limitMs) {
  unsigned long t = micros();
  while (digitalRead(DRDY) == HIGH && micros() - t < limitMs * 1000UL) {}
  return micros() - t;
}

void setup() {
  Serial.begin(115200);
  pinMode(CS, OUTPUT); digitalWrite(CS, HIGH);
  pinMode(DRDY, INPUT);
  SPI.begin();
  waitDrdy(100);
  command(0xFE);                                               // RESET: registers to their defaults, then a self-calibration
  waitDrdy(100);
  byte r[5];
  rreg(0, r, 5);
  Serial.print("regs");
  for (int i = 0; i < 5; i++) { Serial.print(' '); Serial.print(r[i], HEX); }
  Serial.println();

  const byte setupRegs[4] = {0x00, 0x08, 0x00, 0x82};          // STATUS, MUX AIN0-AINCOM, ADCON PGA 1 no CLKOUT, 100 SPS
  wreg(0, setupRegs, 4);
  command(0xF0);                                               // SELFCAL
  unsigned long t = waitDrdy(200);
  Serial.print("selfcal "); Serial.println(t >= 30000 && t <= 33000 ? "ok" : "bad");
  Serial.print("ain0 "); Serial.println(rdata());

  const byte mux1[1] = {0x18};                                 // AIN1 - AINCOM
  wreg(1, mux1, 1);
  command(0xFC); command(0x00);                                // SYNC, WAKEUP
  t = waitDrdy(100);
  Serial.print("settle "); Serial.println(t >= 9500 && t <= 11000 ? "ok" : "bad");
  Serial.print("ain1 "); Serial.println(rdata());

  const byte diff[2] = {0x23, 0x06};                           // AIN2 - AIN3, PGA 64
  wreg(1, diff, 2);
  command(0xFC); command(0x00);
  waitDrdy(100);
  Serial.print("ain23 "); Serial.println(rdata());

  begin(); SPI.transfer(0x03); delayMicroseconds(7); end();    // RDATAC
  long sum = 0;
  unsigned long t0 = micros();
  for (int i = 0; i < 3; i++) {
    waitDrdy(100);
    begin(); sum += data24(false); end();
  }
  unsigned long p = (micros() - t0) / 3;
  waitDrdy(100);
  command(0x0F);                                               // SDATAC
  Serial.print("rdatac "); Serial.print(sum / 3); Serial.print(' '); Serial.println(p >= 8000 && p <= 12000 ? "ok" : "bad");

  command(0xFD);                                               // STANDBY
  rdata();
  t = waitDrdy(40);
  Serial.print("standby "); Serial.println(t >= 40000 ? "quiet" : "busy");
  command(0x00);                                               // WAKEUP: one conversion after t18 + 256 tCLKIN
  t = waitDrdy(100);
  Serial.print("wakeup "); Serial.println(t >= 9500 && t <= 11000 ? "ok" : "bad");

  wreg(1, mux1, 1);
  const byte pga1[1] = {0x00};
  wreg(2, pga1, 1);
  command(0xF3);                                               // SYSOCAL on AIN1 - AINCOM: its input becomes zero
  waitDrdy(100);
  Serial.print("zeroed "); Serial.println(rdata());
  rreg(5, r, 3);
  Serial.print("ofc "); Serial.println((unsigned long)r[2] << 16 | (unsigned long)r[1] << 8 | r[0], HEX);
  Serial.println("end");
}

void loop() {}
