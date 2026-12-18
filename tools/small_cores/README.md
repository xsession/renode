# Tests of the small processor cores and the ColdFire

`run_tests.py` compiles one program per chip, runs it on the chip's platform in Renode and compares what the program says on its
UART: timers, capture and PWM, A/D converter, EEPROM and flash, SPI and I2C with a memory chip, interrupts and their nesting, sleep
modes, watchdogs.

| Case | Compiler | Variable |
| --- | --- | --- |
| `pic16f877a`, `pic16f887`, `pic16f690`, `pic16f628a`, `pic16f1459`, `pic12f1822`, `pic18f4520`, `pic18f4550`, `pic18f45k22`, `pic16f1827`, `pic16f1829`, `pic18f2550`, `pic16f84a`, `pic12f683`, `*-bus` | Microchip XC8 | `XC8`, `XC8_PACKS` |
| `dspic30f4011` | Microchip XC16 | `XC16` (xc16-gcc) |
| `at89s52`, `stm8s003`, `stm8s105k4` | SDCC | `SDCC`, `SDCC_FLAGS` |
| `mcf5206e` | GNU C for m68k | `COLDFIRE_CC` |

Cases without a compiler are skipped. The instruction sets themselves were compared, outside of this repository, with the vendors'
and other free simulators on random programs.
