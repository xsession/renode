#!/usr/bin/env python3
"""Check the CLA table (cla_isa.py) against the TI disassembler.

Every MSW (65536) is combined with a set of LSWs; each pair is followed by MMOVIZ MR0,#0x8000,
whose LSW is never a valid MSW, so dis2000 realigns after an invalid pair. The decoder must
reject exactly what dis2000 prints as .word and print the same text for the rest.
  C2000_CGT=<cgt> ./check_cla_decoder.py [workdir]"""
import os, random, re, subprocess, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from cla_isa import disasm

cgt = os.environ["C2000_CGT"]
work = sys.argv[1] if len(sys.argv) > 1 else "."
random.seed(1)
lsws = [0x0000, 0x0001, 0x00FF, 0xFFFF, 0x1234, 0x0024, 0x00E4, 0x0F00] + [random.randrange(0x10000) for _ in range(8)]
asm = os.path.join(work, "clasweep.asm")
with open(asm, "w") as f:
    f.write('        .sect "Cla1Prog"\n_t:\n        MNOP\n')
    for msw in range(0x10000):
        for l in lsws:
            f.write("        .word 0x%04X, 0x%04X, 0x8000, 0x7840\n" % (l, msw))
obj = os.path.join(work, "clasweep.obj")
subprocess.check_call([cgt + "/bin/cl2000", "-v28", "--cla_support=cla0", "--abi=eabi", "-q",
                       "--output_file=" + obj, asm], cwd=work)
dis = subprocess.check_output([cgt + "/bin/dis2000", "-qq", obj]).decode().split("\n")
texts = {}
for i, l in enumerate(dis):
    m = re.match(r"^([0-9a-f]{8})   ([0-9a-f]{4})\s+(\S.*)$", l)
    if not m:
        continue
    a = int(m.group(1), 16)
    if a >= 2 and (a - 2) % 4 == 0:
        t = m.group(3)
        if i + 1 < len(dis) and dis[i + 1].strip().startswith("||"):
            t += " " + dis[i + 1].strip()
        texts[(a - 2) // 4] = t
norm = lambda t: " ".join(t.split()).rstrip(",").rstrip()
bad = 0
n = len(lsws)
for k, t in sorted(texts.items()):
    msw, lsw = k // n, lsws[k % n]
    want = None if t.startswith(".word") else norm(t)
    got = disasm(lsw, msw)
    if want != got:
        bad += 1
        if bad <= 40:
            print("%04X %04X  dis2000: %-50s  table: %s" % (lsw, msw, want, got))
print("%d pairs, %d mismatches" % (len(texts), bad))
sys.exit(1 if bad else 0)
