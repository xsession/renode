#!/usr/bin/env python3
"""Run pico-examples (Raspberry Pi Pico SDK) on the Renode RP2040 platform and check their results.

  PICO_EXAMPLES_BUILD=<pico-examples build dir> RENODE_BIN=... [GCC_ARM=...] run_examples.py [spec] [example ...]
  run_examples.py --triage [example ...]     run every built example once, print UART output and LED edges

Spec lines (default examples.txt): "example | seconds | checks" (# comments). The example is a directory of the
build tree, or dir:name for a directory with several ELFs. Checks, space separated:
  uart:TEXT        UART0 output contains TEXT ('~' for a space, '\\n' newline, '\\t' tab); uart1:TEXT for UART1
  nouart:TEXT      UART0 output does not contain TEXT
  toggles:N>=K     GPIO N changed level at least K times (io_bank0 RecordPin)
  level:N=V        GPIO N ends at level V
  mem:NAME=V       32-bit variable NAME (from the ELF symbols) or address 0x... equals V (memh:, memb: 16/8-bit;
                   != and >= also work)
  nofault          neither core ended in the SDK's hard fault handler
  mon:CMD=TEXT     the output of monitor command CMD ('~' for spaces) after the run contains TEXT
  pinuart:N:BAUD:TEXT  the edges recorded on GPIO N, decoded as 8N1 UART at BAUD, contain TEXT
Run options in the checks column:
  setup:CMD        monitor command before the run ('~' for spaces)
  at:T:CMD         monitor command at time T (s)
  input:TEXT@T     type TEXT into UART0 at time T (s)
RP2040_JOBS runs several examples at once, RP2040_TIMEOUT limits each run (seconds of real time).
Builds are not made here (see tools/rp2040/README.md). Runs from the Renode root. Exit status 1 on any failure."""
import glob
import os
import re
import shutil
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "..", "..", ".."))
BOARD = "platforms/boards/raspberrypi/raspberry_pi_pico.repl"
ROM = os.path.join(ROOT, "tools", "rp2040", "bootrom", "rp2040_bootrom.elf")


def find_elf(example):
    build = os.environ["PICO_EXAMPLES_BUILD"]
    d, _, name = example.partition(":")
    path = os.path.join(build, d)
    if name:
        cand = os.path.join(path, name if name.endswith(".elf") else name + ".elf")
        return cand if os.path.exists(cand) else None
    elfs = sorted(glob.glob(os.path.join(path, "*.elf")))
    return elfs[0] if len(elfs) == 1 else None


def symbols(elf):
    nm = os.path.join(os.environ["GCC_ARM"], "bin", "arm-none-eabi-nm") if os.environ.get("GCC_ARM") else "arm-none-eabi-nm"
    syms = {}
    for l in subprocess.run([nm, elf], capture_output=True, text=True).stdout.splitlines():
        p = l.split()
        if len(p) == 3:
            syms[p[2]] = int(p[0], 16)
    return syms


def decode_uart(edges, baud, final_level=1):
    """8N1 frames from the change times of a line (its level after the last change is final_level)."""
    t_bit = 1.0 / baud
    out, i = [], 0
    initial = bool(final_level) ^ (len(edges) % 2 == 1)

    def level(t):
        n = sum(1 for e in edges if e <= t)
        return initial ^ (n % 2 == 1)

    while i < len(edges):
        start = edges[i]
        if level(start) is True:                   # a rising edge: not a start bit
            i += 1
            continue
        v = 0
        for b in range(8):
            if level(start + (1.5 + b) * t_bit):
                v |= 1 << b
        out.append(chr(v))
        end = start + 9.5 * t_bit
        while i < len(edges) and edges[i] <= end:
            i += 1
    return "".join(out)


def unescape(t):
    return t.replace("~", " ").replace("\\n", "\n").replace("\\t", "\t")


