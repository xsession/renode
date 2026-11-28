# ASF3 examples on Renode (SAM D10)

Scripts that build Atmel Software Framework 3 (ASF 3.52) examples with plain GCC and run them on the Renode
SAM D10 platform with checks.

* `build_asf.py` builds one example from its `gcc/config.mk` (sources, include paths, defines, linker script) the
  way ASF's `Makefile.sam.in` would. `--part samd10d14am` retargets an example of another part of the family:
  the SAMD11 Xplained Pro examples become SAMD10 builds (CMSIS device files, linker script and part define
  change; the board header and conf files stay).
* `run_asf_examples.py` runs a spec file. It reuses `tools/mcux/run_mcux_examples.py` (same checks; see its help
  text), with `part` added to the settings.
* `fixtures/` adds what a second board or an external part would be: the SAMD11 Xplained Pro's LED0 (PA16) and
  SW0 (PA14), an I2C buffer device at 0x12 on SERCOM2, an SPI loopback device and an SSD1306 OLED on SERCOM0
  (EXT1), an AT30TSE75x (LM75 compatible) on SERCOM1.

```
ASF=<xdk-asf-3.52.0> GCC_ARM=<gcc with newlib> RENODE=<dir with Renode.dll> \
    python3 tools/asf/run_asf_examples.py -j 6 tools/asf/examples_samd10.txt
```

The ASF standalone archive comes from Microchip's ASF page (asf-standalone-archive-3.52.0.113.zip); only its
`sam0`, `common`, `common2` and `thirdparty/CMSIS` folders are used.

## Results (SAMD10 Xplained Mini, ATSAMD10D14AM)

`examples_samd10.txt`: 70 pass, 1 skipped. That is the two SAMD10 Xplained Mini applications, every SAMD11 Xplained
Pro example (built for the SAMD10) except the five USB ones (the D10 has no USB), the twelve variants of
tcc_features_example (a spec line's `define:` switches its `conf_example.h` mode) and our two test programs in
`tests/` (built on the DMA quick start's project).

| Area | Examples | Checks |
|---|---|---|
| applications | getting-started, led_toggle (Mini); led_toggle, i2c_slave_bootloader, sercom_usart_spi_i2c_slave_demo, sleepwalking_adc, tcc_features_example (circular buffer) | console, LED edges, flash programmed over I2C, PWM duty |
| clocks, system | clock, gclk, interrupt, pinmux, pac, bod, port | GCLK channel frequency, NVIC, PINCFG, LED follows SW0 |
| AC, ADC, DAC | ac (single shot, callback), adc (basic, callback 128 samples, free run to the DAC by DMA), dac (basic, RTC event driven) | LED from the comparison, results from set pin voltages, DAC data |
| DMA, events | dma, events (software, interrupt hook) | copied memory, event flags and counts |
| NVM, EEPROM | nvm (PARAM), eeprom emulator | page read back through the emulator |
| RTC | calendar (alarm after 5 s, every 5 s), count (compare, overflow) | LED toggles at the right times |
| SERCOM | I2C master (wait, callback, DMA) and slave (wait, callback, DMA), SPI master (wait, callback, vectored) and slave, USART (echo, callback, DMA) | data at both ends |
| TC, TCC | PWM 25 %, duty stepping, DMA by compare, timer callbacks; TCC timer | pin duty and edges, LED |
| WDT | time-out reset, early warning | reset cause, LED |
| components | SSD1306 (and gfx_mono text), AT30TSE75x | lit pixels on the panel, 25 C read |
| TCC features | circular buffer, one-shot, pattern generation, output matrix with dead time, swap, RAMP2, RAMP2A, dual slope, dithering, recoverable fault (EIC event, software halt), PWP capture, counter | duties incl. dead times, pattern edges, fault log, captured period / pulse width |
| tests/ | samd10_dma_crc (CRC-32 / CRC-16 by I/O and by a DMA channel), samd10_ptc (touch measurement, window comparator) | check values 0xCBF43926 / 0x29B1, counts with and without touch |

The skipped one, dmac_cpu_usage_demo, enables the ADC RESRDY interrupt before calling `adc_enable()`, which
clears every ADC interrupt enable; on the chip it waits forever as well.

## The models (Peripherals/SAMD1x)

* clocks and system: SAMD1x_SYSCTRL (oscillators, ready flags, DFLL48M, FDPLL96M), SAMD1x_GCLK (generators,
  channels; sets SysTick and the core speed from the CPU clock), SAMD1x_PM (reset cause, CPU divider),
  SAMD1x_NVMCTRL (erase, factory-erased flash and user row), SAMD1x_DSU (DID, CRC32), SAMD1x_PAC,
  SAMD1x_WDT (normal and window mode, early warning, reset);
* pins: SAMD1x_PORT (DIR/OUT/IN, PMUX/PINCFG, WRCONFIG, peripheral functions onto pins, pin voltages for the
  analog parts), SAMD1x_EIC (EXTINT0-7 and NMI from the pin map, events);
* SAMD1x_EVSYS (channels and users), SAMD1x_DMAC (descriptors, linked lists, beat/block/transaction triggers,
  peripheral request levels, suspend/resume, events);
* SAMD1x_SERCOM (USART, SPI master/slave, I2C master/slave in one model; external masters for slave firmware:
  `sercomN MasterWrite/MasterRead/MasterWriteRead/MasterTransfer`);
* SAMD1x_TC (8/16/32-bit, NFRQ/MFRQ/NPWM/MPWM, captures, events, DMA), SAMD1x_TCC (24-bit, single and dual
  slope, buffers and circular buffers, pattern generator, output inversion, captures, events, DMA),
  SAMD1x_RTC (32-bit, 16-bit, calendar);
* analog: SAMD1x_ADC (gain, averaging, window, scan, temperature sensor), SAMD1x_DAC, SAMD1x_AC;
* touch: SAMD1x_PTC (register map from FreeTouch);
* the DMAC CRC engine (CRC-16 CCITT, CRC-32; I/O or a channel's beats), TCC faults (recoverable A/B with halt,
  restart, keep, capture; non-recoverable with NRE/NRV), dithering, RAMP2/2A, output matrix, dead time, swap.

The PTC follows the register map that Adafruit's FreeTouch library (MIT) reverse-engineered, since Microchip has
not published one: conversions of the selected Y line give a count that a touch raises (`sysbus.ptc Touch 2`), with
the EOC / WCO flags. Its analog front end (compensation and integration capacitors, series resistor, frequency
hopping) only keeps its settings. TCC fault blanking, qualification and filters are not modelled.

Timing note: a model's event takes effect at the end of the CPU's current translation block (about 1.5 us at
8 MHz). The counters keep exact time over many cycles, but a single edge can be that late, so very fast PWM
(periods of a few microseconds) is checked by edge counts, not by duty.

USB is not modelled (the D11 has it, the D10 does not).
