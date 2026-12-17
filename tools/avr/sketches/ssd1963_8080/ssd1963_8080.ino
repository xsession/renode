// SSD1963 800x480 module on the Mega's 8-bit 8080 bus (UTFT's Mega pins: D0-D7 on D22-D29 = PORTA, RS D38 = PD7,
// WR D39 = PG2, CS D40 = PG1, RST D41 = PG0), written from the SSD1963 data sheet (Rev 1.6): PLL 10 MHz x 30 / 3 =
// 100 MHz (9.67, 9.68), soft reset, pixel clock, LCD mode 800x480, periods, 8-bit pixel data (F0h = 0), display on;
// then windows written with each address order of set_address_mode, write_memory_continue and a window overrun.
// No library: UTFT, the Arduino library for this module, is not installed. FLIP=1 ends with BGR + flips (36h = 0Bh).
// Copyright (c) 2026 embeddyn contributors. MIT License.
#ifndef FLIP
#define FLIP 0
#endif

#define RS_LOW() (PORTD &= ~_BV(7))
#define RS_HIGH() (PORTD |= _BV(7))
#define WR_PULSE() do { PORTG &= ~_BV(2); PORTG |= _BV(2); } while (0)
#define CS_LOW() (PORTG &= ~_BV(1))
#define CS_HIGH() (PORTG |= _BV(1))

static inline void bus(uint8_t v) { PORTA = v; WR_PULSE(); }
void cmd(uint8_t c) { RS_LOW(); bus(c); RS_HIGH(); }
void dat(uint8_t d) { bus(d); }
void cmdN(uint8_t c, const uint8_t *p, uint8_t n) { cmd(c); while (n--) dat(*p++); }

void window(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1) {
  const uint8_t ca[] = {(uint8_t)(x0 >> 8), (uint8_t)x0, (uint8_t)(x1 >> 8), (uint8_t)x1};
  const uint8_t pa[] = {(uint8_t)(y0 >> 8), (uint8_t)y0, (uint8_t)(y1 >> 8), (uint8_t)y1};
  cmdN(0x2A, ca, 4);
  cmdN(0x2B, pa, 4);
}
void pixels(uint32_t rgb, uint16_t n) {
  while (n--) { dat(rgb >> 16); dat(rgb >> 8); dat(rgb); }
}
void addressMode(uint8_t a) { cmd(0x36); dat(a); }

void setup() {
  Serial.begin(115200);
  DDRA = 0xFF; DDRD |= _BV(7); DDRG |= _BV(0) | _BV(1) | _BV(2);
  PORTG |= _BV(2) | _BV(1);
  PORTG |= _BV(0); delay(1); PORTG &= ~_BV(0); delay(10); PORTG |= _BV(0); delay(10);   // hardware reset
  CS_LOW();
  const uint8_t mn[] = {29, 2, 0x04};                         // M = 29, N = 2, C[2] = 1 (9.68)
  cmdN(0xE2, mn, 3);
  cmd(0xE0); dat(0x01); delay(1);                             // enable the PLL, wait, then use it (9.67)
  cmd(0xE0); dat(0x03);
  cmd(0x01); delay(5);                                        // soft reset (9.2)
  const uint8_t ls[] = {0x04, 0xFF, 0xFF};                    // pixel clock 100 MHz x 0x50000 / 2^20 = 31.25 MHz
  cmdN(0xE6, ls, 3);
  const uint8_t lcd[] = {0x20, 0x00, 799 >> 8, 799 & 0xFF, 479 >> 8, 479 & 0xFF, 0x00};   // 24-bit TFT, 800 x 480
  cmdN(0xB0, lcd, 7);
  const uint8_t hp[] = {1055 >> 8, 1055 & 0xFF, 0, 46, 47, 0, 0, 0};   // HT + 1 = 1056 clocks
  cmdN(0xB4, hp, 8);
  const uint8_t vp[] = {524 >> 8, 524 & 0xFF, 0, 23, 2, 0, 0};          // VT + 1 = 525 lines
  cmdN(0xB6, vp, 7);
  cmd(0xF0); dat(0x00);                                       // 8-bit pixel data: R, G, B (table 7-1)
  addressMode(0x00);
  cmd(0x11);                                                  // exit sleep
  cmd(0x29);                                                  // display on

  window(10, 10, 109, 59); cmd(0x2C); pixels(0xFF0000, 5000);         // red 100 x 50
  addressMode(0x40);                                                  // A[6]: columns from EC to SC
  window(200, 100, 209, 101); cmd(0x2C); pixels(0x00FFFF, 1); pixels(0x808080, 19);
  addressMode(0x20);                                                  // A[5]: page first
  window(300, 200, 301, 209); cmd(0x2C); pixels(0x0000FF, 10); pixels(0xFFFF00, 10);
  addressMode(0x80);                                                  // A[7]: pages from EP to SP
  window(350, 200, 351, 201); cmd(0x2C); pixels(0x00FF00, 2); pixels(0xFF00FF, 2);
  addressMode(0x00);
  window(400, 300, 409, 300); cmd(0x2C); pixels(0xFF00FF, 5);         // write_memory_continue goes on at 405
  cmd(0x3C); pixels(0xFFFFFF, 5);
  window(500, 50, 501, 50); cmd(0x2C); pixels(0xFFFFFF, 4);           // 2 dots, the other 2 are ignored
  window(799, 479, 799, 479); cmd(0x2C); pixels(0x00FF00, 1);         // the last dot of the panel
  if (FLIP) addressMode(0x0B);                                        // BGR, flip horizontal and vertical
  CS_HIGH();
  Serial.println(F("SSD1963DONE"));
}

void loop() {
}
