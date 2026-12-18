// A 32 x 16 HUB75 panel (1/8 scan, address A-C) scanned by the Mega from a 3-bit frame buffer, written for this test
// from the HUB75 signal order the drivers use (RGBmatrixPanel, rpi-rgb-led-matrix): OE high, clock one row of columns
// in (x = 0 first), LAT pulse, row address, OE low for the row's on-time. Pins as Adafruit RGBmatrixPanel's Mega
// wiring: R1 24 G1 25 B1 26 R2 27 G2 28 B2 29 (PA2-PA7), CLK 11 (PB5), LAT 10 (PB4), OE 9 (PH6), A-D A0-A3 (PF0-PF3).
//   -DFM6126A    send the FM6126A configuration (registers 1 and 2) first
//   ON_US        row on-time in a 500 us row period (400 until 0.6 s, then 200)
#define W 32
#define H 16
#define ROWS 8
#define CLK_BIT _BV(5)   // PORTB
#define LAT_BIT _BV(4)   // PORTB
#define OE_BIT _BV(6)    // PORTH

uint8_t fb[H][W];   // bit 0 R, 1 G, 2 B

static inline void clockPulse() { PORTB |= CLK_BIT; PORTB &= ~CLK_BIT; }

#ifdef FM6126A
// FM6126A configuration: one word per register, the bit for column i is bit (15 - i % 16); LAT high during the
// last 11 (register 1) or 12 (register 2) clocks of the row (the sequence hzeller's rpi-rgb-led-matrix describes)
static void fmRegister(uint16_t value, int latClocks) {
  for (int i = 0; i < W; i++) {
    uint8_t bits = (value >> (15 - (i % 16)) & 1) ? 0xFC : 0x00;   // all six colour lines
    PORTA = (PORTA & 0x03) | bits;
    if (i >= W - latClocks) PORTB |= LAT_BIT;
    clockPulse();
  }
  PORTB &= ~LAT_BIT;
}
#endif

void setup() {
  Serial.begin(115200);
  DDRA |= 0xFC; DDRB |= CLK_BIT | LAT_BIT; DDRH |= OE_BIT; DDRF |= 0x0F;
  PORTH |= OE_BIT;                 // outputs off
  for (int x = 0; x < 8; x++) for (int y = 0; y < H; y++) fb[y][x] = 1;   // red band, columns 0-7
  fb[3][20] = 2;                   // green dot in the upper half
  fb[12][5] = 4;                   // blue dot in the lower half (inside the red band)
  fb[15][31] = 7;                  // white corner
  fb[8][16] = 3;                   // yellow on the first row of the lower half
#ifdef FM6126A
#ifndef NOINIT
  fmRegister(0x7FFF, 11);          // register 1: "full bright"
  fmRegister(0x0040, 12);          // register 2: "panel on"
#endif
#endif
  Serial.println("HUB75START");
}

unsigned onUs = 400;

void loop() {
  for (int r = 0; r < ROWS; r++) {
    unsigned long t0 = micros();
    PORTH |= OE_BIT;
    for (int x = 0; x < W; x++) {
      uint8_t u = fb[r][x], l = fb[r + ROWS][x];
      PORTA = (PORTA & 0x03) | (u << 2) | (l << 5);
      clockPulse();
    }
    PORTB |= LAT_BIT;
    PORTF = (PORTF & 0xF0) | r;
    PORTB &= ~LAT_BIT;
    PORTH &= ~OE_BIT;
    unsigned long on = micros();
    while (micros() - on < onUs) {}
    PORTH |= OE_BIT;
    while (micros() - t0 < 500) {}
  }
  if (onUs == 400 && millis() > 600) { onUs = 200; Serial.println("HALF"); }
}
