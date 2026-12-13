#!/usr/bin/env python3
"""Build and run TI's F28004x driverlib examples in Renode.

  C2000_CGT=<cgt> C2000WARE=<C2000Ware> RENODE_BIN=<renode> ./examples.py [-j N] [name ...]

The examples are TI's and are compiled from C2000Ware (not copied here), from RAM with the LaunchPad pin set and a 20 MHz crystal.
CASES gives, per example, the virtual run time, monitor commands after loading, and the checks: global variables read at the
end ("name" or "name[index]", 32 bits with ":l", float with ":f") and the condition on them. Examples that need a
second board or a generated SysConfig file are not listed."""
import argparse
import concurrent.futures
import os
import re
import signal
import shutil
import struct
import subprocess
import sys
import xml.etree.ElementTree

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "..", "..", "..", ".."))
CGT = os.environ["C2000_CGT"]
WARE = os.environ["C2000WARE"]
LIB = WARE + "/driverlib/f28004x/driverlib"
COMMON = WARE + "/device_support/f28004x/common"
EXAMPLES = WARE + "/driverlib/f28004x/examples"
OUT = os.environ.get("OUT", os.path.join(HERE, "out"))
RENODE = os.environ.get("RENODE_BIN", os.path.join(ROOT, "output", "bin", "Release", "renode"))
REPL = "platforms/cpus/ti/tms320f280049.repl"

from cases import CASES  # noqa: E402


