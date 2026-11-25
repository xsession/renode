# MSPM0 tools

Support files for the TI MSPM0 platforms (`platforms/cpus/ti/mspm0g3507.repl`,
`mspm0c1103.repl`, `mspm0c1104.repl`, boards `platforms/boards/ti/lp_mspm0g3507.repl` and
`lp_mspm0c1104.repl`). Peripheral reference: [PERIPHERALS.md](PERIPHERALS.md).

## Running the SDK examples

`run_examples.py` builds MSPM0 SDK DriverLib examples with GCC, runs them in Renode and checks
their results:

```sh
export MSPM0_SDK=/path/to/mspm0_sdk_2_01_00_03      # SDK root
export SYSCONFIG=/path/to/sysconfig_1.19.0          # SysConfig, run as node dist/cli.js
export GCC_ARM=/path/to/gcc                         # bin/arm-none-eabi-gcc with newlib (nano specs)
export RENODE_BIN=/path/to/renode                   # this tree's build
./run_examples.py examples_g3507.txt                # all lines of a spec
./run_examples.py examples_c1104.txt dma_block_transfer   # selected examples
```

Spec lines are `example | board | platform | seconds | checks`. The checks are listed in the
script header. They cover variables, float variables, final pin levels, pin edge counts, UART
output, and "no exception active" (`nofault`). Run options in the same column:

* `wire:A->B` jumpers two pins.
* `at:T:cmd` runs a monitor command at time T; `_` in the command stands for a space.
* `repl:` adds a platform line.

Examples ending in `__BKPT(0)` take a HardFault there, as on the device without a debugger, so
they are checked by their results.

Current state: 36/36 MSPM0G3507 and 23/23 MSPM0C1104 examples pass.

| Spec | Covers |
|---|---|
| `examples_g3507.txt` | GPIO, UART, timers (periodic, repeat count, capture, PWM), SPI, DMA (block, fill, table, UART/SPI), CRC (+DMA), MATHACL, TRNG, AES, WWDT (interval, window reset), RTC alarm, ADC (single, window, supply, temperature, DMA), COMP + DAC reference, MCAN loopback, FLASHCTL (program, erase, verify, protection, ECC, NONMAIN, error injection) |
| `examples_c1104.txt` | GPIO, CRC16, DMA, SPI, ADC (10/14-bit, internal reference, window, supply, DMA), timers (periodic, repeat count, capture, dead-band PWM), WWDT, FCC, UART FIFO, FLASHCTL |

`build_example.sh <board> <example> [out]` builds one example out of tree and prints the ELF path.
It copies only the sources and the gcc project, and links libgcc's division helpers ahead of
DriverLib.

Set `MSPM0_KEEP=1` to keep the generated Renode scripts and UART captures, which the runner
otherwise deletes.

## Generators and reference data

| File | Purpose |
|---|---|
| `gen_pinmux.py` | generates `MSPM0_PinMux.cs` (PINCM to pin and function tables) from the SDK device headers |
| `regs_from_headers.py`, `registers.txt` | register offsets from the SDK headers, for checking the models |
| `reset_values_slau846.txt`, `reset_values_slau893.txt` | register reset values extracted from the TRMs (used to check model defaults) |
| `sample.py` | an early pin sampling helper (superseded by the IOMUX recorder: `iomux RecordPin`) |
