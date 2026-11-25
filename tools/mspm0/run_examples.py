#!/usr/bin/env python3
"""Build and run MSPM0 SDK DriverLib examples in Renode and check their results.

  MSPM0_SDK=... SYSCONFIG=... GCC_ARM=... RENODE_BIN=... ./run_examples.py <spec> [example ...]

Spec lines: "example | board | platform | seconds | checks" (# comments). Checks, space separated:
  var:NAME=V        global variable (size from the symbol table) equals V (C literal)
  var:NAME!=V       ... differs from V
  float:NAME=V~T    32-bit float variable within V +- T
  pin:SIG=0|1       final level of a pin; SIG is a SysConfig name (e.g. GPIO_LEDS_USER_LED_1)
                    or PA<n>/PB<n>
  toggles:SIG>=N    the pin changed at least N times
  nofault           no exception active at the end (VECTACTIVE is 0 or an IRQ)
  uart:INST~TEXT    INST (uart0..) transmitted TEXT ('_' stands for a space)
Run options (also space separated, in the checks column):
  wire:SIGA->SIGB   connect pin A's level to pin B (jumper)
  at:T:CMD          monitor command at time T (s); '_' in CMD stands for a space
  repl:TEXT         extra platform description line(s) ('_' for spaces)
Runs from the Renode root (platform paths relative to it). Exit status 1 on any failure."""
import os, re, shutil, subprocess, sys, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))
OUT = os.path.join(os.environ.get("TMPDIR", "/tmp"), "mspm0_examples")


def build(board, ex):
    elf = os.path.join(OUT, board, ex, "gcc", ex + ".out")
    if not os.path.exists(elf):
        subprocess.run([os.path.join(HERE, "build_example.sh"), board, ex, OUT], check=True, stdout=subprocess.DEVNULL)
    return elf


def symbols(elf):
    syms = {}
    out = subprocess.run(["arm-none-eabi-nm", "-S", elf], capture_output=True, text=True).stdout
    for l in out.splitlines():
        p = l.split()
        if len(p) == 4:
            syms[p[3].split(".")[0]] = (int(p[0], 16), int(p[1], 16))
    return syms


def pin_index(sig, header):
    m = re.match(r"^P([AB])(\d+)$", sig)
    if m:
        return 32 * (ord(m.group(1)) - ord("A")) + int(m.group(2))
    port = re.search(r"#define %s_PORT\s+\(?GPIO([AB])\)?" % sig, header)
    pin = re.search(r"#define %s_PIN\s+\(?DL_GPIO_PIN_(\d+)\)?" % sig, header)
    if not pin:
        raise SystemExit("unknown pin " + sig)
    if not port:
        # ports are often defined per group (GPIO_LEDS_PORT)
        group = sig.rsplit("_", 2)[0]
        while group and not port:
            port = re.search(r"#define %s_PORT\s+\(?GPIO([AB])\)?" % group, header)
            group = group.rsplit("_", 1)[0] if "_" in group else ""
    if not port:
        raise SystemExit("no port for " + sig)
    return 32 * (ord(port.group(1)) - ord("A")) + int(pin.group(1))


