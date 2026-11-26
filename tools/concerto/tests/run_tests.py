#!/usr/bin/env python3
"""Run the F28M35x tests built by build.sh in Renode and check their results.
  RENODE_BIN=... ./run_tests.py <build dir> [test ...]
Each test: the M3 ELF (loaded into flash, booted through the M-Boot ROM stub) and optionally a C28
program (loaded, then started by the M3 over IPC). Checks read the M3 result array r[] (or result[])
and the UART0 output."""
import os, re, shutil, subprocess, sys, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "..", "..", ".."))
PLATFORM = "platforms/cpus/ti/f28m35h52c1.repl"

TESTS = {
    "ipc": dict(seconds=0.01, array="result", pins=[6],
                expect={0: 0x1235, 1: 0xC28C28, 2: 1, 4: 0x600D}, uart="M3: C28 says 00001235 00C28C28",
                pin_min_freq={6: 1000}),
    "adc": dict(seconds=0.01, array="result", stimuli=["adc1 SetVoltage 1000000 0"],
                expect={0: 1241, 1: 0xADC1, 2: 1241, 4: 0x600D}),
    "can": dict(seconds=0.01, array="r", setup=['emulation CreateCANHub "canbus"', "connector Connect can0 canbus", "connector Connect can1 canbus"],
                expect={0: 0x78563412, 1: 0x8084, 2: 0xDDCCBBAA, 3: 1, 4: 5, 5: 0x18, 6: 0x600D}),
    "periph": dict(seconds=0.02, array="r",
                   expect={0: 0x89A1897F, 1: 0x31C3, 2: 0xC0008000, 3: 0xBEEF, 4: 0x5A, 5: 0xA5, 7: 1, 8: 0x600D},
                   expect_min={6: 10}, uart="DMA:OK"),
}


def symbol(elf, name):
    out = subprocess.run(["arm-none-eabi-nm", elf], capture_output=True, text=True).stdout
    for l in out.splitlines():
        p = l.split()
        if len(p) == 3 and p[2] == name:
            return int(p[0], 16)
    raise SystemExit("no symbol %s in %s" % (name, elf))


def run(build, name, spec):
    m3 = os.path.join(build, "m3_%s.elf" % name)
    c28 = os.path.join(build, "c28_%s.out" % name)
    base = symbol(m3, spec["array"])
    tmp = tempfile.mkdtemp(prefix="concerto_", dir=os.environ.get("TMPDIR"))
    uart = os.path.join(tmp, "uart0.txt")
    cmds = ['mach create "f"', "machine LoadPlatformDescription @" + PLATFORM, "uart0 CreateFileBackend @%s true" % uart]
    for p in spec.get("pins", []):
        cmds.append("pins RecordPin %d" % p)
    cmds += spec.get("setup", []) + spec.get("stimuli", [])
    cmds += ["sysbus LoadELF @%s false m3" % m3, "m3 VectorTableOffset 0"]
    if os.path.exists(c28):
        cmds.append("c28 LoadTIProgram @%s false" % c28)
    cmds.append('emulation RunFor "%f"' % spec["seconds"])
    n = 1 + max(list(spec.get("expect", {})) + list(spec.get("expect_min", {})))
    for i in range(n):
        cmds += ['echo "@@%d"' % i, "sysbus ReadDoubleWord 0x%X m3" % (base + 4 * i)]
    for p in spec.get("pins", []):
        cmds += ['echo "@@p%d"' % p, "pins PinFrequency %d" % p]
    cmds += ['echo "@@end"', "quit"]
    script = os.path.join(tmp, "t.resc")
    open(script, "w").write("\n".join(cmds) + "\n")
    try:
        out = subprocess.run([os.environ["RENODE_BIN"], "--disable-xwt", "--console", "-e", "include @" + script],
                             capture_output=True, text=True, cwd=ROOT, timeout=240).stdout
    except subprocess.TimeoutExpired:
        out = ""
    out = re.sub(r"\x1b\[[0-9;]*m", "", out)

    def answer(tag):
        m = re.search(r"@@%s\s*\n(.*?)\n.*?@@" % tag, out, re.S)
        if not m:
            return None
        vals = [x.strip() for x in m.group(1).splitlines() if x.strip() and not x.startswith("[") and "(monitor)" not in x]
        return vals[-1] if vals else None
    fails = []
    for i, want in spec.get("expect", {}).items():
        got = answer(str(i))
        if got is None or int(got, 16) != want:
            fails.append("r[%d]=%s want 0x%X" % (i, got, want))
    for i, want in spec.get("expect_min", {}).items():
        got = answer(str(i))
        if got is None or int(got, 16) < want:
            fails.append("r[%d]=%s want >= %d" % (i, got, want))
    for p, f in spec.get("pin_min_freq", {}).items():
        got = answer("p%d" % p)
        if got is None or float(got) < f:
            fails.append("pin %d frequency %s want >= %d" % (p, got, f))
    text = open(uart, errors="replace").read() if os.path.exists(uart) else ""
    shutil.rmtree(tmp, ignore_errors=True)
    if spec.get("uart") and spec["uart"] not in text:
        fails.append("uart0 %r" % text[:60])
    print(("PASS " if not fails else "FAIL ") + name + ("" if not fails else ": " + "; ".join(fails)))
    return not fails


def main():
    build = sys.argv[1]
    wanted = sys.argv[2:] or list(TESTS)
    ok = all([run(build, t, TESTS[t]) for t in wanted])
    sys.exit(0 if ok else 1)


if __name__ == "__main__":
    main()
