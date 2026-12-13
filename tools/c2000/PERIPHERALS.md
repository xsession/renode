# TMS320F28069 platform: peripheral reference

Platform: `platforms/cpus/ti/tms320f28069.repl`. Models: `src/Infrastructure/src/Emulator/
Peripherals/Peripherals/TIC2000/`. References: SPRS698 (datasheet), SPRUH18 (technical reference
manual), SPRU430 / SPRUEO2 / SPRUHS1 (CPU, FPU, VCU). Addresses below are word addresses as in the
manuals; the repl uses bus address = 2 x word address.

Common behaviour (`C2000_Peripheral`): 16-bit registers, 32-bit accesses split low word first;
EALLOW-protected registers ignore writes while ST1.EALLOW is clear (for CLA writes, its
MSTF.MEALLOW); peripherals with a clock gate (`ClockRegister`/`ClockBit` = PCLKCR0/1/3 bit)
take their clocks from the system control block (SYSCLKOUT, LSPCLK).

## Memory

| Block | Words | Model |
|---|---|---|
| M0/M1 | 0x0000-0x07FF | `MappedMemory` |
| L0-L8 | 0x8000-0x13FFF | `MappedMemory` (L1/L2 CLA data, L3 CLA program, L5-L8 DMA) |
| CLA message RAMs | 0x1480-0x157F | `ArrayMemory` |
| User OTP | 0x3D7800-0x3D7BFF | `MappedMemory`, erased 0xFFFF |
| TI OTP | 0x3D7C00-0x3D7FFF | `MappedMemory`, erased; `Device_cal` (0x3D7C80) = LRETR |
| Flash | 0x3D8000-0x3F7FFF | `MappedMemory`, erased 0xFFFF; plain memory (no flash controller or program/erase) |
| Boot ROM | 0x3F8000-0x3FFFFF | `MappedMemory` filled by `C2000_BootROM` |

**Boot ROM** (`bootimage`): the real ROM is not distributed, so a stub is generated: the reset
vector (0x3FFFC0) leads to InitBoot (0x3FF400: OBJMODE, AMODE = 0, M0M1MAP, DP = 0, OVM = 0,
PM = 0, SP = 0x0002), which branches to the entry of `BootMode`: `flash` (0x3F7FF6, default),
`ram` (0x000000), `otp` (0x3D7800) or `wait`. Other ROM vectors lead to ESTOP0. The IQmath and
FPU tables, the serial/parallel boot loaders and the CSM dummy reads are absent (reads give 0):
link such tables into RAM/flash, or load a ROM dump with `bootimage LoadImage @file`.

## System

| Peripheral | Words | Model | Notes |
|---|---|---|---|
| System control | 0x7010 | `C2000_SysCtrl` | INTOSC1/2 or external clock, PLL (locks at once), DIVSEL, LOSPCP, PCLKCR0-3, LPMCR0 (IDLE/STANDBY/HALT), watchdog (WDKEY, WDCHK, WDFLAG survives the reset, WDENINT -> WAKEINT), missing clock (`FailOscillator`, limp mode) |
| PIE | 0x0CE0, vectors 0x0D00 | `C2000_PIE`, `C2000_PIEVectors` | 12 groups x 8, PIEACK, ENPIE; input (group-1)*8 + (channel-1) |
| CPU timers 0-2 | 0x0C00 | `C2000_CpuTimer` | TINT0 -> PIE 1.7, TINT1 -> INT13, TINT2 -> INT14; also ADC, DMA and CLA triggers. `resetValue` (PRD/TIM after reset, default 0xFFFFFFFF). Periods under 256 cycles without TIE are coalesced (no event per period; TIM and TIF are still exact when read) |
| XINT1-3 | 0x7070 | `C2000_XINT` | polarity, counters; pin from GPIOXINTnSEL |
| NMI watchdog | 0x7060 | `C2000_NMIWatchdog` | clock-fail NMI, NMIWDPRD reset |
| GPIO | 0x6F80 | `C2000_GPIO` | full F28069 mux table, qualification, pull-ups, AIO; connections 0-58 pins, 64-79 AIO, 128+s peripheral signals. GPxDAT reads pin levels; GPxSET/CLEAR/TOGGLE read 0 |
| Register files | 0x0880, 0x0985, 0x0A80, 0x0AE0 | `C2000_Registers` | device ID/emulation, BOR, flash wait states, CSM (unsecured) |
| USB0 | 0x4000 | `C2000_Registers` | register storage only: no USB device model |

## Communication

| Peripheral | Words | Model | Notes |
|---|---|---|---|
| SCI-A/B | 0x7050, 0x7750 | `C2000_SCI` (IUART) | baud from LSPCLK, character timing, 4-level FIFOs, loopback, `InjectError`. FIFO interrupts are level-based: after TX/RXFFINTCLR they come back while the level condition holds |
| SPI-A/B | 0x7040, 0x7740 | `C2000_SPI` | master and slave (`SlaveTransfer`), 1-16 bit, 4-level FIFOs, loopback; FIFO interrupts level-based as on the SCI |
| I2C-A | 0x7900 | `C2000_I2C` | master TX/RX with attached II2CPeripherals, FIFOs, repeat mode, NACK, loopback |
| eCAN-A | 0x6000 | `C2000_ECAN` (ICAN) | see below |
| McBSP-A | 0x5000 | `C2000_McBSP` | see below |

