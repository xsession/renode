// PDM library test: record mono 16 kHz from the board's microphone, then print the peak and the tone frequency
// estimated from zero crossings (rounded to 100 Hz).
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <PDM.h>

#ifdef SELFTEST_SERIAL1
#undef Serial
#define Serial Serial1
#endif

static const int N = 4096;
static int16_t rec[N];
static volatile int filled = 0;
static volatile int skip = 2048;    // let the decimation filter settle
static int16_t buf[512];

void onPDMdata() {
  int bytes = PDM.available();
  PDM.read(buf, bytes);
  for (int i = 0; i < bytes / 2; i++) {
    if (skip > 0) { skip--; continue; }
    if (filled < N) rec[filled++] = buf[i];
  }
}

void setup() {
  Serial.begin(115200);
  PDM.onReceive(onPDMdata);
  if (!PDM.begin(1, 16000)) {
    Serial.println(F("PDM FAIL"));
    return;
  }
  Serial.println(F("pdm=ok"));
  unsigned long t = millis();
  while (filled < N && millis() - t < 3000) {}
  PDM.end();
  Serial.print(F("samples=")); Serial.println(filled);
  long mean = 0;
  for (int i = 0; i < filled; i++) mean += rec[i];
  mean = filled ? mean / filled : 0;
  int peak = 0, crossings = 0;
  for (int i = 0; i < filled; i++) {
    int v = rec[i] - mean;
    if (abs(v) > peak) peak = abs(v);
    if (i > 0 && ((rec[i - 1] - mean) < 0) != (v < 0)) crossings++;
  }
  long freq = filled ? (long)crossings * 16000L / 2 / filled : 0;
  Serial.print(F("peak=")); Serial.println(peak);
  Serial.print(F("loud=")); Serial.println(peak > 500 ? F("yes") : F("no"));
  Serial.print(F("freq=")); Serial.println((freq + 50) / 100 * 100);
  Serial.println(F("PDM DONE"));
}

void loop() {
}
