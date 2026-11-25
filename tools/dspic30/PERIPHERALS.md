# dsPIC30F5011 peripheral models: reference

Models: `src/Infrastructure/src/Emulator/Peripherals/Peripherals/dsPIC30/*.cs` (namespace
`Antmicro.Renode.Peripherals.dsPIC30`). Platform: `platforms/cpus/microchip/dspic30f5011.repl`.
Register layouts follow the XC16 device header `p30F5011.h` and linker script `p30F5011.gld`;
behaviour follows the dsPIC30F Family Reference Manual (DS70046) and the data sheet (DS70116).

Every model is checked with XC16-built firmware in `tests/periph/` (see "Tests" at the end).

## Conventions

* **Register access.** SFRs are 16-bit. Byte accesses (`mov.b`, `bset.b`, ...) are merged into
  the word by the model itself, so a byte write never triggers a read side effect.
* **Clock.** Clocked models take `system: system` and follow its Fcy, including clock switches.
  Without `system` they use their `frequency` parameter.
* **Interrupts.** Each model raises a GPIO pulse into the interrupt controller input numbered as
  its vector (`IRQ -> intc@3`). A rising edge sets the IFS flag. Software clears the flag, as on
  the device.
* **Power.** `system` publishes Run, Idle or Sleep. In Sleep, models clocked from Fcy stop. In
  Idle, a model stops only if its xSIDL bit is set.
* **Module disable.** Set `Pmd: system` and `PmdBit: n` on a model: while the PMD1/PMD2 bit is
  set, the module reads 0 and ignores writes. Bit numbering: PMD1 is 0–15, PMD2 is 16–31.
* **Time.** Reads of timer counts, polls of lazy interrupt flags and input captures first call
  `SyncTime()`. This brings virtual time up to the executing instruction, so values read
  mid-block are exact.

## CPU-side registers (inside the CPU, not a peripheral)

The following live in the CPU core (`dspic30_core.c`), in the data space at 0x0000–0x0053 and
0x0080:
* W0–W15, SPLIM, the accumulators;
* PCL/PCH, TBLPAG, PSVPAG, RCOUNT, DCOUNT, DOSTART/DOEND;
* SR, CORCON, MODCON, XMODSRT–XBREV, DISICNT;
* INTCON1.

INTCON1 holds the trap enables (OVATE, OVBTE, COVTE), the status bits (OSCFAIL, STKERR, ADDRERR,
MATHERR) and NSTDIS.

The debugger sees them as CPU registers: `cpu GetRegister n`, using the indices in
`dsPIC33Registers.cs`.

## Interrupt controller (`dsPIC30_InterruptController`, 0x0082)

Registers: INTCON2, IFS0–2, IEC0–2, IPC0–10, INTTREG.

* Inputs 0–47 are the interrupt sources in vector order:

  | Input | Source | Input | Source | Input | Source | Input | Source |
  |---|---|---|---|---|---|---|---|
  | 0 | INT0 | 12 | NVM | 24 | U2RX | 36 | INT3 |
  | 1 | IC1 | 13 | SI2C | 25 | U2TX | 37 | INT4 |
  | 2 | OC1 | 14 | MI2C | 26 | SPI2 | 38 | C2 |
  | 3 | T1 | 15 | CN | 27 | C1 | 41 | DCI |
  | 4 | IC2 | 16 | INT1 | 28 | IC3 | | |
  | 5 | OC2 | 17 | IC7 | 29 | IC4 | | |
  | 6 | T2 | 18 | IC8 | 30 | IC5 | | |
  | 7 | T3 | 19 | OC3 | 31 | IC6 | | |
  | 8 | SPI1 | 20 | OC4 | 32 | OC5 | | |
  | 9 | U1RX | 21 | T4 | 33 | OC6 | | |
  | 10 | U1TX | 22 | T5 | 34 | OC7 | | |
  | 11 | ADC | 23 | INT2 | 35 | OC8 | | |

* Inputs 64–68 are the INT0–INT4 pins. INTCON2.INTxEP selects the active edge: 0 rising,
  1 falling.
* The highest-priority source that is pending and enabled is published to the CPU. Ties go to
  the lower vector. IPC resets to priority 4 for every source.
