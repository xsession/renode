# Concerto (F28M35x) tools

Support files for `platforms/cpus/ti/f28m35h52c1.repl`, the TMS320F28M35H52C1 with its Cortex-M3
master and C28x control subsystems in one Renode machine. Peripheral reference: [PERIPHERALS.md](PERIPHERALS.md).

| File | Purpose |
|---|---|
| `gen_platform.py` | Generates the platform description. Every block needs a per-CPU registration, so edit the generator rather than the repl. |
| `tests/build.sh` | Builds the test firmware into `$1`. It needs `GCC_ARM` (arm-none-eabi-gcc) for the M3 side and `C2000_CGT` (TI cl2000) for the C28 side. |
| `tests/run_tests.py` | Runs the tests in Renode (`RENODE_BIN`) and checks results and UART output. |
| `examples/build_example.py` | Builds a controlSUITE F28M35x v220 example from its CCS project files (C28 with TI cl2000, M3 with GNU Arm from a ported copy of MWare). |
| `examples/run_examples.py` | Builds and runs the examples listed in `examples/examples.txt` and checks each one's results. |

## Tests

```sh
GCC_ARM=/path/to/gcc C2000_CGT=/path/to/ti-cgt-c2000 tools/concerto/tests/build.sh /tmp/concerto
RENODE_BIN=/path/to/renode tools/concerto/tests/run_tests.py /tmp/concerto
```

| Test | Covers |
|---|---|
| `ipc` | M-Boot ROM stub to flash, PLL setup, the C-Boot ROM IPC boot-to-RAM command, shared S0 RAM, CTOMIPC flag interrupt to the M3, a GPIO given to the C28 with GPIOCSEL (C28 toggles it), UART0 output |
| `adc` | C28 ADC1 conversion (software SOC, ADCINT1); the M3 reads the same result through its own mapping |
| `can` | D_CAN loopback test mode (TX object to RX FIFO object), CAN0 to CAN1 over a CAN hub with a receive interrupt |
| `periph` | µCRC through the RAM mirror (CRC32, CRC16), UART0 TX through the µDMA, µDMA auto memory copy, SSI0 loopback, I2C0 master to its own slave, GPTM0 periodic interrupts |

The tests use only register addresses from SPRUH22 (no TI libraries).

## controlSUITE examples

```sh
CONTROLSUITE_F28M35X=.../controlSUITE/device_support/f28m35x/v220 C2000_CGT=/path/to/ti-cgt-c2000 \
GCC_ARM=/path/to/gcc RENODE_BIN=/path/to/renode tools/concerto/examples/run_examples.py [example ...]
```

`examples.txt` has one line per example: `kind/example | seconds | checks`. The checks read C28 or M3
variables by their C name (from the symbol tables), count pin edges (`toggles:N>=K`), look for UART0 text
(`uart:`) and for the C28's `ESTOP0` (most examples' error trap). `setup:`, `at:T:` and `define:` add
monitor commands before the run or at a time, and C28 compiler defines. Each example's board wiring (from its
`//!` header) is made with `pins Wire <from> <to>` or `pins OnGPIO`, and analog inputs with
`adc1 SetVoltage`. Builds are cached in `$TMPDIR/concerto_examples` (`CONCERTO_REBUILD=1` rebuilds), and
`CONCERTO_EX_LOG=file` keeps the Renode log and script.

How they are built (`build_example.py`):

