// A 1 kHz tone() on D8 into an audio amplifier module, its SD pin on D7 (high = on); define NOSD to leave SD high,
// otherwise SD is pulled low for 20 ms at 100 ms. Copyright (c) 2026 embeddyn contributors. MIT License.
void setup() {
  Serial.begin(115200);
  digitalWrite(7, HIGH); pinMode(7, OUTPUT);
  tone(8, 1000);
  Serial.println(F("TONE ON"));
#ifndef NOSD
  delay(100);
  digitalWrite(7, LOW);
  delay(20);
  digitalWrite(7, HIGH);
  Serial.println(F("SD CYCLED"));
#endif
}

void loop() {}