* The CPU vectors when that priority is above its own (SR.IPL plus CORCON.IPL3):
  * DISI holds off priorities 1–6;
  * NSTDIS raises the CPU priority to 7 on entry;
  * INTCON2.ALTIVT selects the alternate vector table;
  * traps (priorities 8–15) always win.
* INTTREG shows the pending vector and its priority. INTCON2.DISI mirrors DISICNT ≠ 0.
* **Lazy sources.** Timers register their flags as lazy while their interrupt is disabled. The
  flag is computed when IFS or INTTREG is read, so a fast timer that is only polled costs no
  events.

## System control (`dsPIC30_SystemControl`, 0x0740)

Registers: RCON, OSCCON, NVMCON/NVMADR/NVMADRU/NVMKEY (+0x20), PMD1/PMD2 (+0x30). It also holds
the watchdog, the clock and the power state.

* **Clock.** Fcy = Fosc / POST / 4. Fosc comes from the FOSC configuration word (ISA 0xF80000),
  read when the machine starts:

  | FOS | Source | Fosc |
  |---|---|---|
  | 11 | primary | FPR modes XT/HS/XTL/EC/ECIO/ERC/ERCIO run at `oscillatorFrequency`; the PLL modes multiply by 4, 8 or 16 |
  | 01 | FRC | 7.37 MHz (FPR `FRC_PLLx` multiplies by 4, 8 or 16) |
  | 10 | LPRC | 512 kHz |
  | 00 | secondary (LP) | `secondaryFrequency` (32.768 kHz) |

  * **Clock switching:** OSCCON.NOSC with OSWEN switches the source when FCKSM allows it
    (`CSW_ON_*`). COSC follows, and LOCK reads 1.
  * **Postscaler:** POST divides Fosc by 1, 4, 16 or 64.
  * **Fixed Fcy:** `cpuFrequency` > 0 fixes Fcy and ignores the fuses.
  * **CPU rate:** the CPU runs at Fcy rounded to whole MIPS, because Renode's CPU rate is an
    integer. The peripherals run at the exact Fcy, and a non-integer Fcy is logged.
* **Reset causes (RCON).**

  | Cause | RCON bits |
  |---|---|
  | power-on | POR, BOR |
  | RESET instruction | SWR |
  | illegal opcode | IOPUWR |
  | trap conflict | TRAPR |
  | watchdog | WDTO |
  | MCLR (`system ExternalReset`) | EXTR |
  | entering Sleep or Idle | SLEEP or IDLE |

  Software resets go through `machine.RequestReset()`. RCON keeps the cause across the reset.
* **Watchdog.** It is enabled by FWDT.FWDTEN (ISA 0xF80002) or RCON.SWDTEN.
  * Period: 2 ms × FWPSA (1, 8, 64 or 512) × FWPSB (1–16).
  * CLRWDT restarts the count.
  * A timeout resets the device (WDTO); in Sleep or Idle it wakes the CPU instead.
* **NVM.** Table writes (TBLWTL/TBLWTH, byte or word) fill the write latches. NVMCON operations
  run after the 0x55/0xAA write to NVMKEY, with WREN set; otherwise WRERR is set.

  | NVMCON | Operation | Duration |
  |---|---|---|
  | 0x4041 | erase a 32-instruction flash row | at once (the CPU stalls on the chip) |
  | 0x4001 | program a flash row | at once |
  | 0x4044 | erase an EEPROM word | `eepromWriteTime` (2 ms) |
  | 0x4045 | erase an EEPROM row (16 words) | `eepromWriteTime` |
  | 0x4046 | erase the whole EEPROM | `eepromWriteTime` |
  | 0x4004 | write an EEPROM word | `eepromWriteTime` |
  | 0x4005 | write an EEPROM row | `eepromWriteTime` |
  | 0x4008 | write a configuration word | at once |

  While an EEPROM operation runs, WR stays set. When the operation ends, WR clears and the NVM
  interrupt is raised. Flash writes invalidate translated code.
* **Power.** PWRSAV #1 enters Idle and PWRSAV #0 enters Sleep. The CPU's first instruction or
  interrupt after waking returns to Run (`PowerChanged`).