- **Control** (C28 only): TI's `setup_m3` runs on the M3 (PLL to 150 MHz, GPIOs to the C28, C28 boot from
  RAM), then the C28 project is linked with its RAM command files. A second C28 image fills the IQmath
  tables that live in the C28 boot ROM on silicon (TI's command files map them `NOLOAD`).
- **Master** (M3 only): MWare driverlib (and usblib when used) is copied and ported to GCC (TI pragmas
  become attributes, TI inline assembly is replaced by `port/ti_gcc_port.c`), and linked with
  `port/m3_flash.ld`.
- **Dual**: both projects; the M3 is built in its "RAM-Standalone" configuration, so it boots the C28
  from RAM over IPC as on a board without a debugger (in the "RAM" configuration the debugger starts the C28).
- Shared RAM sections (`SHARERAMS0`–`7`) go to their own 8 KB S0–S7 blocks, as in TI's command files.

Results (Renode 1.17.1 merge build):

| Kind | Passed | Examples (what is checked) |
|---|---|---|
| Control | 31/31 | blinky (LED edges); adc_soc, epwm_adc_soc (1.0 V/2.0 V read as 1241/2482); comp_dac (stays off, see below); cpu_timers (two interrupts per timer in 2.2 s); dma_ram_to_ram (2048 transfers checked by the ISR); ecap_apwm (APWM pin edges); ecap_capture_pwm (captured periods match TBPRD); epwm_blanking_window, epwm_dcevent_trip, epwm_trip_zone (TZ1 pulled low trips them); epwm_dcevent_trip_comp (COMP2OUT through TRIPIN10); epwm_deadband, epwm_real-time_interrupts, epwm_timer_interrupts (ISR counts); epwm_updown_aq (EPWM1A/2A/3A edges); eqep_freq_cal (5000 Hz), eqep_pos_speed (300 rpm); external_interrupt (XINT1/XINT2 counts); hrpwm_duty_sfo_v7, hrpwm_prdupdown_sfo_v7 (MEP_ScaleFactor 44), hrpwm_slider; mcbsp_loopback, mcbsp_loopback_dma, mcbsp_loopback_interrupts, mcbsp_spi_loopback; scia_loopback, scia_loopback_interrupts, spia_loopback, spia_loopback_interrupts (data counters, no ESTOP0); sw_prioritized_interrupts (nesting order) |
| Master | 12/12 | blinky; can_loopback (3 messages, UART report); i2c_loopback, ssi_loopback, ssi_external_dual_loopback, ssi_dma_loopback (UART verdicts); ssi_dma_quad_fullduplex (four RX tables); timers (both flags); uart_echo; udma_demo (memory and UART ping-pong counts); watchdog (fed every second) |
| Dual | 10/10 | blinky (both LEDs); mtoc/ctom_ipcdrivers, _lite, _wrprotect (final values of the IPC calls, protected writes); Internal_Loopback_Serial, _SPI_Master, _SSI_Master (SERPLOOP data on the C28 side); RAM_management (S0 written by the C28, read by the M3) |

Not run: Master `ucrc` (needs TI ARM's linker-generated `crc_tbl.h`); the USB, Ethernet, EPI and SD card
examples (not modelled); Dual `flash_exe` and `flash_prog` (the Flash API is not modelled) and
`Sleep_Low_Power_Mode_Wakeup`.

Model fixes the examples led to (details in [PERIPHERALS.md](PERIPHERALS.md) and `tools/c2000/PERIPHERALS.md`):
C28 core: an `RPT`-repeated instruction could overrun the CPU's instruction budget and run on for ~2³²
instructions (hrpwm examples hung); CPU timers reset to PRD 0 and coalesce short periods; DMA counts 32-bit
bursts in 16-bit words; ePWM 0x80-word blocks with mirrors, TRIPIN4–12, SFO V7 calibration; eCAP APWM pin
output and delta-mode captures; eQEP 1x/2x resolution; GPIO data reads; SCI/SPI level interrupts;
comparator DACVAL without EALLOW. M3: Cortex-M3 bit-banding, MWRALLOW read-back, RAM init done bits,
SERPLOOP, SSI slave mode and paced transfers, UART loopback timing (and a receive time-out that threw),
µDMA end-pointer alignment and software-transfer completion time, watchdog feed while locked. Build: shared
RAM sections in their own S0–S7 blocks.

Board wiring the examples ask for is made in `examples.txt`: `pins Wire` for GPIO jumpers,
`ssiN WireSlave sysbus.ssiM` (SSI master to slave) and `ssiN ExternalLoopback true` (TX to RX on one SSI).

TI example issues found on the way (they behave the same on silicon; the checks follow them):

- `comp_dac` writes COMPCTL without EALLOW, so COMP1 never turns on; only DACVAL (not protected) changes.
- `eqep_freq_cal` and `eqep_pos_speed` set the unit timer and the ePWM only under `DSP28_F28M35Hx`, which
  nothing defines (the header defines `DSP28_F28M35Hx_150MHZ`). They are built with `define:DSP28_F28M35Hx=1`.
- `spia_loopback_interrupts` sets FIFO levels of 8, but the SPI FIFOs hold 4 words: the RX interrupt never
  fires, and only the TX interrupt runs.
- `sw_prioritized_interrupts` is built with `TEST 2` and ends in `ESTOP0` by design; the check is the
  interrupt nesting order it records.
- `watchdog` locks the watchdog and then feeds it from the interrupt (WDTICR). SPRUH22 3.3.8 says the lock
  covers all registers, 3.1.2 that it protects the configuration; the model keeps WDTICR writable so the
  example behaves as its description says.
- `ssi_dma_loopback`: with Renode's default 100 µs time quantum, 6–7 SSI frames arrive between CPU time
  slices and overrun the slave's 8-word FIFO before its ISR runs; the spec sets a 10 µs quantum.

## Writing firmware for this platform

- **M3:** link the code at the flash entry 0x00200030 (that's where the M-Boot ROM branches), set VTOR to your own vector table, and load it with `sysbus LoadELF @f.elf false m3` followed by `m3 VectorTableOffset 0`.
- **C28 (boot to RAM):** put a `LB _c_int00` at word 0x0 in a section kept with `--retain`, and load it with `c28 LoadTIProgram @f.out false`.
- **C28 (boot to flash):** place the entry at word 0x13FFF0, and have the M3 send boot mode 2.
