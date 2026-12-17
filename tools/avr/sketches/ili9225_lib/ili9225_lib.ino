// ILI9225 176x220 SPI module with the TFT_22_ILI9225 library (Nkawu, 1.4.5) on the Uno's hardware SPI:
// CS D10, RS D9, RST D8 (the pins of the library's Basic_Demo), LED wired to +5 V.
// Portrait: clear, filled rectangles, a frame, a line, single pixels, text in Terminal6x8; then landscape
// (orientation 1) a filled rectangle and a pixel, which go through the library's other auto-increment modes.
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <SPI.h>
#include <TFT_22_ILI9225.h>

TFT_22_ILI9225 tft = TFT_22_ILI9225(8, 9, 10, 0);

void setup() {
  Serial.begin(115200);
  tft.begin();
  tft.clear();
  tft.fillRectangle(10, 10, 59, 39, COLOR_RED);        // 50 x 30 = 1500
  tft.fillRectangle(100, 150, 119, 189, COLOR_BLUE);   // 20 x 40 = 800
  tft.drawRectangle(130, 20, 169, 59, COLOR_YELLOW);   // 40 x 40 frame = 156
  tft.drawLine(0, 100, 175, 100, COLOR_WHITE);         // 176
  tft.drawPixel(175, 219, COLOR_GREEN);
  tft.setFont(Terminal6x8);
  tft.drawText(20, 60, "ILI9225", COLOR_CYAN);
  tft.setOrientation(1);                               // landscape: x 0-219, y 0-175
  tft.fillRectangle(0, 0, 9, 4, COLOR_MAGENTA);        // portrait x 171-175, y 0-9
  tft.drawPixel(219, 175, COLOR_GREEN);                // portrait (0, 219)
  tft.setOrientation(0);
  Serial.println(F("ILI9225DONE"));
}

void loop() {
}