**eCAN-A** (32 mailboxes): CCR/CCE configuration handshake, CANBTC bit timing
(bit rate = SYSCLKOUT / 2 / ((BRP+1)(TSEG1+TSEG2+3))), SCC (16 mailboxes, CANGAM/LAM0/LAM3) and
eCAN mode (LAMs), transmit priority by TPL then mailbox number, frame time from the bit rate,
CANTA/CANAA/CANTRR, receive search from the highest mailbox with acceptance masks (AME), OPC and
RML, remote frames (RFP; auto-answer AAM mailboxes; receive mailboxes with RTR send remote
requests), data byte order (DBO), time stamps (MOTS, CANTSC in bit times), mailbox interrupts
(CANMIM/CANMIL, MIV in CANGIF0/1, GIL), self-test mode (STM) and `InjectError` (TEC/REC with
warning, passive and bus-off levels, ABO recovery). Connect to a `CANHub` like any ICAN.
Not modelled: bus arbitration and acknowledgement (a frame on the bus always completes, even
alone), time-out (MOTO) checking, local power-down and wake-up.

**McBSP-A**: 8/12/16/20/24/32-bit words, sample rate generator timing (CLKG = LSPCLK /
(CLKGDV+1), FSGM frame period), DXR -> XSR (XRDY, XEMPTY), RBR/DRR (RRDY, RFULL), RJUST, digital
loopback (DLB), `WordTransmitted`/`ReceiveWord` for external data, MXEVT/MREVT (DMA) and
MXINT/MRINT (MFFINT). Not modelled: multichannel selection, companding, two-phase frames,
external clocks and frame syncs.

## Analog and control

| Peripheral | Words | Model | Notes |
|---|---|---|---|
| ADC | 0x7100, results 0x0B00 | `C2000_ADC`, `C2000_ADCResults` | 16 SOCs, triggers, priorities, simultaneous mode, ADCINT1-9 (also DMA/CLA triggers); `SetVoltage(µV, channel)` |
| COMP1-3 | 0x6400 | `C2000_Comparator` | 10-bit DAC, qualification; output to ePWM DC/TZ and GPIO. Registers need EALLOW except DACVAL |
| ePWM1-8 | 0x6800 | `C2000_EPWM` | time base, sync chain, counter compare, action qualifier, dead band, trip zone + DC events, event trigger (INT, SOCA/SOCB to ADC and DMA), `DutyCycleA/B`, `Frequency`. MEP calibration registers as TI's SFO V7 library uses them (`mepStepsPerCycle`, 44). `minEdgePeriod` (TBCLKs, 0 = always) stops simulating pin edges for faster PWMs |
| eCAP1-3 | 0x6A00 | `C2000_ECAP` | capture and APWM modes; APWMEN output is set in APWM mode; a delta-mode (CTRRST) capture reads the edge distance - 1 |
| eQEP1-2 | 0x6B00 | `C2000_EQEP` | quadrature decoder (XCR: 2x or 1x resolution in up/direction-count modes), unit timer, capture unit, watchdog; `Move(counts)` |
| HRCAP1-4 | 0x6AC0, 0x6AE0, 0x6C80, 0x6CA0 | `C2000_HRCAP` | pulse widths in capture clocks |

## DMA

`C2000_DMA` (0x1000), 6 channels: the state machine of SPRUH18 figure 11-5 (shadow/active
pointers, burst and transfer loops with signed steps, wrap, one-shot, continuous, CHINTMODE,
overflow), 16/32-bit (a 32-bit word uses two BURST_SIZE counts), triggers by PERINTSEL (ADCINT1/2, XINT1-3, TINT0-2, McBSP MXEVTA/MREVTA,
ePWM2-7 SOCA/SOCB) or PERINTFRC; DINTCH1-6 -> PIE 7.1-7.6. Bursts complete instantly when
triggered (no bus cycles, stalls or arbitration) and may reach any address (the hardware is
limited to L5-L8, ADC results, McBSP and ePWM registers). Not modelled: ADC sync (SYNCE),
USB endpoint triggers, the emulation-halt behaviour (DEBUGCTRL.FREE).

## CLA

`C2000_CLA` (0x1400): see the class documentation. All 76 instruction forms of the type-0 CLA
(decoder identical to `dis2000` over the whole opcode space), MSTF flags, RNDF32 rounding (to zero
by default, to nearest when set; computed exactly), MEALLOW, delayed branch/call/return with the
documented flag timing and three delay slots, MAR load latency, write-then-read ordering. Tasks
start from ADCINTn, EPWMn_INT, TINT0 (task 8), EQEP1, ECAP1 (MPISRCSEL1) or MIFRC; MIRUN, MIOVF;
CLA1_INT1-8 -> PIE 11.1-11.8, LVF/LUF -> PIE 12.7/12.8. A task runs to its MSTOP at once; MIRUN
stays set for its instruction count at SYSCLKOUT before the end-of-task interrupt.

## Not verified against hardware

These follow the manuals but were not compared with a real device:

* MEINVF32/MEISQRTF32 (CLA) and EINVF32/EISQRTF32 (FPU) return the correctly rounded value, not
  the 8-bit estimate; code doing the usual Newton-Raphson steps converges to the same or a
  1-ulp different result.
* CLA pipeline effects (branch flag timing, MAR latency, write/read order) are modelled from the
  TRM text; MMOVZ16's NF/ZF and the conversion instructions' rounding of large integers are
  assumptions. MCMP32 sets NF/ZF from the wrapped difference (the documented hardware issue).
* VCU Viterbi instructions where SPRUHS1 has inconsistent pseudo-code; byte-pointer addressing
  corner cases of the C28x.
* PWM chopper and HRPWM micro-edges change the duty accounting only (no pin edges); digital
  compare filter and blanking windows are not modelled.
* DEVICECNF/PARTID/CLASSID values and the PCLKCR3 reset value (0x2700, timers and GPIO input
  clock on).
* Cycle timing: one cycle per instruction, program-flow instructions with the cycles of SPRU430; wait
  states, pipeline stalls and the flash prefetch are not modelled.
