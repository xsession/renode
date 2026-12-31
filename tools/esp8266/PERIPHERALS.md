# ESP8266 peripheral models

The models are in `src/Infrastructure/src/Emulator/Peripherals/Peripherals/ESP8266/`. Register layouts follow the
ESP8266 Technical Reference and the register headers of ESP8266_RTOS_SDK v3.4 (`components/esp8266/include/esp8266/`).
Some blocks are only reached through Espressif's closed libraries (PHY, power management, WiFi). For those the
model reproduces what the library reads, as traced from its code: the SAR ADC, the RTC sleep handshake and the
TSF timer.

| Block | Address | Covered | Not modelled |
|---|---|---|---|
| Core | | Xtensa L106 (call0, no windowed registers, MUL32, 16-bit instructions), 15 interrupts, CCOUNT and one CCOMPARE (interrupt 6), NMI (14); reset vector at the ROM's 0x40000080 | the core's debug features and data watchpoints (DBREAK) |
| DPORT | 0x3FF00000 | NMI_INT_ENABLE (WiFi MAC to the NMI), EDGE_INT_ENABLE (WDT, FRC1), cache control, DPORT_CTL (80/160 MHz), SPI_INT_STATUS, HOST_INF_SEL, the eFuse words (MAC 5C:CF:7F:12:34:56, `dport SetEfuse`). Also the interrupt routing from the peripherals to the core | |
| WDEV (WiFi MAC timers) | 0x3FF20000 | the microsecond counter, the TSF0 timer with its target and TSF0_REACH interrupt (enable, status, clear), the random-number register | the MAC itself |
| UART0, UART1 | 0x60000000, 0x60000F00 | FIFO, interrupts (RX full, TX empty, RX timeout, overflow), CLKDIV, STATUS, CONF0 (format, loopback, FIFO reset), CONF1 thresholds; output leaves at once | flow control, pin swapping, autobaud, parity and framing errors |
| SPI1 (HSPI) | 0x60000100 | master user transactions: command, address (the low ADDR_BITLEN+1 bits of ADDR), dummy, MOSI and MISO from/to W0–W15 with byte order and high-part selection, full and half duplex, TRANS_DONE interrupt; one ISPIPeripheral attached | slave mode, SPI clock timing |
| SPI0 (flash) | 0x60000200 | flash commands on the flash image: READ, WREN/WRDI, RDID (Winbond ID with the flash size), RDSR/WRSR, PP (bits only cleared, wraps in the page), SE/BE/CE, and user commands with the common opcodes (RDID, RDSR/RDSR2, WRSR, read, program, erase, SFDP, unique ID) | quad modes (accepted), timing |
| GPIO | 0x60000300 | GPIO0–15 OUT/ENABLE/STATUS with W1TS/W1TC, IN (pins, strapping for flash boot), PINn (edge and level interrupts, open drain), SIGMA_DELTA (stored), RTC calibration (answered at once), pull-ups from IO_MUX FUNC_PU; GPIO16 through the RTC block; pins as GPIO lines, `RecordPin`/`PinEdges`/`PinLevel`, `Wire from to` | pin functions (pins act as GPIO whatever IO_MUX selects), sigma-delta output, drive strength |
| FRC1/FRC2 timers | 0x60000600 | FRC1 23-bit down-counter (÷1/16/256, auto-reload, interrupt 9), FRC2 32-bit up-counter with ALARM (interrupt 10) | FRC1 to the NMI |
| RTC | 0x60000700 | software system reset (0x00 bit 31), reset cause (RTC_STATE1), scratch registers kept over resets, the 150 kHz RTC counter, sleep entry with the timer wake-up the power-management library polls, GPIO16 | deep sleep (no power-down and wake-up reset), GPIO wake-up |
| IO_MUX | 0x60000800 | register storage; pull-ups feed the GPIO model | |
| WDT | 0x60000900 | CTL, OP/OP_ND timeouts (2^n × 0.8 ms), feeding (0x73), stage-1 interrupt (8) then chip reset with cause 4 | |
| SLC, I2S | 0x60000B00, 0x60000E00 | register storage, so drivers initialise | DMA: I2S writes wait out their timeout |
| SAR ADC | 0x60000D00 | TOUT conversions as the PHY library reads them (`sar Voltage <V>`, 0–1 V gives adc_read() ≈ 1023 × V) | VDD33 mode, fast-read timing |
| RTC memory | 0x60001000 | 4 KiB memory window (the chip's user and system RTC memory) | |
| Analog I2C | 0x60002000 | not on the chip: the register file behind the ROM's rom_i2c_readReg/writeReg (PLL, RF analog blocks) | the analog blocks |
| Soft I2C | (on `gpio`) | `ESP8266_SoftI2C`: an I2C bus on two GPIO pins for the SDK's bit-banged driver. It decodes START/STOP and bytes, ACKs attached devices and drives SDA for reads. Pull-ups on both lines. `i2c: ESP8266.ESP8266_SoftI2C @ gpio { gpio: gpio; scl: 2; sda: 14 }`, then devices `@ i2c <addr>` | clock stretching |

Chip resets (watchdog, software reset) restart the core at the ROM and reset the peripherals, keeping RAM, RTC
memory and flash.

Known gaps:
- the WiFi radio (a model that takes the place of `sysbus.wdev` and `sysbus.sar` comes with embeddyn:
  `embeddyn/mechatronics/peripherals/radio-esp8266.resc`);
- OTA images in the second megabyte, because Cache_Read_Enable's segment selection is ignored and the flash is
  mapped linearly;
- deep sleep;
- I2S/SLC DMA.
