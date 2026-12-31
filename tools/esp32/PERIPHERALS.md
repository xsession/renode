# ESP32 peripheral models

Models are in `src/Infrastructure/src/Emulator/Peripherals/Peripherals/ESP32Classic/` (namespace `ESP32Classic`);
board parts in `Parts/AXP192.cs`, `Parts/UbloxNeo6.cs`, `Wireless/SX127x.cs` (the SSD1306 is `Parts/SSD1306.cs`).

| Block | Model | Status |
|---|---|---|
| CPUs | `CPU.Xtensa` (`esp32` core, PRID 0xCDCD/0xABAB) | windowed ABI, FPU, S32C1I (host-atomic), CCOUNT/CCOMPARE, unaligned loads |
| DPORT | `ESP32_DPORT` | interrupt matrix (69 sources, edge/level CPU lines), cross-CPU interrupts, APP CPU reset/clock/stall, CPU clock (XTAL/PLL 80/160/240 MHz), cache control |
| Flash MMU / cache | `ESP32_FlashCache` | PRO/APP tables; mapped pages copied into the DROM (0x3F400000) and IROM (0x400C2000) windows on cache enable, table writes and flash changes |
| SPI flash | `ESP32_SpiFlash` (under `spi1`) | 4 MB, JEDEC ID C8 40 16, read/fast/dual/quad reads, PP, SE/BE32/BE64/CE, status 1-3, SFDP, unique ID |
| SPI0/1 | `ESP32_SPI` | built-in flash commands and user transactions |
| SPI2/3 (HSPI/VSPI) | `ESP32_SPI` | user transactions with one ISPIPeripheral (full/half duplex, W0-W15, high part); no DMA |
| RTC_CNTL | `ESP32_RTC_CNTL` | reset causes, software system/CPU resets, RTC timer (150 kHz), RTC watchdog, store registers kept across resets, timer wake-up from light/deep sleep |
| eFuse | `ESP32_EFUSE` | block 0 with MAC (+CRC8), rev 1 D0WDQ6, dual core; `Mac` property |
| TIMG0/1 | `ESP32_TIMG` | T0/T1 64-bit timers with alarm/autoreload, LACT (esp_timer), MWDT stages, RTC slow-clock calibration |
| UART0/1/2 | `ESP32_UART` | 128-byte RX FIFO, RXFIFO_FULL/TOUT, TXFIFO_EMPTY, TX_DONE, AHB FIFO alias |
| GPIO | `ESP32_GPIO` | 40 pads, W1TS/W1TC, interrupts (edge/level, PRO/APP routing), GPIO matrix registers, pull-ups from IO_MUX, `RecordPin`/`PinEdges` |
| I2C0/1 | `ESP32_I2C` | command list (RSTART/WRITE/READ/STOP/END), ACK checks, FIFO, interrupts after the bus time |
| SHA | `ESP32_SHA` | SHA-256 (START/CONTINUE/LOAD) |
| AES | `ESP32_AES` | AES-128/192/256 encrypt/decrypt of one block |
| RNG | WDEV random register (0x3FF75144) | |
| Others | plain registers | LEDC, RMT, PCNT, I2S, UHCI, TWAI, RSA, SENS, RTCIO, APB_CTRL, analog |

Board parts:

| Part | Model | Notes |
|---|---|---|
| SX1278 | `Wireless.SX127x` | LoRa modem registers, FIFO, TX with time on air, RX continuous/single with timeout, CAD, DIO0-5 mapping, NSS/NRESET/supply inputs, wireless medium (`connector Connect spi3.lora <medium>`), `InjectPacket` |
| AXP192 | `Parts.AXP192` | rails (DCDC1-3, LDO2/3, EXTEN) as GPIO outputs, ADCs (battery, VBUS, ACIN, temperature, APS), coulomb counters, IRQs and PEK key, CHGLED, shutdown |
| NEO-6M | `Parts.UbloxNeo6` | NMEA RMC/VTG/GGA/GSA/GSV/GLL once per CFG-RATE, UBX CFG-PRT/MSG/RATE/RST with ACK, MON-VER (protocol 14), NAV polls; powered from LDO3 |
| SSD1306 | `Parts.SSD1306` | I2C 0x3C |

Not modelled here: Wi-Fi, Bluetooth and ADC conversions. Models of the three that take the place of the register stubs
`sysbus.wdev`, `sysbus.ana` and `sysbus.sens` come with embeddyn (`embeddyn/mechatronics/peripherals/radio-esp32.resc`).

Not modelled: PSRAM, LEDC/RMT/PCNT/I2S/TWAI behaviour, SPI DMA, the ULP coprocessor, flash encryption and secure boot.
