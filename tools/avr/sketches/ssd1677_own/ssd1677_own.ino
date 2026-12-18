// SSD1677 e-paper (800x480 glass) written from the controller's command table, without a library: hardware SPI on
// the Uno, CS D10, D/C D9, RES D8, BUSY D2. The sequence of the SSD1677 reference program: hardware reset, software
// reset, internal temperature sensor, gate count, data entry, RAM windows, the black/white RAM (24h) from a function
// (a frame around 800x480, a 40x24 box at (700,400), pixels (5,5) and (790,5)), the second RAM (26h) white, update
// C7h... F7h and master activation, wait for BUSY, deep sleep. Prints the time BUSY was high for the refresh.
// define:PARTIAL=1: after the full refresh, a second picture (the box moved to (100,400)) with the partial update FFh.
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <SPI.h>

const int CS = 10, DC = 9, RES = 8, BUSY = 2;
const int W = 800, H = 480;
int boxX = 700;

static void cmd(uint8_t c) {
  digitalWrite(DC, LOW);
  digitalWrite(CS, LOW);
  SPI.transfer(c);
  digitalWrite(CS, HIGH);
}

static void data(uint8_t d) {
  digitalWrite(DC, HIGH);
  digitalWrite(CS, LOW);
  SPI.transfer(d);
  digitalWrite(CS, HIGH);
}

static unsigned long waitBusy() {
  unsigned long t = millis();
  while(digitalRead(BUSY) == HIGH) {
  }
  return millis() - t;
}

static bool black(int x, int y) {
  if(x == 0 || y == 0 || x == W - 1 || y == H - 1) return true;
  if(x >= boxX && x < boxX + 40 && y >= 400 && y < 424) return true;
  return y == 5 && (x == 5 || x == 790);
}

static void window() {
  cmd(0x11); data(0x03);                    // X and Y increment, X first
  cmd(0x44); data(0); data(0); data((W - 1) & 0xFF); data((W - 1) >> 8);
  cmd(0x45); data(0); data(0); data((H - 1) & 0xFF); data((H - 1) >> 8);
  cmd(0x4E); data(0); data(0);
  cmd(0x4F); data(0); data(0);
}

static void picture(uint8_t ram, bool white) {
  cmd(ram);
  digitalWrite(DC, HIGH);
  digitalWrite(CS, LOW);
  for(int y = 0; y < H; y++) {
    for(int xb = 0; xb < W / 8; xb++) {
      uint8_t v = 0xFF;                       // 1 = white
      if(!white) {
        for(int i = 0; i < 8; i++) {
          if(black(xb * 8 + i, y)) v &= ~(0x80 >> i);
        }
      }
      SPI.transfer(v);
    }
  }
  digitalWrite(CS, HIGH);
}

void setup() {
  Serial.begin(115200);
  pinMode(CS, OUTPUT);
  pinMode(DC, OUTPUT);
  pinMode(RES, OUTPUT);
  pinMode(BUSY, INPUT);
  digitalWrite(CS, HIGH);
  SPI.begin();
  SPI.beginTransaction(SPISettings(8000000, MSBFIRST, SPI_MODE0));
  digitalWrite(RES, LOW);
  delay(1);
  digitalWrite(RES, HIGH);
  delay(1);
  waitBusy();
  cmd(0x12);                                // software reset
  delay(1);
  unsigned long r = waitBusy();
  cmd(0x18); data(0x80);                    // internal temperature sensor
  cmd(0x01); data((H - 1) & 0xFF); data((H - 1) >> 8); data(0x00);   // gates (MUX)
  cmd(0x3C); data(0x01);                    // border
  window();
  picture(0x24, false);
  window();
  picture(0x26, true);
  cmd(0x22); data(0xF7);                    // clock, analog, load LUT (temperature), display, off
  cmd(0x20);
  delay(1);
  unsigned long t = waitBusy();
  Serial.print(F("RESETMS="));
  Serial.println(r);
  Serial.print(F("REFRESHDS="));
  Serial.println((t + 50) / 100);           // tenths of a second
#ifdef PARTIAL
  boxX = 100;
  cmd(0x3C); data(0x80);
  window();
  picture(0x24, false);
  cmd(0x22); data(0xFF);                    // display mode 2 (partial)
  cmd(0x20);
  delay(1);
  t = waitBusy();
  Serial.print(F("PARTIALDS="));
  Serial.println((t + 50) / 100);
#endif
  cmd(0x10); data(0x01);                    // deep sleep
  Serial.println(F("EPDDONE"));
}

void loop() {
}
