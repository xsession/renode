# nRF52840 tools

Support files for the nRF52840 platform (`platforms/cpus/nordic/nrf52840.repl`) and the boards
`platforms/boards/nordic/nrf52840dk_nrf52840.repl` and `platforms/boards/nrf52840_supermini.repl`.

## What the platform models

| Block | Model | Notes |
|---|---|---|
| CLOCK + POWER (0x40000000) | `Nordic.NRF52840_ClockPower` | Renode's NRF_CLOCK for the clock part; RESETREAS, GPREGRET, SYSTEMOFF, POFCON/POFWARN (`SupplyVoltage`), DCDCEN, RAM power, USB VBUS events (`VbusPresent`), SLEEPENTER/EXIT |
| FICR / UICR | `Nordic.NRF52840_FICR`, MappedMemory | FICR: part, variant, sizes, device ID/address, TEMP calibration, errata ID (latest revision); UICR starts erased and keeps its contents across resets |
| NVMC + ACL (0x4001E000) | `Nordic.NRF52840_NVMC` | page/all/UICR erase, partial erase, READY timing (85 ms page erase); ACL regions kept, not enforced |
| Serial 0-3 (twi0, twi1, spi2, spi3) | `Nordic.NRF52840_Serial` | one instance is SPI, SPIM, SPIS, TWI, TWIM or TWIS by ENABLE, as on the chip; EasyDMA, ArrayList, shorts, transfer time from FREQUENCY |
| SAADC | `Nordic.NRF52840_SAADC` | 8 channels, SE/differential, gain, reference, 8-14 bit, oversampling/burst, limits, internal timer, calibration; inputs `SetInputVoltage`, `Vdd`, or a GPIO wired to `saadc@AIN` |
| PWM0-3 | `Nordic.NRF52840_PWM` | sequences, all decoder modes, up/up-down, REFRESH, ENDDELAY, LOOP, NEXTSTEP, shorts; drives the GPIO pins; `Duty(ch)`, `FrequencyHz` |
| TIMER0-4 | `Nordic.NRF52840_TIMER` | timer/counter, BITMODE, PRESCALER, CAPTURE, COMPARE events, COMPAREn_CLEAR/STOP shorts |
| QDEC | `Nordic.NRF52840_QDEC` | `Rotate(steps)` or `CountsPerSecond`; SAMPLE, ACC/ACCDBL, REPORTPER, shorts |
| COMP / LPCOMP | `Nordic.NRF52840_COMP` | both comparators (selected by ENABLE), thresholds, hysteresis, UP/DOWN/CROSS |
| TEMP | `Nordic.NRF52840_TEMP` | `Temperature` property, 36 µs conversion |
| QSPI + XIP flash | `Nordic.NRF52840_QSPI` | external NOR flash mapped at 0x12000000 (8 MB), read/write/erase with timing, custom instructions (RDSR, WREN, RDID ...) |
| CCM / AAR | `Nordic.NRF52840_CCM_AAR` | Bluetooth LE AES-CCM encrypt/decrypt with MIC check, resolvable private address resolution |
| RADIO | Renode's `NRF52840_Radio` | STATE reads RX/TX while a packet is received/sent (link layers check it after READY), MAXLEN limits received packets only, `RxStarted` event and `AccessAddress` for packet-level peers (`Parts.BleRadioPeer`) |
| PPI | Renode's `NRF52840_PPI` | a task triggered from emulation runs at the event's instant (a PAYLOAD capture is in TIMER0 before the interrupt handler reads it) |
| PDM | Renode's `NRF52840_PDM` | without an input file a channel hears a tone (`ToneFrequency`, `ToneAmplitude`) |
| UARTE0/1, GPIO, GPIOTE, RTC0-2, WDT, RNG, ECB, EGU0-5, I2S, USBD | Renode's models | unchanged |
| NFCT, MWU, FPU, CRYPTOCELL | tags | registers read 0 |

Test fixtures (for the nrfx samples, also usable in scripts): `Miscellaneous.PinRecorder` (edges and level of
GPIO outputs wired to it), `uart1 EnableLoopback` (TX to RX), `twi1 Loopback true` (SPI MOSI to MISO),
`twi0 LinkTarget twi1` (a TWIM/SPIM instance talks to the TWIS/SPIS of another instance, as the samples'
jumpers do).

## Running the nrfx samples

`run_samples.py` builds the nrfx samples bare-metal (no Zephyr: `glue/` has the start-up, interrupt routing to
the nrfx handlers, nrfx_glue/config and a log on UARTE1), runs them and checks their own log output:

```sh
export NRFX=/path/to/nrfx              # e.g. <ncs>/modules/hal/nordic/nrfx
export CMSIS=/path/to/CMSIS/Core/Include
export GCC_ARM=/path/to/gcc            # bin/arm-none-eabi-gcc with newlib (nano specs)
export RENODE=/path/to/output/bin/Release
./run_samples.py samples_nrf52840.txt                 # all samples
./run_samples.py samples_nrf52840.txt nrfx_saadc/simple_blocking
```

Spec lines are `sample | seconds | checks`; the checks are listed in the script header.
