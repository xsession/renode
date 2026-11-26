#!/usr/bin/env python3
"""Build a controlSUITE F28M35x example (device_support/f28m35x/<version>) for the Renode Concerto platform.

  CONTROLSUITE_F28M35X=.../device_support/f28m35x/v220 C2000_CGT=... GCC_ARM=... \\
      build_example.py <kind/example> [out dir]

<kind/example> is Control/<name> (C28 project + the setup_m3 M3 project), Master/<name> (M3 only) or
Dual/<name> (M3 and C28 projects). The CCS projects are read for their linked sources, defines and
include paths:
- C28: TI cl2000, the "RAM" configuration and its TI linker command files, unchanged.
- M3: the projects target TI's ARM compiler, so the sources are built with GNU Arm from a ported copy:
  "#pragma DATA_SECTION / CODE_SECTION / DATA_ALIGN" become GCC attributes, driverlib's cpu.c and
  SysCtlDelay (TI inline assembly) are replaced (port/), and port/m3_flash.ld mirrors TI's FLASH command
  file (entry at 0x00200030, vectors at 0x00200200, IPC buffers in the message RAMs). The M3 uses the
  defines of its "RAM-Standalone" configuration where there is one (setup_m3 and the Dual examples: it
  boots the C28 from RAM over IPC, as on a board without a debugger), else "RAM".
Prints the Renode load commands. Nothing in the controlSUITE tree is modified. Existing outputs are reused
unless CONCERTO_REBUILD is set.
"""
import html
import os
import re
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))


def env(name):
    v = os.environ.get(name)
    if not v:
        raise SystemExit("set " + name)
    return v


def project(ccs_dir, config_names):
    """Linked sources and the option values of the first configuration found in config_names."""
    root = env("CONTROLSUITE_F28M35X")
    proj = open(os.path.join(ccs_dir, ".project"), errors="ignore").read()
    files = []
    for uri in re.findall(r"<locationURI>([^<]*)</locationURI>", proj) + re.findall(r"<location>([^<]*)</location>", proj):
        uri = re.sub(r"^(PARENT-\d+-PROJECT_LOC|INSTALLROOT_F28M35X_V\d+)", lambda m: m.group(1), uri)
        if uri.startswith("INSTALLROOT_F28M35X"):
            files.append(os.path.join(root, uri.split("/", 1)[1]))
        elif uri.startswith("PARENT-"):
            n = int(uri.split("-")[1])
            base = ccs_dir
            for _ in range(n):
                base = os.path.dirname(base)
            files.append(os.path.join(base, uri.split("/", 1)[1]))
        elif uri.startswith("PROJECT_LOC"):
            files.append(os.path.join(ccs_dir, uri.split("/", 1)[1]))
        elif os.path.isabs(uri):
            files.append(uri)
    # sources that sit in the parent directory without being linked
    parent = os.path.dirname(ccs_dir)
    for f in sorted(os.listdir(parent)):
        p = os.path.join(parent, f)
        if f.endswith((".c", ".asm", ".cmd")) and p not in files and os.path.isfile(p):
            files.append(p)
    cproj = open(os.path.join(ccs_dir, ".cproject"), errors="ignore").read()
    configs = {}
    for c in re.findall(r"<cconfiguration.*?</cconfiguration>", cproj, re.S):
        name = re.search(r'<configuration [^>]*name="([^"]*)"', c).group(1)
        opts = []
        for m in re.finditer(r'<option\b([^>]*?)(/>|>(.*?)</option>)', c, re.S):
            attrs = m.group(1)
            sc = re.search(r'superClass="([^"]*)"', attrs)
            if not sc:
                continue
            if m.group(3) is not None:
                for v in re.findall(r'<listOptionValue[^>]*value="([^"]*)"', m.group(3)):
                    opts.append((sc.group(1), html.unescape(v)))
            else:
                v = re.search(r'value="([^"]*)"', attrs)
                if v:
                    opts.append((sc.group(1), html.unescape(v.group(1))))
        configs[name] = opts
    for n in config_names:
        if n in configs:
            return files, configs[n], n
    raise SystemExit("no configuration %s in %s (has %s)" % (config_names, ccs_dir, list(configs)))


