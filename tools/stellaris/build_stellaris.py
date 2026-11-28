#!/usr/bin/env python3
"""Build a StellarisWare board example with its own Makefile and a newer GNU toolchain.

    build_stellaris.py --sw <StellarisWare> --gcc <gcc with newlib> --out <dir> <example dir | example .c>

TI's makefiles (makedefs) link with ld and the example's linker script, which predates the .ARM.exidx section
newer libgcc objects carry; it then overlaps .data. The wrapper hands make a copy of the script that discards the
unwind tables (only C++ exceptions use them) and copies the resulting .axf to <out>/example.elf.

A single .c (one of examples/peripherals) is built for the part (--part, default LM3S2965) with utils/uartstdio.c,
driverlib and startup_lm3s.c (beside this script: every vector a weak handler named as the examples name theirs),
linked with a board example's linker script (--ld, default boards/ek-lm3s2965/hello/hello.ld).
"""
import argparse
import glob
import os
import re
import shutil
import subprocess
import sys


def patched_script(path, out):
    text = open(path).read().rstrip()
    index = text.rfind("}")
    target = os.path.join(out, os.path.basename(path))
    open(target, "w").write(text[:index] + "    /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) }\n" + text[index:] + "\n")
    return target


def build_single(a, source, out, env):
    gcc = os.path.join(a.gcc, "bin", "arm-none-eabi-gcc")
    here = os.path.dirname(os.path.abspath(__file__))
    cflags = ["-mthumb", "-mcpu=cortex-m3", "-Os", "-g", "-ffunction-sections", "-fdata-sections", "-std=c99", "-Wall",
              "-DPART_" + a.part, "-Dgcc", "-I" + a.sw]
    # the examples configure pins with GPIOPinConfigure(GPIO_Pxn_...), the pin multiplexer of later classes; a part
    # without one has no such macros: they become 0 (a write of 0 to GPIOPCTL)
    compat = os.path.join(out, "pinmux_compat.h")
    names = sorted(set(re.findall(r"\bGPIO_P[A-Z][0-7]_\w+", open(source).read())))
    open(compat, "w").write("#include \"driverlib/pin_map.h\"\n" + "".join(
        "#ifndef %s\n#define %s 0\n#endif\n" % (n, n) for n in names))
    cflags += ["-include", "inc/hw_types.h", "-include", compat]
    objects = []
    # the utils modules the example includes (uartstdio, softi2c, softssi ...)
    utils = [os.path.join(a.sw, "utils", m + ".c") for m in re.findall(r'#include\s+"utils/(\w+)\.h"', open(source).read())]
    utils = [u for u in utils if os.path.exists(u)]
    for c in [source] + utils + [os.path.join(here, "startup_lm3s.c")]:
        obj = os.path.join(out, os.path.basename(c) + ".o")
        r = subprocess.run([gcc] + cflags + ["-c", c, "-o", obj], env=env, capture_output=True, text=True)
        if r.returncode != 0:
            sys.exit(r.stdout + r.stderr)
        objects.append(obj)
    elf = os.path.join(out, "example.elf")
    script = patched_script(os.path.join(a.sw, a.ld), out)
    r = subprocess.run([gcc, "-mthumb", "-mcpu=cortex-m3", "-nostartfiles", "-Wl,--gc-sections", "-T", script] + objects
                       + [os.path.join(a.sw, "driverlib", "gcc-cm3", "libdriver-cm3.a"), "--specs=nano.specs",
                          "--specs=nosys.specs", "-o", elf], env=env, capture_output=True, text=True)
    if r.returncode != 0:
        sys.exit(r.stdout + r.stderr)
    print(elf)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--sw", required=True)
    ap.add_argument("--gcc", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--part", default="LM3S2965")
    ap.add_argument("--ld", default="boards/ek-lm3s2965/hello/hello.ld")
    ap.add_argument("example")
    a = ap.parse_args()
    example = os.path.abspath(a.example)
    name = os.path.basename(example)
    out = os.path.abspath(a.out)
    os.makedirs(out, exist_ok=True)
    env = dict(os.environ, PATH=os.path.join(a.gcc, "bin") + os.pathsep + os.environ.get("PATH", ""))
    for library in ("driverlib", "grlib", "utils"):
        path = os.path.join(a.sw, library)
        if os.path.exists(os.path.join(path, "Makefile")):
            r = subprocess.run(["make", "-s", "-C", path, "PREFIX=arm-none-eabi"], env=env, capture_output=True, text=True)
            if r.returncode != 0:
                sys.exit(r.stdout[-1500:] + r.stderr[-1500:])
    if example.endswith(".c"):
        return build_single(a, example, out, env)
    makefile = open(os.path.join(example, "Makefile")).read()
    overrides = []
    for variable, script in re.findall(r"^(SCATTERgcc_[\w.-]+)=(\S+)", makefile, re.M):
        text = open(os.path.join(example, script)).read()
        patched = text.rstrip()
        # discard the unwind tables inside SECTIONS (its closing brace is the script's last one)
        index = patched.rfind("}")
        patched = patched[:index] + "    /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) }\n" + patched[index:] + "\n"
        target = os.path.join(out, os.path.basename(script))
        open(target, "w").write(patched)
        overrides.append("%s=%s" % (variable, target))
    r = subprocess.run(["make", "-C", example, "PREFIX=arm-none-eabi"] + overrides, env=env, capture_output=True, text=True)
    if r.returncode != 0:
        sys.exit((r.stdout + r.stderr)[-2500:])
    axf = sorted(glob.glob(os.path.join(example, "gcc", "*.axf")), key=os.path.getmtime)
    if not axf:
        sys.exit("no .axf built")
    shutil.copy(axf[-1], os.path.join(out, "example.elf"))
    print(os.path.join(out, "example.elf"))


if __name__ == "__main__":
    main()
