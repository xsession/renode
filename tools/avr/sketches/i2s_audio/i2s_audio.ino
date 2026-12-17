// nRF52840 I2S (registers programmed directly, nRF52840 Product Specification section 6.11) with a MAX98357A
// amplifier on SDOUT and an INMP441 microphone on SDIN.
//  1. TX, 16-bit stereo, MCK 32 MHz / 8, RATIO 256 (LRCK 15.625 kHz): left = sine of LRCK / 16, amplitude 16000;
//     right = sine of LRCK / 4, amplitude 8000; played for 0.3 s (the buffer is re-armed at every TXPTRUPD).
//  2. RX, "32-bit" slots (SWIDTH = 2) stereo, MCK 32 MHz / 16, RATIO 128 (LRCK 15.625 kHz, 64 SCK per frame):
//     skips the microphone's start-up, records 4096 frames and prints the peak of each slot (24-bit words) and the
//     tone frequency from zero crossings (rounded to 10 Hz).
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <Arduino.h>

#ifdef SELFTEST_SERIAL1
#undef Serial
#define Serial Serial1
#endif

static const int TXWORDS = 32;                // 32 stereo frames of 2 x 16 bits
static int16_t tx[2 * TXWORDS];
static const int RXWORDS = 256;               // 128 stereo frames of 2 x 32 bits
static int32_t rxa[RXWORDS], rxb[RXWORDS];
static const int N = 4096;
static int32_t left[N], right[N];

static void i2s_common(uint32_t mck, uint32_t ratio, uint32_t swidth) {
  NRF_I2S->CONFIG.MODE = I2S_CONFIG_MODE_MODE_Master;
  NRF_I2S->CONFIG.MCKEN = I2S_CONFIG_MCKEN_MCKEN_Enabled;
  NRF_I2S->CONFIG.MCKFREQ = mck;
  NRF_I2S->CONFIG.RATIO = ratio;
  NRF_I2S->CONFIG.SWIDTH = swidth;
  NRF_I2S->CONFIG.ALIGN = I2S_CONFIG_ALIGN_ALIGN_Left;
  NRF_I2S->CONFIG.FORMAT = I2S_CONFIG_FORMAT_FORMAT_I2S;
  NRF_I2S->CONFIG.CHANNELS = I2S_CONFIG_CHANNELS_CHANNELS_Stereo;
  NRF_I2S->PSEL.SCK = 13;                     // P0.13 / P0.14 / P0.15 / P0.16 (any free pins)
  NRF_I2S->PSEL.LRCK = 14;
  NRF_I2S->PSEL.SDOUT = 15;
  NRF_I2S->PSEL.SDIN = 16;
  NRF_I2S->PSEL.MCK = 0xFFFFFFFF;
}

static void i2s_stop() {
  NRF_I2S->EVENTS_STOPPED = 0;
  NRF_I2S->TASKS_STOP = 1;
  unsigned long t = millis();
  while (!NRF_I2S->EVENTS_STOPPED && millis() - t < 100) {}
  NRF_I2S->ENABLE = 0;
}

void setup() {
  Serial.begin(115200);
  delay(100);
  // ---- 1. playback ----
  for (int f = 0; f < TXWORDS; f++) {
    tx[2 * f] = (int16_t)lround(16000.0 * sin(2 * PI * f / 16.0));
    tx[2 * f + 1] = (int16_t)lround(8000.0 * sin(2 * PI * f / 4.0));
  }
  i2s_common(I2S_CONFIG_MCKFREQ_MCKFREQ_32MDIV8, I2S_CONFIG_RATIO_RATIO_256X, I2S_CONFIG_SWIDTH_SWIDTH_16Bit);
  NRF_I2S->CONFIG.TXEN = 1;
  NRF_I2S->CONFIG.RXEN = 0;
  NRF_I2S->TXD.PTR = (uint32_t)tx;
  NRF_I2S->RXTXD.MAXCNT = TXWORDS;
  NRF_I2S->ENABLE = 1;
  NRF_I2S->EVENTS_TXPTRUPD = 0;
  NRF_I2S->TASKS_START = 1;
  int blocks = 0;
  unsigned long t0 = millis();
  while (millis() - t0 < 300) {
    if (NRF_I2S->EVENTS_TXPTRUPD) {
      NRF_I2S->EVENTS_TXPTRUPD = 0;
      NRF_I2S->TXD.PTR = (uint32_t)tx;        // the same buffer again: a steady tone
      blocks++;
    }
  }
  i2s_stop();
  Serial.print(F("txBlocks=")); Serial.println(blocks > 10 ? F("many") : F("few"));
  Serial.println(F("TX DONE"));

  // ---- 2. recording ----
  i2s_common(I2S_CONFIG_MCKFREQ_MCKFREQ_32MDIV16, I2S_CONFIG_RATIO_RATIO_128X, 2);
  NRF_I2S->CONFIG.TXEN = 0;
  NRF_I2S->CONFIG.RXEN = 1;
  NRF_I2S->RXD.PTR = (uint32_t)rxa;
  NRF_I2S->RXTXD.MAXCNT = RXWORDS;
  NRF_I2S->ENABLE = 1;
  NRF_I2S->EVENTS_RXPTRUPD = 0;
  NRF_I2S->TASKS_START = 1;
  int frames = 0, skip = 4096 + 256;          // the start-up zeros, and a little more
  // RXPTRUPD: RXD.PTR was taken for the next block; the block taken at the previous event is complete
  int32_t *latched = 0, *next = rxb;
  t0 = millis();
  while (frames < N && millis() - t0 < 3000) {
    if (NRF_I2S->EVENTS_RXPTRUPD) {
      NRF_I2S->EVENTS_RXPTRUPD = 0;
      int32_t *done = latched;
      latched = (latched == rxb) ? rxa : (latched == rxa ? rxb : rxa);
      NRF_I2S->RXD.PTR = (uint32_t)next;
      next = (next == rxa) ? rxb : rxa;
      if (!done) continue;
      for (int i = 0; i + 1 < RXWORDS && frames < N; i += 2) {
        if (skip > 0) { skip--; continue; }
        left[frames] = done[i] >> 8;           // 24-bit words, left-aligned in the 32-bit slot
        right[frames] = done[i + 1] >> 8;
        frames++;
      }
    }
  }
  i2s_stop();
  Serial.print(F("rxFrames=")); Serial.println(frames);
  long pl = 0, pr = 0, crossings = 0;
  for (int i = 0; i < frames; i++) {
    if (labs(left[i]) > pl) pl = labs(left[i]);
    if (labs(right[i]) > pr) pr = labs(right[i]);
  }
  int32_t *m = pl >= pr ? left : right;
  for (int i = 1; i < frames; i++)
    if ((m[i - 1] < 0) != (m[i] < 0)) crossings++;
  long freq = frames ? crossings * 15625L / 2 / frames : 0;
  Serial.print(F("micLeftPeak=")); Serial.println(pl);
  Serial.print(F("micRightPeak=")); Serial.println(pr);
  Serial.print(F("micFreq=")); Serial.println((freq + 5) / 10 * 10);
  Serial.println(F("I2S DONE"));
}

void loop() {
}
