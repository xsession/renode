# MCUXpresso SDK examples on Renode

Scripts that build the examples of the NXP MCUXpresso SDK (github.com/nxp-mcuxpresso: mcux-sdk and
mcux-sdk-examples) with plain GCC and run them on the Renode platforms, checking what each example shows (console
text, LEDs, pin activity and PWM duty cycles, what a scripted bus partner received).

```
SDK=/path/to/mcux-sdk EXAMPLES=/path/to/mcux-sdk-examples CMSIS=/path/to/CMSIS/Core/Include \
GCC_ARM=/path/to/arm-gnu-toolchain RENODE=/path/to/renode/output/bin/Release \
    python3 run_mcux_examples.py -j 4 examples_lpc812.txt [filter ...]
```

* `build_mcux.py` builds one example from its `armgcc` CMake project without CMake:
  * the sources and include directories of `CMakeLists.txt` and of the SDK modules it includes (`driver_*`,
    `device_*`, `component_*`, `utility_*` .cmake files, recursively);
  * the modules' `if()` conditions on the device (`MCUX_DEVICE`) and their variables are evaluated;
  * the Release flags of `flags.cmake` and the example's linker script.

  CMSIS-Core comes from `--cmsis`: the west manifest pulls it from a separate repository, and any CMSIS 5
  `Include` directory works.
* `run_mcux_examples.py` runs a spec file (format in its help text). Fixtures in `fixtures/` add what a second
  board or an external part would be.
* `tests/` holds our own test programs for what no SDK example uses. A spec line `tests/<name>` builds
  `tests/<name>.c` on the board's hello_world project (`build_mcux.py --source hello_world.c=<file>`).

## Results (LPC812, LPCXpresso812-MAX)

`examples_lpc812.txt`: all 29 SDK examples and our 5 test programs pass (34 lines).

| Area | Examples | Notes |
|---|---|---|
| demo apps | hello_world, led_blinky, power_mode_switch_lpc | sleep and deep sleep woken by the WKT; deep power-down resets on wake-up |
| ACMP | acomp_basic, acomp_interrupt | input voltage from the monitor (`acmp SetInputVoltage 1 0.5`) |
| CRC | crc | CCITT-FALSE, CRC-16/ARC, CRC-32 check values |
| I2C | polling and interrupt b2b, master and slave | master: `fixtures/lpc812_i2c_slave.repl`; slave: the master board is scripted (`i2c0 MasterWrite`, `MasterWriteRead`) |
| SPI | polling, interrupt, transfer_interrupt, master and slave | master: a loopback device; slave: `spi0 MasterTransfer` |
| IAP | iap_basic, iap_flash | ROM IAP entry stub, prepare/erase/copy/blank check/compare/erase page/read signature |
| MRT, WKT, WWDT | mrt, wkt, wwdt | the watchdog example resets the chip and checks the window mode on the second boot |
| SCTimer | simple_pwm, pwm_with_dutycyle_change, 16bit_counter | centre-aligned 24 kHz PWM with 50 % / 80 % measured duty, 16-bit counters at 100/200 ms |
| USART | polling, terminal, transfer_interrupt, transfer_ring_buffer, transfer_sync_mode | typed input from the monitor; USART1 to USART2 through a hub for the sync example |
| PINT pattern match | tests/lpc812_pint_pattern | two product terms (two low levels; a sticky rising edge), their interrupts, PMAT and GPIO_INT_BMAT on a pin |
| SCT inputs | tests/lpc812_sct_capture | CTIN_0 through the switch matrix, an input-edge event loading a capture register (200 ms measured) |
| I2C monitor | tests/lpc812_i2c_monitor | monitor-only (a NACKed address, then idle), then monitor plus slave (address and data bytes) |
| ISP | tests/lpc812_isp, hello_world with PIO0_12 low through a reset | IAP 57 and the ISP pin; the host side is scripted: autobaud, unlock, J, W of a program into SRAM, G |

The LPC812 models are:
* system: LPC8xx_SYSCON (clock tree, resets, PINTSEL), LPC8xx_PMU (sleep modes, deep power-down via the core's
  WFI), LPC8xx_FlashController (signature), LPC8xx_IAP (boot ROM IAP and the ISP UART protocol on USART0);
* pins: LPC8xx_GPIO, LPC8xx_SWM (movable functions onto pins, input functions from their pins),
  LPC8xx_PINT (pin interrupts and the pattern-match engine);
* communication: LPC8xx_USART, LPC8xx_SPI, LPC8xx_I2C (master, slave and monitor);
* timers: LPC8xx_SCT (with inputs, IO events and captures), LPC8xx_MRT, LPC8xx_WKT, LPC8xx_WWDT;
* analog and CRC: LPC8xx_ACMP, LPC8xx_CRC.

See `platforms/cpus/nxp/lpc812.repl` and `platforms/boards/nxp/lpcxpresso812max.repl`. The test-only bus
devices are Mocks.I2CBufferDevice and Mocks.SPILoopbackDevice.

ISP covers the commands a flashing tool uses (U, B, A, W, R, P, C, E, I, J, K, M, N, S, G); the baud rate is
not checked, and the CRP levels are not modelled (the part is unprotected).