def expand(v):
    root = env("CONTROLSUITE_F28M35X")
    v = v.strip('"').replace("${INSTALLROOT_F28M35X_V220}", root)
    v = re.sub(r"\$\{INSTALLROOT_F28M35X_V\d+\}", root, v)
    # other controlSUITE packages: <controlSUITE>/libs/math/IQmath/v160 for INSTALLROOT_IQMATH_v160
    cs = os.path.abspath(os.path.join(root, "..", "..", ".."))
    v = re.sub(r"\$\{INSTALLROOT_IQMATH_v(\d+)\}", lambda m: os.path.join(cs, "libs/math/IQmath/v" + m.group(1)), v)
    return v.replace("${CG_TOOL_ROOT}", env("C2000_CGT"))



def build_c28(ccs_dir, out, extra_defines=()):
    files, opts, cfg = project(ccs_dir, ["RAM", "Debug"])
    cgt = env("C2000_CGT")
    os.makedirs(out, exist_ok=True)
    defs = [v.strip('"') for k, v in opts if k.endswith(".DEFINE")] + list(extra_defines)
    incs = [expand(v) for k, v in opts if k.endswith("INCLUDE_PATH")]
    cmds = [expand(v) for k, v in opts if k.endswith("LIBRARY") and expand(v).endswith(".cmd")]
    libs = [expand(v).strip('"') for k, v in opts if k.endswith("LIBRARY") and not expand(v).endswith(".cmd")]
    srcs = [f for f in files if f.endswith((".c", ".asm"))]
    linked_libs = [f for f in files if f.endswith(".lib")]        # linked prebuilt libraries (SFO, F021)
    cmds += [f for f in files if f.endswith(".cmd") and f not in cmds and "_FLASH" not in os.path.basename(f)]
    if not any("generic_C28_RAM" in c or "RAM" in os.path.basename(c) for c in cmds):
        cmds.append(os.path.join(env("CONTROLSUITE_F28M35X"), "F28M35x_common/cmd/F28M35x_generic_C28_RAM.cmd"))
    name = os.path.basename(os.path.dirname(os.path.dirname(ccs_dir.rstrip("/")))) + "_c28"
    elf = os.path.join(out, name + ".out")
    if _cached(elf):
        return elf
    libs = [l for l in libs if "fast_supplement" not in l]     # FPUfastRTS is not part of device_support
    # IQmath.lib is built for the C2800 ISA: link it as TI's 15.12 build did, with cgt 22.6's ISA-mismatch
    # diagnostic (16008) downgraded to a warning
    cmd = [os.path.join(cgt, "bin/cl2000"), "-v28", "-ml", "-mt", "--float_support=fpu32", "-O1", "-q",
           "--diag_suppress=10063,225,10068,169,173,1463", "--diag_warning=16008", "--display_error_number",
           "-I" + os.path.join(cgt, "include")] + ["-I" + i for i in incs] + ["--define=" + d for d in defs] + \
          ["--obj_directory=" + out] + srcs + \
          ["-z", "--stack_size=0x100", "--warn_sections", "-i" + os.path.join(cgt, "lib"), "--reread_libs"] + \
          ["-i" + expand(v) for k, v in opts if k.endswith("SEARCH_PATH") and "FPU_FASTRTS" not in v] + [
           "--entry_point=code_start", "--output_file=" + elf, "--map_file=" + os.path.join(out, name + ".map")] + cmds + linked_libs + \
          ["-l" + l for l in libs or ["rts2800_fpu32.lib"]]
    r = subprocess.run(cmd, capture_output=True, text=True, cwd=out)
    if r.returncode:
        errors = [l for l in (r.stdout + r.stderr).splitlines() if "error" in l]
        raise SystemExit("C28 build failed (%s):\n%s" % (cfg, "\n".join(errors[:20]) or r.stdout[-3000:] + r.stderr[-3000:]))
    return elf


PRAGMA = re.compile(r'^\s*#\s*pragma\s+(DATA_SECTION|CODE_SECTION|DATA_ALIGN)\s*\(\s*(\w+)\s*,\s*([^)]*?)\s*\)\s*;?\s*$')


