#!/usr/bin/env python3
"""Build one STM32Cube example with GCC the way its SW4STM32 / STM32CubeIDE project does.

    build_example.py <Cube root> <board dir> <Examples/...|Applications/...> <out dir> [--gcc DIR]

The Eclipse project (.project / .cproject) gives the linked sources (PARENT-n-PROJECT_LOC/...), the include
paths, the defined symbols, the optimisation level and the libraries; the linker script and the start-up file
come from the same folder. Objects are cached per source file and full command line. Prints the ELF path.
"""
import argparse
import hashlib
import os
import re
import subprocess
import sys
import xml.etree.ElementTree as ET
from concurrent.futures import ThreadPoolExecutor

CPU = {
    "stm32f0": ["-mcpu=cortex-m0", "-mfloat-abi=soft"],
    "stm32f1": ["-mcpu=cortex-m3", "-mfloat-abi=soft"],
    "stm32f3": ["-mcpu=cortex-m4", "-mfpu=fpv4-sp-d16", "-mfloat-abi=hard"],
    "stm32g0": ["-mcpu=cortex-m0plus", "-mfloat-abi=soft"],
    "stm32f4": ["-mcpu=cortex-m4", "-mfpu=fpv4-sp-d16", "-mfloat-abi=hard"],
    "stm32l0": ["-mcpu=cortex-m0plus", "-mfloat-abi=soft"],
    "stm32l1": ["-mcpu=cortex-m3", "-mfloat-abi=soft"],
    "stm32l4": ["-mcpu=cortex-m4", "-mfpu=fpv4-sp-d16", "-mfloat-abi=hard"],
    "stm32u5": ["-mcpu=cortex-m33", "-mfpu=fpv5-sp-d16", "-mfloat-abi=hard"],
}


def resolve(loc, projdir):
    # STM32CubeIDE writes "${PARENT-1-PROJECT_LOC}/..." URL-encoded as "$%7BPARENT-1-PROJECT_LOC%7D/..."
    loc = loc.replace("$%7B", "").replace("%7D", "").replace("${", "").replace("}", "")
    m = re.match(r"PARENT-(\d+)-PROJECT_LOC/(.*)", loc)
    if m:
        base = projdir
        for _ in range(int(m.group(1))):
            base = os.path.dirname(base)
        return os.path.join(base, m.group(2))
    if loc.startswith("PROJECT_LOC/"):
        return os.path.join(projdir, loc[len("PROJECT_LOC/"):])
    return loc