* **Supply, brown-out and power-up timer.** `system SupplyVoltage v` sets VDD (default 5.0 V).
  * With FBORPOR.BOREN, a supply below BORV (4.5, 4.2, 2.7 or 2.0 V) holds the device in reset.
    When the supply recovers, the power-up timer runs and the device restarts with RCON.BOR.
  * The power-up timer (FBORPOR.PWRT: 0, 4, 16 or 64 ms) also delays the first start. Blank
    silicon reads FBORPOR erased, which is PWRT_64, so firmware without an `_FBORPOR` setting
    starts 64 ms late, as on the chip.
  * MCLR (`system ExternalReset`) resets with RCON.EXTR, and is ignored when FBORPOR.MCLREN is
    clear.
* **Low-voltage detect.** RCON.LVDEN enables it, and BGST then reads 1. LvdIRQ (vector 42) fires
  when the supply falls below the LVDL level (`lvdLevels`: 1.92 V for 0000 up to 4.55 V for
  1110). With LVDL = 1111 the input is LVDIN (AN2 of the `LvdInput` ADC, polled at 1 kHz),
  compared with the 1.24 V band gap. The levels are the data sheet's typical values.
* **Fail-safe clock monitor.** `system FailOscillator` stops the primary oscillator.
  * With FCKSM = 00 (`CSW_FSCM_ON`), the clock switches to FRC, OSCCON.COSC reads FRC, OSCCON.CF
    and INTCON1.OSCFAIL set, and the oscillator-fail trap is taken.
  * Without the monitor, the CPU stops until `system RestoreOscillator`.
  * The internal oscillators (FRC, LPRC) never fail.
* **CodeGuard write protection.** FGS.GWRP, FBS.BWRP and FSS.SWRP = 0 protect the general, boot
  or secure segment. A flash row erase or program there fails with NVMCON.WRERR (the NVM
  interrupt still fires).
  * The boot and secure segment sizes come from FBS.BSS and FSS.SSS: small, medium or large =
    `segmentSizes` instructions (256, 2048, 4096) after the vector tables.
  * Read protection (GCP, BSS/SSS read bits) has no effect on running firmware and is not
    modelled.
* **IDs.** At start, DEVID (ISA 0xFF0000) = `deviceId` and DEVREV (0xFF0002) = `revisionId` are
  written into the `devid` memory. The defaults (0x0080, 0x1003) are placeholders, not verified
  against silicon: set the real values when firmware checks them. The unit ID words FUID0–3
  (ISA 0x8005C0) are ordinary memory loaded from the HEX file (hex2prog.py writes them as their
  own image).
* **Erased memories.** The configuration words, FUID and data EEPROM are `ArrayMemory` filled with
  0xFF, so unprogrammed cells read as all ones and keep their contents across resets.

## Timers (`dsPIC30_Timer1` at 0x0100, `dsPIC30_TimerPair` at 0x0106 and 0x0114)

* **Timer1 (type A).** Registers: TMR1, PR1, T1CON.
  * Counts at Fcy divided by TCKPS (1, 8, 64 or 256). TCS = 1 counts `externalFrequency`, the
    secondary oscillator or T1CK.
  * Resets after TMR1 == PR1.
  * TGATE: counts while T1CK (GPIO input 0, pin RC14) is high, and the flag sets on its falling
    edge.
  * Keeps counting in Sleep when on the external clock. TSIDL stops it in Idle.
* **Timer2/3 and Timer4/5 (type B + type C).** Registers: TMRx, TMRyHLD, TMRy, PRx, PRy, TxCON,
  TyCON.
  * 16-bit or 32-bit (T32). In 32-bit mode:
    * PRy:PRx is the period;
    * the type B control bits apply;
    * the interrupt is the type C source;
    * reading TMRx latches TMRyHLD, and TMRyHLD is written before TMRx.
  * GPIO inputs 0 and 1 are TxCK/TyCK (gate or external clock).
  * Interrupt outputs: 0 is Timer2/4, 1 is Timer3/5.
* **Events.** Output compare, input capture and the ADC read `Counter()`, `Matches()` and
  `PeriodMatch`. They call `RequireEvents()` when they need an event every period.
* **Lazy mode.** A timer with no consumer and its interrupt disabled runs many periods per
  internal event. TMR and the period flag are derived from the count. This keeps 300 kHz time
  bases cheap.

