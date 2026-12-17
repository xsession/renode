// APA102 colours and brightness through FastLED, on hardware SPI (D11/D13) or any two pins.
#include <FastLED.h>

#ifndef APA_DATA
#define APA_DATA 11
#endif
#ifndef APA_CLOCK
#define APA_CLOCK 13
#endif
#define NUM_LEDS 8

CRGB leds[NUM_LEDS];

void setup() {
  Serial.begin(115200);
  FastLED.addLeds<APA102, APA_DATA, APA_CLOCK, BGR>(leds, NUM_LEDS);
  leds[0] = CRGB(255, 0, 0);
  leds[1] = CRGB(0, 255, 0);
  leds[2] = CRGB(0, 0, 255);
  leds[3] = CRGB(0x12, 0x34, 0x56);
  leds[7] = CRGB(255, 255, 255);
  FastLED.show();
  delay(50);
  // half brightness: FastLED scales the colour bytes (the global 5-bit brightness stays 31)
  FastLED.setBrightness(128);
  leds[5] = CRGB(200, 100, 50);
  FastLED.show();
  Serial.println("APADONE");
}

void loop() {
}
