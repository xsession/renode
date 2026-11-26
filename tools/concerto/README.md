# Concerto (F28M35x) tools

Support files for `platforms/cpus/ti/f28m35h52c1.repl`, the TMS320F28M35H52C1 with its Cortex-M3
master and C28x control subsystems in one Renode machine. Peripheral reference: [PERIPHERALS.md](PERIPHERALS.md).

| File | Purpose |
|---|---|
| `gen_platform.py` | Generates the platform description. Every block needs a per-CPU registration, so edit the generator rather than the repl. |
| `tests/build.sh` | Builds the test firmware into `$1`. It needs `GCC_ARM` (arm-none-eabi-gcc) for the M3 side and `C2000_CGT` (TI cl2000) for the C28 side. |
| `tests/run_tests.py` | Runs the tests in Renode (`RENODE_BIN`) and checks results and UART output. |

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

The tests use only register addresses from SPRUH22 (no TI libraries). The controlSUITE F28M35x device
support (headers, driverlib, examples) is not used yet.

## Writing firmware for this platform

- **M3:** link the code at the flash entry 0x00200030 (that's where the M-Boot ROM branches), set VTOR to your own vector table, and load it with `sysbus LoadELF @f.elf false m3` followed by `m3 VectorTableOffset 0`.
- **C28 (boot to RAM):** put a `LB _c_int00` at word 0x0 in a section kept with `--retain`, and load it with `c28 LoadTIProgram @f.out false`.
- **C28 (boot to flash):** place the entry at word 0x13FFF0, and have the M3 send boot mode 2.
