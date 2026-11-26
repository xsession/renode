# nRF51822 in Renode

`platforms/cpus/nordic/nrf51822.repl` describes the nRF51822 (xxAC: 256 KiB flash, 32 KiB RAM; set `ram` to
0x4000 for xxAA parts). `platforms/boards/nordic/nrf51dk.repl` adds the nRF51 DK's (PCA10028) four LEDs. The
models are in `src/Infrastructure/src/Emulator/Peripherals/Peripherals/NRF51/`; [PERIPHERALS.md](PERIPHERALS.md)
lists what each covers.

```
emulation SetGlobalQuantum "0.00001"
mach create "nrf51"
machine LoadPlatformDescription @platforms/boards/nordic/nrf51dk.repl
sysbus LoadELF @blinky.out
uart0 CreateFileBackend @uart0.txt true
emulation RunFor "2"
```

Set the 10 µs quantum. The SDK starts an ADC conversion, the RNG or a timer and then sleeps with `WFE`. With
Renode's default quantum the CPU runs far enough ahead that the event fires before the `WFE`, and the core never
wakes; on the chip the event always arrives while the core sleeps. The CPU runs at 16 MIPS, so the SDK's
busy-wait delays (`nrf_delay_us`) take their real time.

To run a SoftDevice application, load the SoftDevice HEX as well, for example
`sysbus LoadHEX @$NRF5_SDK/components/softdevice/s130/hex/s130_nrf51_2.0.1_softdevice.hex`. The application
ELF and the HEX can be loaded in either order. At reset the MBR at address 0 starts the SoftDevice, which then
starts the application. Flash and UICR come up erased (0xFF), as on a new chip. A software reset (SYSRESETREQ) or
a watchdog timeout restarts the chip with flash and RAM intact.

## nRF5 SDK 12.3 examples

`examples/build_examples.sh` builds every peripheral example for the PCA10028 board with a current GCC. It
makes two adjustments:

- it demotes a new array-bounds warning in `nrf_drv_gpiote.c`, which the SDK's `-Werror` would otherwise make
  fatal;
- it links a `libnosys` of weak stubs (`examples/nosys/nosys.c`) instead of the toolchain's, so the SDK's
  `retarget.c` `_write`/`_read` win.

The script also writes `$TMPDIR/nrf51-nosys/sdcard.img`, a FAT-formatted SD card image that the `fatfs`
example's spec line uses.

```
NRF5_SDK=.../nRF5_SDK_12.3.0_d7731ad GNU_INSTALL_ROOT=<toolchain dir> tools/nrf51/examples/build_examples.sh
NRF5_SDK=... RENODE_BIN=... GCC_ARM=... NRF51_JOBS=6 tools/nrf51/examples/run_examples.py
```

`examples/examples.txt` checks all 37 builds, including the two SoftDevice (S130) variants. Each line checks
UART output, LED activity, pin levels and register values.

- **Stimuli:** button presses, UART input, analogue inputs and the jumper wires the QDEC example's encoder
  simulator expects.
- **Attached devices:** an LM75B and an MMA7660 on TWI (new sensor models, as on the mbed application shield),
  and an SD card on SPI.

The whole list takes about 1.5 minutes with 6 jobs.

`tests/periph.c` is a bare-metal register test built with the SDK's CMSIS start-up. It covers GPIO, a TIMER
interrupt, PPI to GPIOTE, RTC, ADC, TEMP, RNG, an ECB AES-128 vector, NVMC and UART. `tests/periph.resc` runs it.