def port_source(src, dst):
    """Copy a TI-ARM source for GCC: each section/alignment pragma becomes an attribute on the first file-scope
    line (column 0) that declares its symbol, before or after the pragma (TI accepts both)."""
    lines = open(src, errors="ignore").read().split("\n")
    pending = {}                                    # symbol -> attributes
    for i, line in enumerate(lines):
        m = PRAGMA.match(line)
        if m:
            kind, sym, arg = m.groups()
            attr = "aligned(%s)" % arg if kind == "DATA_ALIGN" else "section(%s)" % arg
            pending.setdefault(sym, []).append(attr)
            lines[i] = ""
    for sym, attrs in pending.items():
        decl = re.compile(r"\b%s\s*(\[|=|;|\(|\))" % re.escape(sym))
        for i, line in enumerate(lines):
            if not line or line[0] in " \t#/*" or not decl.search(line):
                continue
            lines[i] = "__attribute__((%s)) %s" % (", ".join(attrs), line)
            break
    text = "\n".join(lines)
    base = os.path.basename(src)
    text = text.replace('#include "driverlib/cpu.c"', '/* driverlib/cpu.c: port/ti_gcc_port.c */')
    # TI assembler syntax in inline asm: "$" is the current location ("B $": branch to self)
    text = re.sub(r'(__asm\s*\(\s*"\s*B\s+)\$(\s*")', r'\1.\2', text)
    if base == "sysctl.c":
        # TI-syntax SysCtlDelay: provided by port/ti_gcc_port.c
        text = re.sub(r'__asm\("\s*\.sect \\"\.text:SysCtlDelay\\".*?\);', "", text, flags=re.S)
    open(dst, "w").write(text)


def build_m3(ccs_dir, out, configs=("RAM-Standalone", "RAM", "Debug")):
    root = env("CONTROLSUITE_F28M35X")
    gcc = os.path.join(env("GCC_ARM"), "bin", "arm-none-eabi-gcc")
    files, opts, cfg = project(ccs_dir, list(configs))
    name = os.path.basename(os.path.dirname(os.path.dirname(ccs_dir.rstrip("/"))))
    if name == "F28M35x_examples_Control":
        name = "setup_m3"
    work = os.path.join(out, "m3src")
    os.makedirs(work, exist_ok=True)
    defs = [v.strip('"') for k, v in opts if k.endswith(".DEFINE") and v.strip('"') != "ccs"] + ["gcc", "PART_F28M35H52C1"]
    incs = [expand(v) for k, v in opts if k.endswith("INCLUDE_PATH") and "CG_TOOL_ROOT" not in v]
    srcs = [f for f in files if f.endswith(".c")]
    # driverlib (the projects link TI's prebuilt driverlib.lib)
    if any(f.endswith("driverlib.lib") for f in files) or True:
        for f in sorted(os.listdir(os.path.join(root, "MWare/driverlib"))):
            if f.endswith(".c") and f != "cpu.c":
                srcs.append(os.path.join(root, "MWare/driverlib", f))
    if any(f.endswith("usblib.lib") for f in files):
        for f in sorted(os.listdir(os.path.join(root, "MWare/usblib"))):
            if f.endswith(".c"):
                srcs.append(os.path.join(root, "MWare/usblib", f))
    ported = []
    seen = set()
    for s in srcs:
        real = os.path.realpath(s)
        if real in seen:
            continue
        seen.add(real)
        # driverlib and the example may both have e.g. watchdog.c: keep both under distinct names
        prefix = "dl_" if os.sep + "driverlib" + os.sep in real else ("ul_" if os.sep + "usblib" + os.sep in real else "")
        d = os.path.join(work, prefix + os.path.basename(s))
        port_source(s, d)
        ported.append(d)
    elf = os.path.join(out, name + "_m3.elf")
    if _cached(elf):
        return elf
    cmd = [gcc, "-mcpu=cortex-m3", "-mthumb", "-O1", "-g", "-ffunction-sections", "-fdata-sections",
           "-Wno-implicit-function-declaration", "-Wno-int-conversion", "-Wno-incompatible-pointer-types",
           "-include", os.path.join(HERE, "port", "ti_gcc_port.h"), "-I" + os.path.join(root, "MWare"),
           "-I" + os.path.dirname(os.path.dirname(ccs_dir.rstrip("/")))] + ["-I" + i for i in incs] + \
          ["-D" + d for d in defs] + ported + [os.path.join(HERE, "port", "ti_gcc_port.c"),
          "-T", os.path.join(HERE, "port", "m3_flash.ld"), "-nostartfiles", "-Wl,--gc-sections",
          "-Wl,-Map=" + os.path.join(out, name + "_m3.map"), "-o", elf, "-lc", "-lm", "-lnosys"]
    r = subprocess.run(cmd, capture_output=True, text=True)
    if r.returncode:
        errors = [l for l in (r.stdout + r.stderr).splitlines() if "error" in l.lower() or "undefined reference" in l]
        raise SystemExit("M3 build failed (%s):\n%s" % (cfg, "\n".join(errors[:20]) or r.stderr[-4000:]))
    return elf