def cl(*args, cwd=OUT):
    r = subprocess.run([CGT + "/bin/cl2000", *args], cwd=cwd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    if r.returncode:
        raise RuntimeError("\n".join([x for x in r.stdout.splitlines() if "rror" in x or "/dev" in x or x.startswith(" ")][:8]) or r.stdout[-800:])
    return r.stdout


def library():
    path = OUT + "/driverlib.lib"
    if os.path.exists(path):
        return path
    work = OUT + "/lib"
    os.makedirs(work, exist_ok=True)
    sources = sorted(LIB + "/" + f for f in os.listdir(LIB) if f.endswith(".c"))
    cl("-v28", "-ml", "-mt", "--float_support=fpu32", "--tmu_support=tmu0", "--vcu_support=vcu0", "--cla_support=cla2", "--abi=eabi",
         "-Ooff", "-q", "--define=DEBUG", "-I" + CGT + "/include", "-I" + LIB, "-I" + LIB + "/inc", "-c", "--gen_func_subsections=on",
         "--obj_directory=" + work, *sources)
    subprocess.check_call([CGT + "/bin/ar2000", "-rq", path] + sorted(work + "/" + f for f in os.listdir(work) if f.endswith(".obj")))
    return path


VARIABLES = {}
PATHS = {"C2000WARE_ROOT": WARE, "C2000WARE_DLIB_ROOT": LIB, "CLB_SYSCFG_ROOT": WARE + "/utilities/clb_tool/clb_syscfg", "CG_TOOL_ROOT": CGT}


def projects():
    """example name -> its CCS project file (they list the sources, options and libraries)"""
    found = {}
    for r, _, fs in os.walk(EXAMPLES):
        for f in sorted(fs):
            if f.endswith(".projectspec"):
                found[os.path.relpath(os.path.join(os.path.dirname(r), f[:-12]), EXAMPLES)] = os.path.join(r, f)
    return found


def expand(text, work, spec):
    if spec not in VARIABLES:
        VARIABLES[spec] = {v.get("name"): os.path.normpath(os.path.join(os.path.dirname(spec), v.get("path")))
                           for v in xml.etree.ElementTree.parse(spec).getroot().iter("pathVariable") if "$" not in v.get("path", "$")}
    for k, v in dict(VARIABLES[spec], **PATHS, PROJECT_BUILD_DIR=work, PROJECT_ROOT=work, PROJECT_LOC=work, BuildDirectory=work).items():
        text = text.replace("${" + k + "}", v)
    return text


LIBRARIES = {
    "SFO_V8.h": [WARE + "/libraries/calibration/hrpwm/f28004x/lib/SFO_v8_fpu_lib_build_c28_driverlib_eabi.lib"],
    "IQmathLib.h": [WARE + "/libraries/math/IQmath/c28/lib/IQmath_fpu32_eabi.lib"],
    "F021_F28004x_C28x.h": [WARE + "/libraries/flash_api/f28004x/lib/F021_API_F28004x_FPU32_EABI.lib"],
}


def eabi(path):
    """some projects build COFF; we build EABI"""
    if path.endswith(".lib") and os.path.isfile(path[:-4] + "_eabi.lib"):
        return path[:-4] + "_eabi.lib"
    return path.replace("F021_API_F28004x_FPU32.lib", "F021_API_F28004x_FPU32_EABI.lib").replace("f28004x_headers_nonBIOS.cmd", "f28004x_headers_nonbios.cmd")


def library_folder(header):
    best = None
    for r, _, fs in [*os.walk(WARE + "/device_support/f28004x/headers/include"), *os.walk(WARE + "/libraries")]:
        if os.path.basename(header) in fs and "boot_rom" not in r and (best is None or "28004" in r):
            best = r[:-len(os.path.dirname(header))].rstrip("/") if os.path.dirname(header) else r
    return best


def build(name, case):
    """Build a TI example as its project file says, configuration CPU1_LAUNCHXL_RAM or CPU1_RAM; returns (.out, sources)."""
    work = os.path.join(OUT, name.replace("/", "_"))
    name = name.split("#")[0]       # "example#variant": the same example with other changes
    spec = projects()[name]
    out = os.path.join(work, os.path.basename(name) + ".out")
    if os.path.exists(work + "/main.txt") and os.path.getmtime(out) > os.path.getmtime(spec):
        return out, open(work + "/main.txt").read()
    shutil.rmtree(work, ignore_errors=True)
    os.makedirs(work + "/syscfg")
    project = xml.etree.ElementTree.parse(spec).getroot().find("project")
    configs = {c.get("name"): c for c in project.iter("configuration")}
    wanted = [case["config"]] if "config" in case else ["CPU1_LAUNCHXL_RAM", "CPU1_RAM", "CPU1_LAUNCHXL_FLASH", "CPU1_FLASH", "BANK0_LDFU", "BANK0_FLASH"]
    config = next((configs[w] for w in wanted if w in configs), None)
    if config is None:
        config = next(iter(configs.values()))
    cname = config.get("name")
    files = []
    for f in project.iter("file"):
        only = [x.strip() for x in f.get("applicableConfigurations", "").split(",") if x.strip()]
        if f.get("excludeFromBuild", "").lower() == "true" and not f.get("path").endswith((".h", ".inc")) or only and cname not in only:
            continue
        path = os.path.normpath(os.path.join(os.path.dirname(spec), expand(f.get("path"), work, spec)))
        path = eabi(path)
        if path.endswith("driverlib.lib"):
            path = library()
        elif os.path.isfile(path):
            shutil.copyfile(path, work + "/" + os.path.basename(path))      # its header files are found beside it
            path = work + "/" + os.path.basename(path)
        files.append(path)
    main = next((f for f in files if f.endswith(".c") and "main(" in open(f, errors="replace").read()), None)
    if main and case.get("globals"):
        # local variables of the program that the checks need to see
        text = open(main, errors="replace").read()
        for n in case["globals"]:
            m = re.search(r"^[ \t]+((?:volatile )?u?int(?:16|32)_t\s+)%s\b\s*(=[^;]*)?;.*$" % n, text, re.M)
            text = text[:m.start()] + ("    %s %s;" % (n, m[2]) if m[2] else "") + text[m.end():]
            text = re.sub(r"^(void\s+main\()", lambda x: m[1].lstrip() + n + ";\n" + x[1], text, count=1, flags=re.M)
        with open(main, "w") as f:
            f.write(text)
    options = []
    for o in (project.get("compilerBuildOptions", "") + " " + config.get("compilerBuildOptions", "")).split():
        o = expand(o, work, spec)
        if not o.startswith("--gen_func"):
            options.append(o)
    linker = [eabi(expand(o, work, spec)) for o in (project.get("linkerBuildOptions", "") + " " + config.get("linkerBuildOptions", "")).split()]
    for old, new in case.get("edit", ()):
        found = 0
        for path in [f for f in files if f.startswith(work) and f.endswith((".c", ".syscfg"))]:
            text, n = re.subn(old, new, open(path, errors="replace").read())
            if n:
                found += n
                with open(path, "w") as f:
                    f.write(text)
        if not found:
            raise RuntimeError("no such text in the project: " + old)
    board = []
    for cfg in [f for f in files if f.endswith(".syscfg")]:
        tool = os.environ.get("SYSCONFIG")
        if not tool:
            raise RuntimeError("needs SYSCONFIG (TI SysConfig, dist/cli.js)")
        if "deviceData.board" in open(cfg, errors="replace").read():
            board = ["--board", "/boards/LAUNCHXL_F280049C"]
        for target in [board, ["--device", "F28004x", "--part", "F28004x_100PZ", "--package", "F28004x_100PZ"]]:
            r = subprocess.run(["node", tool, "--product", WARE + "/.metadata/sdk.json", *target, "-o",
                                work + "/syscfg", cfg], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
            if r.returncode == 0:
                break
        if r.returncode:
            raise RuntimeError("SysConfig: " + "\n".join(x for x in r.stdout.splitlines() if "rror" in x or "nvalid" in x)[-600:])
        files += [work + "/syscfg/" + f for f in sorted(os.listdir(work + "/syscfg"))
                  if f.endswith((".c", ".cla", ".asm")) and not (f == "device.c" and any(x.endswith("/device.c") for x in files))]
    if not any(f.endswith(".asm") and "code_start" in open(f, errors="replace").read() for f in files):
        files.append(COMMON + "/source/f28004x_codestartbranch.asm")
    for f in os.listdir(work + "/syscfg"):
        if f.endswith(".genlibs"):
            text = open(work + "/syscfg/" + f).read()
            with open(work + "/syscfg/" + f, "w") as g:
                g.write(eabi(text))
    # the search path of the project: its folders, TI's libraries
    inc = ["-I" + work, "-I" + work + "/syscfg"]
    sources = [f for f in files if f.endswith((".c", ".asm", ".cla", ".s"))]
    cla = [f for f in sources if f.endswith(".cla")]
    objects = os.path.join(work, "obj")
    os.makedirs(objects)
    opts = [*options, "-q", "--abi=eabi", "--float_support=fpu32", "--gen_func_subsections=on", "--obj_directory=" + objects,
            "-c", *["--define=" + d for d in case.get("defines", ())]]
    common = [*inc, "-I" + CGT + "/include", "-I" + LIB, "-I" + LIB + "/inc", "-I" + COMMON + "/include"]
    for group in ([f for f in sources if f not in cla], cla):
        for attempt in range(6 if group else 0):
            try:
                cl(*opts, *common, *group, cwd=work)
                break
            except RuntimeError as e:
                # a header of one of TI's libraries: take the library's folder into the search path, and its binary into the link
                m = re.search(r'cannot open source file "([^"]+)"', str(e))
                found = library_folder(m[1]) if m and attempt < 5 else None
                if not found or "-I" + found in common:
                    raise
                common.append("-I" + found)
                if not any("/libraries/" in f and f.endswith(".lib") for f in files):
                    files.extend(LIBRARIES.get(m[1], ()))
    objs = [os.path.join(objects, f) for f in sorted(os.listdir(objects)) if f.endswith(".obj")]
    cmds = [f for f in files if f.endswith((".cmd", ".lib"))]
    for f in cmds:
        if f.startswith(work) and f.endswith(".cmd"):
            text = re.sub(r"(F021_(?:ROM_)?API_F28004x_FPU32)\.lib", r"\1_EABI.lib", open(f, errors="replace").read())
            with open(f, "w") as g:
                g.write(re.sub(r"\b_(Ramfuncs(?:Load|Run)\w+)", r"\1", text))
    # ${C2000WARE}/... libraries named by genlibs files
    linker = [o for o in linker if not (o.startswith("-l") and o.endswith(".genlibs") and not os.path.exists(work + "/syscfg/" + o[2:]))]
    if os.path.exists(work + "/syscfg/device_cmd.cmd") and not any(f.endswith("_lnk.cmd") for f in cmds):
        cmds.append(work + "/syscfg/device_cmd.cmd")
    if not any(f.endswith("driverlib.lib") for f in cmds):
        cmds.append(library())
    cl("-v28", "--abi=eabi", "--float_support=fpu32", "-q", *objs, "-z", "-i" + CGT + "/lib", "-i" + work + "/syscfg", "-i" + WARE,
         *linker, "-m" + out[:-4] + ".map", "-o", out, *cmds, "-lrts2800_fpu32_eabi.lib", "--reread_libs", cwd=work)
    with open(work + "/main.txt", "w") as f:
        f.write(main or "")
    return out, main


def symbols(out):
    text = open(out[:-4] + ".map").read()
    table = {}
    for m in re.finditer(r"^(?:\d+\s+)?([0-9a-f]{8})\s+(\S+)\s*$", text, re.M):
        table.setdefault(m[2], int(m[1], 16))
    return table


def read(renode_lines, item):
    return renode_lines.pop(0)


def parse(item):
    m = re.match(r"(\w+)(?:\[(\d+)\])?(?::(\w))?$", item)
    return m[1], int(m[2] or 0), m[3] or "w"


def run(name, case):
    try:
        out, main_c = build(name, case)
    except RuntimeError as e:
        return name, False, "does not build:\n" + str(e)
    table = symbols(out)
    vars_ = case.get("read", ())
    if case.get("survey"):
        text = open(main_c, errors="replace").read()
        vars_ = []
        for m in re.finditer(r"^(?:extern\s+)?(?:volatile\s+)?(?:static\s+)?(u?int16_t|u?int32_t|float32_t|float|bool|unsigned int|int)\s+(?:volatile\s+)?([^;()]+);", text, re.M):
            kind = ":f" if "float" in m[1] else ":l" if "32" in m[1] else ""
            for v in m[2].split(","):
                v = v.split("=")[0].strip()
                v = re.sub(r"\[.*", "[0]", v)
                if re.match(r"^\w+(\[0\])?$", v) and v.split("[")[0] in table:
                    vars_.append(v + kind)
        vars_ = vars_[:14]
    script = ["mach create \"c\"", "machine LoadPlatformDescription @" + os.path.join(ROOT, REPL), "cpu LoadTIProgram @" + out]
    script += list(case.get("before", ()))
    if "run" in case or not case.get("steps"):
        script.append('emulation RunFor "%s"' % case.get("run", "0.05"))
    for s in case.get("steps", ()):
        script.append(s if not re.match(r"^[0-9.]+$", s) else 'emulation RunFor "%s"' % s)
    for item in vars_:
        v, index, kind = parse(item)
        if v not in table:
            return name, False, "no symbol " + v
        step = 1 if kind in "wi" else 2
        script.append('echo "@%s"' % item)
        script.append("sysbus Read%s %d" % ("Word" if kind in "wi" else "DoubleWord", 2 * (table[v] + index * step)))
    for k, c in enumerate(case.get("ask", ())):
        script += ['echo "@?%d"' % k, c]
    script += ['echo "@PC"', "cpu PC", "quit"]
    resc = out[:-4] + ".resc"
    with open(resc, "w") as f:
        f.write("\n".join(script) + "\n")
    try:
        # in a session of its own: the launcher is a script, and a time-out has to end the emulator it starts, too
        process = subprocess.Popen([RENODE, "--disable-xwt", "--console", "--plain", resc], cwd=ROOT, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                                   text=True, stdin=subprocess.DEVNULL, start_new_session=True)
        output = process.communicate(timeout=case.get("timeout", 150))[0]
    except subprocess.TimeoutExpired:
        os.killpg(process.pid, signal.SIGKILL)
        process.communicate()
        return name, False, "the emulation did not end in time"
    with open(out[:-4] + ".log", "w") as f:
        f.write(output)
    values, key = {}, None
    for line in output.splitlines():
        line = line.strip().lstrip("\ufeff")
        if line.startswith("@"):
            key = line[1:]
        elif key and line:
            values[key] = line
            key = None
    v = {}
    for item in vars_:
        if item not in values:
            lines = [x for x in output.splitlines() if re.search("rror|WARN|At ", x)]
            if case.get("survey"):
                continue
            return name, False, "no value for %s\n      %s" % (item, "\n      ".join(x[:300] for x in lines[:5]))
        kind = parse(item)[2]
        n = int(values[item], 16)
        v[item] = struct.unpack("<f", struct.pack("<I", n))[0] if kind == "f" else n - 65536 if kind == "i" and n > 32767 else n
    ask = [values.get("?%d" % k, "") for k in range(len(case.get("ask", ())))]
    shown = ", ".join("%s=%s" % (k, ("%g" % x) if isinstance(x, float) else x) for k, x in v.items())
    if ask:
        shown += " | " + " | ".join(ask)
    warn = [x for x in output.splitlines() if re.search(r"illegal|\[WARNING\]|\[ERROR\]|^There was an error", x)]
    if case.get("survey"):
        case = dict(case, ok=lambda v, a: not warn)
    ok = bool(case["ok"](v, ask)) if vars_ or ask else not warn
    return name, ok, shown + " pc=" + values.get("PC", "?") + ("\n      " + "\n      ".join(x[-170:] for x in warn[:6]) if warn and not ok else "")


def main():
    p = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    p.add_argument("-j", type=int, default=4)
    p.add_argument("--survey", action="store_true", help="run every example for 50 ms and print its variables instead of the checks")
    p.add_argument("names", nargs="*")
    a = p.parse_args()
    os.makedirs(OUT, exist_ok=True)
    library()
    cases = CASES
    if a.survey:
        cases = {n: {k: v for k, v in dict(CASES.get(n, {}), survey=True, ok=None).items() if k not in ("read", "ask")}
                 for n in projects() if "empty" not in n and "universal" not in n}
    todo = [n for n in sorted(cases) if not a.names or any(x in n for x in a.names)]
    bad = 0
    with concurrent.futures.ThreadPoolExecutor(a.j) as pool:
        for name, ok, text in pool.map(lambda n: run(n, cases[n]), todo):
            print("%-5s %-45s %s" % ("ok" if ok else "FAIL", name, text), flush=True)
            bad += not ok
    print("%d of %d passed" % (len(todo) - bad, len(todo)))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.path.insert(0, HERE)
    sys.exit(main())
