// ADE7953 on I2C 0x38 (IRQ D2, RESET D7), written from the data sheet Rev. B (no ADE7953 Arduino library installed; the
// Tasmota/ESPHome drivers are not Arduino libraries): reset interrupt, the 0xFE/0x120 unlock, default values, 24- and 32-bit
// reads, rms, powers, power factor, angle, period, PGA, write protection, energy with read-with-reset, software reset.
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <Wire.h>

const byte ADDR = 0x38;
const int IRQ = 2, RST = 7;

static int len(unsigned int reg) {
  if (reg == 0x702 || reg == 0x800 || reg < 0x100) return 1;
  return reg < 0x200 ? 2 : reg < 0x300 ? 3 : 4;
}

static long rd(unsigned int reg) {
  Wire.beginTransmission(ADDR); Wire.write(reg >> 8); Wire.write(reg & 0xFF); Wire.endTransmission(false);
  int n = len(reg);
  Wire.requestFrom(ADDR, (byte)n);
  unsigned long v = 0;
  for (int i = 0; i < n; i++) v = v << 8 | Wire.read();
  if (n == 2 && (reg == 0x10A || reg == 0x10B || reg == 0x10C || reg == 0x10D)) return (int)v;
  return (long)v;
}

static void wr(unsigned int reg, unsigned long v) {
  Wire.beginTransmission(ADDR); Wire.write(reg >> 8); Wire.write(reg & 0xFF);
  for (int i = len(reg) - 1; i >= 0; i--) Wire.write((byte)(v >> (8 * i)));
  Wire.endTransmission();
}

void setup() {
  Serial.begin(115200);
  pinMode(IRQ, INPUT_PULLUP);
  pinMode(RST, OUTPUT); digitalWrite(RST, LOW); delay(1); digitalWrite(RST, HIGH);
  Wire.begin();
  delay(100);                                                   // the start-up time asked for when IRQ is not used
  Serial.print("irq "); Serial.print(digitalRead(IRQ));
  Serial.print(" stat "); Serial.print(rd(0x32E), HEX); Serial.print(" irq "); Serial.println(digitalRead(IRQ));
  wr(0x120, 0x10);                                              // without the key: ignored
  long before = rd(0x120);
  wr(0xFE, 0xAD); wr(0x120, 0x30);
  Serial.print("unlock "); Serial.print(before, HEX); Serial.print(' '); Serial.println(rd(0x120), HEX);
  Serial.print("defaults "); Serial.print(rd(0x102), HEX); Serial.print(' '); Serial.print(rd(0x004), HEX);
  Serial.print(' '); Serial.print(rd(0x380), HEX); Serial.print(' '); Serial.println(rd(0x303), HEX);
  Serial.print("rms "); Serial.print(rd(0x31C)); Serial.print(' '); Serial.print(rd(0x21C)); Serial.print(' ');
  Serial.print(rd(0x31A)); Serial.print(' '); Serial.println(rd(0x31B));
  Serial.print("a "); Serial.print(rd(0x312)); Serial.print(' '); Serial.print(rd(0x314)); Serial.print(' ');
  Serial.print(rd(0x310)); Serial.print(" pf "); Serial.print(rd(0x10A)); Serial.print(" angle "); Serial.println(rd(0x10C));
  Serial.print("b "); Serial.print(rd(0x313)); Serial.print(' '); Serial.print(rd(0x315)); Serial.print(' ');
  Serial.print(rd(0x215)); Serial.print(" pf "); Serial.print(rd(0x10B)); Serial.print(" angle "); Serial.println(rd(0x10D));
  Serial.print("period "); Serial.print(rd(0x10E));
  Serial.print(" last "); Serial.print(rd(0x0FD), HEX); Serial.print(' '); Serial.println(rd(0x1FE), HEX);
  wr(0x008, 1);                                                 // PGA_IA = 2
  Serial.print("pga2 "); Serial.println(rd(0x31A));
  wr(0x040, 4);                                                 // protect the 24/32-bit registers
  wr(0x380, 0x200000);
  Serial.print("protected "); Serial.print(rd(0x380), HEX);
  wr(0x040, 0);
  wr(0x380, 0x200000);
  Serial.print(" gain "); Serial.print(rd(0x380), HEX); Serial.print(' '); Serial.println(rd(0x31A));
  wr(0x380, 0x400000); wr(0x008, 0);

  rd(0x31E); rd(0x321);                                         // read with reset: start from 0
  delay(1000);
  long ea = rd(0x31E), rb = rd(0x321), again = rd(0x31E);
  Serial.print("energy "); Serial.print(ea >= 27800 && ea <= 29600 ? "ok" : "bad"); Serial.print(' ');
  Serial.print(rb <= -13900 && rb >= -14800 ? "ok" : "bad"); Serial.print(" again "); Serial.println(again < 300 ? "ok" : "bad");

  wr(0x102, 0x8084);                                            // SWRST
  delay(100);
  Serial.print("swrst "); Serial.print(digitalRead(IRQ)); Serial.print(' '); Serial.print(rd(0x102), HEX);
  Serial.print(' '); Serial.println(rd(0x120), HEX);
  Serial.println("end");
}

void loop() {}
