#!/usr/bin/env python3
"""Run an ELF on an MSPM0 platform in Renode and sample expressions periodically.
  RENODE_BIN=... ./sample.py <platform.repl> <elf> <interval s> <count> <expr> [expr ...] [--pre cmd] [--at t:cmd]
Each expr is a monitor command printing one value (e.g. "iomux PinLevel 0"). Prints one line per
sample: time and the values. Run from the Renode root."""
import os, re, subprocess, sys, tempfile
args = sys.argv[1:]
pre, at = [], []
while "--pre" in args:
    i = args.index("--pre"); pre.append(args[i + 1]); del args[i:i + 2]
while "--at" in args:
    i = args.index("--at"); t, c = args[i + 1].split(":", 1); at.append((float(t), c)); del args[i:i + 2]
plat, elf, interval, count, exprs = args[0], args[1], float(args[2]), int(args[3]), args[4:]
L = ['mach create "m"', "machine LoadPlatformDescription @" + plat, "sysbus LoadELF @" + elf] + pre
t = 0.0
at.sort()
for k in range(count):
    t1 = (k + 1) * interval
    while at and at[0][0] <= t1:
        ta, c = at.pop(0)
        if ta > t:
            L.append('emulation RunFor "%.9f"' % (ta - t)); t = ta
        L.append(c)
    L.append('emulation RunFor "%.9f"' % (t1 - t)); t = t1
    L += exprs
L.append("quit")
with tempfile.NamedTemporaryFile("w", suffix=".resc", delete=False, dir=os.environ.get("TMPDIR")) as f:
    f.write("\n".join(L) + "\n")
out = subprocess.run([os.environ["RENODE_BIN"], "--disable-xwt", "--console", "-e", "include @" + f.name],
                     capture_output=True, text=True, timeout=3600).stdout
os.unlink(f.name)
out = re.sub(r"\x1b\[[0-9;]*m", "", out)
vals = []
for line in out.splitlines():
    line = line.strip().lstrip("\ufeff")
    if re.match(r"^(0x[0-9A-Fa-f]+|True|False|-?[0-9.]+)$", line):
        vals.append(line)
    elif "rror" in line or "No such" in line:
        print("!!", line)
n = len(exprs)
for k in range(min(count, len(vals) // max(1, n))):
    print("%.6f" % ((k + 1) * interval), " ".join(vals[k * n:(k + 1) * n]))
