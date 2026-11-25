# dsPIC33FJ128MC802 peripheral models: reference

Platform: `platforms/cpus/microchip/dspic33fj128mc802.repl` (28-pin motor-control part, 128 KB
flash, 16 KB RAM). It uses the same dsPIC33 core as the dsPIC30F5011 (`cpuType` containing
`33fj128` selects the 33F family) and reuses the dsPIC30 models where the 33F peripheral is
compatible. Conventions are the same as in [PERIPHERALS.md](PERIPHERALS.md).

## Core differences (selected by `cpuType`)

| Item | dsPIC30F5011 | dsPIC33FJ128MC802 |
|---|---|---|
| INTCON1 writable bits | 0x871E | 0xFFFE (adds DMACERR, math-error cause bits) |
| Alternate vector table | 0x84 | 0x104 |
| Y data space | 0x1000–0x17FF | 0x2800–0x47FF |
| Traps | — | DMA trap (vector 5, priority 10) |
| Math-error causes | — | DIV0ERR, SFTACERR, OVAERR/OVBERR, COVAERR/COVBERR set in INTCON1 |

## Memory map

| Block | Address | Model |
|---|---|---|
| RAM (incl. 2 KB DMA RAM at 0x4000) | 0x0800–0x47FF | `MappedMemory` |
| Program flash (word a at 0x01000000 + 2a) | 0x01000000 | `MappedMemory` |
| Configuration fuses | 0x02F00000 (0xF80000) | `ArrayMemory`, erased 0xFF |
| Device ID | 0x02FE0000 (0xFF0000) | `MappedMemory` (DEVID 0, unverified) |

## Peripherals

| Peripheral | Address | Model | Notes |
|---|---|---|---|
| Interrupt controller | 0x0082 | `dsPIC30_InterruptController` | IFS0-4, IEC0-4, IPC0-19, INTTREG; INT0-INT2 pin inputs at 128.. |
| System control | 0x0740 | `dsPIC33F_SystemControl` | RCON, OSCCON, CLKDIV, PLLFBD, OSCTUN, NVM, PMD1-3; see below |
| Change notification | 0x0060 | `dsPIC30_ChangeNotification` | CNEN1/2, CNPU1/2 |
| Timer1, Timer2/3, Timer4/5 | 0x0100, 0x0106, 0x0114 | dsPIC30 timers | |
| IC1, IC2, IC7, IC8 | 0x0140.. | `dsPIC30_InputCapture` | inputs from PPS |
| OC1-OC4 | 0x0180.. | `dsPIC30_OutputCompare` | outputs through PPS; re-plan when the timer is reconfigured |
| I²C1 | 0x0200 | `dsPIC30_I2C` (`family33f`) | I2C1MSK; BRG = Fcy/Fscl − Fcy/10 MHz − 1 |
| UART1/2 | 0x0220, 0x0230 | `dsPIC30_UART` (`family33f`) | BRGH, UTXISEL<1:0>, error interrupt |
| SPI1/2 | 0x0240, 0x0260 | `dsPIC30_SPI` (`bufferOffset` 8) | SPIxCON2, error interrupt |
| PORTA, PORTB | 0x02C0, 0x02C8 | `dsPIC30_GPIOPort` | ODCx open drain; AD1PCFGL analog pins read 0 |
| ADC1 | 0x0300 | `dsPIC33F_ADC1` | 10-bit 4 S&H or 12-bit; SSRC triggers incl. PWM special event |
| DMA (8 channels) | 0x0380 | `dsPIC33F_DMA` | request IRQ numbers from the intc; peripheral-indirect mode |
| ECAN1 | 0x0400 | `dsPIC33F_ECAN` | DMA buffers, filters/masks, FIFO, C1VEC ICODE |
| Motor-control PWM1 (3 pairs), PWM2 (1 pair) | 0x01C0, 0x05C0 | `dsPIC33F_MCPWM` | time base modes, duty, override, fault A, special event |
| QEI1/2 | 0x01E0, 0x01F0 | `dsPIC33F_QEI` | `Move(counts)`, `Index()` |
| Peripheral pin select | 0x0680 | `dsPIC33F_PPS` | RPINR inputs, RPOR outputs, IOLOCK |
| Parallel master port | 0x0600 | `dsPIC33F_PMP` | master modes, busy timing |
| RTCC | 0x0620 | `dsPIC33F_RTCC` | BCD time, alarm |
| Comparators | 0x0630 | `dsPIC33F_Comparator` | CMCON, CVRCON |
| CRC | 0x0640 | `dsPIC33F_CRC` | programmable polynomial |
| PADCFG1 | 0x02FC | `ArrayMemory` stub | |

### System control (`dsPIC33F_SystemControl`)

* **Fuses** (configuration words at 0xF80000): FBS(0), FSS(1), FGS(2), FOSCSEL(3), FOSC(4),
  FWDT(5), FPOR(6).
* **Clock.** FRC 7.37 MHz, LPRC 32.768 kHz (datasheet: 32 kHz nominal). PLL:
  Fosc = Fin · (PLLDIV + 2) / ((PLLPRE + 2) · N2), N2 = 2, 4, 4, 8; Fcy = Fosc / 2; DOZE
  divides the CPU clock only. The PLL locks immediately (OSCCON.LOCK).
* **Watchdog.** Prescaler 32/128 × 2^WDTPOST at LPRC; windowed mode (WINDIS = 0) resets on an
  early CLRWDT.
* **Power-up timer.** FPWRT: 0, 2, 4, 8, 16, 32, 64, 128 ms.
* **NVM.** Page erase (512 instructions), row program (64), word program; the address comes
  from the last table write.
* **Brown-out.** `SupplyVoltage` property; reset below 2.55 V (typical, unverified).

## Tests

`tests/build_firmware.sh` builds `tests/dspic33f/*.c` too.

| Script | Checks |
|---|---|
| `dspic33f/smoke33.resc` | core on the 33F: FRC + PLL to 39.6 MIPS, Timer1 interrupts, UART1 output |
| `dspic33f/periph33.resc` | 12-bit ADC (4 inputs), ECAN loopback through DMA, MCPWM period/duty/frequency, PPS output, CRC-8, comparator, PMP busy, INT1 via PPS, QEI count, RTCC seconds |

## Unverified (from memory, check against the datasheet DS70291)

* 28-pin pin mapping of the CN inputs and analog pins (`cnMap`, `analogMap` in the `.repl`).
* PWM2 output pins (RB8/RB9 assumed).
* Comparator CxNEG input semantics, OSCTUN step size, brown-out level, DEVID value.
* CRC: augmented form is modelled; the shift direction of the real module was not checked.

No public prebuilt dsPIC33FJ128MC802 binaries are used; the test firmware is built locally with
XC16.
