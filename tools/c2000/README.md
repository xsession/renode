# TI C2000 (C28x) support

The C28x core (`CPU.C2000`, tlib `arch/c2000`) with the FPU32 and VCU-I extensions, the CLA
co-processor and the TMS320F28069 and TMS320F280049 platforms. Peripheral reference:
[PERIPHERALS.md](PERIPHERALS.md) (F28069), [F280049.md](F280049.md).

## Core

* Word-addressed CPU on a byte bus: word address *a* is bus address 2*a*; tlib's PC is the bus
  address (register 18), 32-bit accesses use the even word first (low half).
* Every C28x, FPU32 (`c28x-fpu`), VCU-I and TMU0 instruction, one helper call per instruction; RPT
  repeats inside one step, RPTB through the RB register. `cpuType`: `tms320f28069` (FPU and VCU),
  `tms320f280049` or `c28x-tmu` (TMU too), `c28x-fpu` (no VCU), `c28x` (fixed point only).
* Branches, calls, returns and traps take the cycles of SPRU430, every other instruction one: TI's delay loops
  (`SysCtl_delay`, `DSP28x_usDelay`) last as long as on the chip.
* Interrupts: CPU inputs 0-13 INT1-INT14, 14 DLOGINT, 15 RTOSINT, 16 NMI; vectors from the PIE
  (`VectorProvider`) or the table at 0x3FFFC0 / 0x000000 (VMAP). Context save in TRAP order.
* `LoadTIProgram path [setPc] [minWord] [maxWord]` loads a TI EABI ELF (`.out`). After a reset
  the CPU fetches the reset vector at 0x3FFFC0 when memory is mapped there.
* ESTOP0 pauses the emulation (`PauseOnEstop`) and is logged; IDLE enters the low-power mode of
  the system control block.

## Tools

| Path | Purpose |
|---|---|
| `isa/c28x_isa.py`, `c28x_fpu_isa.py`, `c28x_vcu_isa.py` | instruction tables (opcode patterns, operands) |
| `isa/gen.py` | generates the tlib decoder (`c28x_ops.h`, `c28x_table.inc`) |
| `isa/check_decoder.py`, `isa/dischk.c` | sweeps 1,048,576 opcode pairs through the decoder and TI `dis2000` |
| `isa/cla_isa.py` | CLA (type 0) instruction table and a reference disassembler |
| `isa/check_cla_decoder.py` | every CLA MSW x 16 LSWs against `dis2000` (0 mismatches) |
| `isa/gen_cla.py` | generates `C2000_CLATable.cs` for the CLA model |
| `f2806x/registers.txt`, `regs_from_headers.py` | register offsets taken from the C2000Ware F2806x headers |
| `run/c28run.c` | native runner of the tlib core for an ELF (`-t` trace, `-T sym:n`, `-d sym:n`, `-n`) |

The decoder checks need the TI C2000 code generation tools (`C2000_CGT`): the remaining C28x
mismatches are instructions of other C2000 variants, not of the F28069.

## Tests

* `tests/cpu`: self-checking C28x, FPU32, VCU and TMU programs (`cpu_int`, `cpu_float`,
  `cpu_vcu`, `cpu_tmu`), compared with a host-compiled reference (`run_tests.sh` natively, `run_renode.sh`
  in Renode). TI's RTS float division is not correctly rounded, hence a 1-ulp tolerance there.
* `tests/f280049`: TI's own F28004x examples, see [F280049.md](F280049.md).
* `tests/f28069`: peripheral firmware for the F28069 platform, built with
  `C2000_CGT=... C2000WARE=... ./build.sh`, run with `renode tests/f28069/<test>.resc` (each
  script prints the expected values next to the results):

| Test | Covers |
|---|---|
| `sys_test` | PLL, CPU timers through PIE and INT13, XINT1, GPIO, IDLE wake-up |
| `comm_test` | SCI (interrupt RX, FIFO loopback), SPI loopback 8/16 bit with FIFO, I2C FRAM write/read |
| `ctrl_test` | ePWM + dead band + trip zone, ADC triggered by ePWM, comparator, eCAP, eQEP, HRCAP |
| `can_test` / `can_hub` | eCAN self test (priorities, masks, remote frame auto-answer, lost message, time stamps) and two nodes on a CANHub |
| `dma_test` | DMA one-shot 32-bit copy, timer-triggered transfers with wrap, McBSP loopback fed and drained by DMA, McBSP sign extension |
| `cla_test` | CLA tasks in C (TI CLA compiler) and assembly: arithmetic, loops, conversions, delayed branches, MAR latency, write/read order, call/return, rounding modes, LVF interrupt, timer-triggered task |
| `boot_test` | flash-linked image from reset: boot ROM -> 0x3F7FF6 -> c_int00, Device_cal, watchdog reset and WDFLAG |

`mkresc.py` writes the scripts from the link maps (`boot:reset` starts from the reset vector).
