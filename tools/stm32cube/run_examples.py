#!/usr/bin/env python3
"""Build STM32Cube examples (build_example.py), run them in Renode and check what they show.

  CUBE=<STM32Cube root> GCC_ARM=<gcc with newlib> RENODE=<dir with Renode.dll> \
      ./run_examples.py [-j N] <spec> [filter ...]

Spec: a "board <name> <platform .repl> <PORT><pin>=<peripheral> ..." line names a Cube board folder, the Renode
board file and its LEDs/buttons (connections of a watched pin are kept); the lines that follow are
"example | seconds | checks" for that board. Checks (space separated; '_' stands for a space in text):
  (always)          none of Error_Handler, _Error_Handler, HardFault_Handler, assert_failed ran,
                    unless "error-ok" is given
  hit:SYM[>=N|<=N|==N]  function SYM ran (N times); !hit:SYM it never ran
  edges:PA5>=N      pin PA5 changed at least N times (also <=, ==); the first drive of a pin counts as an edge
  level:PA5=1       pin PA5 ends high (0: low)
  var:SYM=V         the 32-bit word at symbol SYM ends as V, or within V..W (var8:/var16: for smaller types)
  uart:usart2~TEXT  the text the example printed on usart2 contains TEXT
  mon:CMD~TEXT      after the run, monitor command CMD prints TEXT (e.g. mon:lcd_Updates~0x)
  at:T:CMD          run monitor command CMD at T seconds (e.g. at:1.0:sysbus.gpioPortC.userButton_PressAndRelease)
  cmd:CMD           monitor command before the run
  repl:TEXT         extra platform lines ('|' for a new line)
  platform:FILE     an extra platform file (a shield), loaded after the board
  sdcard:MUX        a fresh FAT-formatted 32 MB SD card (SPI mode) at the SPI multiplexer MUX;
                    sdcard:SDMMC:sd puts it in SD mode on an SD host controller
  define:SYM        build with -DSYM (an option the example leaves commented out); undef:SYM removes its #define
  skip:REASON       not run (needs hardware the emulation does not have)
  xfail:REASON      run, but a failure is a known model gap (reported as XFAIL, not counted as failed)
Two boards (the TwoBoards examples): "pair:-SYM" or "pair:+SYM" runs a second machine "b" built without the
example's own #define SYM (or with -DSYM); "link:usart1" joins that UART of both machines through a UART hub.
Checks prefixed "b." (b.level:PA5=1, b.hit:..., b.at:...) apply to machine b; the error check covers both.
Exit status 1 when a check fails.
"""
import os
import re
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor, as_completed

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))
CUBE = os.environ.get("CUBE", "")
RENODE = os.environ.get("RENODE", os.path.join(ROOT, "bin"))
OUT = os.path.join(os.environ.get("TMPDIR", "/tmp"), "stm32cube_examples")
NM = os.path.join(os.environ.get("GCC_ARM", ""), "bin", "arm-none-eabi-nm") if os.environ.get("GCC_ARM") \
    else "arm-none-eabi-nm"
ERROR_SYMS = ("Error_Handler", "_Error_Handler", "ErrorHandler", "BSP_ErrorHandler", "HardFault_Handler", "assert_failed")


def build(board, example, variant=()):
    r = subprocess.run([sys.executable, os.path.join(HERE, "build_example.py"), CUBE, board, example, OUT]
                       + list(variant), capture_output=True, text=True)
    if r.returncode:
        return None, r.stderr[-1500:]
    return r.stdout.strip().splitlines()[-1], ""


def symbols(elf):
    out = subprocess.run([NM, elf], capture_output=True, text=True).stdout
    syms = {}
    for line in out.splitlines():
        p = line.split()
        if len(p) == 3:
            syms.setdefault(p[2], int(p[0], 16))
    return syms


def pin_id(name):
    m = re.match(r"P([A-K])(\d+)$", name)
    return (ord(m.group(1)) - ord("A")) * 16 + int(m.group(2))


