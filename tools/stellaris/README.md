# StellarisWare examples on Renode (LM3S2965, EK-LM3S2965)

Scripts that build TI StellarisWare examples with plain GCC and run them on the Renode LM3S2965 platform with
checks.

* `build_stellaris.py` builds one example:
  * a board example (`boards/ek-lm3s2965/<name>`) with TI's own makefile, its linker script patched for current
    binutils (`.ARM.exidx` / `.ARM.extab` discarded);
  * an `examples/peripherals/<folder>/<name>.c` program as a program of its own for the LM3S2965
    (`-DPART_LM3S2965`, `startup_lm3s.c`, the `utils/` modules it includes, `driverlib`). These examples were
    written for parts with a pin multiplexer: a generated `pinmux_compat.h` defines the `GPIO_Pxn_*` names they use
    as 0 (`GPIOPinConfigure` is a no-op on this part).
* `startup_lm3s.c` (MIT): a vector table with StellarisWare's handler names, all weak aliases of a default handler.
* `run_stellaris_examples.py` runs a spec file. It reuses `tools/mcux/run_mcux_examples.py` (same checks; see its
  help text), with `boards` added to the settings and `peer:` for a second machine on the same CAN hub.
* `fixtures/lm3s2965-peripheral-examples.repl`: the LM3S2965 wired for the peripheral examples: an SPI loopback
  device on SSI0, PA5 wired to PA4 (SoftSSI), an AT24C08A (four 256-byte blocks at 0x54-0x57) on a bit-banged I2C
  bus on PB2 / PB3, the PWM and CCP outputs on their pins.

```
STELLARISWARE=<StellarisWare> GCC_ARM=<gcc with newlib> RENODE=<dir with Renode.dll> \
    python3 tools/stellaris/run_stellaris_examples.py -j 6 tools/stellaris/examples_ek-lm3s2965.txt
```

StellarisWare comes from TI's SW-LM3S package, or from a public mirror of it (e.g. github.com/VENGEL/StellarisWare).
Only `boards/ek-lm3s2965`, `driverlib`, `inc`, `utils`, `grlib`, `third_party`, `boot_loader`,
`examples/peripherals` and `makedefs` are used.

## Results

`examples_ek-lm3s2965.txt`: 36 pass, 2 skipped.

| Area | Examples | Checks |
|---|---|---|
| board examples | hello, blinky, bitband, gpio_jtag, graphics, interrupts (preemption, tail chaining), mpu_fault, pwmgen, timers, uart_echo, watchdog | text on the OLED (read back with the RIT128x96x4 driver's font), LED edges, PWM duty, console |
| boot loader | boot_serial at 0 with boot_demo1 / boot_demo2 at 0x1000 | the demo's screen |
| CAN | can_fifo against can_device_fifo, qs_ek-lm3s2965 with can_device_qs (second machine, LM3S2110 board, one CAN hub), can_device_led | screen, LED |
| ADC | single ended, differential, temperature sensor | values from set input voltages and die temperature |
| CAN (peripherals) | simple_rx / multi_rx against simple_tx / multi_tx | received IDs and data |
| I2C | master/slave loopback, slave interrupt, SoftI2C to the AT24C08A | bytes received, EEPROM written and read back |
| PWM | dead band, output inversion, reload interrupt | duties incl. the dead-band pair, edges |
| SSI | SPI master, TI frame format, SoftSSI | bytes through the loopback |
| clocks, timers | PLL system clock, SysTick interrupt, 16-bit one-shot / periodic / PWM timers | clock, counters, CCP duty |
| UART | polled echo | console |

Skipped: `rom/rom_direct` and `rom/rom_mapped` call the ROM driverlib, which the LM3S2965 does not have.
`systick/interrupt` and `timer/oneshot_16bit` keep their interrupt flags in non-volatile variables, so with `-Os`
`main` never sees them change (on the chip as well); their checks read the variables.

## The models (Peripherals/Stellaris)

* Stellaris_SYSCTL: DID0/DID1 (part number), DC0-DC4, RCC/RCC2 (crystal table, PLL, SYSDIV, PWMDIV), PLL lock
  interrupt, reset cause (RESC), software reset, flash user registers; sets the SysTick frequency and the core
  speed from the system clock.
* Stellaris_GPIO: masked DATA, DIR, interrupts (edge / both / level), AFSEL, pads (open drain reads and releases
  the line), LOCK/CR commit protection; inputs 0-7 come from outside, 8+n is the peripheral function of pin n.
* Stellaris_GPTM: 32-bit, RTC, 16-bit halves with prescaler; one-shot, periodic, edge count and edge time capture
  on the CCP inputs, PWM.
* Stellaris_PWM: generators (count down / up-down), GENA/GENB actions, dead band, fault input, inversion,
  interrupts and triggers.
* Stellaris_CAN: C_CAN with IF1/IF2, 32 message objects, FIFOs, filters, paced transmission at the bit rate,
  loopback and silent test modes, error and status interrupts (CAN clock fixed at 8 MHz on this class).
* Stellaris_I2C: master and slave (slave at +0x800), loopback mode, scripted external master.
* Stellaris_SSI (PL022 style, loopback), Stellaris_Watchdog (interrupt, then reset), Stellaris_FlashController and
  Stellaris_Flash (program / erase through FMA/FMD/FMC; CPU stores are ignored), Stellaris_ADC (four sequencers,
  temperature sensor, differential pairs), Stellaris_Comparator, Stellaris_QEI, Stellaris_Hibernate.
* Parts: SSD1329 (the RIT P14201 128x96 4-bit OLED of the EK: commands, window addressing, `Text` reads glyphs
  back with a font loaded from the driver's C file), BitBangI2CBus (an I2C bus on two GPIO lines for
  II2CPeripheral devices).

Platforms: `platforms/cpus/ti/lm3s2965.repl`, boards `platforms/boards/ti/ek-lm3s2965.repl` (OLED, LED PG2,
select button PG4) and `ek-lm3s2965-can-device.repl` (the LM3S2110 CAN device board: LED PF2, up / down buttons).
