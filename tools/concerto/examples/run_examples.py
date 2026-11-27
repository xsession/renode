#!/usr/bin/env python3
"""Build and run controlSUITE F28M35x examples in Renode and check their results.

  CONTROLSUITE_F28M35X=.../f28m35x/v220 C2000_CGT=... GCC_ARM=... RENODE_BIN=... \\
      run_examples.py [spec] [example ...]

Spec lines (default examples.txt): "kind/example | seconds | checks" (# comments). Checks, space separated:
  c28:NAME=V   C28 16-bit variable (C name, from the COFF symbol table; NAME+n: n words further, e.g. a
               struct member) equals V (C literal; V~T: within T);
               c28l: a 32-bit one; != for "differs"; >= for "at least"
  m3:NAME=V    M3 32-bit variable (likewise m3h: 16-bit, m3b: 8-bit)
               NAME may be an address instead (0x...: C28 word address, M3 byte address)
  toggles:N>=K GPIO N changed at least K times (pins RecordPin)
  noestop      the C28 never executed ESTOP0 (the examples' error() trap)
  estop        the C28 reached ESTOP0 (examples that stop there when done)
  estopin:F    the C28 reached ESTOP0, and only in function F (e.g. Example_Done, not Example_Error)
  uart:TEXT    UART0 transmitted TEXT ('_' stands for a space)
  log:TEXT     the Renode log contains TEXT ('_' for spaces; e.g. the USB test host's messages)
  m3loop:F:N   the M3 ends in the N-th tight loop (a while(1) of a nop and a branch back) of function F, e.g.
               an example's "passed" loop; N = -1 is the last loop
Run options in the checks column:
  at:T:CMD     monitor command at time T (s), '_' for spaces
  setup:CMD    monitor command before the run ('_' for spaces)
  define:N=V   extra C28 compiler define (built into its own directory)
  uartin:T:TEXT  type TEXT into UART0 at time T (s), '_' for spaces, followed by a carriage return
  usbhost      a Concerto_USBTestHost ("usbhost") with usb0 attached as its device
  netpeer[:IP] a Concerto_NetTestPeer ("netpeer": DHCP server, ARP, Ping, HttpGet; address IP, default
               192.168.1.1) on a switch with emac0
  usbdevice:K  a USB device K plugged into usb0: keyboard (usb0.usbkbd, Concerto_USBBootKeyboard), mouse
               (usb0.usbmouse, Renode's USBMouse) or pendrive (usb0.usbdisk, the SDCARD_FILES FAT16 image)
  sdcard:SSI:G  an SD card (SPI mode, FAT16 image from fat_image.py with SDCARD_FILES) on SSI n, chip select GPIO G
Builds go to $TMPDIR/concerto_examples. Runs from the Renode root. Exit status 1 on any failure."""
import os
import re
import shutil
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "..", "..", ".."))
sys.path.insert(0, HERE)
import build_example  # noqa: E402
import fat_image  # noqa: E402

# the files on the sd_card example's card
SDCARD_FILES = [("HELLO.TXT", "Hello from the emulated SD card.\r\n"),
                ("DOCS/NOTES.TXT", "FAT16 image written by fat_image.py.\r\n")]

PLATFORM = "platforms/cpus/ti/f28m35h52c1.repl"
OUT = os.path.join(os.environ.get("TMPDIR", "/tmp"), "concerto_examples")


def c28_symbols(out_file):
    nm = os.path.join(os.environ["C2000_CGT"], "bin", "nm2000")
    syms = {}
    for l in subprocess.run([nm, out_file], capture_output=True, text=True).stdout.splitlines():
        p = l.split()
        if len(p) == 3:
            name = p[2][1:] if p[2].startswith("_") else p[2]
            syms.setdefault(name, int(p[0], 16))
    return syms


