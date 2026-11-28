#!/usr/bin/env python3
"""Build an Atmel Software Framework 3 (ASF3) example from its gcc/config.mk with plain GCC (no make).

    build_asf.py --asf <xdk-asf-3.52.0> --gcc <gcc with newlib> --out <dir> <example gcc dir> [--part samd10d14am]

What ASF's Makefile.sam.in does: CSRCS/ASSRCS/INC_PATH relative to the ASF root, CPPFLAGS, -mcpu=$(ARCH) -mthumb
-D__$(PART)__, -std=gnu99 -ffunction-sections -fdata-sections -Dprintf=iprintf, link with --specs=nano.specs
--gc-sections -T $(LINKER_SCRIPT_FLASH), LIB_PATH/LIBS.

--part retargets a project to another part of the same family (a SAMD11 Xplained Pro example built for a SAMD10:
the CMSIS device files, linker script and part define change; the board, pins and conf files stay).
"""
import argparse
import hashlib
import os
import re
import subprocess
import sys


def parse_config(path):
    text = open(path).read().replace("\\\n", " ")
    variables = {}
    for line in text.splitlines():
        line = line.split("#", 1)[0]
        m = re.match(r"\s*([A-Za-z_][A-Za-z0-9_]*)\s*(\+?)=\s*(.*)$", line)
        if m:
            name, append, value = m.group(1), m.group(2), m.group(3).strip()
            if append and name in variables:
                variables[name] += " " + value
            else:
                variables[name] = value
    return variables


def retarget(value, old, new):
    """samd11d14am -> samd10d14am in paths and defines (cmsis/samd11 -> cmsis/samd10, __SAMD11D14AM__ ...)."""
    family_old, family_new = old[:6], new[:6]
    value = value.replace(old, new).replace(old.upper(), new.upper())
    value = value.replace("cmsis/%s/" % family_old, "cmsis/%s/" % family_new).replace("cmsis/%s " % family_old, "cmsis/%s " % family_new)
    value = re.sub(r"cmsis/%s$" % family_old, "cmsis/%s" % family_new, value)
    value = value.replace("startup_%s" % family_old, "startup_%s" % family_new).replace("system_%s" % family_old, "system_%s" % family_new)
    value = value.replace("linker_scripts/%s/" % family_old, "linker_scripts/%s/" % family_new)
    return value


def run(cmd):
    r = subprocess.run(cmd, capture_output=True, text=True)
    if r.returncode != 0:
        sys.stderr.write(" ".join(cmd)[:600] + " ...\n" + r.stdout + r.stderr)
        sys.exit(1)
    return r


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--asf", required=True)
    ap.add_argument("--gcc", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--part", help="build for this part instead (e.g. samd10d14am)")
    ap.add_argument("-D", dest="defines", action="append", default=[])
    ap.add_argument("--source", action="append", default=[], metavar="NAME=PATH",
                    help="build PATH in place of the project's source file NAME (a test program on an example's project)")
    ap.add_argument("--swap-define", action="append", default=[], metavar="HEADER:OLD:NEW",
                    help="build with a copy of HEADER (under the ASF root) whose '#define OLD' reads '#define NEW' "
                         "(selects a variant of an example, e.g. a TCC_MODE_* of tcc_features_example)")
    ap.add_argument("project", help="the example's gcc directory (with config.mk)")
    a = ap.parse_args()

    project = os.path.abspath(a.project)
    v = parse_config(os.path.join(project, "config.mk"))
    if a.part and a.part != v["PART"]:
        old = v["PART"]
        for key in list(v):
            v[key] = retarget(v[key], old, a.part)
        v["PART"] = a.part
    root = os.path.abspath(a.asf)

    def paths(name):
        return [os.path.join(root, p) for p in v.get(name, "").split()]

    cppflags = re.findall(r"-D\s*(\S+)", v.get("CPPFLAGS", ""))
    cpu = ["-mcpu=" + v.get("ARCH", "cortex-m0plus"), "-mthumb", "-D__%s__" % v["PART"].upper()]
    cflags = cpu + [v.get("OPTIMIZATION", "-O1"), "-g", "-std=gnu99", "-fno-strict-aliasing", "-ffunction-sections",
                    "-fdata-sections", "-Dprintf=iprintf", "-Wall"] + v.get("CFLAGS", "").split()
    cflags += ["-D" + d for d in cppflags + a.defines]
    # the project's own gcc directory (asf.h, conf files) comes first, as in ASF; patched headers before it
    includes = ["-I" + project] + ["-I" + p for p in paths("INC_PATH")]
    if a.swap_define:
        patched = os.path.join(os.path.abspath(a.out), "patched")
        os.makedirs(patched, exist_ok=True)
        for item in a.swap_define:
            header, old, new = item.split(":")
            text = open(os.path.join(root, header)).read()
            text, n = re.subn(r"^(\s*#\s*define\s+)%s\b" % re.escape(old), r"\g<1>" + new, text, flags=re.M)
            if n == 0:
                sys.exit("no '#define %s' in %s" % (old, header))
            open(os.path.join(patched, os.path.basename(header)), "w").write(text)
        includes = ["-I" + patched] + includes
    gcc = os.path.join(a.gcc, "bin", "arm-none-eabi-gcc")
    out = os.path.abspath(a.out)
    os.makedirs(out, exist_ok=True)
    cache = os.path.join(os.path.dirname(out), "asf_objects")
    os.makedirs(cache, exist_ok=True)
    objects = []
    sources = paths("CSRCS") + paths("ASSRCS")
    for replacement in a.source:
        name, path = replacement.split("=", 1)
        sources = [os.path.abspath(path) if os.path.basename(src) == name else src for src in sources]
        includes.insert(0, "-I" + os.path.dirname(os.path.abspath(path)))
    for src in sources:
        if not os.path.exists(src):
            sys.exit("missing source " + src)
        cmd = [gcc] + cflags + (["-x", "assembler-with-cpp"] if src.endswith((".S", ".s")) else []) + includes + ["-c"]
        key = hashlib.sha1((src + "\0" + " ".join(cmd) + str(os.path.getmtime(src))).encode()).hexdigest()[:16]
        obj = os.path.join(cache, os.path.basename(src) + "." + key + ".o")
        if not os.path.exists(obj):
            run(cmd + [src, "-o", obj])
        objects.append(obj)
    elf = os.path.join(out, "example.elf")
    script = os.path.join(root, v["LINKER_SCRIPT_FLASH"])
    libs = ["-L" + p for p in paths("LIB_PATH")] + ["-l" + l for l in v.get("LIBS", "").split()]
    run([gcc] + cpu + ["--specs=nano.specs", "-Wl,--gc-sections", "-Wl,--entry=Reset_Handler", "-Wl,-T", script]
        + objects + ["-o", elf, "-Wl,-Map=" + os.path.join(out, "example.map")] + v.get("LDFLAGS", "").split()
        + libs + ["-Wl,--start-group", "-lm", "-lc", "-lgcc", "-lnosys", "-Wl,--end-group"])
    size = run([os.path.join(a.gcc, "bin", "arm-none-eabi-size"), elf]).stdout.splitlines()[-1].split()
    print("%s: text %s, data %s, bss %s" % (elf, size[0], size[1], size[2]))


if __name__ == "__main__":
    main()