ROM_TABLES_CMD = """
MEMORY
{
PAGE 0:
   IQTABLES  : origin = 0x3FD8F8, length = 0x000B50
   IQTABLES2 : origin = 0x3FE448, length = 0x00008C
   IQTABLES3 : origin = 0x3FE4D4, length = 0x0000AA
}
SECTIONS
{
   IQmathTables : > IQTABLES, PAGE = 0
   iqexp  : { -l IQmath.lib<IQNexpTable.obj>(IQmathTablesRam) } > IQTABLES2, PAGE = 0
   iqasin : { -l IQmath.lib<IQNasinTable.obj>(IQmathTablesRam) } > IQTABLES3, PAGE = 0
}
"""


def rom_tables(out):
    """The IQmath tables of the C28 boot ROM (0x3FD8F8, 0x3FE448, 0x3FE4D4), which TI's linker command files map
    NOLOAD: linked from the local controlSUITE IQmath library to their ROM addresses, so that the C-Boot ROM
    model can be filled with them (no TI data is kept in this repository). None if IQmath is not there."""
    lib = os.path.join(env("CONTROLSUITE_F28M35X"), "..", "..", "..", "libs", "math", "IQmath", "v160", "lib")
    if not os.path.exists(os.path.join(lib, "IQmath.lib")):
        return None
    image = os.path.join(out, "c28_rom_iqtables.out")
    if _cached(image):
        return image
    cmd_file = os.path.join(out, "rom_tables.cmd")
    open(cmd_file, "w").write(ROM_TABLES_CMD)
    cgt = env("C2000_CGT")
    r = subprocess.run([os.path.join(cgt, "bin", "cl2000"), "-v28", "-ml", "-q", "-z", "--diag_warning=16008",
                        "-i" + lib, "--undef_sym=_IQ24mpyRndSatTable", "--undef_sym=_IQexpTable",
                        "--undef_sym=_IQasinTable", "--output_file=" + image, cmd_file,
                        "-lIQmath.lib"], capture_output=True, text=True, cwd=out)
    if r.returncode:
        raise SystemExit("IQmath ROM tables: " + (r.stdout + r.stderr)[-1500:])
    return image


def _cached(path):
    return os.path.exists(path) and not os.environ.get("CONCERTO_REBUILD")


def build(example, out, c28_defines=()):
    root = env("CONTROLSUITE_F28M35X")
    kind, name = example.split("/", 1)
    d = os.path.join(root, "F28M35x_examples_" + kind, name)
    os.makedirs(out, exist_ok=True)
    loads = []
    if kind == "Control":
        loads.append(("m3", build_m3(os.path.join(root, "F28M35x_examples_Control/setup_m3/m3/ccs"), out)))
        loads.append(("c28", build_c28(os.path.join(d, "c28/ccs"), out, c28_defines)))
        tables = rom_tables(out)
        if tables:
            loads.insert(0, ("c28rom", tables))
    elif kind == "Master":
        loads.append(("m3", build_m3(os.path.join(d, "m3/ccs"), out, ("RAM", "Flash", "Debug"))))
    else:
        # standalone: the M3 boots the C28 from RAM over IPC (the debugger does it in the "RAM" configuration)
        loads.append(("m3", build_m3(os.path.join(d, "m3/ccs"), out, ("RAM-Standalone", "RAM", "Flash", "Debug"))))
        loads.append(("c28", build_c28(os.path.join(d, "c28/ccs"), out, c28_defines)))
        tables = rom_tables(out)
        if tables:
            loads.insert(0, ("c28rom", tables))
    return loads


def load_commands(loads):
    cmds = []
    for cpu, f in loads:
        if cpu == "m3":
            cmds += ["sysbus LoadELF @%s false m3" % f, "m3 VectorTableOffset 0"]
        elif cpu == "c28rom":
            cmds.append("c28 LoadTIProgram @%s false" % f)       # boot ROM IQmath tables
        else:
            cmds.append("c28 LoadTIProgram @%s false" % f)
    return cmds


if __name__ == "__main__":
    if len(sys.argv) < 2:
        raise SystemExit(__doc__)
    out = sys.argv[2] if len(sys.argv) > 2 else os.path.join(os.environ.get("TMPDIR", "/tmp"), "concerto_examples",
                                                           sys.argv[1].replace("/", "_"))
    for line in load_commands(build(sys.argv[1], out)):
        print(line)
