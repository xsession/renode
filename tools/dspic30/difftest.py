#!/usr/bin/env python3
"""Differential test of the dsPIC30 core against Microchip's sim30.

Builds a test program with XC16 (C or assembly), steps it in sim30 and in the
native runner (d30run, same core as Renode's), and compares PC, opcode,
W0-W15 and SR before every instruction. Prints the first difference with
the instruction that caused it.

    difftest.py tests/alu.s [--steps 2000]
    difftest.py tests/*.c tests/*.s
    difftest.py --family 33e tests/dspic33e/*.s

Needs XC16 v2.x (XC16_BIN, default the Linux install on the data drive) and
`make` in this directory for d30run.
"""
from __future__ import annotations

import argparse
import os
import re
import subprocess
import sys
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
XC16 = Path(os.environ.get("XC16_BIN", "/media/riko/model_store/Microchip/xc16-linux/v2.10/bin"))
# --family 30f (default): dsPIC30F5011 against sim30's dspic30super; 33e: dsPIC33EP512GP806 against
# dspic33epsuper (ISA3: EDS/PSV paging, 4-level DO stack, the 33E instruction additions)
FAMILIES = {
    "30f": dict(cpu="30F5011", gld="support/dsPIC30F/gld/p30F5011.gld", sim="dspic30super", ram=0x0800,
                native=["YDATA=3000:ffff"]),
    "33e": dict(cpu="33EP512GP806", gld="support/dsPIC33E/gld/p33EP512GP806.gld", sim="dspic33epsuper",
                ram=0x1000, native=["FAMILY=33e", "YDATA=9000:ffff"]),
}
FAMILY = FAMILIES["30f"]


def build(source: Path, work: Path) -> tuple[Path, Path]:
    elf = work / (source.stem + ".elf")
    env = dict(os.environ, TMPDIR=os.environ.get("TMPDIR", "/tmp"))
    cpu, gld = FAMILY["cpu"], XC16.parent / FAMILY["gld"]
    if source.suffix == ".c":
        cmd = [str(XC16 / "xc16-gcc"), f"-mcpu={cpu}", "-O1", "-o", str(elf), str(source),
               f"-Wl,--script={gld}"]
    else:
        obj = work / (source.stem + ".o")
        subprocess.run([str(XC16 / "xc16-as"), f"-p{cpu}", "-o", str(obj), str(source)], check=True,
                       capture_output=True, env=env)
        cmd = [str(XC16 / "xc16-ld"), f"-p{cpu}", "-o", str(elf), str(obj), f"--script={gld}"]
    result = subprocess.run(cmd, capture_output=True, text=True, env=env)
    if result.returncode:
        raise SystemExit(f"build failed for {source}:\n{result.stdout}{result.stderr}")
    subprocess.run([str(XC16 / "xc16-bin2hex"), str(elf)], check=True, capture_output=True, env=env)
    return elf, elf.with_suffix(".hex")


STATE = re.compile(r"PC = ([0-9a-fA-F]{6}) ([0-9a-fA-F]{6})")


def run_sim30(elf: Path, steps: int) -> list[tuple]:
    base = FAMILY["ram"]
    script = [f"LD {FAMILY['sim']}", f"LC {elf}", "RP"] + ["DC", "DW", "DS", "S"] * steps \
        + [f"DF {base:x} {base + 0xffe:x}", "Q"]
    marker = f"Memory dump from 0x{base:04x}"
    out = subprocess.run([str(XC16 / "sim30")], input="\n".join(script) + "\n", capture_output=True,
                         text=True, cwd=elf.parent).stdout
    states, current = [], None
    words: list[int] = []
    ram_part = out[out.rfind(marker):] if marker in out else ""
    ram = [int(x, 16) for line in ram_part.splitlines() if line.startswith("Loc <") for x in line.split(">", 1)[1].split()]
    out = out[:out.rfind(marker)] if ram_part else out
    for line in out.splitlines():
        m = STATE.search(line)
        if m:
            current = [int(m.group(1), 16), int(m.group(2), 16)]
            words = []
            continue
        if current is None:
            continue
        if "Loc <" in line:
            words += [int(x, 16) for x in line.split(">", 1)[1].split()]
        elif line.strip().startswith("Binary"):
            sr = int("".join(line.split("=", 1)[1].split()), 2)
            states.append((current[0], current[1], tuple(words[:16]), sr))
            current = None
    return states, ram


def run_native(hexfile: Path, steps: int, w: tuple) -> tuple[list[tuple], str]:
    # sim30's super devices have Y data RAM at 0x3000-0xFFFF (dspic30super; the 5011: 0x1000-0x17FF)
    # and 0x9000-0xFFFF (dspic33epsuper)
    args = [str(HERE / "d30run"), str(hexfile), str(steps)] + FAMILY["native"] + [f"W{i}={v:x}" for i, v in enumerate(w)]
    out = subprocess.run(args, capture_output=True, text=True).stdout
    states, note, ram = [], "", []
    for line in out.splitlines():
        if line.startswith("RAM"):
            ram = [int(x, 16) for x in line.split()[1:]]
            continue
        if line.startswith("UNDEF"):
            note = line
            break
        parts = line.split()
        states.append((int(parts[0], 16), int(parts[1], 16), tuple(int(x, 16) for x in parts[2:18]),
                       int(parts[18], 16)))
    return states, note, ram


