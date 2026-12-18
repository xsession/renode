// ST7302 reflective LCD, written from the ST7302 data sheet (V0.0) without a library: hardware SPI on the Uno,
// CS D10, D/C D9, RES D8. The whole RAM window (cells 14h-27h = 240 sources, Y 0-159 = 320 gate lines) is filled
// from a function: a frame around 240 x 320, a 20x16 box at (100,200) and pixels (5,5) and (232,5).
// define:MIRROR=1 sets MADCTL 48h (MX, DO): the picture is mirrored left to right.
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <SPI.h>

const int CS = 10, DC = 9, RES = 8;
const int W = 240, H = 320;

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

static bool px(int x, int y) {
  if(x == 0 || y == 0 || x == W - 1 || y == H - 1) return true;
  if(x >= 100 && x < 120 && y >= 200 && y < 216) return true;
  return (y == 5 && (x == 5 || x == 232));
}

void setup() {
  Serial.begin(115200);
  pinMode(CS, OUTPUT);
  pinMode(DC, OUTPUT);
  pinMode(RES, OUTPUT);
  digitalWrite(CS, HIGH);
  SPI.begin();
  SPI.beginTransaction(SPISettings(4000000, MSBFIRST, SPI_MODE0));
  digitalWrite(RES, LOW);
  delay(1);
  digitalWrite(RES, HIGH);
  delay(10);
  cmd(0x01);                    // software reset
  delay(10);
  cmd(0x11);                    // sleep out
  delay(10);
  cmd(0x36);                    // MADCTL
#ifdef MIRROR
  data(0x48);
#else
  data(0x00);
#endif
  cmd(0x3A); data(0x11);        // data format: 3 bytes a cell (BPS = 1)
  cmd(0x2A); data(0x14); data(0x27);
  cmd(0x2B); data(0x00); data(0x9F);
  cmd(0x2C);
  digitalWrite(DC, HIGH);
  digitalWrite(CS, LOW);
  for(int ya = 0; ya < H / 2; ya++) {
    for(int cell = 0; cell < W / 12; cell++) {
      for(int b = 0; b < 3; b++) {
        uint8_t v = 0;
        for(int i = 0; i < 4; i++) {
          int x = cell * 12 + b * 4 + i;
          if(px(x, 2 * ya)) v |= 0x80 >> (2 * i);
          if(px(x, 2 * ya + 1)) v |= 0x40 >> (2 * i);
        }
        SPI.transfer(v);
      }
    }
  }
  digitalWrite(CS, HIGH);
  cmd(0x29);                    // display on
  Serial.println(F("ST7302DONE"));
}

void loop() {
}
