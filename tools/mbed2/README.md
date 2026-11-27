# Mbed OS bare-metal programs on Renode

Scripts that build small Mbed OS 5.15 programs (bare-metal profile, no RTOS) with plain GCC and run them on a
Renode board. They check the Renode models of parts whose vendor code is the Mbed target HAL, such as the
NXP KL05Z (FRDM-KL05Z), which MCUXpresso SDK 2.x does not cover.

```
MBED=/path/to/mbed-os-5.15 GCC_ARM=/path/to/arm-gnu-toolchain RENODE=/path/to/renode/output/bin/Release \
    python3 run_mbed_tests.py -j 4 tests_kl05z.txt [filter ...]
```

* `build_mbed.py --mbed <mbed-os> --target KL05Z --gcc <toolchain> --out <dir> program.cpp` does what mbed-cli
  would do for a bare-metal build:
  * labels from `targets/targets.json` pick the `TARGET_*` and `TOOLCHAIN_GCC_ARM` directories;
  * `mbed_config.h` comes from the `mbed_lib.json` files and the program's `mbed_app.json`;
  * flags come from the GCC_ARM release profile, with newlib-nano and Mbed's minimal-printf.

  Only the parts of the Mbed OS tree that a bare-metal build reads are needed: `targets/` (the target's
  vendor directory and `targets.json`), `cmsis/`, `hal/`, `platform/`, `drivers/` and `tools/profiles/`.
* `run_mbed_tests.py` builds and runs a spec file (format in its help text). The programs in `tests/` check
  themselves and print `PASS <name>` or `FAIL <name>: ...`, then `DONE`. The spec adds the stimuli (typed
  characters, pin edges, ADC voltages, sensor values) and board-level checks (LED states, LED edges).

## Results (NXP KL05Z, Mbed OS 5.15.9)

`tests_kl05z.txt`, FRDM-KL05Z: 17 programs, all passing. Together they exercise the vendor KL05Z HAL
(`targets/TARGET_Freescale/TARGET_KLXX`):

| Program | What it covers |
|---|---|
| blinky | SystemInit FEE clock setup (48 MHz from the 32.768 kHz crystal), GPIO, us_ticker (PIT ch0/ch1 chained) |
| ticker | Ticker/Timeout through LPTMR0 events, wait_us |
| serial, serial_irq | UART0 polling and receive interrupts |
| i2c_accel | I2C0 master with the MMA8451Q accelerometer: repeated start, burst read, NACK |
| analog | ADC0 through AnalogIn, DAC0 through AnalogOut, read back on the ADC's internal DAC channel |
| pwm | TPM0 PWM on the RGB LED |
| rtc | RTC seconds counter and alarm (register level: the KL05Z target leaves DEVICE_RTC out) |
| interrupt | PORTA pin interrupts with the core sleeping |
| sleep | hal_sleep and hal_deepsleep (VLPS) woken by the LPTMR |
| spi_flash | SPI0 master reading a serial flash's JEDEC ID, with a GPIO chip select |
| dma | DMA memory copy with the channel interrupt; UART0 transmit through DMAMUX source 3 |
| tsi | TSI0 scans on the slider electrodes, a touch (out-of-range interrupt), a slider position |
| cmp | CMP0 against its 6-bit DAC (rising-edge interrupt), and against DAC0 |
| llwu | LLS wake-up through an LLWU pin and through the LPTMR module source |
| cop | the COP watchdog running from reset, serviced, then resetting the chip (RCM_SRS0.WDOG) |
| flash | FTFA erase sector, program longword, Read 1s Section, Program Check, FPROT protection |

The KL05Z models are:
* clocks and system: KinetisL_MCG, KinetisL_SIM (with the COP watchdog), KinetisL_SMC/PMC/RCM, KinetisL_LLWU,
  KinetisL_FTFA (flash programming);
* I/O: KinetisL_GPIO (PORT, GPIO and FGPIO), KinetisL_UART0, KinetisL_SPI, KinetisL_I2C;
* timers: KinetisL_TPM, KinetisL_PIT, KinetisL_LPTMR, KinetisL_RTC;
* analog and touch: KinetisL_ADC, KinetisL_DAC, KinetisL_CMP, KinetisL_TSI;
* DMA: KinetisL_DMA with KinetisL_DMAMUX.

The board's accelerometer is Sensors.MMA8451Q. See
`platforms/cpus/nxp/mkl05z32.repl` and `platforms/boards/nxp/frdm_kl05z.repl`.

Notes:
* The KL05 RM marks ADC CFG1.MODE = 3 as reserved. The Mbed KLXX HAL selects it anyway: it is the 16-bit mode
  of the larger Kinetis ADC. The model returns results in that 16-bit format.
* DAC0_OUT is PTB1, the board's UART0 TX. The model doesn't route pins, so the console keeps working after
  AnalogOut takes the pin.
* Stimuli:
  * the slider: `sysbus.tsi0 Touch 9 true`, `sysbus.tsi0 Slide 9 8 0.25` (TSI0_IN9 PTA13 and TSI0_IN8 PTB12);
  * comparator inputs: `sysbus.cmp0 SetInputVoltage 0 1.2`;
  * LLWU wake-up pins: driven like any pin (`sysbus.portb OnGPIO 0 true` is LLWU_P4).
* The LLWU only latches wake-ups while the SMC selects LLS/VLLS. A VLLS exit resumes the core instead of
  resetting it.
* The DMAMUX's periodic trigger (TRIG) and the MTB trace buffer are not modelled.
* A COP test has to keep SystemInit from disabling the watchdog: `cop.cpp` wraps it (`// mbed-build:` line).
