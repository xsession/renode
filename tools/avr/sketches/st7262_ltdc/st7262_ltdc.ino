// An 800x480 parallel RGB panel with the ST7262 (the 5 / 7 inch "RGB" panels) on the STM32H747's LTDC, set up the
// STM32Cube way (HAL_LTDC_Init / HAL_LTDC_ConfigLayer, pixel clock from PLL3) with the typical timing of the ST7262E43
// data sheet table 7.3.4: HSYNC 4, back porch 8 (from the sync start), front porch 8 -> 816 DCLK per line; VSYNC 4,
// 8, 8 -> 496 lines; DCLK 16 MHz / 16 x 400 / 16 = 25 MHz. Frame buffer RGB565 in the SDRAM. DISP on D2 (PA3).
// The GIGA R1 itself routes the LTDC to its DSI bridge; this is the H747 with an RGB panel on the LTDC pins.
// TIMING=1 programs a back porch of 60 (out of range); DISP_LOW=1 leaves DISP low (standby).
// Copyright (c) 2026 embeddyn contributors. MIT License.
#include "SDRAM.h"

#ifndef TIMING
#define TIMING 0
#endif
#ifndef DISP_LOW
#define DISP_LOW 0
#endif

static LTDC_HandleTypeDef hltdc;
static const uint16_t W = 800, H = 480;
static const uint16_t HSW = 4, HBP = TIMING ? 60 : 4, HFP = 8, VSW = 4, VBP = 4, VFP = 8;   // HBP / VBP after the pulse

void fill(uint16_t *fb, int x0, int y0, int w, int h, uint16_t c) {
  for (int y = y0; y < y0 + h; y++)
    for (int x = x0; x < x0 + w; x++) fb[y * W + x] = c;
}

void setup() {
  Serial1.begin(115200);
  pinMode(2, OUTPUT);
  digitalWrite(2, LOW);                                   // DISP low: standby while the host starts
  SDRAM.begin();
  uint16_t *fb = (uint16_t *)(((uint32_t)SDRAM.malloc(W * H * 2 + 64) + 63) & ~63u);
  fill(fb, 0, 0, W, H, 0x0000);
  fill(fb, 10, 10, 100, 50, 0xF800);                      // red 100 x 50
  fill(fb, 700, 400, 50, 30, 0x07E0);                     // green 50 x 30
  fb[(H - 1) * W + (W - 1)] = 0xFFFF;                     // the last dot white

  RCC_PeriphCLKInitTypeDef clk = {0};
  clk.PeriphClockSelection = RCC_PERIPHCLK_LTDC;
  clk.PLL3.PLL3M = 16; clk.PLL3.PLL3N = 400; clk.PLL3.PLL3P = 2; clk.PLL3.PLL3Q = 7; clk.PLL3.PLL3R = 16;
  clk.PLL3.PLL3RGE = RCC_PLL3VCIRANGE_0; clk.PLL3.PLL3VCOSEL = RCC_PLL3VCOWIDE;
  HAL_RCCEx_PeriphCLKConfig(&clk);
  __HAL_RCC_LTDC_CLK_ENABLE();

  hltdc.Instance = LTDC;
  hltdc.Init.HSPolarity = LTDC_HSPOLARITY_AL;
  hltdc.Init.VSPolarity = LTDC_VSPOLARITY_AL;
  hltdc.Init.DEPolarity = LTDC_DEPOLARITY_AL;
  hltdc.Init.PCPolarity = LTDC_PCPOLARITY_IPC;
  hltdc.Init.HorizontalSync = HSW - 1;
  hltdc.Init.AccumulatedHBP = HSW + HBP - 1;
  hltdc.Init.AccumulatedActiveW = HSW + HBP + W - 1;
  hltdc.Init.TotalWidth = HSW + HBP + W + HFP - 1;
  hltdc.Init.VerticalSync = VSW - 1;
  hltdc.Init.AccumulatedVBP = VSW + VBP - 1;
  hltdc.Init.AccumulatedActiveH = VSW + VBP + H - 1;
  hltdc.Init.TotalHeigh = VSW + VBP + H + VFP - 1;
  hltdc.Init.Backcolor.Blue = 0; hltdc.Init.Backcolor.Green = 0; hltdc.Init.Backcolor.Red = 0;
  int r = HAL_LTDC_Init(&hltdc);

  LTDC_LayerCfgTypeDef layer = {0};
  layer.WindowX0 = 0; layer.WindowX1 = W; layer.WindowY0 = 0; layer.WindowY1 = H;
  layer.PixelFormat = LTDC_PIXEL_FORMAT_RGB565;
  layer.Alpha = 255; layer.Alpha0 = 0;
  layer.BlendingFactor1 = LTDC_BLENDING_FACTOR1_CA; layer.BlendingFactor2 = LTDC_BLENDING_FACTOR2_CA;
  layer.FBStartAdress = (uint32_t)fb;
  layer.ImageWidth = W; layer.ImageHeight = H;
  r |= HAL_LTDC_ConfigLayer(&hltdc, &layer, 0);
  Serial1.print(F("ltdc=")); Serial1.println(r);
  delay(200);
  if (!DISP_LOW) digitalWrite(2, HIGH);                   // DISP high: normal display
  Serial1.println(F("PANELON"));
}

void loop() {
}
