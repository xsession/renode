// AS3935 antenna tuning with the SparkFun AS3935 library (I2C 0x03): the antenna's LC oscillator is shown on IRQ (D2)
// divided by 128; for each internal tuning capacitor (0..120 pF in 8 pF steps) the sketch counts IRQ's rising edges for
// 100 ms and prints the antenna frequency; the capacitor nearest to 500 kHz is chosen at the end, as the data sheet asks.
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <Wire.h>
#include "SparkFun_AS3935.h"

SparkFun_AS3935 lightning(0x03);
volatile unsigned long edges = 0;

void count() { edges++; }

void setup() {
  Serial.begin(115200);
  Wire.begin();
  if (!lightning.begin()) {
    Serial.println(F("no AS3935"));
    while (1);
  }
  lightning.changeDivRatio(128);
  Serial.print(F("div ")); Serial.println(lightning.readDivRatio());
  attachInterrupt(digitalPinToInterrupt(2), count, RISING);
  long bestError = 1000000L;
  int best = -1;
  for (int cap = 0; cap <= 120; cap += 8) {
    lightning.tuneCap(cap);
    lightning.displayOscillator(true, 3);
    delay(5);
    noInterrupts(); edges = 0; interrupts();
    delay(100);
    noInterrupts(); unsigned long n = edges; interrupts();
    lightning.displayOscillator(false, 3);
    long hz = (long)n * 128L * 10L;
    Serial.print(F("cap ")); Serial.print(lightning.readTuneCap()); Serial.print(F(" pF: ")); Serial.print(hz); Serial.println(F(" Hz"));
    long error = labs(hz - 500000L);
    if (error < bestError) { bestError = error; best = cap; }
  }
  lightning.tuneCap(best);
  Serial.print(F("best ")); Serial.print(best); Serial.println(F(" pF"));
}

void loop() {}
