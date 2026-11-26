# dsPIC30 core: native runner and differential tests

The dsPIC30F CPU core used by Renode's `CPU.DSPIC33` (cpuType `dspic30f5011`)
is a plain C interpreter, `src/Infrastructure/src/Emulator/Cores/tlib/arch/dspic33/dspic30_core.c`,
with memory callbacks. The same file builds natively here and is checked
instruction by instruction against Microchip's `sim30` (shipped with XC16).

| File | Purpose |
|---|---|
| `d30run.c` | native runner: loads an XC16 HEX file, steps the core, prints PC, opcode, W0–W15, SR per step and the RAM at the end |
| `difftest.py` | builds a test with XC16, runs it in `sim30` and `d30run`, reports the first difference (registers, SR, end-of-run RAM 0x0800–0x17FF; with `--family 33e` the dsPIC33E core against sim30's `dspic33epsuper`, RAM 0x1000–0x1FFF) |
| `gen_isa.py` | generates random-operand tests covering every non-DSP instruction form |
| `gen_dsp.py` | random DSP tests: MAC/MSC/MPY/MPY.N/SQR/SQRAC/ED/EDAC/CLR/MOVSAC with prefetches and write-back, SFTAC, ADD/SUB/NEG Acc, ADD/LAC Ws, SAC/SAC.R, under random CORCON modes (US, IF, RND, SATA/SATB/SATDW/ACCSAT) |
| `gen_mod.py` | random modulo (X and Y) and bit-reversed addressing tests |
| `tests/*.s`, `tests/*.c` | CPU-only tests (no peripherals) |
| `tests/periph/` | tests that need peripherals (interrupts from timers, ...); run in Renode |
| `tests/dspic33f/`, `tests/dspic33e/` | dsPIC33F and dsPIC33E firmware tests for Renode, and `tests/dspic33e/isa33e.s` for `difftest.py --family 33e` |
| `gen_platform33e.py` | generates the dsPIC33E platform descriptions from device data copied from the DFP |

```bash
make
XC16_BIN=/path/to/xc16/v2.10/bin python3 difftest.py tests/*.s tests/*.c --steps 14000
python3 gen_isa.py --count 600 --seed 7 > tests/isa_random_7.s
python3 gen_dsp.py --seed 7 > tests/dsp_random_7.s
python3 gen_mod.py --seed 7 > tests/mod_random_7.s
```

`sim30` is run as its generic `dspic30super` device, whose Y data RAM starts at 0x3000
(the 5011's at 0x1000); `difftest.py` passes `YDATA=3000:ffff` to `d30run` and the
generators put Y pointers there. The core's default (`dspic30_reset`) is the 5011's
0x1000-0x17FF.

## Status

The whole instruction set is implemented. All tests are identical to `sim30`:

- six random non-DSP seeds (about 3,600 instructions: every form, all addressing modes, byte/word);
- six random DSP seeds (about 1,800 DSP instructions with prefetches, write-back, every
  CORCON mode, saturation and overflow status);
- six random modulo/bit-reversed seeds;
- the compiled C workload (start-up code, soft float, 32/64-bit division, recursion, switch
  tables, function pointers, PSV constant tables, string functions), DO/REPEAT/TBLRD/PSV and
  the division survey.

The DSP rules were checked against both `sim30` and the MPLAB X simulator model
(`com.microchip.mplab.mdbcore.simulator.dspic`, from the open_microchip_tools archive):
products are 33-bit on the accumulate path (MAC, MSC, MPY, SQRAC, EDAC) and loaded without
saturation by SQR, ED and MPY.N; SFTAC saturates only on left shifts; SAC saturates with the
sign of the accumulator before its shift; ED/EDAC set C/Z/OV/N/DC from `[Wx]-[Wy]`.
MAC-class X prefetches from Y space and Y prefetches outside it raise an address error.

Not covered: modulo addressing of `[Wn+Wb]` / `[Wn+lit]` (MPLAB X wraps the effective
address; the core does not), and the instruction after a MODCON write (the core applies
the new MODCON at once).

## dsPIC33E core

`cpuType` values containing `33ep` select the dsPIC33E settings: SFRs up to 0x0FFF, RAM and the
stack from 0x1000, INTCON1 at 0x08C0, DSRPAG (0x32) / DSWPAG (0x34) paging of EA 0x8000–0xFFFF
(page 1 = the plain upper 32 KB, pages ≥ 0x200 read program memory through PSV), TBLPAG at
0x54, a four-level DO stack, 15-bit DO/REPEAT counts, writable DSP status bits, and the added
instructions: CP/CPB with an 8-bit literal, CPBEQ/CPBNE/CPBGT/CPBLT, CALL.L/GOTO.L, MUL to an
accumulator, MULW, MOVPAG, BOOTSWP.

```bash
XC16_BIN=/path/to/xc16/v2.10/bin python3 difftest.py --family 33e tests/dspic33e/isa33e.s --steps 51150
```

sim30's `dspic33epsuper` model (ISA3 rev G, 2010) is wrong in several 33E places, so these are
checked in Renode by `tests/dspic33e/cpu33e.c` against DS70157 instead:

| Case | sim30 (`dspic33epsuper`) | core (DS70157) |
|---|---|---|
| Nested DO loops | the outer loop ends when an inner one does | four-level DO stack (section 2.19) |
| CPBxx taken | target (PC + 4) + 2·Expr, one instruction past the label | (PC + 2) + 2·Expr, as the assembler encodes Expr and the examples show |
| CP Wb, #lit8 | Z = 0 for an equal compare, DC not set | full SUB flags |
| MUL.xx Wb, Ws, A/B | ACCx = 0xFF00000000 | the 32-bit product, ×2 when CORCON.IF = 0, sign-extended |
| Reading TBLPAG/DSRPAG/DSWPAG with MOV | their reset values | the current page |

The 30F random tests do not run on the 33E as they are: they keep data at 0x0800–0x0FFF, which
is SFR space on the 33E.

## Known differences from sim30 (the core follows DS70157)

`difftest.py` tolerates or the generators avoid these, and counts the tolerated ones:

| Case | sim30 | core |
|---|---|---|
| DC after **word** operations | carry out of bit 3 | carry out of bit 7 (DS70157) |
| N/C/OV after `DIV` | iteration-exact flags of the non-restoring divider | quotient, remainder and Z exact; N from the quotient |
| `DIV` quotient overflow | leftover W0/W1 | W0/W1 undefined per DS70157 (core leaves its own) |
| Inside `REPEAT #17; DIV` | intermediate W0/W1 per iteration | result after the first iteration |
| Destination post-modify (`[Wd++]`/`[Wd--]`) after an indirect source, in shift/rotate and unary ops, and on bit operations | not applied | applied |
| Same pointer modified in source and destination | one modification | both, source first |
| Shift by `Wns` > 15 | inconsistent | `Wns<4:0>`, result 0 (ASR: sign fill) |
| Destination post-decrement (`[Wd--]`) under modulo addressing | wraps when the *old* address is below XMODSRT | wraps when the new address is below XMODSRT (DS70157; also MPLAB X and sim30's own source post-decrement) |
| Modulo buffers that are not power-of-two aligned | inconsistent | wrap by length at the boundaries (only aligned buffers are specified) |

## In Renode

The same core runs in tlib (`arch/dspic33`): each instruction is one call of the
interpreter, and a translation block runs until the first non-sequential PC.
Bus layout: data space at 0x0000-0xFFFF, program word at ISA address *a* at
`0x01000000 + 2a` (4 bytes per instruction, as in XC16 HEX files).

```bash
python3 hex2prog.py firmware.hex out/      # prints the sysbus LoadBinary lines
```

```
mach create
machine LoadPlatformDescription @platforms/cpus/microchip/dspic30f5011.repl
sysbus LoadBinary @out/firmware_000000.bin 0x1000000
sysbus LoadBinary @out/firmware_f80000.bin 0x2f00000
emulation RunFor "0.1"
```

Peripheral models are in `src/Infrastructure/src/Emulator/Peripherals/Peripherals/dsPIC30/`:
interrupt controller, system control (clock from the configuration fuses, power states, reset
causes, watchdog, NVM), timers, output compare, input capture, 12-bit ADC, UART, SPI, I2C, CAN,
DCI, GPIO and change notification. Every register, mode, timing rule and limit is described in
[PERIPHERALS.md](PERIPHERALS.md).
`platforms/boards/microchip/dspic30f5011-bodycontour.repl` is the body-contour board (10 MHz
external clock, so Fcy is 20 MHz from its ECIO_PLL8 fuses).
Firmware tests: `tests/build_firmware.sh` builds them; `tests/renode/smoke.resc` (core only) and
`tests/periph/*.resc` (peripherals) run from the Renode root with `include @tools/dspic30/tests/...`.
dsPIC33F: [PERIPHERALS_33F.md](PERIPHERALS_33F.md); dsPIC33E (dsPIC33EP512GP806, dsPIC33EP128GM604): [PERIPHERALS_33E.md](PERIPHERALS_33E.md).
