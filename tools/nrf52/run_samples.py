#!/usr/bin/env python3
"""Build the nrfx samples bare-metal, run them on the nRF52840 platform in Renode and check their own log output.

  GCC_ARM=... NRFX=... CMSIS=... RENODE=<dir with Renode.dll> ./run_samples.py <spec> [sample ...]

Spec lines: "sample | seconds | checks" (# comments). Checks and run options, space separated:
  log~TEXT          the sample's log contains TEXT ('_' stands for a space)
  !log~TEXT         ... does not contain TEXT
  count~TEXT>=N     TEXT occurs at least N times
  noassert          no NRFX_ASSERT fired (the support code logs 'ASSERT file:line')
  edges:P>=N        GPIO P0.P (or 32+n for P1.n) changed at least N times
  cmd:CMD           monitor command before the run ('_' for spaces), e.g. cmd:twi0_LinkTarget_twi1
  repl:TEXT         extra platform line(s) ('_' for spaces, '|' for a new line)
The log is read from UARTE1, or UARTE0 for the nrfx_uarte samples (which use UARTE1 themselves).
Exit status 1 when any check fails."""
import os
import re
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
PLATFORM = os.environ.get("NRF52840_REPL", os.path.join(HERE, "..", "..", "platforms", "cpus", "nordic", "nrf52840.repl"))
OUT = os.path.join(os.environ.get("TMPDIR", "/tmp"), "nrf52_samples")
RENODE = os.environ.get("RENODE", "")


def build(sample):
    r = subprocess.run(["sh", os.path.join(HERE, "build_sample.sh"), sample, OUT], capture_output=True, text=True)
    if r.returncode != 0 or not r.stdout.strip():
        raise SystemExit("build failed for %s:\n%s" % (sample, r.stderr[-2000:]))
    return r.stdout.strip().splitlines()[-1]


def run(sample, seconds, options):
    elf = build(sample)
    log_uart = "uart0" if sample.startswith("nrfx_uarte") else "uart1"
    work = tempfile.mkdtemp(prefix="nrf52run", dir=os.environ.get("TMPDIR"))
    log = os.path.join(work, "uart.log")
    resc = os.path.join(work, "run.resc")
    pins = sorted({int(m) for o in options for m in re.findall(r"^edges:(\d+)", o)})
    lines = ['mach create "nrf"', "machine LoadPlatformDescription @%s" % os.path.abspath(PLATFORM)]
    # extra platform lines go through a file: connections need their own indented lines
    extra = []
    conns = {}
    if pins:
        extra.append("pins: Miscellaneous.PinRecorder @ gpio0 0")
        for p in pins:
            conns.setdefault("gpio%d" % (p // 32), []).append("%d -> pins@%d" % (p % 32, p))
    for o in options:
        if o.startswith("repl:"):
            # 'repl:gpio0:_31_->_saadc@1' is the connection "31 -> saadc@1" of gpio0
            text = o[5:].replace("_", " ")
            m = re.match(r"^(\w+):\s+(.*->.*)$", text)
            if m:
                conns.setdefault(m.group(1), []).append(m.group(2))
            else:
                extra += text.split("|")
    for name, items in conns.items():
        # several connections of one GPIO pin go into one list: "13 -> [pins@13, led@0]" is not needed here
        extra.append("%s:" % name)
        extra += ["    " + c for c in items]
    if extra:
        path = os.path.join(work, "extra.repl")
        open(path, "w").write("\n".join(extra) + "\n")
        lines.append("machine LoadPlatformDescription @%s" % path)
    for o in options:
        if o.startswith("cmd:"):
            lines.append(o[4:].replace("_", " "))
    lines += ["%s CreateFileBackend @%s true" % (log_uart, log), "sysbus LoadELF @%s" % elf]
    lines.append('emulation RunFor "%s"' % seconds)
    pinfile = os.path.join(work, "pins.txt")
    if pins:
        lines.append('sysbus.gpio0.pins Dump "%s"' % pinfile)
    lines.append("quit")
    open(resc, "w").write("\n".join(lines) + "\n")
    env = dict(os.environ)
    try:
        r = subprocess.run(["dotnet", os.path.join(RENODE, "Renode.dll"), "--disable-gui", "--console", "-e",
                            "include @" + resc], stdin=subprocess.DEVNULL,
                           # (--console opens no monitor socket: --plain listens on 1234, which another Renode may hold)
                           capture_output=True, text=True, timeout=float(seconds) * 30 + 120,
                           cwd=os.path.dirname(RENODE.rstrip("/")) or None, env=env)
        output = r.stdout + r.stderr
    except subprocess.TimeoutExpired as e:
        output = "TIMEOUT (a monitor command probably failed and Renode waits at its prompt)\n%s" % (e.stdout or "")
    text = open(log, errors="replace").read().replace("\r", "") if os.path.exists(log) else ""
    edges = {p: 0 for p in pins}
    if pins and os.path.exists(pinfile):
        for l in open(pinfile):
            pin, count, _ = l.split()
            edges[int(pin)] = int(count)
    return text, edges, output


def check(text, edges, options):
    failures = []
    for o in options:
        if o.startswith("log~"):
            t = o[4:].replace("_", " ")
            if t not in text:
                failures.append("missing log '%s'" % t)
        elif o.startswith("!log~"):
            t = o[5:].replace("_", " ")
            if t in text:
                failures.append("unexpected log '%s'" % t)
        elif o.startswith("count~"):
            t, n = o[6:].rsplit(">=", 1)
            t = t.replace("_", " ")
            if text.count(t) < int(n):
                failures.append("'%s' %d times, want >= %s" % (t, text.count(t), n))
        elif o == "noassert":
            if "ASSERT " in text:
                failures.append("assert: " + text[text.index("ASSERT "):].splitlines()[0])
        elif o.startswith("edges:"):
            p, n = o[6:].split(">=")
            if edges.get(int(p), -1) < int(n):
                failures.append("pin %s: %d edges, want >= %s" % (p, edges.get(int(p), -1), n))
    return failures


def main():
    spec = sys.argv[1]
    only = set(sys.argv[2:])
    passed = failed = 0
    for line in open(spec):
        line = line.split("#", 1)[0].strip()
        if not line:
            continue
        sample, seconds, opts = [x.strip() for x in line.split("|")]
        if only and sample not in only:
            continue
        options = opts.split()
        text, edges, output = run(sample, seconds, options)
        failures = check(text, edges, options)
        if output.startswith("TIMEOUT"):
            failures.insert(0, "timeout")
        if failures:
            failed += 1
            print("FAIL %s: %s" % (sample, "; ".join(failures)))
            if os.environ.get("NRF52_VERBOSE"):
                print(text[-3000:])
        else:
            passed += 1
            print("ok   %s" % sample)
    print("%d passed, %d failed" % (passed, failed))
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
