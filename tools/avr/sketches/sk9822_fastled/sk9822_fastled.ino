// SK9822 through FastLED's SK9822 controller on the Uno's hardware SPI (DI = D11, CI = D13), 8 LEDs.
// Picture A, then (0.5 s later) picture B. An SK9822 shows a picture when the next start frame comes, so after the
// first show() the LEDs are still dark and after the second they show picture A.
#include <FastLED.h>

#define NUM_LEDS 8
CRGB leds[NUM_LEDS];

void setup() {
  Serial.begin(115200);
  FastLED.addLeds<SK9822, 11, 13, BGR>(leds, NUM_LEDS);
  leds[0] = CRGB(255, 0, 0);
  leds[1] = CRGB(0, 255, 0);
  leds[2] = CRGB(0, 0, 255);
  leds[7] = CRGB(0x12, 0x34, 0x56);
  FastLED.show();
  Serial.println("SHOWA");
  delay(500);
  fill_solid(leds, NUM_LEDS, CRGB(0, 0, 0));
  leds[3] = CRGB(255, 255, 255);
  FastLED.show();
  Serial.println("SHOWB");
  delay(500);
  FastLED.show();
  Serial.println("SHOWC");
}

void loop() {
}
