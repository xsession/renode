# RP2040 peripheral models

These models live in `src/Infrastructure/src/Emulator/Peripherals/Peripherals/RP2040/`. Section numbers refer to
the RP2040 datasheet. Every APB/AHB block (all of them except SIO and the SSI) has the atomic register
aliases at +0x1000 (XOR), +0x2000 (SET) and +0x3000 (CLR). An 8- or 16-bit write is replicated across the
whole 32-bit register, as the APB bridge does. RESETS resets a block's model when software puts that block
into reset.

| Block | Address | Model | Covered | Not modelled |
|---|---|---|---|---|
| Cores | — | `CPU.CortexM` ×2, one NVIC each | both start in the boot ROM; core 1 waits for the SIO-FIFO launch; WFE/SEV; PSM FRCE_OFF.PROC1 holds and restarts core 1 | cycle timing (the cores run at clk_sys MIPS) |
| Boot ROM | 0x00000000 | `tools/rp2040/bootrom` | see README: lookup tables, bit/mem/flash helpers, soft float/double, boot2 copy, watchdog reboot-to-address, core 1 launch | USB mass-storage boot, PICOBOOT |
| SYSINFO, SYSCFG, VREG, TBMAN, BUSCTRL | 0x4000_0000… | `RP2040_Registers` | CHIP_ID B2 (0x20002927), ASIC platform, VREG ROK, plain storage | bus priorities and performance counters have no effect (the counters stay 0) |
| CLOCKS | 0x40008000 | `RP2040_Clocks` | the 10 generators (CTRL, DIV, SELECTED), the frequencies each source yields, FC0 frequency counter (immediate result), resus registers; clk_sys sets both cores' MIPS | glitches, resus events, GPIN inputs (settable through `GpinHz`) |
| XOSC, ROSC, PLL_SYS/USB | 0x40024000, 0x40060000, 0x40028000/0x4002C000 | `RP2040_XOSC`, `RP2040_ROSC`, `RP2040_PLL` | enable/stable status, PLL lock and output frequency, ROSC random bit | start-up delays, dormant mode |
| RESETS, PSM | 0x4000C000, 0x40010000 | `RP2040_Resets`, `RP2040_PSM` | RESET/RESET_DONE, resetting the models; PSM done bits, core 1 power | watchdog-selected partial resets (a watchdog reboot restarts everything except RAM and scratch) |
| IO_BANK0, PADS_BANK0 | 0x40014000, 0x4001C000 | `RP2040_IOBank`, `RP2040_Pads` | function select, OUT/OE/IN/IRQ overrides, pull-up/pull-down/bus-keeper, input enable, edge and level interrupts for both cores and dormant wake; `RecordPin`/`PinEdges`/`PinLevel`, `OnGPIO`/`Release`, `Wire from to` (a jumper wire: it carries the source pad's level while that pad is driven) | drive strength, slew, Schmitt trigger |
| IO_QSPI, SSI, XIP_CTRL, XIP_AUX | 0x40018000, 0x18000000, 0x14000000, 0x50400000 | `RP2040_IOQSPI`, `RP2040_SSI`, `RP2040_XIPCtrl`, `RP2040_XIPAux` | a W25Q flash behind the SSI (read, fast read, JEDEC/unique ID, status, write enable, program, erase), chip select through the SS override or FIFO drain, EEPROM-read mode for DMA, XIP streaming FIFO with DREQ | the XIP cache (flash is mapped directly: CTR_HIT/CTR_ACC count only streamed words), QSPI timing |
| UART0/1 | 0x40034000, 0x40038000 | `RP2040_UART` (PL011) | FIFOs, IFLS levels, RX timeout, error flags, loopback, DMA; TX/RX as waveforms on GPIO pins switched to the UART (each TX edge carries its exact time, RX decoded at the bit centres) | modem/flow-control lines, IrDA, transmit timing on the terminal side (characters leave at once) |
| SPI0/1 | 0x4003C000, 0x40040000 | `RP2040_SPI` (PL022 master) | 4–16-bit frames at the SCK rate, 8-entry FIFOs, loopback, interrupts, DMA; one attached device per controller, transfers end on the CS GPIO (`csPin`) rising | slave mode, TI/Microwire formats, SPI signals on pins |
| I2C0/1 | 0x40044000, 0x40048000 | `RP2040_I2C` (DW_apb_i2c) | master transfers to attached `II2CPeripheral`s (RESTART, STOP, address NACK abort) through a 16-entry command FIFO, one byte time (9 SCL periods) per command; slave mode between controllers with `SharedBus` (STOP reaches the slave after the last byte); transfers left open without STOP survive the disable/enable the SDK does between burst calls; interrupts, DMA | 10-bit addressing on the bus, clock stretching, SCL/SDA on pins, general call |
| ADC | 0x4004C000 | `RP2040_ADC` | one-shot and free-running conversions at 96 clk_adc cycles or DIV, round robin, FIFO with shift, threshold IRQ, DMA; temperature sensor | noise, INL/DNL, error bit |
| PWM | 0x40050000 | `RP2040_PWM` | 8 slices, edge- and phase-correct counting, fractional divider, CC/TOP, inversion, PH_ADV/RET, gated/edge input modes on B pins, wrap IRQ and DREQ; outputs drawn on the pins up to 2 MHz, faster slices give their level at any instant to readers such as PIO (`FastPins`) | phase-correct waveforms are drawn as one pulse of the same width per period |
| TIMER | 0x40054000 | `RP2040_Timer` | 64-bit µs counter with latched reads, 4 alarms, PAUSE, interrupts to both cores | DBGPAUSE has no effect |
| WATCHDOG | 0x40058000 | `RP2040_Watchdog` | counter (×2 per tick, RP2040-E1), LOAD, TRIGGER, REASON, SCRATCH0–7, TICK; reboot keeps RAM and scratch | PSM/RESETS WDSEL selection |
| RTC | 0x4005C000 | `RP2040_RTC` | 1 Hz from clk_rtc / (CLKDIV_M1 + 1), load, leap years, alarm: a second matching the enabled fields latches the interrupt until the match is disabled | |
| DMA | 0x50000000 | `RP2040_DMA` | 12 channels with all alias layouts, chaining, null trigger / IRQ_QUIET, ring buffers, byte swap, 4 pacing timers, MULTI_CHAN_TRIGGER, abort, sniffer (CRC-32 and reversed, CRC-16-CCITT and reversed, XOR, sum, output reverse/invert), DREQs from every peripheral | bus priority and transfer timing (a paced channel moves each item as soon as its DREQ allows) |
| PIO0/1 | 0x50200000, 0x50300000 | `RP2040_PIO` | all instructions, side-set with optional enable and pindirs, delays, wrap, autopush/autopull, FIFO join, EXEC via OUT/MOV/INSTR, IRQ flags with relative indices, STATUS, interrupts, DREQs; exact timing among the block's machines and against pin edges (the machines catch up to each edge's time before it lands), CPU accesses catch up to the synchronised virtual time, otherwise every `TickMicroseconds` (10 µs) | input synchronisers (INPUT_SYNC_BYPASS is ignored) |
| SIO | 0xD0000000 | `RP2040_SIO` | per-core CPUID, GPIO registers, FIFOs with IRQs, 32 spinlocks, hardware divider (results at once), both interpolators (shift/mask/sign, cross, add raw, force MSB, blend, clamp) | GPIO_HI (QSPI) pins |
| USB | 0x50100000, 0x50110000 | `RP2040_USB` + DPRAM memory | device mode: SETUP, buffer control (single and double buffered), BUFF_STATUS, bus reset, SOF, interrupts | host mode; the controller sees buffers the firmware armed only when the host polls (every 1 ms SOF) |

