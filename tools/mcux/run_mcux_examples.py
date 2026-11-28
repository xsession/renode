#!/usr/bin/env python3
"""Build and run the MCUXpresso SDK examples of a spec file on a Renode board.

    SDK=<mcux-sdk> EXAMPLES=<mcux-sdk-examples> CMSIS=<CMSIS/Core/Include dir> GCC_ARM=<gcc with newlib> \
    RENODE=<dir with Renode.dll> python3 run_mcux_examples.py [-j N] examples_lpc812.txt [name ...]

Spec file:
  sdk-board lpcxpresso812max                    (the board folder of the examples tree)
  board platforms/boards/nxp/lpcxpresso812max.repl
  uart sysbus.usart0                            (the debug console)
  <example path> | <seconds> | <checks...>      (path under examples/<sdk-board>, without /armgcc)

Checks, all must hold:
  uart~TEXT             the console contains TEXT (_ is a space); uart~TEXT*N: at least N times
  nouart~TEXT           the console does not contain TEXT
  log~TEXT              Renode's log contains TEXT (what a model reports, e.g. a scripted bus master)
  led:PATH=true|false   the LED's State at the end (PATH under sysbus, e.g. gpio.ledRed)
  edges:PATH>=N         the LED changed state at least N times
  pinedges:PIN>=N       pin PIN of the port (spec: "port sysbus.gpio") changed at least N times
  duty:PIN=LO..HI       the fraction of time pin PIN was high since its first edge
  var:SYM[+OFF][/SIZE]OP VALUE
                        a global of the program at the end (from the ELF symbols; SIZE 1, 2 or 4 bytes,
                        default 4): OP is =, !=, >= or <=; =LO..HI is a range. e.g. var:transfer_is_done/1=1
  query:PATH OP VALUE   a number a monitor command prints at the end (_ is a space), e.g.
                        query:sysbus.sercom0.oled_LitPixels>=4000
Setup:
  cmd:CMD               a monitor command before the start (_ is a space)
  at:T:CMD              a monitor command at T seconds
  repl:FILE             an extra platform description (relative to this script)
  end:CMD               a monitor command after the run (its answer can be checked with log~)
  board:FILE            this line's board instead of the spec's (relative to the Renode tree)
  port:PATH             the port this line's pin checks watch, instead of the spec's
  elf:NAME              build example NAME too and load it as well (e.g. a boot loader under an application)
  peer:NAME@FILE        a second machine "peer" (board FILE) running example NAME, its can0 and this machine's
                        can0 on one CAN hub
  skip:REASON           not run
In commands _ is a space and ${NAME} the environment variable NAME.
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
SDK = os.environ.get("SDK", "")
EXAMPLES = os.environ.get("EXAMPLES", "")
CMSIS = os.environ.get("CMSIS", "")
GCC = os.environ.get("GCC_ARM", "")
OUT = os.path.join(os.environ.get("TMPDIR", "/tmp"), "mcux_examples")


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


def build(config, name, checks=None):
    out = os.path.join(OUT, config["sdk-board"], name.replace("/", "_"))
    extra = []
    if name.startswith("tests/"):
        # a test program of ours (tests/<name>.c) built on the board's hello_world project
        project = os.path.join(EXAMPLES, config["sdk-board"], "demo_apps", "hello_world", "armgcc")
        extra = ["--source", "hello_world.c=" + os.path.join(HERE, name + ".c")]
    else:
        project = os.path.join(EXAMPLES, config["sdk-board"], name, "armgcc")
    r = subprocess.run([sys.executable, os.path.join(HERE, "build_mcux.py"), "--sdk", SDK, "--examples", EXAMPLES,
                        "--cmsis", CMSIS, "--gcc", GCC, "--out", out, project] + extra, capture_output=True, text=True)
    if r.returncode != 0:
        return None, (r.stdout + r.stderr)[-1500:]
    return os.path.join(out, "example.elf"), ""


def run(config, name, seconds, checks):
    skip = [c for c in checks if c.startswith("skip:")]
    if skip:
        return None, skip[0][5:].replace("_", " ")
    elf, error = build(config, name, checks)
    if not elf:
        return False, "build failed: " + error
    work = tempfile.mkdtemp(prefix="mcux", dir=os.environ.get("TMPDIR"))
    board_file = next((c[6:] for c in checks if c.startswith("board:")), config["board"])
    board = board_file if os.path.isabs(board_file) else os.path.join(ROOT, board_file)
    extra_elfs = []
    for c in checks:
        if c.startswith("elf:"):
            extra, error = build(config, c[4:], [])
            if not extra:
                return False, "build of %s failed: %s" % (c[4:], error)
            extra_elfs.append(extra)
    uart_log = os.path.join(work, "uart.log")
    leds = sorted({re.split(r"[=>]", c.split(":", 1)[1])[0] for c in checks if c.startswith(("led:", "edges:"))})
    pins = sorted({int(re.split(r"[=>]", c.split(":", 1)[1])[0]) for c in checks if c.startswith(("duty:", "pinedges:"))})
    port = next((c[5:] for c in checks if c.startswith("port:")), config.get("port", "sysbus.gpio"))
    lines = []
    peers = [c[5:] for c in checks if c.startswith("peer:")]
    for peer in peers:
        peer_name, peer_board = peer.split("@", 1)
        peer_elf, error = build(config, peer_name, [])
        if not peer_elf:
            return False, "build of %s failed: %s" % (peer_name, error)
        lines += ['mach create "peer"', "machine LoadPlatformDescription @" + os.path.join(ROOT, peer_board),
                  "sysbus LoadELF @" + peer_elf, 'macro reset', '"""', "    sysbus LoadELF @" + peer_elf, '"""']
    lines += ['mach create "dut"', "machine LoadPlatformDescription @" + board]
    for c in checks:
        if c.startswith("repl:"):
            lines.append("machine LoadPlatformDescription @" + os.path.join(HERE, c[5:]))
    # a machine reset (watchdog) reloads the program, as flash keeps it on the board
    if pins:
        recorder = os.path.join(work, "pins.repl")
        open(recorder, "w").write("pins: Miscellaneous.PinRecorder @ %s 0\n\n%s:\n" % (port.replace("sysbus.", ""), port.replace("sysbus.", ""))
                                  + "".join("    %d -> pins@%d\n" % (p, p) for p in pins))
        lines.append("machine LoadPlatformDescription @" + recorder)
    # extras last: a boot loader at address 0 provides the vector table Renode starts from
    loads = ["sysbus LoadELF @" + e for e in [elf] + extra_elfs]
    if peers:
        lines += ['emulation CreateCANHub "canhub"', 'connector Connect sysbus.can0 canhub', 'mach set "peer"',
                  'connector Connect sysbus.can0 canhub', 'mach set "dut"']
    lines += loads + ['macro reset', '"""'] + ["    " + load for load in loads] + ['"""',
              "%s CreateFileBackend @%s true" % (config["uart"], uart_log)]
    lines += ["logLevel -1 sysbus.%s" % led for led in leds]
    lines += [monitor_command(c[4:]) for c in checks if c.startswith("cmd:")]
    t = 0.0
    for c in sorted((c for c in checks if c.startswith("at:")), key=lambda c: float(c.split(":")[1])):
        _, when, cmd = c.split(":", 2)
        when = float(when)
        if when > t:
            lines.append('emulation RunFor "%g"' % (when - t))
            t = when
        lines.append(monitor_command(cmd))
    lines.append('emulation RunFor "%g"' % (seconds - t))
    lines += [monitor_command(c[4:]) for c in checks if c.startswith("end:")]
    lines += ["sysbus.%s State" % led for led in leds]
    queries = [(c.split(":")[0], int(re.split(r"[=>]", c.split(":", 1)[1])[0])) for c in checks if c.startswith(("duty:", "pinedges:"))]
    lines += ["%s.pins %s %d" % (port, "Duty" if kind == "duty" else "Edges", pin) for kind, pin in queries]
    variables = [c for c in checks if c.startswith(("var:", "query:"))]
    if variables:
        symbols = elf_symbols(elf)
        for c in variables:
            if c.startswith("query:"):
                lines.append(parse_var(c)[0].replace("_", " "))
                continue
            name, offset, size, _, _ = parse_var(c)
            if name not in symbols:
                return False, "no symbol %s" % name
            command = {1: "ReadByte", 2: "ReadWord", 4: "ReadDoubleWord"}[size]
            lines.append("sysbus %s 0x%X" % (command, symbols[name] + offset))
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
    for c in checks:
        if c.startswith("log~") and c[4:].replace("_", " ") not in out:
            fails.append("log lacks '%s'" % c[4:].replace("_", " "))
        elif c.startswith("nouart~") and c[7:].replace("_", " ") in console:
            fails.append("console has '%s'" % c[7:].replace("_", " "))
        elif c.startswith("uart~"):
            # TEXT*N: at least N times (only a number after the last * counts)
            text, _, times = c[5:].rpartition("*")
            if not times.isdigit() or not text:
                text, times = c[5:], ""
            text = text.replace("_", " ")
            if console.count(text) < (int(times) if times else 1):
                fails.append("console has '%s' %d times" % (text, console.count(text)))
        elif c.startswith(("duty:", "pinedges:")):
            # the recorder queries run last: their answers are the last numeric lines, in order
            numbers = re.findall(r"^(0x[0-9A-Fa-f]+|-?[0-9]+(?:[.,][0-9]+)?(?:E-?[0-9]+)?)\s*$", out, re.M)
            numbers = numbers[-(len(queries) + len(variables)):][:len(queries)] if queries else []
            index = queries.index((c.split(":")[0], int(re.split(r"[=>]", c.split(":", 1)[1])[0])))
            got = None
            if len(numbers) == len(queries):
                text = numbers[index]
                got = float(int(text, 16)) if text.startswith("0x") else float(text.replace(",", "."))
            if c.startswith("duty:"):
                low, high = [float(x) for x in c.split("=", 1)[1].split("..")]
                if got is None or not low <= got <= high:
                    fails.append("pin %s duty %s" % (c[5:].split("=")[0], got))
            else:
                if got is None or got < int(c.split(">=")[1]):
                    fails.append("pin %s edges %s" % (c[9:].split(">")[0], got))
        elif c.startswith(("var:", "query:")):
            # the variable reads run last
            numbers = re.findall(r"^(0x[0-9A-Fa-f]+|-?[0-9]+)\s*$", out, re.M)[-len(variables):]
            name, offset, size, op, want = parse_var(c)
            got = int(numbers[variables.index(c)], 0) if len(numbers) == len(variables) else None
            if got is None or not compare(got, op, want):
                fails.append("%s is %s" % (c[4:].split("=")[0].split("<")[0].split(">")[0].split("!")[0],
                                           "?" if got is None else hex(got)))
        elif c.startswith("led:"):
            led, want = c[4:].split("=")
            # the State queries run before the recorder ones: their answers are the last True/False lines
            answers = re.findall(r"^(True|False)\s*$", out, re.M)[-len(leds):]
            got = answers[leds.index(led)].lower() if len(answers) == len(leds) else "?"
            if got != want.lower():
                fails.append("%s is %s" % (led, got))
        elif c.startswith("edges:"):
            led, n = c[6:].split(">=")
            count = len(re.findall(r"%s: LED state changed" % re.escape(led.split(".")[-1]), out))
            if count < int(n):
                fails.append("%s changed %d times" % (led, count))
    summary = " | ".join(l.strip() for l in console.splitlines() if l.strip())[:200]
    if fails:
        return False, "; ".join(fails) + "  [" + summary + "]  (" + work + ")"
    return True, summary


def monitor_command(text):
    """A monitor command from a spec item: _ is a space, ${NAME} an environment variable."""
    return re.sub(r"\$\{(\w+)\}", lambda m: os.environ.get(m.group(1), ""), text.replace("_", " "))


def parse_var(check):
    """var:SYM[+OFF][/SIZE]OP VALUE -> (symbol, offset, size, op, value or (lo, hi))."""
    if check.startswith("query:"):
        m = re.match(r"query:(.+?)(=|!=|>=|<=)([^=<>!]+)$", check)
        value = m.group(3)
        want = tuple(int(x, 0) for x in value.split("..")) if ".." in value else int(value, 0)
        return m.group(1), 0, 4, m.group(2), want
    m = re.match(r"var:([A-Za-z_][A-Za-z0-9_.]*)(?:\+(\w+))?(?:/([124]))?(=|!=|>=|<=)(.+)$", check)
    if not m:
        raise ValueError("bad check " + check)
    value = m.group(5)
    want = tuple(int(x, 0) for x in value.split("..")) if ".." in value else int(value, 0)
    return m.group(1), int(m.group(2) or "0", 0), int(m.group(3) or "4"), m.group(4), want


def compare(got, op, want):
    if isinstance(want, tuple):
        return want[0] <= got <= want[1]
    return {"=": got == want, "!=": got != want, ">=": got >= want, "<=": got <= want}[op]


def elf_symbols(elf):
    nm = os.path.join(GCC, "bin", "arm-none-eabi-nm")
    symbols = {}
    for line in subprocess.run([nm, elf], capture_output=True, text=True).stdout.splitlines():
        parts = line.split()
        if len(parts) == 3:
            symbols[parts[2]] = int(parts[0], 16)
    return symbols


def main():
    args = sys.argv[1:]
    jobs = 1
    if args[:1] == ["-j"]:
        jobs, args = int(args[1]), args[2:]
    config, tests = parse(args[0])
    wanted = args[1:]
    tests = [t for t in tests if not wanted or any(w in t[0] for w in wanted)]
    passed = failed = skipped = 0
    with concurrent.futures.ThreadPoolExecutor(max_workers=jobs) as pool:
        futures = {pool.submit(run, config, *t): t[0] for t in tests}
        for f in concurrent.futures.as_completed(futures):
            ok, detail = f.result()
            if ok is None:
                print("SKIP %s: %s" % (futures[f], detail), flush=True)
                skipped += 1
                continue
            print("%s %s: %s" % ("PASS" if ok else "FAIL", futures[f], detail), flush=True)
            passed += ok
            failed += not ok
    print("\n%d passed, %d failed, %d skipped" % (passed, failed, skipped))
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