def m3_symbols(elf):
    syms = {}
    nm = os.path.join(os.environ["GCC_ARM"], "bin", "arm-none-eabi-nm")
    for l in subprocess.run([nm, elf], capture_output=True, text=True).stdout.splitlines():
        p = l.split()
        if len(p) == 3:
            syms[p[2]] = int(p[0], 16)
    return syms


def m3_loops(elf, func):
    """Address ranges of the tight loops (a backward branch over at most 4 bytes) in an M3 function."""
    nm = os.path.join(os.environ["GCC_ARM"], "bin", "arm-none-eabi-objdump")
    text = subprocess.run([nm, "-d", "--disassemble=" + func, elf], capture_output=True, text=True).stdout
    loops = []
    for m in re.finditer(r"^\s*([0-9a-f]+):\s+[0-9a-f ]+\s+b(?:\.n|\.w)?\s+([0-9a-f]+)\b", text, re.M):
        at, to = int(m.group(1), 16), int(m.group(2), 16)
        if 0 <= at - to <= 4:
            loops.append((to, at))
    return loops


def run(example, seconds, checks):
    defines = [c[7:] for c in checks if c.startswith("define:")]
    out = os.path.join(OUT, example.replace("/", "_") + "".join("_" + d.replace("=", "_") for d in defines))
    loads = build_example.build(example, out, defines)
    files = dict(loads)
    c28 = c28_symbols(files["c28"]) if "c28" in files else {}
    m3 = m3_symbols(files["m3"]) if "m3" in files else {}
    tmp = tempfile.mkdtemp(prefix="concerto_ex_")
    uart = os.path.join(tmp, "uart0.txt")
    lines = ['mach create "f28m35"', "machine LoadPlatformDescription @" + PLATFORM]
    lines += build_example.load_commands(loads)
    lines.append("uart0 CreateFileBackend @%s true" % uart)
    reads, pins, timed = [], [], []
    for c in checks:
        if c.startswith("setup:"):
            lines.append(c[6:].replace("_", " "))
        elif c.startswith("at:"):
            _, t, cmd = c.split(":", 2)
            timed.append((float(t), cmd.replace("_", " ")))
        elif c.startswith("uartin:"):
            _, t, text = c.split(":", 2)
            for ch in text.replace("_", " ") + "\r":
                timed.append((float(t), "uart0 WriteChar 0x%02X" % ord(ch)))
        elif c == "usbhost":
            repl = os.path.join(tmp, "usbhost.repl")
            open(repl, "w").write("usbhost: Concerto.Concerto_USBTestHost @ sysbus\n")
            lines.append("machine LoadPlatformDescription @" + repl)
            lines.append("usbhost Attach sysbus.usb0")
        elif c == "netpeer" or c.startswith("netpeer:"):
            repl = os.path.join(tmp, "netpeer.repl")
            address = c.split(":", 1)[1] if ":" in c else None
            open(repl, "w").write("netpeer: Concerto.Concerto_NetTestPeer @ sysbus\n" +
                                  ('    address: "%s"\n' % address if address else ""))
            lines += ['emulation CreateSwitch "switch"', "machine LoadPlatformDescription @" + repl,
                      "connector Connect sysbus.emac0 switch", "connector Connect sysbus.netpeer switch"]
        elif c.startswith("usbdevice:"):
            kind = c.split(":")[1]
            repl = os.path.join(tmp, "usbdevice.repl")
            if kind == "pendrive":
                image = os.path.join(tmp, "usbdisk.img")
                fat_image.make(image, SDCARD_FILES)
                text = 'usbdisk: USB.USBPendrive @ usb0 1\n    imageFile: "%s"\n' % image
            else:
                text = {"keyboard": "usbkbd: Concerto.Concerto_USBBootKeyboard @ usb0 1\n", "mouse": "usbmouse: USB.USBMouse @ usb0 1\n"}[kind]
            open(repl, "w").write(text)
            lines.append("machine LoadPlatformDescription @" + repl)
        elif c.startswith("sdcard:"):
            _, ssi, cs = c.split(":")
            image = os.path.join(tmp, "sdcard.img")
            size = fat_image.make(image, SDCARD_FILES)
            repl = os.path.join(tmp, "sdcard.repl")
            open(repl, "w").write('sdcard: SD.SDCard @ ssi%s 0\n    imageFile: "%s"\n    capacity: 0x%X\n    spiMode: true\n'
                                  % (ssi, image, size))
            lines.append("machine LoadPlatformDescription @" + repl)
            lines.append("ssi%s SetChipSelect pins %s" % (ssi, cs))
        elif c.startswith("toggles:"):
            n = int(re.match(r"toggles:(\d+)", c).group(1))
            pins.append(n)
            lines.append("pins RecordPin %d" % n)
    t = 0.0
    for at, cmd in sorted(timed, key=lambda x: x[0]):     # stable: typed characters keep their order
        if at > t:
            lines.append('emulation RunFor "%.6f"' % (at - t))
            t = at
        lines.append(cmd)
    if seconds > t:
        lines.append('emulation RunFor "%.6f"' % (seconds - t))
    marks = []
    for c in checks:
        m = re.match(r"(c28l?|m3[hb]?):(\w+(?:\+\d+)?)(=|!=|>=)(.+)", c)
        if not m:
            continue
        kind, name, _, _ = m.groups()
        name, _, off = name.partition("+")
        off = int(off or 0)                         # words (C28) or bytes (M3) after the symbol
        if kind.startswith("c28"):
            if not name.startswith("0x") and name not in c28:
                return False, "no C28 symbol " + name
            a = 2 * ((int(name, 16) if name.startswith("0x") else c28[name]) + off)
            cmd = ("sysbus ReadDoubleWord 0x%X c28" if kind == "c28l" else "sysbus ReadWord 0x%X c28") % a
        else:
            if not name.startswith("0x") and name not in m3:
                return False, "no M3 symbol " + name
            op = {"m3": "ReadDoubleWord", "m3h": "ReadWord", "m3b": "ReadByte"}[kind]
            cmd = "sysbus %s 0x%X m3" % (op, (int(name, 16) if name.startswith("0x") else m3[name]) + off)
        marks.append(c)
        lines.append('echo "@@%s"' % c)
        lines.append(cmd)
    if any(c.startswith("m3loop:") for c in checks):
        lines.append('echo "@@m3pc"')
        lines.append("m3 PC")
    for n in pins:
        lines.append('echo "@@edges %d"' % n)
        lines.append("pins PinEdges %d" % n)
    lines.append("quit")
    script = os.path.join(tmp, "run.resc")
    open(script, "w").write("\n".join(lines) + "\n")
    renode = os.environ["RENODE_BIN"]
    try:
        # stdin closed: a script that stops on an error must not leave Renode waiting at its console
        r = subprocess.run([renode, "--disable-xwt", "--console", "-e", "include @" + script], capture_output=True,
                           text=True, cwd=ROOT, timeout=900, stdin=subprocess.DEVNULL)
        log = re.sub(r"\x1b\[[0-9;]*m", "", r.stdout + r.stderr)
    except subprocess.TimeoutExpired:
        return False, "timeout"
    finally:
        text = open(uart, errors="ignore").read() if os.path.exists(uart) else ""
        shutil.rmtree(tmp, ignore_errors=True)
    if "There was an error" in log:
        return False, "monitor error: " + log[log.index("There was an error"):][:300]
    if "No such command or device" in log:
        return False, "monitor error: " + log[log.index("No such command or device"):][:120]
    if os.environ.get("CONCERTO_EX_LOG"):
        open(os.environ["CONCERTO_EX_LOG"], "w").write(log + "\n---- script\n" + "\n".join(lines))
    values, edges, current = {}, {}, None
    for l in log.splitlines():
        l = l.strip().lstrip("\ufeff")
        m = re.match(r"^@@(.+)$", l)
        if m:
            current = m.group(1)
            continue
        if current is None or not l or l.startswith(("[", "(")):
            continue
        if current.startswith("edges "):
            edges[int(current.split()[1])] = len([x for x in l.split() if re.match(r"^[0-9.]+$", x)])
        elif re.match(r"^0x[0-9A-Fa-f]+$", l):
            values[current] = int(l, 16)
        current = None
    failures = []
    for c in checks:
        m = re.match(r"(c28l?|m3[hb]?):(\w+(?:\+\d+)?)(=|!=|>=)(.+)", c)
        if m:
            v = values.get(c)
            want, _, tol = m.group(4).partition("~")
            want, tol = int(want, 0), int(tol or "0", 0)
            if v is not None and m.group(1) in ("c28l", "m3"):
                v = v - (1 << 32) if v & 0x80000000 and want < 0 else v
            ok = v is not None and (abs(v - want) <= tol if m.group(3) == "=" else v != want if m.group(3) == "!=" else v >= want)
            if not ok:
                failures.append("%s (got %s)" % (c, hex(v) if v is not None else "nothing"))
        elif c.startswith("toggles:"):
            n, k = re.match(r"toggles:(\d+)>=(\d+)", c).groups()
            if edges.get(int(n), 0) < int(k):
                failures.append("%s (got %d)" % (c, edges.get(int(n), 0)))
        elif c == "noestop" and "ESTOP0" in log:
            failures.append("ESTOP0 reached: " + re.search(r"ESTOP0 at \S+", log).group(0))
        elif c == "estop" and "ESTOP0" not in log:
            failures.append("ESTOP0 not reached")
        elif c.startswith("estopin:"):
            func = c[8:]
            at = [int(x, 16) for x in re.findall(r"ESTOP0 at (0x[0-9A-Fa-f]+)", log)]
            start = c28.get(func)
            after = min([a for a in c28.values() if start is not None and a > start] or [start or 0])
            # the log names the word after ESTOP0
            bad = [hex(a) for a in at if start is None or not start < a <= after]
            if not at or bad:
                failures.append("%s (ESTOP0 at %s)" % (c, ", ".join(hex(a) for a in at) or "none"))
        elif c.startswith("m3loop:"):
            func, _, n = c[7:].partition(":")
            loops = m3_loops(files["m3"], func)
            pc = values.get("m3pc")
            k = int(n) - 1 if int(n) > 0 else int(n)
            if not -len(loops) <= k < len(loops):
                failures.append("%s (%s has %d loops)" % (c, func, len(loops)))
            elif pc is None or not loops[k][0] <= pc <= loops[k][1]:
                failures.append("%s (PC %s)" % (c, hex(pc) if pc is not None else "unknown"))
        elif c.startswith("log:") and c[4:].replace("_", " ") not in log:
            failures.append("log: no %r" % c[4:].replace("_", " "))
        elif c.startswith("uart:") and c[5:].replace("_", " ") not in text:
            failures.append("uart: wanted %r, got %r" % (c[5:].replace("_", " "), text[-200:]))
    return not failures, "; ".join(failures)


def main():
    args = sys.argv[1:]
    spec = os.path.join(HERE, "examples.txt")
    if args and os.path.isfile(args[0]):
        spec = args.pop(0)
    entries = []
    for line in open(spec):
        line = line.split("#", 1)[0].strip()
        if not line:
            continue
        ex, secs, checks = [x.strip() for x in line.split("|")]
        if args and ex not in args and ex.split("/")[-1] not in args:
            continue
        entries.append((ex, float(secs), checks.split()))
    failed = 0
    for ex, secs, checks in entries:
        try:
            ok, why = run(ex, secs, checks)
        except SystemExit as e:
            ok, why = False, str(e).splitlines()[0] + " ..." if str(e) else "build failed"
        failed += not ok
        print("%-48s %s %s" % (ex, "PASS" if ok else "FAIL", why), flush=True)
    print("%d/%d passed" % (len(entries) - failed, len(entries)))
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
