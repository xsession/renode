// E-paper through GxEPD2 (paged, as on an Uno): CS D10, DC D9, RST D8, BUSY D7, hardware SPI.
// EPD: 1 GxEPD2_154 (GDEP015OC1, IL3829 / SSD1608), 2 GxEPD2_370_GDEY037T03 (UC8253), 3 GxEPD2_310_GDEQ031T10 (UC8253),
// 4 GxEPD2_270 (GDEW027W3, IL91874), 5 GxEPD2_270c (GDEW027C44, IL91874 3-colour), 6 GxEPD2_213c_GDEY0213F51 (JD79661),
// 7 GxEPD2_565c (GDEP0565D90-like 7 colour, UC8159C).
// Picture: white, a black 20 x 16 box at (10, 10), a black dot at (W - 6, 5); colour panels: a red / yellow box at
// (10, 40) 20 x 16. PARTIAL=1: then a black 16 x 16 box at (48, 48) with a partial window update.
#include <GxEPD2_BW.h>
#include <GxEPD2_3C.h>
#include <GxEPD2_4C.h>
#include <GxEPD2_7C.h>

#define CS 10
#define DC 9
#define RST 8
#define BUSY 7

#if EPD == 1
GxEPD2_BW<GxEPD2_154, GxEPD2_154::HEIGHT / 8> display(GxEPD2_154(CS, DC, RST, BUSY));
#elif EPD == 2
GxEPD2_BW<GxEPD2_370_GDEY037T03, 16> display(GxEPD2_370_GDEY037T03(CS, DC, RST, BUSY));
#elif EPD == 3
GxEPD2_BW<GxEPD2_310_GDEQ031T10, 16> display(GxEPD2_310_GDEQ031T10(CS, DC, RST, BUSY));
#elif EPD == 4
GxEPD2_BW<GxEPD2_270, 16> display(GxEPD2_270(CS, DC, RST, BUSY));
#elif EPD == 5
GxEPD2_3C<GxEPD2_270c, 16> display(GxEPD2_270c(CS, DC, RST, BUSY));
#define COLOUR GxEPD_RED
#elif EPD == 6
GxEPD2_4C<GxEPD2_213c_GDEY0213F51, 16> display(GxEPD2_213c_GDEY0213F51(CS, DC, RST, BUSY));
#define COLOUR GxEPD_YELLOW
#elif EPD == 7
GxEPD2_7C<GxEPD2_565c, 4> display(GxEPD2_565c(CS, DC, RST, BUSY));
#define COLOUR GxEPD_RED
#endif

void setup() {
  Serial.begin(115200);
  display.init(0);
  display.setRotation(0);
  display.setFullWindow();
  display.firstPage();
  do {
    display.fillScreen(GxEPD_WHITE);
    display.fillRect(10, 10, 20, 16, GxEPD_BLACK);
    display.drawPixel(display.width() - 6, 5, GxEPD_BLACK);
#ifdef COLOUR
    display.fillRect(10, 40, 20, 16, COLOUR);
#endif
  } while (display.nextPage());
  Serial.print("FULLDONE-");
  Serial.print(display.width());
  Serial.print("x");
  Serial.println(display.height());
#if PARTIAL
  display.setPartialWindow(48, 48, 16, 16);
  display.firstPage();
  do {
    display.fillScreen(GxEPD_WHITE);
    display.fillRect(48, 48, 16, 16, GxEPD_BLACK);
  } while (display.nextPage());
  Serial.println("PARTDONE");
#endif
  display.hibernate();
  Serial.println("EPDDONE");
}

void loop() {
}