## Output compare (`dsPIC30_OutputCompare`, OC1–OC8 at 0x0180 + 6n)

Registers: OCxRS, OCxR, OCxCON. OCTSEL selects Timer2 or Timer3 of `timer23` as the time base.
Output "Pin" drives RD0–RD7 through the port (port input 16+n).

| OCM | Mode | Interrupt |
|---|---|---|
| 001 | pin low, compare forces it high (once) | at the compare |
| 010 | pin high, compare forces it low (once) | at the compare |
| 011 | toggle at every compare | at every compare |
| 100 | one pulse: high at OCxR, low at OCxRS | at the falling edge |
| 101 | continuous pulses every period | at every falling edge |
| 110 | PWM: high at the period start, low at OCxR; OCxR reloads from OCxRS each period | none |
| 111 | PWM with fault: input 0 low (OCFA/OCFB) drives the pin low and sets OCFLT | at the fault |

* PWM edges are emitted only with `pwmEdges: true`. Otherwise:
  * Pin is high while the duty cycle is above 0;
  * `DutyCycle` and `PwmFrequency` describe the waveform;
  * OCxRS reaches OCxR at the next period boundary, computed from the timer count, so no events
    are needed.
* OCSIDL stops the module in Idle.

## Input capture (`dsPIC30_InputCapture`, IC1–IC8 at 0x0140 + 4n)

Registers: ICxBUF, ICxCON. The ICx pin is GPIO input 0. The platform routes IC1–IC4 from
RD8–RD11, IC5/IC6 from RD4/RD5 and IC7/IC8 from RB4/RB5.

* ICM modes:
  * 001: every edge;
  * 010: falling edges;
  * 011: rising edges;
  * 100: every 4th rising edge;
  * 101: every 16th rising edge;
  * 111: interrupt only, on a rising edge (also works in Sleep).
* The capture stores TMR2 (ICTMR = 1) or TMR3 into a 4-deep FIFO.
* ICBNE shows the FIFO is not empty, and ICOV that it overflowed. The interrupt fires after
  ICI + 1 captures.

## ADC (`dsPIC30_ADC12`, 0x0280)

Registers: ADCBUF0–F, ADCON1–3, ADCHS, ADPCFG, ADCSSL. It is a 12-bit SAR converter with one
sample-and-hold.

* **Inputs.** AN0–AN15 are IADC channels, in microvolts. Set them with `adc SetVoltage µV
  channel`, or from embeddyn through External Control `adc`.
* **References.** By VCFG: AVdd/AVss (`referenceVoltage`), or VREF+ = AN0 and VREF− = AN1. CH0NA
  or CH0NB selects AN1 as the negative input.
* **Triggers.** By SSRC:
  * 000: manual, clearing SAMP starts the conversion;
  * 001: INT0 (input 0, routed from RF6);
  * 010: Timer3 period match;
  * 111: auto-convert after SAMC × TAD.

  ASAM restarts sampling after each conversion.
* **Timing.** A conversion takes 14 TAD. TAD = Tcy (ADCS + 1) / 2, or `rcTad` (1.5 µs) with
  ADRC.
* **Sequencing.**
  * CSCNA scans the inputs set in ADCSSL;
  * ALTS alternates MUX A and MUX B;
  * SMPI + 1 conversions make one interrupt;
  * BUFM splits ADCBUF into two halves of 8 words (BUFS shows the half being filled).
* **Result formats (FORM).** Integer; signed integer; fractional (value << 4); signed
  fractional.
* **Power.** With ADRC it keeps converting in Sleep, and its interrupt wakes the CPU. Otherwise
  Sleep stops it, and ADSIDL stops it in Idle.
