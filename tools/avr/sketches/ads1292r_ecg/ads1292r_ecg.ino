// ADS1292R on hardware SPI mode 1 (CS D10, DRDY D2, START D5, PWDN/RESET D4), written from the data sheet SBAS502C (the
// ProtoCentral ADS1292R library is not installed): reset by the pin, SDATAC, ID and register reset values, WREG, RDATAC
// with the START pin (status word + 2 channels), the 500 SPS period, RDATA, the temperature sensor, single-shot.
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <SPI.h>

const int CS = 10, DRDY = 2, START = 5, PWDN = 4;

static void begin() { SPI.beginTransaction(SPISettings(500000, MSBFIRST, SPI_MODE1)); digitalWrite(CS, LOW); }
static void end() { digitalWrite(CS, HIGH); SPI.endTransaction(); }
static void command(byte c) { begin(); SPI.transfer(c); end(); delayMicroseconds(10); }

static void wreg(byte reg, byte v) { begin(); SPI.transfer(0x40 | reg); SPI.transfer(0); SPI.transfer(v); end(); }

static long s24(byte a, byte b, byte c) {
  long v = (long)a << 16 | (long)b << 8 | c;
  return v & 0x800000 ? v - 0x1000000 : v;
}

static void frame(long *status, long *ch1, long *ch2) {
  byte b[9];
  for (int i = 0; i < 9; i++) b[i] = SPI.transfer(0);
  *status = (long)b[0] << 16 | (long)b[1] << 8 | b[2];
  *ch1 = s24(b[3], b[4], b[5]);
  *ch2 = s24(b[6], b[7], b[8]);
}

static bool waitDrdy(unsigned long ms) {
  unsigned long t = millis();
  while (digitalRead(DRDY) == HIGH) if (millis() - t > ms) return false;
  return true;
}

void setup() {
  Serial.begin(115200);
  pinMode(CS, OUTPUT); digitalWrite(CS, HIGH);
  pinMode(START, OUTPUT); digitalWrite(START, LOW);
  pinMode(PWDN, OUTPUT); digitalWrite(PWDN, HIGH);
  pinMode(DRDY, INPUT);
  SPI.begin();
  delay(10);
  digitalWrite(PWDN, LOW); delayMicroseconds(10); digitalWrite(PWDN, HIGH);   // reset
  delay(1);
  command(0x11);                                               // SDATAC (RDATAC is the mode after reset)
  begin(); SPI.transfer(0x20); SPI.transfer(11);               // RREG 0, 12 registers
  Serial.print("regs");
  for (int i = 0; i < 12; i++) { Serial.print(' '); Serial.print(SPI.transfer(0), HEX); }
  end();
  Serial.println();

  wreg(2, 0xA0);                                               // CONFIG2: reference buffer on, 2.42 V
  wreg(4, 0x10);                                               // CH1SET: gain 1, electrodes
  wreg(5, 0x60);                                               // CH2SET: gain 12, electrodes
  command(0x10);                                               // RDATAC
  digitalWrite(START, HIGH);                                   // conversions at 500 SPS
  waitDrdy(100);
  long st, c1, c2;
  begin(); frame(&st, &c1, &c2); end();
  Serial.print("status "); Serial.print(st, HEX); Serial.print(" ch1 "); Serial.print(c1); Serial.print(" ch2 "); Serial.println(c2);
  waitDrdy(10);
  unsigned long t = micros();
  for (int i = 0; i < 10; i++) {
    begin(); frame(&st, &c1, &c2); end();                       // reading takes DRDY high
    waitDrdy(10);
  }
  t = micros() - t;
  Serial.print("period "); Serial.println(t >= 19500 && t <= 20500 ? "ok" : "bad");
  digitalWrite(START, LOW);
  command(0x11);                                               // SDATAC

  wreg(5, 0x14);                                               // CH2SET: gain 1, temperature sensor
  command(0x08);                                               // START
  waitDrdy(100);
  begin(); SPI.transfer(0x12); frame(&st, &c1, &c2); end();    // RDATA
  float mv = c2 * 2420.0 / 8388607.0;
  Serial.print("temp "); Serial.println((mv - 145.3) / 0.49 + 25, 1);
  command(0x0A);                                               // STOP

  wreg(1, 0x82);                                               // CONFIG1: single-shot, 500 SPS
  t = millis();
  command(0x08);
  waitDrdy(100);
  t = millis() - t;
  Serial.print("single "); Serial.print(t >= 7 && t <= 10 ? "ok" : "bad");
  delay(20);
  Serial.print(" stays "); Serial.println(digitalRead(DRDY));
  command(0x06);                                               // RESET command
  delay(1);
  command(0x11);
  begin(); SPI.transfer(0x21); SPI.transfer(0); Serial.print("config1 "); Serial.println(SPI.transfer(0), HEX); end();
  Serial.println("end");
}

void loop() {}