def find_project(exdir):
    for ide in ("SW4STM32", "STM32CubeIDE"):
        root = os.path.join(exdir, ide)
        for dp, _, fs in sorted(os.walk(root)):
            if ".project" in fs and ".cproject" in fs:
                return dp
    return None


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("cube")
    ap.add_argument("board")
    ap.add_argument("example")
    ap.add_argument("out")
    ap.add_argument("--gcc", default=os.environ.get("GCC_ARM", ""))
    ap.add_argument("--undef", action="append", default=[],
                    help="build a variant without the example's own '#define SYM' (e.g. the second board of a "
                         "TwoBoards example: --undef MASTER_BOARD)")
    ap.add_argument("--define", action="append", default=[], help="extra -D for the variant")
    a = ap.parse_args()
    cc = os.path.join(a.gcc, "bin", "arm-none-eabi-gcc") if a.gcc else "arm-none-eabi-gcc"
    exdir = os.path.join(a.cube, "Projects", a.board, a.example)
    proj = find_project(exdir)
    if not proj:
        sys.exit("no SW4STM32/STM32CubeIDE project in " + exdir)
    out = os.path.join(a.out, a.board, a.example.replace("/", "_") +
                       "".join("_no_" + u for u in a.undef) + "".join("_" + re.sub(r"\W", "_", d) for d in a.define))
    cache = os.path.join(a.out, "objcache")
    os.makedirs(out, exist_ok=True)
    os.makedirs(cache, exist_ok=True)

    # sources: linked resources and files inside the project folder tree
    srcs = []
    for loc in ET.parse(os.path.join(proj, ".project")).getroot().iter():
        if loc.tag in ("location", "locationURI") and loc.text:
            p = resolve(loc.text.strip(), proj)
            if os.path.isfile(p) and p.endswith((".c", ".s", ".S")):
                srcs.append(os.path.normpath(p))
    for dp, _, fs in os.walk(os.path.dirname(proj) if os.path.basename(os.path.dirname(proj)) in ("SW4STM32",) else proj):
        for f in fs:
            if f.endswith((".s", ".S")) and f.startswith("startup_"):
                srcs.append(os.path.normpath(os.path.join(dp, f)))
    # STM32CubeIDE keeps Core/Startup inside the example
    for dp, _, fs in os.walk(exdir):
        if "STM32CubeIDE" in dp and ("Startup" in dp or "Application" in dp):
            for f in fs:
                if f.endswith((".s", ".S")):
                    srcs.append(os.path.normpath(os.path.join(dp, f)))
    srcs = list(dict.fromkeys(srcs))

    # options of the first (Debug) configuration
    croot = ET.parse(os.path.join(proj, ".cproject")).getroot()
    cfg = next(croot.iter("configuration"), None)
    incs, defs, libs, libpaths = [], [], [], []
    opt = "-Os"
    builddir = os.path.join(proj, "Debug")
    for o in cfg.iter("option"):
        vt = o.get("valueType", "")
        sc = (o.get("superClass") or "") + (o.get("id") or "")
        vals = [v.get("value") for v in o.findall("listOptionValue")]
        if vt == "includePath" and "compiler" in sc.lower():
            incs += vals
        elif vt == "definedSymbols" and "compiler" in sc:
            defs += vals
        elif vt == "libs":
            libs += vals
        elif vt == "libPaths":
            libpaths += vals
        if "optimization.level" in sc and "c.compiler" in sc:
            v = o.get("value") or ""
            opt = {"none": "-O0", "size": "-Os", "more": "-O2", "most": "-O3", "optimize": "-O1",
                   "speed": "-O3", "debug": "-Og"}.get(v.split(".")[-1], "-Os")

    def path(p):
        p = p.replace('"', "").replace("${ProjDirPath}", proj).replace("${workspace_loc:/${ProjName}/", proj + "/").rstrip("}")
        return os.path.normpath(p if os.path.isabs(p) else os.path.join(builddir, p))

    incs = list(dict.fromkeys(path(i) for i in incs))
    defs = list(dict.fromkeys(defs))
    ld = next((os.path.join(dp, f) for dp, _, fs in os.walk(os.path.dirname(proj)) for f in sorted(fs)
               if f.endswith("FLASH.ld") or f.endswith("_flash.ld")), None)
    if not ld:
        ld = next((os.path.join(dp, f) for dp, _, fs in os.walk(os.path.dirname(proj)) for f in sorted(fs)
                   if f.endswith(".ld")), None)
    dev = next((os.path.basename(s)[len("startup_"):-2].lower() for s in srcs if os.path.basename(s).startswith("startup_")), "")
    cpu = CPU.get(dev[:7])
    if not cpu or not ld:
        sys.exit("cannot tell the device (%s) or linker script (%s)" % (dev, ld))
    if a.undef:
        # patched copies of the example's own files that define one of the symbols
        vdir = os.path.join(out, "variant")
        os.makedirs(vdir, exist_ok=True)
        pat = re.compile(r"^\s*#\s*define\s+(%s)\b.*$" % "|".join(map(re.escape, a.undef)), re.M)

        def patched(f):
            text = open(f, errors="replace").read()
            if not pat.search(text):
                return None
            dst = os.path.join(vdir, os.path.basename(f))
            open(dst, "w").write(pat.sub(r"/* \1 undefined by build_example.py */", text))
            return dst
        srcs = [patched(f) or f if os.path.abspath(f).startswith(os.path.abspath(exdir)) else f for f in srcs]
        for dp, _, fs in os.walk(exdir):
            for f in fs:
                if f.endswith(".h"):
                    patched(os.path.join(dp, f))
        incs.insert(0, vdir)
    defs += a.define
    flags = cpu + ["-mthumb", opt, "-g", "-std=gnu11", "-ffunction-sections", "-fdata-sections", "-w",
             # keep Error_Handler() and friends as functions the runner can hook
             "-fno-inline-functions-called-once", "-fno-inline-small-functions"] + \
        ["-D" + d for d in defs] + ["-I" + i for i in incs]

    def compile_one(src):
        cmd = [cc] + flags + ["-c", src]
        key = hashlib.md5((" ".join(cmd) + str(os.path.getmtime(src))).encode()).hexdigest()[:16]
        obj = os.path.join(cache, os.path.basename(src) + "." + key + ".o")
        if not os.path.exists(obj):
            r = subprocess.run(cmd + ["-o", obj + ".tmp"], capture_output=True, text=True)
            if r.returncode:
                return None, r.stderr
            os.replace(obj + ".tmp", obj)
        return obj, ""

    with ThreadPoolExecutor(8) as ex:
        res = list(ex.map(compile_one, srcs))
    errs = [e for o, e in res if o is None]
    if errs:
        sys.stderr.write("\n".join(errs)[-3000:])
        sys.exit(1)
    objs = [o for o, _ in res]
    lib_args = ["-L" + path(p) for p in libpaths] + ["-l" + l.replace('"', "") for l in libs]
    elf = os.path.join(out, "example.elf")
    cmd = [cc] + cpu + ["-mthumb", "-T" + ld, "-Wl,--gc-sections", "--specs=nano.specs", "--specs=nosys.specs",
                        "-Wl,-Map," + os.path.join(out, "example.map")] + objs + lib_args + ["-lc", "-lm", "-lgcc", "-o", elf]
    r = subprocess.run(cmd, capture_output=True, text=True)
    if r.returncode:
        sys.stderr.write(r.stderr[-3000:])
        sys.exit(1)
    print(elf)


if __name__ == "__main__":
    main()