def run(example, seconds, checks):
    elf = find_elf(example)
    if not elf:
        return False, "no single ELF for " + example, ""
    syms = symbols(elf)
    tmp = tempfile.mkdtemp(prefix="rp2040_ex_")
    uart = [os.path.join(tmp, "uart0.txt"), os.path.join(tmp, "uart1.txt")]
    lines = ['mach create "pico"', "machine LoadPlatformDescription @" + BOARD,
             "sysbus LoadELF @" + ROM, "sysbus LoadELF @" + elf,
             "uart0 CreateFileBackend @%s true" % uart[0], "uart1 CreateFileBackend @%s true" % uart[1]]
    pins, timed = [], []
    for c in checks:
        if c.startswith("setup:"):
            lines.append(unescape(c[6:]))
        elif c.startswith("at:"):
            _, t, cmd = c.split(":", 2)
            timed.append((float(t), unescape(cmd)))
        elif c.startswith("input:"):
            text, _, t = c[6:].rpartition("@")
            for k, ch in enumerate(unescape(text)):          # one character per millisecond
                timed.append((float(t) + k * 0.001, "uart0 WriteChar %d" % ord(ch)))
        elif c.startswith("toggles:") or c.startswith("level:") or c.startswith("pinuart:"):
            n = int(re.match(r"\w+:(\d+)", c).group(1))
            if n not in pins:
                pins.append(n)
                lines.append("io_bank0 RecordPin %d" % n)
    t = 0.0
    for at, cmd in sorted(timed, key=lambda x: x[0]):
        if at > t:
            lines.append('emulation RunFor "%.6f"' % (at - t))
            t = at
        lines.append(cmd)
    if seconds > t:
        lines.append('emulation RunFor "%.6f"' % (seconds - t))
    for c in checks:
        m = re.match(r"(memb|memh|mem):(\w+)(=|!=|>=)(.+)", c)
        if not m:
            continue
        kind, name = m.group(1), m.group(2)
        if not name.startswith("0x") and name not in syms:
            return False, "no symbol " + name, ""
        a = int(name, 16) if name.startswith("0x") else syms[name]
        op = {"mem": "ReadDoubleWord", "memh": "ReadWord", "memb": "ReadByte"}[kind]
        lines += ['echo "@@%s"' % c, "sysbus %s 0x%X" % (op, a)]
    for c in checks:
        if c.startswith("mon:"):
            cmd = unescape(c[4:].rsplit("=", 1)[0])
            lines += ['echo "@@%s"' % c, cmd]
    for n in pins:
        lines += ['echo "@@edges %d"' % n, "io_bank0 PinEdges %d" % n, 'echo "@@level %d"' % n, "io_bank0 PinLevel %d" % n]
    lines += ['echo "@@pc0"', "cpu0 PC", 'echo "@@pc1"', "cpu1 PC", "quit"]
    script = os.path.join(tmp, "run.resc")
    open(script, "w").write("\n".join(lines) + "\n")
    try:
        r = subprocess.run([os.environ["RENODE_BIN"], "--disable-xwt", "--console", "-e", "include @" + script],
                           capture_output=True, text=True, cwd=ROOT,
                           timeout=float(os.environ.get("RP2040_TIMEOUT", "900")))
        log = re.sub(r"\x1b\[[0-9;]*m", "", r.stdout + r.stderr)
    except subprocess.TimeoutExpired:
        shutil.rmtree(tmp, ignore_errors=True)
        return False, "timeout", ""
    text = [open(u, errors="ignore").read() if os.path.exists(u) else "" for u in uart]
    shutil.rmtree(tmp, ignore_errors=True)
    if os.environ.get("RP2040_EX_LOG"):
        open(os.environ["RP2040_EX_LOG"], "w").write(log + "\n---- script\n" + "\n".join(lines))
    if "No such command or device" in log:
        return False, "monitor error: " + log[log.index("No such command or device"):][:200], text[0]
    if "There was an error" in log:
        return False, "monitor error: " + log[log.index("There was an error"):][:300], text[0]
    # the output of each echoed marker runs until the next marker (long answers may span several lines)
    blocks, current = {}, None
    for l in log.splitlines():
        l = l.strip().lstrip("\ufeff")
        m = re.match(r"^@@(.+)$", l)
        if m:
            current = m.group(1)
            blocks[current] = []
            continue
        if current is None or not l or l.startswith(("[", "(")) or "Renode is quitting" in l:
            continue
        blocks[current].append(l)
    values, edges, levels, times = {}, {}, {}, {}
    for k, ls in blocks.items():
        text_ = " ".join(ls)
        if k.startswith("edges "):
            n = int(k.split()[1])
            times[n] = [float(x) for x in text_.split() if re.match(r"^[0-9]+\.[0-9]+$", x)]
            edges[n] = len(times[n])
        elif k.startswith("level "):
            m = re.search(r"\b(0x[0-9A-Fa-f]+|\d)\b", text_)
            if m:
                levels[int(k.split()[1])] = int(m.group(1), 0)
        else:
            m = re.search(r"0x[0-9A-Fa-f]+", text_)
            if m:
                values[k] = int(m.group(0), 16)
    failures = []
    fault = syms.get("isr_hardfault")
    for c in checks:
        m = re.match(r"(memb|memh|mem):(\w+)(=|!=|>=)(.+)", c)
        if m:
            v = values.get(c)
            want = int(m.group(4), 0)
            ok = v is not None and (v == want if m.group(3) == "=" else v != want if m.group(3) == "!=" else v >= want)
            if not ok:
                failures.append("%s (got %s)" % (c, hex(v) if v is not None else "nothing"))
        elif c.startswith("toggles:"):
            n, k = re.match(r"toggles:(\d+)>=(\d+)", c).groups()
            if edges.get(int(n), 0) < int(k):
                failures.append("%s (got %d)" % (c, edges.get(int(n), 0)))
        elif c.startswith("level:"):
            n, v = re.match(r"level:(\d+)=(\d)", c).groups()
            if levels.get(int(n)) != int(v):
                failures.append("%s (got %s)" % (c, levels.get(int(n))))
        elif c.startswith("uart:") or c.startswith("uart1:"):
            u = 1 if c.startswith("uart1:") else 0
            want = unescape(c.split(":", 1)[1])
            if want not in text[u]:
                failures.append("%s: wanted %r, got %r" % (c.split(":")[0], want, text[u][-300:]))
        elif c.startswith("pinuart:"):
            _, n, baud, want = c.split(":", 3)
            got = decode_uart(times.get(int(n), []), int(baud), levels.get(int(n), 1))
            if unescape(want) not in got:
                failures.append("%s: got %r" % (c, got[-200:]))
        elif c.startswith("mon:"):
            want = unescape(c[4:].rsplit("=", 1)[1])
            got = " ".join(blocks.get(c, []))
            if want not in got:
                failures.append("%s (got %r)" % (c, got[:120]))
        elif c.startswith("nouart:"):
            if unescape(c[7:]) in text[0]:
                failures.append("unexpected %r on UART0" % unescape(c[7:]))
        elif c == "nofault" and fault is not None:
            for k in ("pc0", "pc1"):
                pc = values.get(k)
                if pc is not None and fault <= pc < fault + 8:
                    failures.append("%s in isr_hardfault" % k)
    return not failures, "; ".join(failures), text[0]


