// SH1107 128x128 over hardware SPI with Adafruit_SH110X: text in the top-left corner and one pixel far from it.
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SH110X.h>

#define OLED_DC 9
#define OLED_CS 53
Adafruit_SH1107 display(128, 128, &SPI, OLED_DC, -1, OLED_CS);

void setup() {
  Serial.begin(115200);
  if (!display.begin(0, true)) {
    Serial.println("begin failed");
    return;
  }
  display.clearDisplay();
  display.setTextSize(2);
  display.setTextColor(SH110X_WHITE);
  display.setCursor(0, 0);
  display.print("SH1107");
  display.drawPixel(100, 120, SH110X_WHITE);
  display.display();
  Serial.println("SH1107DONE");
}

void loop() {
}
