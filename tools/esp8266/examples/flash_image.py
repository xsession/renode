#!/usr/bin/env python3
"""Writes <build dir>/flash.bin (4 MiB, erased 0xFF) from an ESP8266 RTOS SDK make build: the images
`make print_flash_cmd` lists at their offsets (bootloader, partition table, application, OTA data ...)."""
import os
import subprocess
import sys

d = sys.argv[1]
size = int(sys.argv[2], 0) if len(sys.argv) > 2 else 0x400000
args = subprocess.run(["make", "--no-print-directory", "-s", "print_flash_cmd"], cwd=d, capture_output=True,
                      text=True).stdout.split()
img = bytearray(b"\xff" * size)
pairs = [(args[i], args[i + 1]) for i in range(len(args) - 1) if args[i].startswith("0x") and args[i + 1].endswith(".bin")]
if not pairs:
    sys.exit("no images listed by print_flash_cmd in " + d)
for off, path in pairs:
    p = path if os.path.isabs(path) else os.path.join(d, "build", path)
    data = open(p, "rb").read()
    o = int(off, 16)
    img[o:o + len(data)] = data
open(os.path.join(d, "flash.bin"), "wb").write(img)
