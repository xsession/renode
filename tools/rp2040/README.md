# RP2040 (Raspberry Pi Pico) in Renode

`platforms/cpus/raspberrypi/rp2040.repl` describes the RP2040 with both Cortex-M0+ cores, and
`platforms/boards/raspberrypi/raspberry_pi_pico.repl` adds the Pico's LED on GPIO25. The peripheral models are
in `src/Infrastructure/src/Emulator/Peripherals/Peripherals/RP2040/`. Each class documents its registers and
gives the RP2040 datasheet section it follows. [PERIPHERALS.md](PERIPHERALS.md) summarises what each model
covers and where it falls short of the silicon.

## Running a Pico SDK program

```
mach create "pico"
machine LoadPlatformDescription @platforms/boards/raspberrypi/raspberry_pi_pico.repl
sysbus LoadELF @tools/rp2040/bootrom/rp2040_bootrom.elf
sysbus LoadELF @hello_serial.elf
uart0 CreateFileBackend @uart0.txt true
emulation RunFor "1"
```

Load the boot ROM first and the program second. Both cores start in the ROM. Core 0 copies boot stage 2
(the first 256 bytes of flash) to SRAM and runs it, exactly as on the chip, and boot2 then enters the program
through the vector table at 0x10000100. Core 1 waits in the ROM until `multicore_launch_core1` sends it the
launch sequence through the SIO FIFO. Use the ELF of a normal flash build (`pico_set_binary_type` default), the
same file you would turn into a UF2.

## The boot ROM

`bootrom/` holds a behavioural replacement for the RP2040's mask ROM, written from the datasheet's description
of the ROM interface (section 2.8). It contains no Raspberry Pi code. It provides:

- the header at 0x10 ('M' 'u' 1, version 3 = B2);
- the function and data lookup tables at 0x14/0x16/0x18, with the bit helpers (P3 R3 L3 T3), memory helpers
  (MS S4 MC C4), flash helpers (IF EX RE RP FC CX), UB, DT/DE, and the data entries CR, GR, SF, SD;
- the soft float and double tables, using the semantics the SDK relies on: float-to-integer conversions
  round towards minus infinity and saturate, and sincos returns both results in registers;
- the core 0 boot path, which honours a watchdog reboot-to-address request (SCRATCH4 = 0xB007C0D3, as
  `watchdog_reboot` writes);
- the core 1 launch protocol: announce with a 0, then take 0, 0, 1, VTOR, SP, entry, echoing each word.

A blank flash, or `reset_usb_boot`, parks core 0 in WFI, since there is no USB mass-storage boot. The ROM is
about 34 KiB, more than the chip's 16 KiB, because the maths routines come from libgcc/newlib; the platform
maps 64 KiB of ROM. To rebuild it, run `bootrom/build.sh` with `GCC_ARM` pointing at an arm-none-eabi GCC
with newlib.

## pico-examples

`examples/run_examples.py` runs the pico-examples programs that work without external hardware, or with
hardware the platform script provides. It checks each one's UART output, pin activity and variables against
`examples/examples.txt`:

```
PICO_SDK_PATH=.../pico-sdk PICO_EXAMPLES=.../pico-examples PICO_EXAMPLES_BUILD=$TMPDIR/pico-build \
    tools/rp2040/examples/build_examples.sh
PICO_EXAMPLES_BUILD=$TMPDIR/pico-build RENODE_BIN=... GCC_ARM=... tools/rp2040/examples/run_examples.py
```

`run_examples.py --triage` runs every built example once and prints its UART output, which is useful when
adding entries to the spec. The script's docstring lists the check syntax. `RP2040_JOBS=6` runs six examples
at a time; the whole list then takes about 10 minutes, `rtc_alarm_repeat` (61 s of virtual time) being
the longest.

`tests/` holds a bare-metal start-up (`crt0.S`, `rp2040.ld`: a minimal boot2 and the vector table at
0x10000100) and `periph.c`, a register-level test of SIO, the timer, DMA, PIO, the ADC, UART0 and core 1's
launch through the boot ROM. `periph.resc` runs it.

Builds use `PICO_BOARD=pico`. They do not need picotool: `-Dpicotool_FOUND=0` stops the SDK from fetching it.
Examples that need TinyUSB, mbedTLS, FreeRTOS, a CYW43 Wi-Fi chip or an RP2350 are skipped by the SDK's own
CMake.
