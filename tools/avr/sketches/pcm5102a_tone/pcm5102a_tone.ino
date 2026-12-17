// nRF52840 I2S (registers programmed directly, nRF52840 Product Specification 6.11) playing to a PCM5102A DAC.
// Default: 16-bit stereo, MCK 32 MHz / 21, RATIO 32X: LRCK 47.62 kHz, BCK 32 per frame (the DAC's PLL makes its clock
// from BCK, SCK at ground); left = sine of LRCK / 48 (992 Hz) amplitude 16000, right = LRCK / 12 (3968 Hz) amplitude
// 8000; played for PLAY_MS. Build options: -DI2S_SW=2 (24-bit), -DI2S_MCK=..., -DI2S_RATIO=..., -DFMT_ALIGNED (send
// left-justified), -DXSMT_PIN=n (drive the DAC's XSMT from P0.n: high, then low at MUTE_MS).
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include <Arduino.h>

#ifdef SELFTEST_SERIAL1
#undef Serial
#define Serial Serial1
#endif

#ifndef I2S_SW
#define I2S_SW I2S_CONFIG_SWIDTH_SWIDTH_16Bit
#endif
#ifndef I2S_MCK
#define I2S_MCK I2S_CONFIG_MCKFREQ_MCKFREQ_32MDIV21
#endif
#ifndef I2S_RATIO
#define I2S_RATIO I2S_CONFIG_RATIO_RATIO_32X
#endif
#ifndef PLAY_MS
#define PLAY_MS 300
#endif
#ifndef MUTE_MS
#define MUTE_MS 200
#endif

static const int FRAMES = 48;
static int16_t tx16[2 * FRAMES];
static int32_t tx32[2 * FRAMES];

void setup() {
  Serial.begin(115200);
  delay(100);
#ifdef XSMT_PIN
  NRF_P0->PIN_CNF[XSMT_PIN] = 1;              // output
  NRF_P0->OUTSET = 1u << XSMT_PIN;
#endif
  for (int f = 0; f < FRAMES; f++) {
    double l = 16000.0 * sin(2 * PI * f / 48.0), r = 8000.0 * sin(2 * PI * f / 12.0);
    tx16[2 * f] = (int16_t)lround(l);
    tx16[2 * f + 1] = (int16_t)lround(r);
    tx32[2 * f] = (int32_t)lround(l * 256);   // 24-bit samples in 32-bit words
    tx32[2 * f + 1] = (int32_t)lround(r * 256);
  }
  bool wide = I2S_SW == I2S_CONFIG_SWIDTH_SWIDTH_24Bit;
  NRF_I2S->CONFIG.MODE = I2S_CONFIG_MODE_MODE_Master;
  NRF_I2S->CONFIG.MCKEN = I2S_CONFIG_MCKEN_MCKEN_Enabled;
  NRF_I2S->CONFIG.MCKFREQ = I2S_MCK;
  NRF_I2S->CONFIG.RATIO = I2S_RATIO;
  NRF_I2S->CONFIG.SWIDTH = I2S_SW;
  NRF_I2S->CONFIG.ALIGN = I2S_CONFIG_ALIGN_ALIGN_Left;
#ifdef FMT_ALIGNED
  NRF_I2S->CONFIG.FORMAT = I2S_CONFIG_FORMAT_FORMAT_Aligned;
#else
  NRF_I2S->CONFIG.FORMAT = I2S_CONFIG_FORMAT_FORMAT_I2S;
#endif
  NRF_I2S->CONFIG.CHANNELS = I2S_CONFIG_CHANNELS_CHANNELS_Stereo;
  NRF_I2S->PSEL.SCK = 13;
  NRF_I2S->PSEL.LRCK = 14;
  NRF_I2S->PSEL.SDOUT = 15;
  NRF_I2S->PSEL.MCK = 17;
  NRF_I2S->CONFIG.TXEN = 1;
  NRF_I2S->CONFIG.RXEN = 0;
  uint32_t buf = wide ? (uint32_t)tx32 : (uint32_t)tx16;
  NRF_I2S->TXD.PTR = buf;
  NRF_I2S->RXTXD.MAXCNT = wide ? 2 * FRAMES : FRAMES;   // 32-bit words
  NRF_I2S->ENABLE = 1;
  NRF_I2S->EVENTS_TXPTRUPD = 0;
  NRF_I2S->TASKS_START = 1;
  int blocks = 0;
  unsigned long t0 = millis();
  while (millis() - t0 < PLAY_MS) {
#ifdef XSMT_PIN
    if (millis() - t0 >= MUTE_MS) NRF_P0->OUTCLR = 1u << XSMT_PIN;
#endif
    if (NRF_I2S->EVENTS_TXPTRUPD) {
      NRF_I2S->EVENTS_TXPTRUPD = 0;
      NRF_I2S->TXD.PTR = buf;                  // the same buffer again: a steady tone
      blocks++;
    }
  }
  Serial.print(F("txBlocks=")); Serial.println(blocks > 10 ? F("many") : F("few"));
  Serial.println(F("PCM DONE"));
}

void loop() {
  // keep playing so the DAC's output can be read at the end of the run
  if (NRF_I2S->EVENTS_TXPTRUPD) {
    NRF_I2S->EVENTS_TXPTRUPD = 0;
    NRF_I2S->TXD.PTR = NRF_I2S->TXD.PTR;
  }
}
