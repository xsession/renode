// MCP3008 through the Adafruit MCP3008 library: hardware SPI with CS on D10, or (built with -DSOFT_SPI=1) the library's
// software SPI on SCK D13, MOSI D11, MISO D12, CS D10. Prints the eight single-ended codes and the eight differences
// readADCDifference(0..7) on one line each, with spaces (the library's own examples print tabs).
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <Adafruit_MCP3008.h>

Adafruit_MCP3008 adc;

void setup() {
  Serial.begin(115200);
#if SOFT_SPI
  bool ok = adc.begin(13, 11, 12, 10);
#else
  bool ok = adc.begin(10);
#endif
  Serial.println(ok ? F("begin ok") : F("begin failed"));
}

void loop() {
  Serial.print(F("single"));
  for (int ch = 0; ch < 8; ch++) {
    Serial.print(' ');
    Serial.print(adc.readADC(ch));
  }
  Serial.println();
  Serial.print(F("diff"));
  for (int d = 0; d < 8; d++) {
    Serial.print(' ');
    Serial.print(adc.readADCDifference(d));
  }
  Serial.println(F(" end"));
  delay(200);
}
