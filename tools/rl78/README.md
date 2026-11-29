# RL78 core tools

The RL78 core (`src/Infrastructure/src/Emulator/Cores/tlib/arch/rl78/rl78_core.c`) builds on its own into a host
harness, so it can be checked without Renode:

    gcc -O2 -I ../../src/Infrastructure/src/Emulator/Cores/tlib/arch/rl78 -o host host.c \
        ../../src/Infrastructure/src/Emulator/Cores/tlib/arch/rl78/rl78_core.c
    ./host decode <file> <stride>       # disassemble fixed-size cases (compare with rl78-elf-objdump)
    ./host run <elf> <steps> [trace|pcs]  # run an ELF (flat memory, the G13 MDU and flash mirror); DUMP=addr:len

`tests/run_tests.sh` builds the test programs with GNU rl78-elf-gcc (`-mcpu=g13`) and runs them on the harness:
each must end with the checksum its `expect:` line gives (C tests at -O0, -O2 and -Os; `a_isa.S` checks the
instructions compilers rarely emit, against the software manual). `t_int` and `t_misc` are also compared with GDB's
RL78 simulator (`rl78-elf-run -M g13 -d`), instruction by instruction.

    RL78_TOOLS=<prefix with bin/rl78-elf-gcc and bin/rl78-elf-run> HOST=./host ./tests/run_tests.sh

Notes on the references:

* binutils' decoder takes 0x61 0x81 and 0x61 0xA1 for `add/sub a, [hl+b]` (a 7-bit pattern); the opcode map leaves
  them undefined, and so does the core.
* GDB's simulator (18.1) sign-extends the MDU's division operands on 64-bit hosts and does not set CY for MOVS;
  `t_long` and `a_isa` therefore use worked or host-computed results instead of the simulator.
* libgcc's RL78 float code rounds with one guard bit, half up: `t_float`'s checksum is the core's, checked by hand
  for 1.5f - 0.001f, not an IEEE host's.