* **Analog pins.** ADPCFG analog pins read 0 on PORTB (the port's `analog: adc`).

## UART (`dsPIC30_UART`, U1 at 0x020C, U2 at 0x0216)

Registers: UxMODE, UxSTA, UxTXREG, UxRXREG, UxBRG. Baud rate = Fcy / (16 (BRG + 1)).

* **Transmit.**
  * A 4-character buffer feeds the shift register. UTXBF is set while the buffer is full.
  * Each character takes its frame time: start bit, 8 or 9 data bits, parity, and 1 or 2 stop
    bits (PDSEL/STSEL).
  * TRMT is set once the buffer and the shift register are empty.
  * UTXISEL 0 raises the interrupt each time a character moves into the shift register.
    UTXISEL 1 raises it when that move empties the buffer.
  * Setting UTXEN raises the interrupt (buffer empty).
  * `instantTransmit: true` sends at once.
* **Receive.**
  * 4-character FIFO. URXISEL selects the interrupt: every character, 3 characters, or 4.
  * OERR is set on overflow and stops reception until software clears it, which also resets the
    FIFO.
  * LPBACK loops the transmitter back to the receiver.
  * In Sleep with WAKE set, a received start bit raises the receive interrupt, which wakes the
    CPU, and clears WAKE.
  * USIDL stops the UART in Idle.
* **Limits.** Renode characters are 8-bit. In 9-bit mode bit 8 reads 0, and ADDEN accepts
  nothing. UTXBRK, ABAUD and the ALTIO pins are stored only.

## SPI (`dsPIC30_SPI`, SPI1 at 0x0220, SPI2 at 0x0226)

Registers: SPIxSTAT, SPIxCON, SPIxBUF.

* **Master (MSTEN).**
  * A write to SPIxBUF goes to the transmit buffer (SPITBF) and moves to the shift register
    when it is free.
  * Each transfer takes 8 or 16 (MODE16) clocks. Fsck = Fcy / (PPRE 64, 16, 4 or 1 ×
    SPRE 8 down to 1).
  * The data is then exchanged with the attached ISPIPeripheral (MODE16 sends the high byte
    first), SPIRBF or SPIROV is set, and the interrupt is raised.
  * Chip selects are GPIOs driven by the firmware.
* **Slave.** The module is an ISPIPeripheral itself (`Transmit`) and answers with the word
  written to SPIxBUF. With SSEN, GPIO input 0 (SS1 on RB2, SS2 on RG9) must be low.
* **Other.** Disabling the module ends the transfer (`FinishTransmission`).
  `instantTransfer: true` skips the transfer time. Framed mode (FRMEN) is not modelled.

## I²C (`dsPIC30_I2C`, 0x0200)

Registers: I2CRCV, I2CTRN, I2CBRG, I2CCON, I2CSTAT, I2CADD.

* **Master.** Devices register at their 7-bit address (`@ i2c 0x50`).
* **Timing.** Fscl = Fcy / (I2CBRG + 1 + Fcy / 1.111 MHz). Start, repeated start, stop and
  acknowledge take 1 bit time; a byte with its ACK takes 9.
* **Status bits.** SEN, RSEN, PEN, RCEN and ACKEN stay set while their action runs, as do TBF and
  TRSTAT during a transmit. When the action ends they clear and MasterIRQ is raised.
* **Data flow.**
  * A missing device NACKs (ACKSTAT).
  * Written bytes reach the device on the next repeated start or stop.
  * RBF sets when a byte arrives, and I2COV if the previous one wasn't read.
  * Starting an action while another runs sets IWCOL.
* **Not modelled.** Slave mode, 10-bit addresses and SMBus levels.

## CAN (`dsPIC30_CAN`, C1 at 0x0300, C2 at 0x03C0)

Registers: filters RXF0–5, masks RXM0–1, transmit buffers TX0–2, receive buffers RX0–1, CxCTRL,
CxCFG1/2, CxINTF, CxINTE, CxEC. It implements ICAN: connect it to a `CANHub`, or to External
Control CAN.

* **Modes.** REQOP is mirrored to OPMODE at once: normal, disable, loopback, listen-only,
  configuration, listen-all.
* **Transmit.**
  * TXREQ queues a buffer. Buffers go by TXPRI, then the higher buffer number.
  * A frame occupies the bus for its length at the bit rate: about 47 bits standard or 67
    extended, plus 8 per data byte, plus 20 % for stuffing. Then TXREQ clears, TXnIF sets and the
    frame leaves.
  * Bit time = 1 + (PRSEG + 1) + (SEG1PH + 1) + SEG2 TQ, where SEG2 is SEG2PH + 1 with SEG2PHTS
    set, otherwise max(SEG1, 2). TQ = 2 (BRP + 1) / Fcan, Fcan = Fcy (CANCKS = 1) or 4 Fcy.
    `BitRate` gives the result.
  * ABAT aborts pending requests and sets TXABT.
* **Receive.**
  * Frames are filtered into RXB0 (RXM0 with RXF0/RXF1; DBEN overflows into RXB1) or RXB1 (RXM1
    with RXF2–RXF5). MIDE/EXIDE match standard or extended frames.
  * The buffer gets RXFUL, FILHIT and RXRTRRO, and RXnIF sets.
  * A full buffer sets RXnOVFL and ERRIF.
  * Listen-all accepts every frame.
  * In disable mode, bus activity sets WAKIF (wake-up) instead.
* **Interrupt.** ICODE follows the highest-priority active flag. The IRQ fires on a new enabled
  flag.
* **Errors (fault injection).** No bus errors arise by themselves; they are injected:
  * `canX InjectTransmitErrors n` adds 8 per error to TEC, and `canX InjectReceiveErrors n` adds
    1 per error to REC.
  * `canX AcknowledgePresent false` makes every transmission an ACK error: TXERR is set and the
    frame is retried. TEC grows by 8 per attempt until error-passive (128), where, as the CAN
    rules say, an ACK error no longer counts.
  * Each successful transmission or reception decrements its counter.
  * CxEC holds TEC (high byte) and REC (low byte). CxINTF shows EWARN, TXWARN and RXWARN (≥ 96),
    TXBP and RXBP (≥ 128) and TXBO (TEC > 255). ERRIF is set on every state change.
  * Bus-off stops transmission. After 128 × 11 bit times the node recovers, with both counters
    back to 0. `TransmitErrorCount` and `ReceiveErrorCount` read the counters from the monitor.
* **Not modelled.** TXLARB (lost arbitration: there is no bus contention) and CANCAP.

## DCI codec interface (`dsPIC30_DCI`, 0x0240)

Registers: DCICON1–3, DCISTAT, TSCON, RSCON, RXBUF0–3, TXBUF0–3.

* **Frames.** A frame has COFSG + 1 slots of WS + 1 bits. In master mode the bit clock is Fcy /
  (2 (BCG + 1)) and frames repeat at `FrameRate`. With an external frame sync (COFSD = 1), each
  rising edge of COFS (GPIO input 0, routed from RG15) starts a frame.
* **Slots.**
  * Every slot enabled in TSCON sends the next TXBUF word (`WordTransmitted`).
  * Every slot enabled in RSCON stores the next word queued with `QueueReceive`, or the sent word
    with DLOOP.
* **Blocks.** BLEN + 1 words make a block, and the TXBUF words written since the last block go
  out in it. At the end of a block:
  * RXBUF is updated and RFUL set; ROV is set if the previous block was not read;
  * TMPTY sets;
  * the interrupt is raised.
* **Underflow.** A block with no new TXBUF data sets TUNF and sends 0, or the last word with
  UNFM.
* **SLOT.** Shows the current slot.
* **Not modelled.** COFSM (multichannel, I²S, AC'97) only changes the frame-sync waveform on the
  wire, which is not modelled.

## GPIO ports and change notification

`dsPIC30_GPIOPort`, ports B, C, D, F, G: registers TRISx, PORTx, LATx. `dsPIC30_ChangeNotification`
at 0x00C0: CNEN1/2, CNPU1/2.

* **Inputs.** Inputs 0–15 are the pins driven from outside (`portd OnGPIO 8 true`). Inputs 16–31
  are a peripheral output on pin n−16: once it drives, it overrides TRIS and LAT for that pin.
* **Outputs.** Outputs 0–15 carry the pin level while the MCU drives it. Outputs 16–79 mirror
  every pin's level in four banks (A = 16+n, B = 32+n, C = 48+n, D = 64+n), which the platform
  uses to wire one pin to up to four peripheral inputs:

  | Pin | Bank A | Bank B | Bank C | Bank D |
  |---|---|---|---|---|
  | RF6 | INT0 (`intc@64`) | ADC INT0 trigger | | |
  | RD8–RD11 | INT1–INT4 | IC1–IC4 | | |
  | RD4, RD5 | IC5, IC6 | | | |
  | RB4, RB5 | IC7, IC8 | | | |
  | RB6 (OCFA) | OC1 fault | OC2 fault | OC3 fault | OC4 fault |
  | RB15 (OCFB) | OC5 fault | OC6 fault | OC7 fault | OC8 fault |
  | RC14 | T1CK | | | |
  | RC1 | T2CK | | | |
  | RC2 | T3CK | | | |
  | RC13 | T4CK | | | |
  | RB2 | SS1 | | | |
  | RG9 | SS2 | | | |
  | RG15 | COFS | | | |

  A fault pin only acts on OC modules in mode 111. A fault is a falling edge, so drive the pin
  high first (`portb OnGPIO 6 true`, then `false`).

* **Reading PORTx.** For each pin, PORTx reads:
  * the level driven by the MCU or a peripheral, if any;
  * otherwise the external level;
  * otherwise the CN pull-up (CNPU) or `idleLevel`, while nothing drives it.

  On PORTB, pins set analog by ADPCFG read 0.
* **Change notification.** Input changes on CN pins raise the CN interrupt when enabled in CNEN.
  The CN pins of the 5011:

  | CN | Pin | CN | Pin | CN | Pin |
  |---|---|---|---|---|---|
  | 0 | RC14 | 7 | RB5 | 14 | RD5 |
  | 1 | RC13 | 8 | RG6 | 15 | RD6 |
  | 2 | RB0 | 9 | RG7 | 16 | RD7 |
  | 3 | RB1 | 10 | RG8 | 17 | RF4 |
  | 4 | RB2 | 11 | RG9 | 18 | RF5 |
  | 5 | RB3 | 12 | RB15 | | |
  | 6 | RB4 | 13 | RD4 | | |

## Tests

The dsPIC33FJ128MC802 models and tests are described in [PERIPHERALS_33F.md](PERIPHERALS_33F.md).

`tests/build_firmware.sh` builds the firmware. Run the scripts from the Renode root with
`include @tools/dspic30/tests/...`.

| Script | Checks |
|---|---|
| `renode/smoke.resc` | core only: C start-up, PSV, arithmetic, recursion |
| `periph/periph.resc` | Timer1 interrupts; UART output and interrupt-driven echo; LATD output pin |
| `periph/periph_all.resc` | ADC; PWM 25 %; toggle compare captured by IC; CAN1 → CAN2 through a hub; I²C NACK; SPI; EEPROM and flash programming; RCON |
| `periph/periph_detail.resc` | UART buffer and timing; lazy Timer3 flag; Sleep (timer frozen, INT0 wake); Idle (Timer1 wake); PMD; SPI and I²C busy timing; DCI loopback; INT1 + IC1 from one pin; CN; analog pins; clock switch to FRC; CAN bit rate |
| `periph/wdt_reset.resc` | watchdog reset, RCON.WDTO, CLRWDT |
| `periph/periph_system.resc` | power-up timer delay; DEVID/DEVREV and FUID0 by table read; CodeGuard WRERR; LVD interrupt and BGST; OC fault (OCFLT); fail-safe clock monitor (trap, COSC = FRC, CF); CAN warning, error-passive with missing ACK, bus-off and recovery; brown-out reset (RCON.BOR); MCLR reset (RCON.EXTR) |

The test firmware sets `_FBORPOR(... PWRT_OFF ...)` so that its scripted stimuli line up; only
`periph_system` exercises the 64 ms power-up timer.

## Known limits

* **Bus errors.** They don't arise from bus activity. CAN errors are injected (see CAN); there is
  no I²C arbitration loss.
* **Framed and alternate modes.** SPI framed mode, I²C slave mode, UART 9-bit address detection
  and auto-baud are not modelled.
* **Analog front end.** There is no real sample-and-hold settling: a conversion uses the input
  voltage at its end.
* **IDs.** The DEVID/DEVREV defaults are placeholders (see System control).
* **Analog levels.** Brown-out and LVD use typical thresholds, with no hysteresis or tolerance.
* **CPU rate.** It is rounded to whole MIPS; see "Clock".
* **Speed.** Firmware that toggles port pins in tight loops costs one call from the CPU into C#
  per access. On the development host, compute-bound code runs at about 19 MIPS, and a
  port-heavy firmware at 1.5 to 4.7 MIPS depending on host load.
