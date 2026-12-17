// SSD1331 graphic acceleration commands (data sheet section 9.2), sent through Adafruit_SSD1331's sendCommand
// (D/C low for the command and its parameters, as the chip wants).
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1331.h>
#include <SPI.h>

Adafruit_SSD1331 display(&SPI, 10, 8, 9);

void cmd(const uint8_t *b, uint8_t n) {
  for (uint8_t i = 0; i < n; i++) display.sendCommand(b[i]);
}

void setup() {
  Serial.begin(115200);
  display.begin();
  display.fillScreen(0x0000);
  // a red line (colour C = 31, the high field of RGB565) from (0, 0) to (95, 63)
  const uint8_t line[] = {0x21, 0, 0, 95, 63, 0x3E, 0, 0};
  cmd(line, sizeof line);
  // fill on; rectangle (10, 10)-(20, 20): green outline, blue inside
  const uint8_t fill[] = {0x26, 0x01};
  cmd(fill, sizeof fill);
  const uint8_t rect[] = {0x22, 10, 10, 20, 20, 0, 0x3F, 0, 0, 0, 0x3E};
  cmd(rect, sizeof rect);
  // copy it to (40, 10), then clear the original: a "move"
  const uint8_t copy[] = {0x23, 10, 10, 20, 20, 40, 10};
  cmd(copy, sizeof copy);
  const uint8_t clear[] = {0x25, 10, 10, 20, 20};
  cmd(clear, sizeof clear);
  // a second copy at (60, 10), dimmed
  const uint8_t copy2[] = {0x23, 40, 10, 50, 20, 60, 10};
  cmd(copy2, sizeof copy2);
  const uint8_t dim[] = {0x24, 60, 10, 70, 20};
  cmd(dim, sizeof dim);
  // reverse copy of a black block (80, 40)-(82, 42) to (85, 40): white
  const uint8_t rev[] = {0x26, 0x11, 0x23, 80, 40, 82, 42, 85, 40};
  cmd(rev, sizeof rev);
  Serial.println("ACCELDONE");
}

void loop() {
}
