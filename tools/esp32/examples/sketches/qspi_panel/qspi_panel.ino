// QSPI display controllers (RM67162, SH8601, CO5300, RM690B0, ST77916, NV3041A, AXS15231B, SPD2010) driven the way
// the ESP32 Arduino display libraries drive them (Arduino_GFX's Arduino_ESP32QSPI, LilyGO's and the vendors' examples):
// ESP-IDF spi_master in quad mode, CS as a GPIO held low over a whole frame, every frame = 8-bit instruction +
// 24-bit address (0x00, command, 0x00) + data; 0x02 = command with parameters on one line, 0x32 = pixels on four lines.
// Written for this test (MIT). The classic ESP32's SPI3 (VSPI) stands in for the ESP32-S3's SPI2: the byte stream on
// the bus is the same. Without DMA a transaction carries at most 64 data bytes, so pixel runs are cut in pieces;
// later pieces leave out the instruction and address (SPI_TRANS_VARIABLE_CMD/ADDR), as the libraries do for big runs.
//   -DPANEL=n  (1 RM67162, 2 SH8601, 3 CO5300, 4 RM690B0, 5 ST77916, 6 NV3041A, 7 AXS15231B, 8 SPD2010)
#include <Arduino.h>
#include "driver/spi_master.h"

#ifndef PANEL
#define PANEL 1
#endif
#define PIN_SCK 18
#define PIN_D0 23
#define PIN_D1 19
#define PIN_D2 22
#define PIN_D3 21
#define PIN_CS 5
#define PIN_RST 4

static spi_device_handle_t dev;

static void cs(int level) { digitalWrite(PIN_CS, level); }

// one SPI transaction: [cmd 8 bits][addr 24 bits] data (<= 64 bytes); cmd < 0 leaves out cmd and address
static void tx(int cmd, uint32_t addr, const uint8_t *data, size_t len, bool quad)
{
  spi_transaction_ext_t t = {};
  t.base.flags = SPI_TRANS_VARIABLE_CMD | SPI_TRANS_VARIABLE_ADDR | (quad ? SPI_TRANS_MODE_QIO : 0);
  if (cmd >= 0) {
    t.base.cmd = cmd;
    t.base.addr = addr;
    t.command_bits = 8;
    t.address_bits = 24;
  }
  t.base.length = len * 8;
  t.base.tx_buffer = len ? data : NULL;
  ESP_ERROR_CHECK(spi_device_polling_transmit(dev, (spi_transaction_t *)&t));
}

static void command(uint8_t c, const uint8_t *p = NULL, size_t n = 0)
{
  cs(0);
  tx(0x02, (uint32_t)c << 8, p, n, false);
  cs(1);
}

static void cmd1(uint8_t c, uint8_t v) { command(c, &v, 1); }

#include "init_tables.h"

// frame memory size, the window the test draws into, MADCTL of the library's rotation 0
#if PANEL == 1
#define NAME "RM67162"
#define W 240
#define H 536
#define MADCTL 0x00
#define LILYGO 1          // pixels as LilyGO's lcd_PushColors: 0x32 with address 0x2C00, no separate RAMWR
#elif PANEL == 2
#define NAME "SH8601"
#define W 368
#define H 448
#define MADCTL 0x00
#define TABLE init_sh8601
#elif PANEL == 3
#define NAME "CO5300"
#define W 466
#define H 466
#define XOFF 6            // Arduino_GFX col_offset1 of the 1.43 in 466 x 466 board
#define MADCTL 0x00
#define TABLE init_co5300
#elif PANEL == 4
#define NAME "RM690B0"
#define W 450
#define H 600
#define XOFF 16           // LilyGO T4-S3
#define MADCTL 0x00
#define TABLE init_rm690b0
#elif PANEL == 5
#define NAME "ST77916"
#define W 360
#define H 360
#define MADCTL 0x00
#define TABLE init_st77916
#elif PANEL == 6
#define NAME "NV3041A"
#define W 480
#define H 272
#define MADCTL 0xC0       // Arduino_GFX rotation 0 = MX | MY
#define TABLE init_nv3041a
#elif PANEL == 7
#define NAME "AXS15231B"
#define W 320
#define H 480
#define MADCTL 0x00
#define TABLE init_axs15231b
#elif PANEL == 8
#define NAME "SPD2010"
#define W 412
#define H 412
#define NOMADCTL 1        // Arduino_GFX: rotation "not implemented"
#define TABLE init_spd2010
#endif
#ifndef XOFF
#define XOFF 0
#endif
#ifndef YOFF
#define YOFF 0
#endif

// Arduino_ESP32QSPI framing: 0x02 frames for commands, 0x32 / 0x3C00 frames for data bytes
static void dataFrame(const uint8_t *p, size_t n)
{
  cs(0);
  bool first = true;
  while (n) {
    size_t k = n > 64 ? 64 : n;
    tx(first ? 0x32 : -1, 0x003C00, p, k, true);
    first = false;
    p += k;
    n -= k;
  }
  cs(1);
}

