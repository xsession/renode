#!/usr/bin/env python3
"""Model-level test of RM67162.cs: replays LilyGO's T-Display-S3 AMOLED QSPI driver sequence (rm67162.cpp:
rm67162_qspi_init, lcd_address_set, lcd_PushColors) byte by byte into the model, attached as an always-selected
SPI slave of an otherwise idle Uno (no firmware runs), with CS on GPIO input 0. Writes a .resc and runs Renode.

  RENODE_BIN=... rm67162_frames.py      (from any folder; the script goes to $TMPDIR)
"""
import os
import re
import subprocess
import sys
import tempfile

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
L = []


def tx(b):
    L.append("sysbus.spi.lcd Transmit %d" % b)


def cs(level):
    L.append("sysbus.spi.lcd OnGPIO 0 %s" % ("true" if level else "false"))


def send_cmd(cmd, data=()):
    # lcd_send_cmd: t.cmd = 0x02, t.addr = cmd << 8 (24 bits), then the data; CS low around it
    cs(0)
    for b in (0x02, 0x00, cmd, 0x00) + tuple(data):
        tx(b)
    cs(1)


def push_colors(color, n, chunk):
    # lcd_PushColors: CS low once; first chunk with cmd 0x32 addr 0x002C00, later chunks without cmd/addr
    cs(0)
    for b in (0x32, 0x00, 0x2C, 0x00):
        tx(b)
    sent = 0
    while sent < n:
        k = min(chunk, n - sent)
        for _ in range(k):
            tx(color >> 8)
            tx(color & 0xFF)
        L.append("sysbus.spi.lcd FinishTransmission")    # end of one SPI transaction, CS still low
        sent += k
    cs(1)


# init (rm67162_qspi_init)
send_cmd(0x11)
send_cmd(0x3A, [0x55])
send_cmd(0x51, [0x00])
send_cmd(0x29)
send_cmd(0x51, [0xD0])
# MADCTL 0 (rotation 0)
send_cmd(0x36, [0x00])
# a 10 x 10 red block at (20, 30): lcd_address_set then PushColors
send_cmd(0x2A, [0, 20, 0, 29])
send_cmd(0x2B, [0, 30, 0, 39])
send_cmd(0x2C)
push_colors(0xF800, 100, 64)
# a 4 x 2 blue block at the bottom right corner (239, 535 inclusive)
send_cmd(0x2A, [0, 236, 0, 239])
send_cmd(0x2B, [0x02, 0x16, 0x02, 0x17])
push_colors(0x001F, 8, 8)
# a frame with an unknown instruction is dropped
cs(0)
for b in (0x99, 0x00, 0x28, 0x00):
    tx(b)
cs(1)
# manufacturer page 0x20: 0x28 there is not DISPOFF
send_cmd(0xFE, [0x20])
send_cmd(0x28)
send_cmd(0xFE, [0x00])

checks = {
    "DisplayOn": "True", "Sleeping": "False", "Brightness": "0x000000D0", "PixelFormat": "0x00000055",
    "Pixel 20 30": "FF0000", "Pixel 29 39": "FF0000", "Pixel 30 39": "000000", "Pixel 20 40": "000000",
    "CountColor \"FF0000\"": "0x00000064", "Pixel 236 534": "0000FF", "Pixel 239 535": "0000FF",
    "CountColor \"0000FF\"": "0x00000008", "UnknownInstructions": "0x00000001", "Page": "0x00000000",
    "PixelsWritten": "0x000000000000006C",
}
lines = ['mach create "rm"', "machine LoadPlatformDescription @platforms/boards/arduino/arduino_uno.repl",
         'machine LoadPlatformDescriptionFromString "lcd: Parts.RM67162 @ spi -1"'] + L
for i, k in enumerate(checks):
    lines += ['echo "CHECK-%d"' % i, "sysbus.spi.lcd " + k]
lines.append("quit")
script = os.path.join(tempfile.mkdtemp(prefix="rm67162_"), "rm67162.resc")
open(script, "w").write("\n".join(lines) + "\n")
r = subprocess.run([os.environ["RENODE_BIN"], "--disable-xwt", "--console", "-e", "include @" + script],
                   capture_output=True, text=True, cwd=ROOT, timeout=600, stdin=subprocess.DEVNULL)
log = r.stdout + r.stderr
fails = 0
for i, (k, want) in enumerate(checks.items()):
    m = re.search(r"CHECK-%d\s*\n(.*?)\n" % i, log)
    got = m.group(1).strip() if m else None
    ok = got == want
    fails += not ok
    print("%-28s %-22s %s" % (k, got, "ok" if ok else "FAIL (want %s)" % want))
if "error" in log.lower() and "There was an error" in log:
    print(re.findall(r"There was an error.*\n.*", log)[:3])
    fails += 1
print("PASS" if not fails else "FAIL")
sys.exit(1 if fails else 0)
