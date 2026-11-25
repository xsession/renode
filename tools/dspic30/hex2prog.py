#!/usr/bin/env python3
"""Convert an XC16 Intel HEX file into images for Renode's dsPIC CPU.

The HEX byte address of program word `a` is 2*a, four bytes per instruction (24 bits +
phantom byte) - the same layout the dsPIC CPU expects on the bus at 0x01000000 + 2*a.
Writes one binary per contiguous region (program flash, data EEPROM, configuration)
and prints Renode commands that load them.

    hex2prog.py firmware.hex out_dir [--base 0x01000000]
"""
import argparse
from pathlib import Path


def read_hex(path):
    mem, base = {}, 0
    for line in Path(path).read_text().splitlines():
        if not line.startswith(":"):
            continue
        n, addr, typ = int(line[1:3], 16), int(line[3:7], 16), int(line[7:9], 16)
        data = bytes.fromhex(line[9:9 + 2 * n])
        if typ == 4:
            base = int.from_bytes(data, "big") << 16
        elif typ == 0:
            for i, b in enumerate(data):
                mem[base + addr + i] = b
    return mem


def regions(mem, gap=0x1000):
    addrs = sorted(mem)
    start = prev = addrs[0]
    for a in addrs[1:]:
        if a - prev > gap:
            yield start, prev + 1
            start = a
        prev = a
    yield start, prev + 1


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("hex")
    ap.add_argument("out_dir")
    ap.add_argument("--base", type=lambda s: int(s, 0), default=0x01000000)
    args = ap.parse_args()
    mem = read_hex(args.hex)
    out = Path(args.out_dir)
    out.mkdir(parents=True, exist_ok=True)
    for start, end in regions(mem):
        start &= ~3
        end = (end + 3) & ~3
        blob = bytes(mem.get(a, 0xFF if (a & 3) != 3 else 0) for a in range(start, end))
        name = out / f"{Path(args.hex).stem}_{start // 2:06x}.bin"
        name.write_bytes(blob)
        print(f"sysbus LoadBinary @{name} 0x{args.base + start:x}")


if __name__ == "__main__":
    main()
