// TLC59711 (own sketch from SBVS181A: write command 25h, function bits, 3 x 7-bit BC, 12 x 16-bit GS, MSB first),
// bit-banged on SCKI D13 / SDTI D11 with shiftOut; CHIPS devices in a chain (the last one's data first).
// Copyright (c) 2026 embeddyn contributors. MIT License.
#ifndef CHIPS
#define CHIPS 1
#endif
const int SCKI = 13, SDTI = 11;

void sendChip(uint16_t gsBase, uint8_t bc) {
  // 32 bits: 6-bit command, OUTTMG 1, EXTGCK 0, TMGRST 1, DSPRPT 1, BLANK 0, BCB, BCG, BCR
  uint32_t cmd = 0x25;
  cmd = (cmd << 5) | 0x16;
  cmd = (cmd << 7) | bc; cmd = (cmd << 7) | bc; cmd = (cmd << 7) | bc;
  for(int s = 24; s >= 0; s -= 8) shiftOut(SDTI, SCKI, MSBFIRST, cmd >> s);
  for(int ch = 11; ch >= 0; ch--) {                         // OUTB3 first ... OUTR0 last
    uint16_t gs = gsBase + ch * 4096;
    shiftOut(SDTI, SCKI, MSBFIRST, gs >> 8);
    shiftOut(SDTI, SCKI, MSBFIRST, gs & 0xFF);
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(SCKI, OUTPUT); pinMode(SDTI, OUTPUT);
  for(int c = CHIPS - 1; c >= 0; c--) sendChip(c * 100, 127 - c);
  delay(5);
  Serial.println(F("SENT"));
}

void loop() {}