def run(line):
    ex, board, plat, secs, checks = [x.strip() for x in line.split("|")]
    elf = build(board, ex)
    header = open(os.path.join(os.path.dirname(elf), "ti_msp_dl_config.h")).read()
    syms = symbols(elf)
    items = checks.split()
    L = ['mach create "m"', "machine LoadPlatformDescription @" + plat]
    uarts = set()
    stimuli = []
    for it in items:
        if it.startswith("wire:"):
            a, b = it[5:].split("->")
            L.append('machine LoadPlatformDescriptionFromString "iomux: { %d -> iomux@%d }"' % (pin_index(a, header), pin_index(b, header)))
        elif it.startswith("repl:"):
            L.append('machine LoadPlatformDescriptionFromString "%s"' % it[5:].replace("_", " ").replace('"', '\\"'))
        elif it.startswith("at:"):
            _, t, cmd = it.split(":", 2)
            stimuli.append((float(t), cmd.replace("_", " ")))
        elif it.startswith("uart:"):
            uarts.add(it[5:].split("~")[0])
        elif it.startswith(("pin:", "toggles:")):
            sig = re.split(r"[=><!]", it.split(":", 1)[1])[0]
            L.append("iomux RecordPin %d" % pin_index(sig, header))
    tmp = tempfile.mkdtemp(prefix="mspm0ex_", dir=os.environ.get("TMPDIR"))
    for u in uarts:
        L.append("%s CreateFileBackend @%s/%s.txt true" % (u, tmp, u))
    L.append("sysbus LoadELF @" + elf)
    t = 0.0
    for ts, cmd in sorted(stimuli):
        L.append('emulation RunFor "%.9f"' % (ts - t))
        L.append(cmd)
        t = ts
    L.append('emulation RunFor "%.9f"' % (float(secs) - t))
    queries = []
    for it in items:
        if it.startswith("var:"):
            m = re.match(r"var:(\w+)(!=|=)(.+)", it)
            addr, size = syms[m.group(1)]
            op = {1: "ReadByte", 2: "ReadWord"}.get(size, "ReadDoubleWord")
            queries.append((it, "sysbus %s 0x%X" % (op, addr)))
        elif it.startswith("float:"):
            m = re.match(r"float:(\w+)=", it)
            queries.append((it, "sysbus ReadDoubleWord 0x%X" % syms[m.group(1)][0]))
        elif it.startswith(("pin:", "toggles:")):
            sig = re.split(r"[=><!]", it.split(":", 1)[1])[0]
            queries.append((it, "iomux PinEdges %d" % pin_index(sig, header)))
            queries.append((it + "#level", "iomux PinLevel %d" % pin_index(sig, header)))
        elif it == "nofault":
            queries.append((it, "sysbus ReadDoubleWord 0xE000ED04"))
    for k, (name, q) in enumerate(queries):
        L.append('echo "@@Q%d"' % k)
        L.append(q)
    L.append('echo "@@END"')
    L.append("quit")
    script = os.path.join(tmp, "run.resc")
    open(script, "w").write("\n".join(L) + "\n")
    try:
        out = subprocess.run([os.environ["RENODE_BIN"], "--disable-xwt", "--console", "-e", "include @" + script],
                             capture_output=True, text=True, cwd=ROOT, timeout=300 + 20 * float(secs)).stdout
    except subprocess.TimeoutExpired as e:
        # a failing monitor command stops the script before "quit"
        out = (e.stdout or b"").decode(errors="replace") if isinstance(e.stdout, bytes) else (e.stdout or "")
        out += "\nThere was an error: Renode did not finish (timeout)"
    out = re.sub(r"\x1b\[[0-9;]*m", "", out).replace("﻿", "")
    answers = {}
    for k in range(len(queries)):
        m = re.search(r"@@Q%d\s*\n(.*?)(?=\n.*@@Q%d|\n.*@@END)" % (k, k + 1), out, re.S)
        val = ""
        if m:
            lines = [x.strip() for x in m.group(1).splitlines() if x.strip() and "@@" not in x and "(monitor)" not in x and not x.startswith("[")]
            val = lines[-1] if lines else ""
        answers[queries[k][0]] = val
    fails = []
    for it in items:
        if it.startswith("var:"):
            m = re.match(r"var:(\w+)(!=|=)(.+)", it)
            got = int(answers[it], 16) if answers[it].startswith("0x") else None
            want = int(m.group(3), 0)
            ok = got is not None and ((got == want) if m.group(2) == "=" else (got != want))
            if not ok:
                fails.append("%s (got %s)" % (it, answers[it]))
        elif it.startswith("float:"):
            import struct
            m = re.match(r"float:(\w+)=([-0-9.e]+)~([0-9.e]+)", it)
            got = struct.unpack("<f", struct.pack("<I", int(answers[it], 16)))[0] if answers[it].startswith("0x") else None
            if got is None or abs(got - float(m.group(2))) > float(m.group(3)):
                fails.append("%s (got %s)" % (it, got))
        elif it.startswith("pin:"):
            want = it.split("=")[1] == "1"
            got = answers[it + "#level"] == "True"
            if got != want:
                fails.append("%s (got %d)" % (it, got))
        elif it.startswith("toggles:"):
            n = int(it.split(">=")[1])
            got = len(answers[it].split()) if answers[it] else 0
            if got < n:
                fails.append("%s (got %d)" % (it, got))
        elif it == "nofault":
            v = int(answers[it], 16) & 0x1FF if answers[it].startswith("0x") else -1
            if v != 0 and v < 16:
                fails.append("exception %d active" % v)
        elif it.startswith("uart:"):
            inst, text = it[5:].split("~")
            got = open(os.path.join(tmp, inst + ".txt"), errors="replace").read() if os.path.exists(os.path.join(tmp, inst + ".txt")) else ""
            if text.replace("_", " ") not in got:
                fails.append("%s (got %r)" % (it, got[:60]))
    if not os.environ.get("MSPM0_KEEP"):
        shutil.rmtree(tmp, ignore_errors=True)     # script and UART captures (MSPM0_KEEP=1 keeps them)
    if "rror" in out and "There was an error" in out:
        fails.append("Renode error: " + re.search(r"There was an error.*", out).group(0)[:200])
    print(("PASS " if not fails else "FAIL ") + ex + ("" if not fails else ": " + "; ".join(fails)))
    sys.stdout.flush()
    return not fails


def main():
    spec, wanted = sys.argv[1], sys.argv[2:]
    ok = True
    for line in open(spec):
        line = line.strip()
        if not line or line.startswith("#"):
            continue
        if wanted and line.split("|")[0].strip() not in wanted:
            continue
        try:
            ok &= run(line)
        except Exception as e:
            print("FAIL %s: %s" % (line.split("|")[0].strip(), e))
            ok = False
    sys.exit(0 if ok else 1)


if __name__ == "__main__":
    main()
