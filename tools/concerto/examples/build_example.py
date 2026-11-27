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
    # sources that sit in the parent directory without being linked (a linked file of the same name wins)
    parent = os.path.dirname(ccs_dir)
    for f in sorted(os.listdir(parent)):
        p = os.path.join(parent, f)
        if f.endswith((".c", ".asm", ".cmd")) and f not in [os.path.basename(x) for x in files] and os.path.isfile(p):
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
    files, opts, cfg = project(ccs_dir, ["RAM", "Debug", "Flash"])
    cgt = env("C2000_CGT")
    os.makedirs(out, exist_ok=True)
    defs = [v.strip('"') for k, v in opts if k.endswith(".DEFINE")] + list(extra_defines)
    incs = [expand(v) for k, v in opts if k.endswith("INCLUDE_PATH")]
    cmds = [expand(v) for k, v in opts if k.endswith("LIBRARY") and expand(v).endswith(".cmd")]
    libs = [expand(v).strip('"') for k, v in opts if k.endswith("LIBRARY") and not expand(v).endswith(".cmd")]
    srcs = [f for f in files if f.endswith((".c", ".asm"))]
    linked_libs = [f for f in files if f.endswith(".lib")]        # linked prebuilt libraries (SFO, F021)
    linked_cmds = [f for f in files if f.endswith(".cmd") and f not in cmds]
    if any("RAM" in os.path.basename(c) for c in cmds + linked_cmds) or not any("FLASH" in os.path.basename(c) for c in cmds + linked_cmds):
        linked_cmds = [f for f in linked_cmds if "_FLASH" not in os.path.basename(f)]
    cmds += linked_cmds         # a project with only flash command files (flash_exe, flash_prog) links to flash
    if not any("RAM" in os.path.basename(c) or "FLASH" in os.path.basename(c) for c in cmds):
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
          ["-i" + expand(v) for k, v in opts if k.endswith("SEARCH_PATH") and "FPU_FASTRTS" not in v] + \
          ["-i" + d for d in sorted(set(os.path.dirname(l) for l in linked_libs))] + [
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
    # an extern declaration missing its ';' before the next declaration (TI's compiler accepted one before a
    # pragma)
    text = re.sub(r"^(extern\s+[\w\s*]*?\w+\s*\([^;{)]*\))[ \t]*\n(?=(?:[ \t]*(?://[^\n]*)?\n)*[ \t]*(?:__attribute__|void|static|extern|const))",
                  r"\1;\n", text, flags=re.M)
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
        for sub in ("", "device", "host"):
            d = os.path.join(root, "MWare/usblib", sub)
            srcs += [os.path.join(d, f) for f in sorted(os.listdir(d)) if f.endswith(".c")]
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
    # the project's own linker command file may move .bss to the shared RAM (enet_lwip's lwip.cmd: S0)
    ld_script = os.path.join(HERE, "port", "m3_flash.ld")
    own_cmds = [os.path.join(ccs_dir, f) for f in os.listdir(ccs_dir) if f.endswith(".cmd")] + \
               [f for f in files if f.endswith(".cmd") and os.sep + "MWare" + os.sep not in f]
    if any(re.search(r"^\s*\.bss\s*:\s*>+\s*S\d", open(c, errors="ignore").read(), re.M) for c in own_cmds):
        ld_script = os.path.join(out, "m3_flash_bss_shared.ld")
        text = open(os.path.join(HERE, "port", "m3_flash.ld")).read()
        text = re.sub(r"(\.bss \(NOLOAD\) : ALIGN\(4\) \{[^}]*\}) > C0C1", r"\1 > S0S7", text)
        open(ld_script, "w").write(text)
    # -fno-aggressive-loop-optimizations: usblib indexes arrays past their end (usbhhidkeyboard.c's
    # pucKeyState[6] with 2..7, into the next member); TI's compiler keeps such loops, GCC would cut them short
    cmd = [gcc, "-mcpu=cortex-m3", "-mthumb", "-O1", "-g", "-ffunction-sections", "-fdata-sections",
           "-fno-aggressive-loop-optimizations",
           "-Wno-implicit-function-declaration", "-Wno-int-conversion", "-Wno-incompatible-pointer-types",
           "-include", os.path.join(HERE, "port", "ti_gcc_port.h"), "-I" + os.path.join(root, "MWare"),
           "-I" + os.path.dirname(os.path.dirname(ccs_dir.rstrip("/"))), "-I" + os.path.dirname(ccs_dir.rstrip("/"))] + \
          ["-I" + i for i in incs] + \
          ["-I" + d for d in sorted(set(os.path.dirname(os.path.realpath(x)) for x in srcs))
           if os.sep + "driverlib" not in d and os.sep + "usblib" not in d] + \
          ["-D" + d for d in defs] + ported + [os.path.join(HERE, "port", "ti_gcc_port.c"),
          "-T", ld_script, "-nostartfiles", "-Wl,--gc-sections",
          "-Wl,-Map=" + os.path.join(out, name + "_m3.map"), "-o", elf] + \
          [f for f in files if f.endswith(".lib") and os.path.basename(f) not in ("driverlib.lib", "usblib.lib")] + \
          ["-lc", "-lm", "-lnosys"]       # prebuilt TI ARM libraries (the F021 Flash API) are EABI objects
    tables = sorted(set(t for s in srcs if os.sep + "MWare" + os.sep not in s
                        for t in re.findall(r"extern\s+CRC_TABLE\s+(\w+)", open(s, errors="ignore").read())))
    if tables:
        # TI's linker builds these from crc_table() in the command file: link once with empty records, then
        # again with the CRCs of the linked image (the layout does not change)
        crc_c = os.path.join(work, "ti_crc_tables.c")
        open(crc_c, "w").write(crc_tables_source(tables, None))
        cmd.insert(cmd.index("-T"), crc_c)
        cmd.insert(1, "-I" + os.path.join(HERE, "port"))
    r = subprocess.run(cmd, capture_output=True, text=True)
    if not r.returncode and tables:
        open(crc_c, "w").write(crc_tables_source(tables, crc_records(elf)))
        r = subprocess.run(cmd, capture_output=True, text=True)
    if r.returncode:
        errors = [l for l in (r.stdout + r.stderr).splitlines() if "error" in l.lower() or "undefined reference" in l or "ld:" in l]
        raise SystemExit("M3 build failed (%s):\n%s" % (cfg, "\n".join(errors[:20]) or r.stderr[-4000:]))
    return elf


def crc32_prime(data):
    """TI's CRC32_PRIME: polynomial 0x04C11DB7, initial value 0, MSB first, no reflection or final XOR (the µCRC's
    CRC32 mode)."""
    crc = 0
    for b in data:
        crc ^= b << 24
        for _ in range(8):
            crc = ((crc << 1) ^ 0x04C11DB7) if crc & 0x80000000 else crc << 1
        crc &= 0xFFFFFFFF
    return crc


def crc_records(elf):
    """(address, size, CRC32_PRIME) of the code and constants (.text) and the initial data image in flash (the
    load image of .data, TI's .cinit)."""
    tools = os.path.join(env("GCC_ARM"), "bin", "arm-none-eabi-")
    heads = subprocess.run([tools + "objdump", "-h", elf], capture_output=True, text=True).stdout
    recs = []
    for name in (".text", ".data"):
        m = re.search(r"^\s*\d+\s+%s\s+([0-9a-f]+)\s+[0-9a-f]+\s+([0-9a-f]+)" % re.escape(name), heads, re.M)
        if not m or not int(m.group(1), 16):
            continue
        size, lma = int(m.group(1), 16), int(m.group(2), 16)
        image = elf + name + ".bin"
        subprocess.run([tools + "objcopy", "-O", "binary", "--only-section=" + name, elf, image], check=True)
        recs.append((lma, size, crc32_prime(open(image, "rb").read()[:size])))
        os.remove(image)
    return recs


def crc_tables_source(names, recs):
    recs = recs or [(0, 0, 0), (0, 0, 0)]
    body = ",\n".join("        { 0x%08XULL, CRC32_PRIME, 0x%08X, 0x%X, 0 }" % (c, a, s) for a, s, c in recs)
    out = ['#include "crc_tbl.h"']
    for n in names:
        out.append("struct { uint32_t rec_size, num_recs; CRC_RECORD recs[%d]; } %s __attribute__((section(\".TI.crctab\"), "
                   "used)) = {\n    sizeof(CRC_RECORD), %d, {\n%s\n    }\n};" % (len(recs), n, len(recs), body))
    return "\n".join(out) + "\n"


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
        loads.append(("m3", build_m3(os.path.join(d, "m3/ccs"), out, ("RAM-Standalone", "RAM", "Flash-Standalone", "Flash", "Debug"))))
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
