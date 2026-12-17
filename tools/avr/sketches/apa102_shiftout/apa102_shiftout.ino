// APA102 bit-banged with shiftOut() on D4 (data) / D5 (clock): start frame, 4 LED words, end frame.
// (FastLED on AVR always drives the hardware SPI, whatever pins are given.)
const int DATA = 4, CLOCK = 5;

void word32(uint8_t a, uint8_t b, uint8_t c, uint8_t d) {
  shiftOut(DATA, CLOCK, MSBFIRST, a);
  shiftOut(DATA, CLOCK, MSBFIRST, b);
  shiftOut(DATA, CLOCK, MSBFIRST, c);
  shiftOut(DATA, CLOCK, MSBFIRST, d);
}

void led(uint8_t bri, uint8_t r, uint8_t g, uint8_t b) {
  word32(0xE0 | bri, b, g, r);        // 111 + 5-bit brightness, blue, green, red
}

void setup() {
  Serial.begin(115200);
  pinMode(DATA, OUTPUT);
  pinMode(CLOCK, OUTPUT);
  word32(0, 0, 0, 0);
  led(31, 0xFF, 0x00, 0x00);
  led(16, 0x00, 0xFF, 0x00);
  led(1, 0x10, 0x20, 0x30);
  led(0, 0xFF, 0xFF, 0xFF);
  word32(0xFF, 0xFF, 0xFF, 0xFF);
  Serial.println("APADONE");
}

void loop() {
}
