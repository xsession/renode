// A steady 1 kHz tone() on D8 into an LM386 module. Copyright (c) 2026 embeddyn contributors. MIT License.
void setup() {
  Serial.begin(115200);
  tone(8, 1000);
  Serial.println(F("TONE ON"));
}

void loop() {}
