// U8g2 on grey OLEDs and monochrome LCDs: the constructor is chosen at build time (define:LCD=n), the picture is the
// same for all, placed by the glass size W x H: a frame around the glass (2W + 2H - 4 dots), a 20x16 box at
// (W-28, H-24) (320 dots), pixels (5,5) and (W-8,5), and "U8g2" in u8g2_font_6x10_tr at (10,30).
// Hardware SPI on the Uno: CS D10, DC D9, RST D8 unless noted.
//   1 SSD1322 NHD 256x64          2 SSD1322 ZJY 256x64
//   3 SSD1322 NHD 256x64, 8080 bus: D0-D7 on D2-D9, WR D10, CS D11, DC D12, RST D13
//   4 SSD1325 NHD 128x64          5 SSD1362 256x64           6 SH1122 256x64
//   7 UC1609 SLG19264 192x64      8 ST75256 JLX256128         9 ST75256 JLX256160
//  10 ST7305 168x384             11 ST7302 122x250           12 KS0108 128x64 (Mega, see the wiring)
//  13 LS013B7DH03 128x128 (SCS D10, high active)              14 LS027B7DH01 400x240
//  15 SSD1362 256x64 on I2C (0x3C)
//  20 T6963C 240x128, 8080 bus as LCD 3     21 T6963C 240x64 (batch 4)
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <U8g2lib.h>
#include <SPI.h>
#include <Wire.h>

#if LCD == 1
U8G2_SSD1322_NHD_256X64_1_4W_HW_SPI u8g2(U8G2_R0, 10, 9, 8);
#elif LCD == 2
U8G2_SSD1322_ZJY_256X64_1_4W_HW_SPI u8g2(U8G2_R0, 10, 9, 8);
#elif LCD == 3
U8G2_SSD1322_NHD_256X64_1_8080 u8g2(U8G2_R0, 2, 3, 4, 5, 6, 7, 8, 9, /* enable=*/ 10, /* cs=*/ 11, /* dc=*/ 12, /* reset=*/ 13);
#elif LCD == 4
U8G2_SSD1325_NHD_128X64_1_4W_HW_SPI u8g2(U8G2_R0, 10, 9, 8);
#elif LCD == 5
U8G2_SSD1362_256X64_1_4W_HW_SPI u8g2(U8G2_R0, 10, 9, 8);
#elif LCD == 6
U8G2_SH1122_256X64_1_4W_HW_SPI u8g2(U8G2_R0, 10, 9, 8);
#elif LCD == 7
U8G2_UC1609_SLG19264_1_4W_HW_SPI u8g2(U8G2_R0, 10, 9, 8);
#elif LCD == 8
U8G2_ST75256_JLX256128_1_4W_HW_SPI u8g2(U8G2_R0, 10, 9, 8);
#elif LCD == 9
U8G2_ST75256_JLX256160_1_4W_HW_SPI u8g2(U8G2_R0, 10, 9, 8);
#elif LCD == 10
U8G2_ST7305_168X384_1_4W_HW_SPI u8g2(U8G2_R0, 10, 9, 8);
#elif LCD == 11
U8G2_ST7302_122X250_1_4W_HW_SPI u8g2(U8G2_R0, 10, 9, 8);
#elif LCD == 12
// Mega: DB0-DB7 on D22-D29 (PORTA), E D30, DI D31, CS1 D32, CS2 D33, RST D34
U8G2_KS0108_128X64_1 u8g2(U8G2_R0, 22, 23, 24, 25, 26, 27, 28, 29, /* enable=*/ 30, /* dc=*/ 31, /* cs0=*/ 32, /* cs1=*/ 33, /* cs2=*/ U8X8_PIN_NONE, /* reset=*/ 34);
#elif LCD == 13
U8G2_LS013B7DH03_128X128_1_4W_HW_SPI u8g2(U8G2_R0, 10, U8X8_PIN_NONE, 8);
#elif LCD == 14
U8G2_LS027B7DH01_400X240_1_4W_HW_SPI u8g2(U8G2_R0, 10, U8X8_PIN_NONE, 8);
#elif LCD == 15
U8G2_SSD1362_256X64_1_HW_I2C u8g2(U8G2_R0, 8);
#elif LCD == 20
// T6963C 240x128 on the 8080 bus: D0-D7 on D2-D9, WR D10, CE D11, C/D D12, RST D13
U8G2_T6963_240X128_1_8080 u8g2(U8G2_R0, 2, 3, 4, 5, 6, 7, 8, 9, /* enable=*/ 10, /* cs=*/ 11, /* dc=*/ 12, /* reset=*/ 13);
#elif LCD == 21
U8G2_T6963_240X64_1_8080 u8g2(U8G2_R0, 2, 3, 4, 5, 6, 7, 8, 9, /* enable=*/ 10, /* cs=*/ 11, /* dc=*/ 12, /* reset=*/ 13);
#else
#error "define LCD"
#endif

void setup() {
  Serial.begin(115200);
  u8g2.begin();
#ifdef FLIP
  u8g2.setFlipMode(1);    // define:FLIP=1: the picture turned by 180 degrees (U8g2's flip sequence of the controller)
#endif
  int w = u8g2.getDisplayWidth(), h = u8g2.getDisplayHeight();
  u8g2.firstPage();
  do {
    u8g2.drawFrame(0, 0, w, h);
    u8g2.drawBox(w - 28, h - 24, 20, 16);
    u8g2.drawPixel(5, 5);
    u8g2.drawPixel(w - 8, 5);
    u8g2.setFont(u8g2_font_6x10_tr);
    u8g2.drawStr(10, 30, "U8g2");
  } while(u8g2.nextPage());
  Serial.print(F("U8G2DONE "));
  Serial.print(w);
  Serial.print('x');
  Serial.println(h);
}

void loop() {
}
