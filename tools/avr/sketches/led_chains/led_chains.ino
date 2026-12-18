// HD107S / LPD8806 / P9813 chains through FastLED on hardware SPI (MOSI D11 = data, SCK D13 = clock).
// LEDCHIP: 1 HD107S, 2 LPD8806, 3 P9813. FastLED 3.10.10 on a chip with an SPI unit (the Uno's ATmega328P) always
// drives its SPIOutput by the SPI unit (platforms/avr/spi_output_template.h), whatever pins are named, so the
// HWSPI=0 pins D4/D5 do not bit-bang there: only the hardware SPI lines are spec lines.
#include <FastLED.h>

#if 1
#define DATA_PIN 11
#define CLOCK_PIN 13
#else
#define DATA_PIN 4
#define CLOCK_PIN 5
#endif
#define NUM_LEDS 8

CRGB leds[NUM_LEDS];

void setup() {
  Serial.begin(115200);
#if LEDCHIP == 1
  FastLED.addLeds<HD107S, DATA_PIN, CLOCK_PIN, BGR>(leds, NUM_LEDS);
#elif LEDCHIP == 2
  FastLED.addLeds<LPD8806, DATA_PIN, CLOCK_PIN, GRB>(leds, NUM_LEDS);
#else
  FastLED.addLeds<P9813, DATA_PIN, CLOCK_PIN, RGB>(leds, NUM_LEDS);
#endif
  leds[0] = CRGB(255, 0, 0);
  leds[1] = CRGB(0, 255, 0);
  leds[2] = CRGB(0, 0, 255);
  leds[3] = CRGB(0x12, 0x34, 0x56);
  leds[7] = CRGB(255, 255, 255);
  FastLED.show();
  delay(50);
  FastLED.setBrightness(128);
  leds[5] = CRGB(200, 100, 50);
  FastLED.show();
  Serial.println("LEDDONE");
}

void loop() {
}
