#!/usr/bin/env python3
"""List MSPM0 register offsets from the SDK headers (hw_*.h, struct members with "(@ 0x...)").
  ./regs_from_headers.py <sdk>/source/ti/devices/msp > registers.txt
Output: "<header> <register> <offset> <count>" (count > 1 for arrays)."""
import glob, os, re, sys
root = sys.argv[1]
files = sorted(glob.glob(os.path.join(root, "peripherals", "hw_*.h")) +
               glob.glob(os.path.join(root, "peripherals", "m0p", "hw_*.h")) +
               glob.glob(os.path.join(root, "peripherals", "m0p", "sysctl", "*.h")))
for f in files:
    name = os.path.basename(f)[:-2]
    for m in re.finditer(r"__(?:IO|I|O)\s+uint\d+_t\s+(\w+)(?:\[(\d+)\])?;\s*/\* !< \(@ (0x[0-9A-Fa-f]+)\)", open(f).read()):
        print(name, m.group(1), m.group(3), m.group(2) or 1)