## pico-examples

`examples/examples.txt` lists 72 example programs. Every one passes with Pico SDK 2.1.1. The list includes:

- the jumper-wired loopbacks the examples ask for: PIO Manchester, UART→PIO, PIO UART with DMA, `measure_duty_cycle`;
- I2C master↔slave between I2C0 and I2C1;
- Renode's own BMP280, LIS3DH, MMA8451 and MPU6050 on I2C, and a generic SPI flash.

These are left out:

- they need parts with no model in Renode: displays, LED drivers, DHT11, GPS, the PCF8523 RTC, the MPL3115A2,
  HT16K33, the SPI BME280/MPU9250, OneWire sensors. Renode's MCP9808 model fails to construct (two registers at
  offset 0x06);
- they need an IR receiver: `ir_loopback`. The LED pin carries the 38 kHz carrier, and the NEC decoder expects
  the demodulated, inverted envelope a TSOP-style detector produces, which a plain wire is not;
- they wait for a human: the button on `hello_7segment`, `picoboard/button` (BOOTSEL via the QSPI SS pin);
- they need the XIP cache: `flash/cache_perfctr`;
- they need two boards: `spi_master`/`spi_slave`;
- they need SPI signals on pins: `pio/clocked_input`;
- they run too long: `system/rand` draws 500,000 numbers, so its spec line checks only the start;
- they need TinyUSB, CYW43, mbedTLS or FreeRTOS: the SDK's CMake skips these.
