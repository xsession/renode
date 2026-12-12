# CPU32 / MC68331

Renode support for the Motorola (Freescale/NXP) CPU32 core of the 68300 family, and the MC68331 microcontroller.

## Files

| Path | What |
| --- | --- |
| `src/Infrastructure/src/Emulator/Cores/tlib/arch/m68k/` | the core: `cpu32_core.c` (an interpreter of the CPU32 instruction set) and the tlib glue; built as `translate-m68k-be.so` |
| `src/Infrastructure/src/Emulator/Cores/M68K/CPU32.cs` | `CPU.CPU32`: interrupt level input (`SetInterruptLevel`, level 7 edge-triggered), the acknowledge callback `InterruptAcknowledge` (return a vector, or -1 for the autovector), events `Stopped` (STOP/LPSTOP) and `ResetInstruction` |
| `src/Infrastructure/src/Emulator/Peripherals/Peripherals/M68K/MC68331.cs` | `MC68331_SIM`, `MC68331_GPT`, `MC68331_QSM` |
| `platforms/cpus/mc68331.repl` | the chip: CPU, SIM, GPT, QSM at $FFF000 (also $FFFFF000), 512 Kbytes ROM at 0, 256 Kbytes RAM at $100000, big-endian bus |
| `tools/cpu32/tests/` | `crt0.S`, `link.ld`, `mc68331.h` and the test programs |
| `tools/cpu32/run_tests.py` | builds and runs the tests |

## The core

The CPU32 instruction set: the 68020 user and supervisor instructions without bit fields, CAS/CAS2, CALLM/RTM,
PACK/UNPK, coprocessor instructions and memory-indirect addressing (all take the illegal-instruction exception),
plus TBLS/TBLU/TBLSN/TBLUN and LPSTOP. BGND and BKPT take the illegal-instruction exception (no background debug
mode). Exception frames are format $0, $2 (CHK, CHK2, TRAPcc, TRAPV, zero divide, trace) and $C (bus and address
error, with the fault address and SSW). The reset SSP and PC are
fetched from 0 and 4 at the first step unless the PC was set before (an ELF entry). Registers in the monitor:
`cpu PC`, `cpu SR`, `cpu VBR`, `cpu GetRegister n` (D0-D7 0-7, A0-A7 8-15, SR 16, PC 17, USP 18, SSP 19, VBR 20,
SFC 21, DFC 22).

Timing is one instruction per cycle of the `cpuFrequency`; there are no bus wait states.

The core was compared out of tree against an independent 68020 emulator on several million random instructions
(the CPU32-only instructions and the places where the CPU32 Reference Manual differs from the 68020 were checked
with directed tests against the manual's examples).

## MC68331 modules

- **SIM**: SIMCR, SYNCR (fsys = fref x 4(Y+1) x 2^(2W+X), lock at once), RSR, ports E/F/C, SYPCR (write-once),
  the periodic interrupt timer (PICR/PITR), the software watchdog (SWSR $55/$AA; on timeout it resets the machine,
  `WatchdogResets false` to only count), chip-select registers (stored; the memory map comes from the platform).
  The SIM is the interrupt arbiter: module requests by level and IARB, the IRQ1-7 pins (GPIO inputs 1..7, active high
  in the model, autovectored), the spurious vector when no one answers.
- **GPT**: TCNT with the prescaler (TMSK2 CPR; the PCLK pin clock is not modelled), OC1-OC5 with pin actions and
  OC1M/OC1D, CFORC, IC1-IC4 on GPIO inputs 0-3, TOF, the pulse accumulator counting GPIO input 8; flags clear by
  writing 0. The PWM unit keeps its registers but drives no pins.
- **QSM**: SCI as a Renode UART (`qsm Transmitted` holds what was sent; TDRE/TC after one character time at the
  programmed baud, RDRF/OR, TIE/TCIE/RIE), QSPI queue (TR/CR/RR, NEWQP..ENDQP, WREN/WRTO, SPIF) to SPI devices
  registered by their PCS value (`spidev: ... @ qsm 0`). QSPI delays and PCS timing are not modelled.

Not modelled: the other 68300 parts (the 68332's TPU, the 68336/68376 modules), the external bus interface and DSACK timing, background debug mode,
the clock synthesizer's lock time and the loss-of-clock logic.

## Tests

```
RENODE=renode/renode CPU32_CC=m68k-linux-gnu-gcc ./run_tests.py
```

`CPU32_CFLAGS` adds compiler options. A test's header comment carries its directives: `run: <seconds>`,
`expect: 0xADDR=0xVALUE`, `expect-min: 0xADDR=<n>`, `expect-uart: <text>`, and `standalone` for a program with its
own vector table.

- `t_cpu32.S`: arithmetic, TBLU (the manual's example: 1674), MULU.L/DIVS.L, TRAP and zero-divide vectors, STOP halts.
- `t_mc68331.c`: clock set-up, SCI output, CHK2 with signed and unsigned bounds, PIT and GPT output-compare
  interrupts with the OC2 pin toggling, a QSPI queue, LPSTOP woken by the PIT.
