// TLC5947 driven exactly as the Adafruit TLC5947 library's write() does (data D4, clock D5, latch D6 as in its
// example): 24 x NUM_TLC channels, last channel first, 12 bits MSB first, then a latch pulse.
#ifndef NUM_TLC
#define NUM_TLC 1
#endif
const int DATA = 4, CLOCK = 5, LATCH = 6, BLANK_PIN = 7;
uint16_t pwm[24 * NUM_TLC];

void write() {
  digitalWrite(LATCH, LOW);
  for (int16_t c = 24 * NUM_TLC - 1; c >= 0; c--) {
    for (int8_t b = 11; b >= 0; b--) {
      digitalWrite(CLOCK, LOW);
      digitalWrite(DATA, (pwm[c] & (1 << b)) ? HIGH : LOW);
      digitalWrite(CLOCK, HIGH);
    }
  }
  digitalWrite(CLOCK, LOW);
  digitalWrite(LATCH, HIGH);
  digitalWrite(LATCH, LOW);
}

void setup() {
  Serial.begin(115200);
  pinMode(CLOCK, OUTPUT);
  pinMode(DATA, OUTPUT);
  pinMode(LATCH, OUTPUT);
  digitalWrite(LATCH, LOW);
  pinMode(BLANK_PIN, OUTPUT);
  digitalWrite(BLANK_PIN, LOW);
  for (int c = 0; c < 24 * NUM_TLC; c++) pwm[c] = (c * 170) & 0xFFF;
  pwm[0] = 4095;
  pwm[1] = 2048;
  pwm[5] = 1;
  pwm[23] = 100;
  write();
  // a second update: only channel 2 changes
  pwm[2] = 3000;
  write();
  Serial.println("TLC47DONE");
#ifdef BLANK_AT_END
  digitalWrite(BLANK_PIN, HIGH);
#endif
}

void loop() {
}