static void panelInit()
{
#if PANEL == 1
  // LilyGO T-Display-S3 AMOLED rm67162.cpp (rm67162_qspi_init)
  command(0x11); delay(120);
  cmd1(0x3A, 0x55);
  cmd1(0x51, 0x00);
  command(0x29); delay(120);
  cmd1(0x51, 0xD0);
#else
  // Arduino_GFX tftInit: hardware reset (done in setup), batchOperation(init table), invertDisplay(false) twice
  const uint8_t *t = TABLE;
  while (*t != 0xFF) {
    uint8_t kind = *t++;
    if (kind == 0) { uint8_t c = *t++; uint8_t n = *t++; command(c, n ? t : NULL, n); t += n; }
    else if (kind == 1) { uint8_t n = *t++; dataFrame(t, n); t += n; }
    else if (kind == 2) { delay(*t++); }
    else { uint8_t hi = *t++, lo = *t++; t++; cs(0); tx(0x02, ((uint32_t)hi << 8) | lo, NULL, 0, false); cs(1); }
  }
#if PANEL != 2 && PANEL != 3 && PANEL != 4
  command(0x20);
  command(0x20);
#else
  command(0x20);
#endif
#endif
}

static void address(int x0, int y0, int x1, int y1)
{
  x0 += XOFF; x1 += XOFF; y0 += YOFF; y1 += YOFF;
  uint8_t c[4] = {(uint8_t)(x0 >> 8), (uint8_t)x0, (uint8_t)(x1 >> 8), (uint8_t)x1};
  uint8_t r[4] = {(uint8_t)(y0 >> 8), (uint8_t)y0, (uint8_t)(y1 >> 8), (uint8_t)y1};
  command(0x2A, c, 4);
  command(0x2B, r, 4);
}

// n pixels of one RGB565 colour, CS low over all of them: 0x32 with address 0x2C00 (from the window start: LilyGO,
// Espressif) or 0x3C00 (after a RAMWR command frame: Arduino_GFX writeAddrWindow + writeColor)
static void pixels(uint16_t color, long n, uint8_t ramwr)
{
  uint8_t buf[64];
  for (int i = 0; i < 64; i += 2) { buf[i] = color >> 8; buf[i + 1] = color; }
  cs(0);
  bool first = true;
  while (n > 0) {
    int k = n > 32 ? 32 : n;
    tx(first ? 0x32 : -1, (uint32_t)ramwr << 8, buf, k * 2, true);
    first = false;
    n -= k;
  }
  cs(1);
}

static void fill(int x, int y, int w, int h, uint16_t color)
{
  address(x, y, x + w - 1, y + h - 1);
#ifdef LILYGO
  pixels(color, (long)w * h, 0x2C);
#else
  command(0x2C);
  pixels(color, (long)w * h, 0x3C);
#endif
}

#if PANEL == 7
// Espressif esp_lcd_axs15231b over QSPI: CASET only, RAMWR (0x2C00) for a band at row 0, RAMWRC (0x3C00) below it
static void bandEsp(int y, int h, uint16_t color)
{
  uint8_t c[4] = {(uint8_t)(XOFF >> 8), (uint8_t)XOFF, (uint8_t)((XOFF + W - 1) >> 8), (uint8_t)(XOFF + W - 1)};
  command(0x2A, c, 4);
  pixels(color, (long)W * h, y == 0 ? 0x2C : 0x3C);
}
#endif

void setup()
{
  Serial.begin(115200);
  pinMode(PIN_CS, OUTPUT);
  cs(1);
  pinMode(PIN_RST, OUTPUT);
  digitalWrite(PIN_RST, 0); delay(20); digitalWrite(PIN_RST, 1); delay(150);
  spi_bus_config_t bus = {};
  bus.data0_io_num = PIN_D0;
  bus.data1_io_num = PIN_D1;
  bus.sclk_io_num = PIN_SCK;
  bus.data2_io_num = PIN_D2;
  bus.data3_io_num = PIN_D3;
  bus.max_transfer_sz = 64;
  bus.flags = SPICOMMON_BUSFLAG_MASTER | SPICOMMON_BUSFLAG_QUAD;
  ESP_ERROR_CHECK(spi_bus_initialize(SPI3_HOST, &bus, SPI_DMA_DISABLED));
  spi_device_interface_config_t cfg = {};
  cfg.mode = 0;
  cfg.clock_speed_hz = 40000000;
  cfg.spics_io_num = -1;
  cfg.queue_size = 1;
  cfg.flags = SPI_DEVICE_HALFDUPLEX;
  ESP_ERROR_CHECK(spi_bus_add_device(SPI3_HOST, &cfg, &dev));
  Serial.println("QSPI " NAME);
  panelInit();
#ifndef NOMADCTL
  cmd1(0x36, MADCTL);
#endif
#if PANEL == 7 && defined(ESPSTYLE)
  bandEsp(0, 8, 0x001F);                // blue band on top, then 22 rows of black, then a red band
  bandEsp(8, 22, 0x0000);
  bandEsp(30, 10, 0xF800);
#else
  fill(0, 0, W, 8, 0x001F);             // blue band on top
  fill(20, 30, 10, 10, 0xF800);         // red block
  fill(W - 4, H - 4, 4, 4, 0x07E0);     // green corner
#endif
  Serial.println("PANELDONE");
}

void loop()
{
  delay(1000);
}
