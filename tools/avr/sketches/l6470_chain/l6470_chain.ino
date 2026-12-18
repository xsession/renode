// Two L6470 in a daisy chain (data sheet DocID16737 Rev 7, figure 18): one CS (D10) for both, every CS-low frame
// carries one byte per device - first the byte for the far device (1), then the one for device 0 whose SDI is on MOSI.
// Device 0 moves 100 full steps forward, device 1 300 back, at the same time; BUSY (wired) D4. Own sketch.
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <SPI.h>

const int CS = 10, BUSY = 4;

// one frame: b1 goes to device 1, b0 to device 0; returns the two answers (device 1 first)
uint16_t frame(uint8_t b0, uint8_t b1) {
  SPI.beginTransaction(SPISettings(1000000, MSBFIRST, SPI_MODE3));
  digitalWrite(CS, LOW);
  uint8_t r1 = SPI.transfer(b1);
  uint8_t r0 = SPI.transfer(b0);
  digitalWrite(CS, HIGH);
  SPI.endTransaction();
  return ((uint16_t)r1 << 8) | r0;
}

void both3(uint8_t c0, uint32_t v0, uint8_t c1, uint32_t v1) {
  frame(c0, c1);
  for(int8_t i = 2; i >= 0; i--) frame(v0 >> (8 * i), v1 >> (8 * i));
}

long sign22(uint32_t v) { return (v & 0x200000) ? (long)v - 0x400000L : (long)v; }

void setup() {
  Serial.begin(115200);
  pinMode(CS, OUTPUT); digitalWrite(CS, HIGH);
  pinMode(BUSY, INPUT_PULLUP);
  SPI.begin();
  both3(0x41, 100UL * 128, 0x40, 300UL * 128);       // Move forward / reverse
  delay(5);
  Serial.print(F("busy moving=")); Serial.println(digitalRead(BUSY));
  while(digitalRead(BUSY) == LOW) {}
  // GetParam(ABS_POS) on both: the answers come in the three following frames
  frame(0x21, 0x21);
  uint32_t a0 = 0, a1 = 0;
  for(int i = 0; i < 3; i++) {
    uint16_t r = frame(0, 0);
    a1 = (a1 << 8) | (r >> 8);
    a0 = (a0 << 8) | (r & 0xFF);
  }
  Serial.print(F("abs0=")); Serial.println(sign22(a0));
  Serial.print(F("abs1=")); Serial.println(sign22(a1));
  Serial.println(F("CHAIN DONE"));
}

void loop() {}
