// U8g2 on an ST7565 / ST7567 128x64 LCD: the constructor is chosen at build time (define:LCD=n), the drawing is the
// same for all: a frame around the glass, a filled box, a line of text and single pixels.
//   1 ST7565 "64128N" (generic 128x64), hardware SPI: CS D10, A0 D9, RST D8 (page buffer, Uno)
//   2 ST7567 "JLX12864", hardware SPI: same pins
//   3 ST7567 "JLX12864", hardware I2C (0x3C), RST D8
//   4 ST7567 "ENH_DG128064I", hardware I2C (0x3C)
//   5 ST7565 "ERC12864" (ADC normal, COM reverse), hardware SPI
//   6 ST7565 "64128N", 8080 parallel bus: D0-D7 on D2-D9, WR D10 (U8g2's "enable"), CS D11, A0 D12, RST D13
//   7 ST7567S "HEM6432" 64x32, hardware I2C at 0x3F (U8g2's 8-bit address 0x7E), RST D8; a smaller picture:
//     frame 0,0-63,31 (188 dots), box 40,16 16x8 (128 dots), pixels (5,5) and (60,5), "ST" at (8,26)
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <U8g2lib.h>
#include <SPI.h>
#include <Wire.h>

#if LCD == 1
U8G2_ST7565_64128N_1_4W_HW_SPI u8g2(U8G2_R0, /* cs=*/ 10, /* dc=*/ 9, /* reset=*/ 8);
#elif LCD == 2
U8G2_ST7567_JLX12864_1_4W_HW_SPI u8g2(U8G2_R0, /* cs=*/ 10, /* dc=*/ 9, /* reset=*/ 8);
#elif LCD == 3
U8G2_ST7567_JLX12864_1_HW_I2C u8g2(U8G2_R0, /* reset=*/ 8);
#elif LCD == 4
U8G2_ST7567_ENH_DG128064I_1_HW_I2C u8g2(U8G2_R0, /* reset=*/ U8X8_PIN_NONE);
#elif LCD == 5
U8G2_ST7565_ERC12864_1_4W_HW_SPI u8g2(U8G2_R0, /* cs=*/ 10, /* dc=*/ 9, /* reset=*/ 8);
#elif LCD == 6
U8G2_ST7565_64128N_1_8080 u8g2(U8G2_R0, 2, 3, 4, 5, 6, 7, 8, 9, /* enable=*/ 10, /* cs=*/ 11, /* dc=*/ 12, /* reset=*/ 13);
#elif LCD == 7
U8G2_ST7567_HEM6432_1_HW_I2C u8g2(U8G2_R0, /* reset=*/ 8);
#else
#error "define LCD"
#endif

void setup() {
  Serial.begin(115200);
  u8g2.begin();
  u8g2.firstPage();
  do {
#if LCD == 7
    u8g2.drawFrame(0, 0, 64, 32);
    u8g2.drawBox(40, 16, 16, 8);
    u8g2.drawPixel(5, 5);
    u8g2.drawPixel(60, 5);
    u8g2.setFont(u8g2_font_6x10_tr);
    u8g2.drawStr(8, 26, "ST");
#else
    u8g2.drawFrame(0, 0, 128, 64);          // the border: 2 * 128 + 2 * 62 = 380 dots
    u8g2.drawBox(100, 40, 20, 16);          // 320 dots at x 100-119, y 40-55
    u8g2.drawPixel(5, 5);
    u8g2.drawPixel(120, 5);
    u8g2.setFont(u8g2_font_6x10_tr);
    u8g2.drawStr(10, 30, "ST756x");         // baseline 30: glyphs in rows 23-29
#endif
  } while(u8g2.nextPage());
  Serial.println(F("U8G2DONE"));
}

void loop() {
}
