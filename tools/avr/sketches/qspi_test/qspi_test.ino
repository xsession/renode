// QSPI flash test (GIGA R1): QSPIFBlockDevice init (SFDP), size, erase, program and read back one sector.
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <QSPIFBlockDevice.h>

QSPIFBlockDevice flash(PD_11, PD_12, PF_7, PD_13, PF_10, PG_6, QSPIF_POLARITY_MODE_1, 40000000);

void setup() {
  Serial1.begin(115200);
  int r = flash.init();
  Serial1.print(F("init=")); Serial1.println(r);
  Serial1.print(F("size=")); Serial1.println((unsigned long)(flash.size() >> 20));
  Serial1.print(F("erase_size=")); Serial1.println((unsigned long)flash.get_erase_size());
  char buf[256], back[256];
  for (int i = 0; i < 256; i++) buf[i] = (char)(i * 7);
  Serial1.print(F("erase=")); Serial1.println(flash.erase(0x10000, flash.get_erase_size()));
  Serial1.print(F("program=")); Serial1.println(flash.program(buf, 0x10000, 256));
  Serial1.print(F("read=")); Serial1.println(flash.read(back, 0x10000, 256));
  Serial1.print(F("match=")); Serial1.println(memcmp(buf, back, 256) == 0 ? F("yes") : F("no"));
  Serial1.println(F("QSPI DONE"));
}

void loop() {
}
