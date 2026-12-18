// MY9291 (one chip, 4 channels) on DI D4 / DCKI D5, the two-wire protocol as the my92xx driver uses it, written by
// hand: init pulses, command 0x10 (APDM, 12-bit, divider 1, fast, continuous), then four 12-bit values and the
// 8-pulse latch. Copyright (c) 2026 embeddyn contributors. MIT License.
const int DI = 4, DCKI = 5;
#ifndef CHANNELS
#define CHANNELS 4
#endif

void diPulses(int n) {
  for(int i = 0; i < n; i++) { digitalWrite(DI, HIGH); digitalWrite(DI, LOW); }
}

void writeBits(uint16_t v, int bits) {
  for(int i = bits - 1; i > 0; i -= 2) {
    digitalWrite(DI, (v >> i) & 1); digitalWrite(DCKI, HIGH);
    digitalWrite(DI, (v >> (i - 1)) & 1); digitalWrite(DCKI, LOW);
  }
}

void command(uint8_t c) {
  digitalWrite(DCKI, LOW); delayMicroseconds(12);
  diPulses(12); delayMicroseconds(12);
  writeBits(c, 8); delayMicroseconds(12);
  diPulses(16); delayMicroseconds(12);
}

void setup() {
  Serial.begin(115200);
  pinMode(DI, OUTPUT); pinMode(DCKI, OUTPUT);
  for(int i = 0; i < 32; i++) { digitalWrite(DCKI, HIGH); digitalWrite(DCKI, LOW); }
  command(0x10);
  uint16_t v[4] = { 4095, 2048, 1000, 0 };
  for(int ch = 0; ch < CHANNELS; ch++) writeBits(v[ch], 12);
  delayMicroseconds(12);
  diPulses(8); delayMicroseconds(12);
  Serial.println(F("MY92 DONE"));
}

void loop() {}