def port_name(pid):
    return "gpioPort" + chr(ord("A") + pid // 16)


class Machine:
    """One emulated board of a run: its checks, the monitor lines that set it up, and the parsed results."""

    def __init__(self, name, board, elf, checks, work):
        self.name, self.checks, self.work = name, checks, work
        _, repl, wiring = board
        self.elf = elf
        self.syms = symbols(elf)
        self.hooks = [s for s in ERROR_SYMS if s in self.syms]
        self.error = None
        for c in checks:
            m = re.match(r"!?hit:(\w+)", c)
            if m:
                if m.group(1) not in self.syms:
                    self.error = "no symbol " + m.group(1)
                self.hooks.append(m.group(1))
            m = re.match(r"var(?:8|16)?:(\w+)=", c)
            if m and m.group(1) not in self.syms:
                self.error = "no symbol " + m.group(1)
        self.pins = sorted({pin_id(m) for c in checks for m in re.findall(r"^(?:edges|level):(P[A-K]\d+)", c)})
        self.uarts = sorted({m for c in checks for m in re.findall(r"^uart:(\w+)~", c)})
        self.logs = {u: os.path.join(work, "%s_%s.log" % (name, u)) for u in self.uarts}
        self.result = os.path.join(work, name + "_pins.txt")
        # extra platform: a recorder on the watched pins (keeping the board's own connections of those pins)
        extra, conns = [], {}
        if self.pins:
            extra.append("pins: Miscellaneous.PinRecorder @ gpioPortA 0")
            for p in self.pins:
                dests = ["pins@%d" % p] + wiring.get(p, [])
                conns.setdefault(port_name(p), []).append("%d -> %s" % (p % 16, " | ".join(dests)))
        for c in checks:
            if c.startswith("repl:"):
                text = c[5:].replace("_", " ")
                m = re.match(r"^(\w+):\s+(.*->.*)$", text)
                if m:
                    conns.setdefault(m.group(1), []).append(m.group(2))
                else:
                    extra += text.split("|")
        for c in checks:
            if c.startswith("sdcard:"):
                # a fresh FAT-formatted card (32 MB) on the SPI multiplexer named after "sdcard:"
                img = os.path.join(work, name + "_sd.img")
                with open(img, "wb") as f:
                    f.truncate(32 << 20)
                subprocess.run(["mkfs.vfat", "-n", "RENODE", img], capture_output=True)
                host, _, mode = c[7:].partition(":")
                extra += ["", "sdcard: SD.SDCard @ %s%s" % (host, "" if mode == "sd" else " 0"),
                          "    imageFile: \"%s\"" % img, "    capacity: 0x2000000"]
                if mode != "sd":
                    extra.append("    spiMode: true")
        for n, items in conns.items():
            extra += ["", n + ":"] + ["    " + i for i in items]
        self.setup = ['mach create "%s"' % name, "machine LoadPlatformDescription @" + os.path.join(ROOT, repl)]
        for c in checks:
            if c.startswith("platform:"):
                self.setup.append("machine LoadPlatformDescription @" + os.path.join(ROOT, c[9:]))
        if extra:
            path = os.path.join(work, name + "_extra.repl")
            open(path, "w").write("\n".join(extra) + "\n")
            self.setup.append("machine LoadPlatformDescription @" + path)
        for u in self.uarts:
            self.setup.append("sysbus.%s CreateFileBackend @%s true" % (u, self.logs[u]))
        self.setup.append("sysbus LoadELF @" + elf)
        # a watchdog/software reset reloads the program
        self.setup += ['macro reset', '"""', "    sysbus LoadELF @" + elf, '"""']
        for s in self.hooks:
            if s not in self.syms:
                continue
            a = self.syms[s] & ~1
            # the instruction count keeps the lines distinct (Renode folds repeated log lines into one)
            msg = "self.InfoLog('HOOK %s %s %%d' %% self.ExecutedInstructions)" % (name, s)
            if s in ERROR_SYMS and s not in [c.split(":", 1)[1] for c in checks if c.startswith("hit:")]:
                # error handlers are endless loops: report the first entry only, with the caller
                msg = ("self.InfoLog('HOOK %s %s %%d lr=0x%%x' %% (self.ExecutedInstructions, "
                       "self.GetRegisterUnsafe(14).RawValue)); self.RemoveHooksAt(0x%x)") % (name, s, a)
            self.setup.append('cpu AddHook 0x%x "%s"' % (a, msg))
        self.setup += [c[4:].replace("_", " ") for c in checks if c.startswith("cmd:")]

    def finish(self):
        lines = ['mach set "%s"' % self.name]
        if self.pins:
            lines.append('sysbus.gpioPortA.pins Dump "%s"' % self.result)
        for c in self.checks:
            m = re.match(r"var(8|16)?:(\w+)=", c)
            if m:
                fn = {"8": "ReadByte", "16": "ReadWord"}.get(m.group(1), "ReadDoubleWord")
                lines.append('python "print(\\"VAR %s %s\\")"' % (self.name, m.group(2)))
                lines.append("sysbus %s 0x%x" % (fn, self.syms[m.group(2)]))
        for i, c in enumerate(self.checks):
            m = re.match(r"mon:(.+?)~", c)
            if m:
                lines += ['python "print(\\"MON %s %d\\")"' % (self.name, i), m.group(1).replace("_", " "),
                          'python "print(\\"MONEND %s %d\\")"' % (self.name, i)]
        return lines

    def evaluate(self, out):
        counts = {s: len(re.findall(r"HOOK %s %s \d+" % (self.name, s), out)) for s in self.hooks}
        edges, levels = {}, {}
        if os.path.exists(self.result):
            for line in open(self.result):
                p = line.split()
                if len(p) >= 3 and p[0].isdigit():
                    edges[int(p[0])] = int(p[1])
                    levels[int(p[0])] = p[2] in ("1", "True", "high")
        values = {}
        for m in re.finditer(r"VAR %s (\w+)\s*\n\s*(?:\(\w+\)\s*)?(0x[0-9A-Fa-f]+)" % self.name, out):
            values[m.group(1)] = int(m.group(2), 16)
        fails = []
        if "error-ok" not in self.checks:
            for s in ERROR_SYMS:
                if counts.get(s):
                    where = ""
                    m = re.search(r"HOOK %s %s \d+ lr=(0x[0-9a-fA-F]+)" % (self.name, s), out)
                    if m:
                        a2l = os.path.join(os.path.dirname(NM), "arm-none-eabi-addr2line")
                        r = subprocess.run([a2l, "-f", "-s", "-e", self.elf, hex((int(m.group(1), 16) & ~1) - 2)],
                                           capture_output=True, text=True).stdout.split()
                        where = " (from %s)" % " ".join(r[:2]) if r else ""
                    fails.append("%s ran%s" % (s, where))

        def cmp(v, op, n):
            return {">=": v >= n, "<=": v <= n, "==": v == n}[op]

        for c in self.checks:
            m = re.match(r"(!?)hit:(\w+)(?:(>=|<=|==)(\d+))?$", c)
            if m:
                n = counts.get(m.group(2), 0)
                if m.group(1):
                    if n:
                        fails.append("%s ran %d times" % (m.group(2), n))
                elif not cmp(n, m.group(3) or ">=", int(m.group(4) or 1)):
                    fails.append("%s ran %d times" % (m.group(2), n))
                continue
            m = re.match(r"edges:(P[A-K]\d+)(>=|<=|==)(\d+)$", c)
            if m:
                n = edges.get(pin_id(m.group(1)), 0)
                if not cmp(n, m.group(2), int(m.group(3))):
                    fails.append("%s has %d edges" % (m.group(1), n))
                continue
            m = re.match(r"level:(P[A-K]\d+)=([01])$", c)
            if m:
                v = levels.get(pin_id(m.group(1)), False)
                if v != (m.group(2) == "1"):
                    fails.append("%s is %d" % (m.group(1), v))
                continue
            m = re.match(r"var(?:8|16)?:(\w+)=(\w+)(?:\.\.(\w+))?$", c)
            if m:
                lo = int(m.group(2), 0)
                hi = int(m.group(3), 0) if m.group(3) else lo
                got = values.get(m.group(1))
                if got is None or not lo <= got <= hi:
                    fails.append("%s = %s, expected %s" % (m.group(1), "?" if got is None else hex(got),
                                                           m.group(2) + (".." + m.group(3) if m.group(3) else "")))
                continue
            m = re.match(r"mon:(.+?)~(.*)$", c)
            if m:
                i = self.checks.index(c)
                seg = re.search(r"MON %s %d\s*\n(.*?)MONEND %s %d" % (self.name, i, self.name, i), out, re.S)
                text = seg.group(1) if seg else ""
                if m.group(2).replace("_", " ") not in text:
                    fails.append("'%s' lacks '%s' (got %r)" % (m.group(1), m.group(2), text[-200:]))
                continue
            m = re.match(r"uart:(\w+)~(.*)$", c)
            if m:
                log = self.logs[m.group(1)]
                text = open(log, errors="replace").read() if os.path.exists(log) else ""
                if m.group(2).replace("_", " ") not in text:
                    fails.append("%s lacks '%s' (got %r)" % (m.group(1), m.group(2), text[-120:]))
        detail = " ".join("%s:%d" % (port_name(p)[-1] + str(p % 16), edges.get(p, 0)) for p in self.pins)
        return fails, detail


def run(board, example, seconds, checks):
    for c in checks:
        if c.startswith("skip:"):
            return None, c[5:].replace("_", " ")
    own_variant = []
    for c in checks:
        if c.startswith("define:"):
            own_variant += ["--define", c[7:]]
        elif c.startswith("undef:"):
            own_variant += ["--undef", c[6:]]
    elf, err = build(board[0], example, own_variant)
    if not elf:
        return False, "build failed:\n" + err
    work = tempfile.mkdtemp(prefix="cube", dir=os.environ.get("TMPDIR"))
    own = [c for c in checks if not c.startswith("b.") and not c.startswith(("pair:", "link:", "define:", "undef:", "xfail:"))]
    machines = [Machine("a", board, elf, [c for c in own if not c.startswith("at:")], work)]
    timed = [("a", c) for c in own if c.startswith("at:")]
    pair = [c[5:] for c in checks if c.startswith("pair:")]
    if pair:
        variant = []
        for p in pair:
            variant += ["--undef", p[1:]] if p[0] == "-" else ["--define", p[1:]]
        elf_b, err = build(board[0], example, variant)
        if not elf_b:
            return False, "build failed (board b):\n" + err
        bchecks = [c[2:] for c in checks if c.startswith("b.")]
        machines.append(Machine("b", board, elf_b, [c for c in bchecks if not c.startswith("at:")], work))
        timed += [("b", c) for c in bchecks if c.startswith("at:")]
    for m in machines:
        if m.error:
            return False, m.error
    lines = []
    for m in machines:
        lines += m.setup
    links = [c[5:] for c in checks if c.startswith("link:")]
    if links:
        for i, u in enumerate(links):
            lines.append('emulation CreateUARTHub "hub%d"' % i)
            for m in machines:
                lines += ['mach set "%s"' % m.name, "connector Connect sysbus.%s hub%d" % (u, i)]
    # timed commands split the run
    t = 0.0
    for name, c in sorted(timed, key=lambda x: float(x[1].split(":")[1])):
        _, when, cmd = c.split(":", 2)
        when = float(when)
        if when > t:
            lines.append('emulation RunFor "%g"' % (when - t))
            t = when
        lines += ['mach set "%s"' % name, cmd.replace("_", " ")]
    lines.append('emulation RunFor "%g"' % (seconds - t))
    for m in machines:
        lines += m.finish()
    lines.append("quit")
    resc = os.path.join(work, "run.resc")
    open(resc, "w").write("\n".join(lines) + "\n")
    renode_root = os.environ.get("RENODE_ROOT_DIR", os.path.join(ROOT, "..", "renode"))
    # Renode's console reader spins on end-of-file (slowing the emulation): its stdin stays open for the run
    feeder = subprocess.Popen(["sleep", "1000000"], stdout=subprocess.PIPE)
    try:
        r = subprocess.run(["dotnet", os.path.join(RENODE, "Renode.dll"), "--disable-gui", "--console", "-e",
                            "include @" + resc], cwd=renode_root, stdin=feeder.stdout, capture_output=True,
                           text=True, errors="replace", timeout=60 + seconds * 40 * len(machines))
        out = r.stdout + r.stderr
    except subprocess.TimeoutExpired as e:
        partial = e.stdout if isinstance(e.stdout, str) else (e.stdout or b"").decode("utf-8", "replace")
        open(os.path.join(work, "renode.log"), "w").write(re.sub(r"\x1b\[[0-9;]*m", "", partial))
        return False, "timeout (%s)" % work
    finally:
        feeder.kill()
        feeder.wait()
    out = re.sub(r"\x1b\[[0-9;]*m", "", out)
    open(os.path.join(work, "renode.log"), "w").write(out)
    # (a Renode started outside its source tree warns that it "Could not find '.renode-root'": not an error)
    bad = re.search(r"There was an error executing command|Could not find (?!'\.renode-root')|No such command", out)
    if bad:
        return False, "monitor error: " + out[bad.start():bad.start() + 600]
    fails, details = [], []
    for m in machines:
        f, d = m.evaluate(out)
        prefix = "" if m.name == "a" else "b: "
        fails += [prefix + x for x in f]
        if d:
            details.append(prefix + d)
    detail = "; ".join(details)
    if fails:
        return False, "; ".join(fails) + ("  [edges %s]" % detail if detail else "") + "  (" + work + ")"
    return True, ("edges " + detail) if detail else ""


def main():
    args = sys.argv[1:]
    jobs = 1
    if args[:1] == ["-j"]:
        jobs = int(args[1])
        args = args[2:]
    spec, filters = args[0], args[1:]
    board = None
    todo = []
    for raw in open(spec):
        line = re.sub(r"(^|\s)#(\s.*)?$", "", raw.rstrip("\n")).strip()  # '# comment', but not ~#
        if not line:
            continue
        if line.startswith("board "):
            p = line.split()
            wiring = {}
            for w in p[3:]:
                pin, dest = w.split("=")
                wiring.setdefault(pin_id(pin), []).append(dest)
            board = (p[1], p[2], wiring)
            continue
        example, secs, *rest = [x.strip() for x in line.split("|")]
        checks = rest[0].split() if rest else []
        tag = board[0] + "/" + example
        if filters and not any(f in tag for f in filters):
            continue
        todo.append((tag, board, example, float(secs), checks))
    passed = failed = skipped = xfailed = 0
    failures = []

    def one(item):
        tag, board, example, secs, checks = item
        try:
            return tag, run(board, example, secs, checks)
        except Exception as e:  # a broken spec line must not stop the others
            return tag, (False, "runner error: %r" % e)

    with ThreadPoolExecutor(jobs) as ex:
        for fut in as_completed([ex.submit(one, item) for item in todo]):
            tag, (ok, msg) = fut.result()
            if ok is None:
                skipped += 1
                print("SKIP %s: %s" % (tag, msg), flush=True)
            elif ok:
                passed += 1
                print("PASS %s %s" % (tag, msg), flush=True)
            elif any(c.startswith("xfail:") for c in dict((t[0], t[4]) for t in todo)[tag]):
                xfailed += 1
                print("XFAIL %s: %s" % (tag, msg), flush=True)
            else:
                failed += 1
                failures.append(tag)
                print("FAIL %s: %s" % (tag, msg), flush=True)
    print("\n%d passed, %d failed, %d known failures, %d skipped" % (passed, failed, xfailed, skipped))
    for f in failures:
        print("  failed: " + f)
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