def triage(args):
    import concurrent.futures
    build = os.environ["PICO_EXAMPLES_BUILD"]
    seconds = float(os.environ.get("RP2040_TRIAGE_SECONDS", "0.5"))
    elfs = sorted(glob.glob(os.path.join(build, "**", "*.elf"), recursive=True))
    todo = []
    for e in elfs:
        rel = os.path.relpath(e, build)
        if "pico-sdk" in rel or (args and not any(a in rel for a in args)):
            continue
        todo.append(os.path.dirname(rel) + ":" + os.path.basename(rel)[:-4])
    with concurrent.futures.ThreadPoolExecutor(int(os.environ.get("RP2040_JOBS", "6"))) as pool:
        for ex, (ok, why, out) in zip(todo, pool.map(lambda ex: run(ex, seconds, ["toggles:25>=0", "nofault"]), todo)):
            print("== %s %s %s" % (ex, "ok" if ok else "FAIL", why))
            print("   " + out[:400].replace("\n", "\n   "), flush=True)


def main():
    args = sys.argv[1:]
    if args and args[0] == "--triage":
        triage(args[1:])
        return 0
    spec = os.path.join(HERE, "examples.txt")
    if args and os.path.isfile(args[0]):
        spec = args.pop(0)
    entries = []
    for line in open(spec):
        line = line.split("#", 1)[0].strip()
        if not line:
            continue
        ex, secs, checks = [x.strip() for x in line.split("|", 2)]
        if args and ex not in args and ex.split("/")[-1] not in args:
            continue
        entries.append((ex, float(secs), checks.split()))
    import concurrent.futures
    failed = 0
    with concurrent.futures.ThreadPoolExecutor(int(os.environ.get("RP2040_JOBS", "1"))) as pool:
        for (ex, secs, checks), (ok, why, _) in zip(entries, pool.map(lambda e: run(*e), entries)):
            failed += not ok
            print("%-48s %s %s" % (ex, "PASS" if ok else "FAIL", why), flush=True)
    print("%d/%d passed" % (len(entries) - failed, len(entries)))
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
