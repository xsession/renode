#!/usr/bin/env python3
"""Build and run the Mbed test programs of a spec file on a Renode board.

    MBED=<mbed-os root> GCC_ARM=<gcc with newlib> RENODE=<dir with Renode.dll> \\
        python3 run_mbed_tests.py [-j N] tests_kl05z.txt [name ...]

Spec file:
  target KL05Z                                  (Mbed target name)
  board platforms/boards/nxp/frdm_kl05z.repl    (relative to the Renode tree or absolute)
  uart sysbus.uart0                             (the console)
  <program> | <seconds> | <checks...>           (program: tests/<program>.cpp next to this script)

Checks, all must hold (every run also needs "DONE" on the console and no "FAIL"):
  pass:NAME             the console has the line "PASS NAME"
  uart~TEXT             the console contains TEXT (_ is a space)
  led:PATH=true|false   the LED's State at the end (PATH under sysbus, e.g. portb.ledGreen)
  edges:PATH>=N         the LED changed state at least N times
Setup:
  cmd:CMD               a monitor command before the start (_ is a space)
  at:T:CMD              a monitor command at T seconds
  repl:FILE             an extra platform description (relative to this script)
"""
import concurrent.futures
import os
import re
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))
RENODE = os.environ.get("RENODE", os.path.join(ROOT, "bin"))
MBED = os.environ.get("MBED", "")
GCC = os.environ.get("GCC_ARM", "")
OUT = os.path.join(os.environ.get("TMPDIR", "/tmp"), "mbed_tests")


def parse(spec):
    config, tests = {"uart": "sysbus.uart0"}, []
    for line in open(spec):
        line = line.split("#", 1)[0].strip()
        if not line:
            continue
        if "|" not in line:
            key, value = line.split(None, 1)
            config[key] = value
            continue
        name, seconds, checks = [x.strip() for x in line.split("|", 2)]
        tests.append((name, float(seconds), checks.split()))
    return config, tests


def build(config, name):
    out = os.path.join(OUT, config["target"], name)
    r = subprocess.run([sys.executable, os.path.join(HERE, "build_mbed.py"), "--mbed", MBED, "--target", config["target"],
                        "--gcc", GCC, "--out", out, os.path.join(HERE, "tests", name + ".cpp")],
                       capture_output=True, text=True)
    if r.returncode != 0:
        return None, (r.stdout + r.stderr)[-1500:]
    return os.path.join(out, "program.elf"), ""


def run(config, name, seconds, checks):
    elf, error = build(config, name)
    if not elf:
        return False, "build failed: " + error
    work = tempfile.mkdtemp(prefix="mbed", dir=os.environ.get("TMPDIR"))
    board = config["board"] if os.path.isabs(config["board"]) else os.path.join(ROOT, config["board"])
    uart_log = os.path.join(work, "uart.log")
    leds = sorted({re.split(r"[=>]", c.split(":", 1)[1])[0] for c in checks if c.startswith(("led:", "edges:"))})
    lines = ['mach create "dut"', "machine LoadPlatformDescription @" + board]
    for c in checks:
        if c.startswith("repl:"):
            lines.append("machine LoadPlatformDescription @" + os.path.join(HERE, c[5:]))
    # a machine reset (watchdog) reloads the program, as flash keeps it on the board
    lines += ["sysbus LoadELF @" + elf, 'macro reset', '"""', "    sysbus LoadELF @" + elf, '"""',
              "%s CreateFileBackend @%s true" % (config["uart"], uart_log)]
    lines += ["logLevel -1 sysbus.%s" % led for led in leds]
    lines += [c[4:].replace("_", " ") for c in checks if c.startswith("cmd:")]
    t = 0.0
    for c in sorted((c for c in checks if c.startswith("at:")), key=lambda c: float(c.split(":")[1])):
        _, when, cmd = c.split(":", 2)
        when = float(when)
        if when > t:
            lines.append('emulation RunFor "%g"' % (when - t))
            t = when
        lines.append(cmd.replace("_", " "))
    lines.append('emulation RunFor "%g"' % (seconds - t))
    lines += ["sysbus.%s State" % led for led in leds]
    lines.append("quit")
    resc = os.path.join(work, "run.resc")
    open(resc, "w").write("\n".join(lines) + "\n")
    renode_root = os.environ.get("RENODE_ROOT_DIR", os.path.join(ROOT, "..", "renode"))
    try:
        r = subprocess.run(["dotnet", os.path.join(RENODE, "Renode.dll"), "--disable-gui", "--console", "-e",
                            "include @" + resc], cwd=renode_root, stdin=subprocess.DEVNULL, capture_output=True,
                           text=True, errors="replace", timeout=60 + seconds * 40)
        out = re.sub(r"\x1b\[[0-9;]*m", "", r.stdout + r.stderr)
    except subprocess.TimeoutExpired:
        return False, "timeout (%s)" % work
    open(os.path.join(work, "renode.log"), "w").write(out)
    bad = re.search(r"There was an error executing command|Could not find|No such command", out)
    if bad:
        return False, "monitor error: " + out[bad.start():bad.start() + 400]
    console = open(uart_log, errors="replace").read() if os.path.exists(uart_log) else ""
    fails = []
    if "DONE" not in console and not any(c.startswith("uart~") for c in checks):
        fails.append("no DONE")
    for line in console.splitlines():
        if line.startswith("FAIL"):
            fails.append(line.strip())
    for c in checks:
        if c.startswith("pass:") and ("PASS " + c[5:]) not in console:
            fails.append("no PASS " + c[5:])
        elif c.startswith("uart~") and c[5:].replace("_", " ") not in console:
            fails.append("console lacks '%s'" % c[5:].replace("_", " "))
        elif c.startswith("led:"):
            led, want = c[4:].split("=")
            # the State queries run last, in the order of `leds`: their answers are the last True/False lines
            answers = re.findall(r"^(True|False)\s*$", out, re.M)[-len(leds):]
            got = answers[leds.index(led)].lower() if len(answers) == len(leds) else "?"
            if got != want.lower():
                fails.append("%s is %s" % (led, got))
        elif c.startswith("edges:"):
            led, n = c[6:].split(">=")
            count = len(re.findall(r"%s: LED state changed" % re.escape(led.split(".")[-1]), out))
            if count < int(n):
                fails.append("%s changed %d times" % (led, count))
    summary = " | ".join(l for l in console.splitlines() if l and not l.startswith(("PASS", "DONE")))[:200]
    if fails:
        return False, "; ".join(fails) + "  [" + summary + "]  (" + work + ")"
    return True, summary


def main():
    args = sys.argv[1:]
    jobs = 1
    if args[:1] == ["-j"]:
        jobs, args = int(args[1]), args[2:]
    config, tests = parse(args[0])
    wanted = args[1:]
    tests = [t for t in tests if not wanted or any(w in t[0] for w in wanted)]
    passed = failed = 0
    with concurrent.futures.ThreadPoolExecutor(max_workers=jobs) as pool:
        futures = {pool.submit(run, config, *t): t[0] for t in tests}
        for f in concurrent.futures.as_completed(futures):
            ok, detail = f.result()
            print("%s %s: %s" % ("PASS" if ok else "FAIL", futures[f], detail), flush=True)
            passed += ok
            failed += not ok
    print("\n%d passed, %d failed" % (passed, failed))
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