SR_NAMES = ["C", "Z", "OV", "N", "RA", "IPL0", "IPL1", "IPL2", "DC", "DA", "SAB", "OAB", "SB", "SA", "OB", "OA"]


def describe(a: tuple, b: tuple) -> str:
    diffs = []
    if a[0] != b[0]:
        diffs.append(f"PC sim30={a[0]:06X} core={b[0]:06X}")
    for i, (x, y) in enumerate(zip(a[2], b[2])):
        if x != y:
            diffs.append(f"W{i} sim30={x:04X} core={y:04X}")
    if a[3] != b[3]:
        bits = [SR_NAMES[i] for i in range(16) if (a[3] ^ b[3]) >> i & 1]
        diffs.append(f"SR sim30={a[3]:04X} core={b[3]:04X} ({','.join(bits)})")
    return "; ".join(diffs)


def compare(source: Path, steps: int) -> bool:
    with tempfile.TemporaryDirectory(dir=os.environ.get("TMPDIR")) as tmp:
        elf, hexfile = build(source, Path(tmp))
        ref, ref_ram = run_sim30(elf, steps)
        if not ref:
            print(f"{source.name}: sim30 produced no states")
            return False
        got, note, got_ram = run_native(hexfile, len(ref), ref[0][2])
        dc_only = div_flags = 0
        div_mask = False
        overflow_regs: set = set()
        div_overflow = 0
        for k, (a, b) in enumerate(zip(ref, got)):
            if a[0] == b[0] and ((a[3] | b[3]) & 0x10) and k and ref[k - 1][0] == a[0]:
                # Inside a REPEAT the core finishes DIV on the first iteration while the hardware
                # (and sim30) iterates; compare again once the repeat has ended.
                continue
            if k and (got[k - 1][1] >> 16) == 0xD8 and a[3] != b[3]:
                div_mask = True           # flags after DIV differ: see below
            if k and (got[k - 1][1] >> 16) == 0xD8 and (a[3] & 0x4) and a[0] == b[0]:
                # Quotient overflow (OV): W0/W1 are undefined in DS70157; adopt nothing, move on.
                overflow_regs = {0, 1}
            if overflow_regs and (a[2][0], a[2][1]) == (b[2][0], b[2][1]) and a[3] == b[3]:
                overflow_regs = set()     # both rewrote W0/W1 and the flags
            if overflow_regs and any(x != y for i, (x, y) in enumerate(zip(a[2], b[2])) if i not in overflow_regs):
                overflow_regs = set()
            if overflow_regs and a[0] == b[0] and all(x == y for i, (x, y) in enumerate(zip(a[2], b[2]))
                                                      if i not in overflow_regs):
                div_overflow += 1
                continue
            if div_mask and a[3] == b[3]:
                div_mask = False          # a later instruction rewrote the flags in both
            if (div_mask and a[0] == b[0] and a[2] == b[2] and not ((a[3] ^ b[3]) & ~0x010D)):
                # N/C/OV/DC after DIV: sim30 models the iterative non-restoring divider bit by bit;
                # the core gives exact quotient, remainder and Z. The difference persists until
                # an instruction sets those flags again.
                div_flags += 1
                continue
            if a[0] == b[0] and a[2] == b[2] and (a[3] ^ b[3]) == 0x0100:
                # sim30 sets DC from bit 3 for word operations too; the Programmer's Reference
                # Manual (DS70157) specifies bit 7 for words, which the core follows.
                dc_only += 1
                continue
            if a[:1] + a[2:] != b[:1] + b[2:]:
                prev = ref[k - 1] if k else a
                print(f"{source.name}: step {k}: after {prev[0]:06X} {prev[1]:06X}: {describe(a, b)}")
                return False
        if note and len(got) < len(ref):
            print(f"{source.name}: {note} (step {len(got)})")
            return False
        if ref_ram and got_ram and len(got) == len(ref):
            diff = [(FAMILY["ram"] + 2 * i, x, y) for i, (x, y) in enumerate(zip(ref_ram, got_ram)) if x != y]
            if diff:
                shown = ", ".join(f"[{a:04X}] sim30={x:04X} core={y:04X}" for a, x, y in diff[:6])
                print(f"{source.name}: RAM differs at the end ({len(diff)} words): {shown}")
                return False
        notes = [f"{dc_only} word-DC" if dc_only else "", f"{div_flags} DIV-flag" if div_flags else "",
                 f"{div_overflow} DIV-overflow" if div_overflow else ""]
        extra = f" (tolerated: {', '.join(n for n in notes if n)})" if any(notes) else ""
        print(f"{source.name}: {len(ref)} steps identical{extra}")
        return True


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("sources", nargs="+", type=Path)
    ap.add_argument("--steps", type=int, default=3000)
    ap.add_argument("--family", choices=sorted(FAMILIES), default="30f")
    args = ap.parse_args()
    global FAMILY
    FAMILY = FAMILIES[args.family]
    subprocess.run(["make", "-s", "-C", str(HERE)], check=True)
    results = [compare(src, args.steps) for src in args.sources]
    return 0 if all(results) else 1


if __name__ == "__main__":
    sys.exit(main())
