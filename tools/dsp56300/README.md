# DSP56300 core tools

The DSP56300 core (`src/Infrastructure/src/Emulator/Cores/tlib/arch/dsp56300/dsp563_core.c`) is an interpreter
written from the DSP56300 Family Manual (DSP56300FM): instruction patterns from appendix A, the parallel data
ALU/move model of chapters 11-13, the AGU's linear, modulo and reverse-carry modes, hardware DO/REP loops and the
fast/long interrupt rules of chapter 2. tlib calls it once per instruction (`helper_step`).

## Memory and registers in Renode

The three 24-bit word spaces share the 32-bit system bus, one word per 4 bytes (bits 23-0 of a little-endian
32-bit access):

| space | DSP address | bus address              |
|-------|-------------|--------------------------|
| P     | a           | a * 4                    |
| X     | a           | 0x04000000 + a * 4       |
| Y     | a           | 0x08000000 + a * 4       |

so the on-chip peripherals at X:$FFFF80-$FFFFFF are at 0x07FFFE00-0x07FFFFFF. The CPU register `PC` is the bus
address of the next instruction; `WPC` is the P word address. `A2/A1/A0`, `B2/B1/B0`, `R0-R7`, `N0-N7`, `M0-M7`,
`SR`, `OMR`, `SP`, `SSH`/`SSL` (top of the stack, reading them does not pop), `LA`, `LC`, `VBA`, `SC`, `SZ`, `EP`
are all accessible from the monitor.

Interrupts come from `DSP56300.DSP56300_InterruptController` (IPR-C/IPR-P): the CPU takes a request whose level
is at least the SR mask, runs the two words at its vector as a fast interrupt, or as a long interrupt when one of
them is a JSR-type instruction. ILLEGAL/undefined codes (VBA+$04), TRAP (VBA+$08) and stack errors (VBA+$02) are
level-3 interrupts of the core itself.

Platforms (64K words of P/X/Y RAM each; the peripherals are in `Peripherals/DSP56300`):

* `platforms/cpus/dsp56303.repl`: interrupt controller (IPR-C/IPR-P), triple timer, HI08 host interface, SCI
  (a Renode UART), ESSI0 and ESSI1.
* `platforms/cpus/dsp56362.repl`: interrupt controller with the DSP56362 vectors and priorities, timer/event
  counter (vectors $54-$5E), HDI08, ESAI.

The serial audio interfaces step whole time slots rather than bits: transmitted slots are kept (`GetTransmitted`,
`TransmittedCount`, an optional `OutputFile`) and received slots come from `QueueSample`; `WordRate` sets the rate
of an external clock. The HI08/HDI08 host side is the region "host" (eight bytes, for a host CPU's bus) and the
monitor methods `HostRead`, `HostWrite`, `HostReadWord`, `HostWriteWord`.

## Tests

`asm56.py` is a small assembler for test programs (the subset its docstring lists; no parallel moves except
single moves). `run_tests.py` assembles `tests/*.asm`, loads each into its platform (`; platform:`, default
dsp56303) and runs its directive comments in order: `; run: <seconds>`, `; monitor: <command>`,
`; check: <command> = <number>`, `; check-text: <command> = <text>`; then it checks the `; expect: x:$addr=$value`
lines:

    RENODE=<renode launcher> ./run_tests.py

* `t_core.asm`: MPY/MAC, DO, REP, ASL #n, modulo and bit-reverse addressing, nested subroutines and SP,
  TRAP and illegal-instruction interrupts, BSET/BCLR/BTST, 24-step DIV.
* `t_timer.asm`: timer 0 compare as a long interrupt and timer 1 compare as a fast interrupt, with the main
  program in WAIT; checks the interrupt counts after 1 ms and that the fast interrupt leaves the mask alone.
* `t_hi08.asm`: a host word answered by the receive interrupt, host flags both ways, a host command at HV = $40.
* `t_sci.asm`: polled output and an interrupt-driven echo.
* `t_essi.asm`: ESSI0 network mode, transmit and receive interrupts every slot.
* `t_dsp56362.asm`: the DSP56362 platform: ESAI with two transmitters, its timer vectors, an HDI08 host command.

## How the core was checked

Single instructions were compared against an independent DSP56300 emulator with random register, memory and
address-mode states (several hundred thousand cases; MOVEP with the peripheral space reading as 0 and ignoring
writes on both sides), and short programs (loops, branches, stack) were compared
whole. The comparison harness links that emulator and is kept outside this repository. Where the two disagreed
the manual decided; the remaining differences are:

* the S (scaling) bit is sticky, and ADDL/SUBL/ADDR/SUBR set C/V/L as the manual describes;
* REP with LC = 0 repeats 65,536 times (the manual); EXTRACT/INSERT with a width or offset beyond the 56-bit
  accumulator, and an ALU result and a parallel move to the same accumulator in one instruction, are undefined;
* MAC/MACR: V when the 56-bit sum itself overflows (rare).

Bit-reverse addressing adds or subtracts Nn (and displacements) with reverse carry; modulo addressing wraps
once per update; a stored Rn is its value before the instruction's own update.

Not modelled yet: the instruction cache and PLOCK/PUNLOCK/PFLUSH (no-ops), OMR memory-map switching, the
debug port (OnCE), DMA, the DSP56362's SHI and DAX, the bootstrap ROMs, port A (external memory timing), the
SCI's synchronous mode, and the serial interfaces' pins (clock, frame sync, flags).
