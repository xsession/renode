#!/usr/bin/env python3
"""Build an MCUXpresso SDK example from its armgcc CMake project with plain GCC (no CMake, no west).

    build_mcux.py --sdk <mcux-sdk> --examples <mcux-sdk-examples> --cmsis <CMSIS/Core/Include dir> \\
        --gcc <gcc with newlib> --out <dir> <example armgcc dir> [--release|--debug] [--source NAME=PATH]

What the CMake build would do:
  * sources and include directories from the example's CMakeLists.txt (${SdkRootDirPath}/core is the
    mcux-sdk tree, ${SdkRootDirPath}/examples the examples tree);
  * the include(...) modules (driver_*.cmake, device_*.cmake, component_*.cmake ...) from the SDK, recursively,
    with their target_sources and target_include_directories;
  * compiler and linker flags from flags.cmake (release by default), the example's linker script.
The CMSIS-Core headers come from --cmsis (the west manifest pulls them from a separate repository).
"""
import argparse
import glob
import hashlib
import os
import re
import subprocess
import sys


def strip_comments(text):
    return "\n".join(line.split("#", 1)[0] for line in text.splitlines())


def calls(text, name):
    """Arguments of every name(...) call in a CMake file."""
    for m in re.finditer(r"\b%s\s*\((.*?)\)" % re.escape(name), text, re.S):
        yield m.group(1)


def tokens(args):
    return [t.strip('"') for t in re.findall(r'"[^"]*"|\S+', args)]


class Project:
    def __init__(self, sdk, examples, cmsis):
        self.sdk, self.examples, self.cmsis = sdk, examples, cmsis
        self.modules = {}
        for path in glob.glob(os.path.join(sdk, "**", "*.cmake"), recursive=True):
            self.modules.setdefault(os.path.basename(path)[:-6], path)
        self.sources, self.includes, self.seen = [], [], set()
        self.device = ""
        self.variables = {}

    def expand(self, text, current_dir, project_dir):
        text = text.replace("${CMAKE_CURRENT_LIST_DIR}", current_dir)
        text = text.replace("${ProjDirPath}", project_dir)
        text = text.replace("${SdkRootDirPath}/core", self.sdk)
        text = text.replace("${SdkRootDirPath}/examples", self.examples)
        return text

    def substitute(self, text):
        """${VAR} with the variables set so far (unknown ones are empty)."""
        return re.sub(r"\$\{([A-Za-z0-9_]+)\}", lambda m: self.variables.get(m.group(1), ""), text)

    def condition(self, args):
        """if() conditions: comparisons of known values are evaluated; anything else counts as false."""
        expr = args.replace("${MCUX_DEVICE}", '"%s"' % self.device)
        expr = re.sub(r"\$\{([A-Za-z0-9_]+)\}", lambda m: '"%s"' % self.variables.get(m.group(1), ""), expr)
        expr = re.sub(r'(?<!")\b(MCUX_[A-Z_]+)\b(?=\s+(MATCHES|STREQUAL))', lambda m: '"%s"' % self.variables.get(m.group(1), ""), expr)
        expr = re.sub(r'"([^"]*)"\s+STREQUAL\s+"([^"]*)"', lambda m: " True " if m.group(1) == m.group(2) else " False ", expr)
        expr = re.sub(r'"([^"]*)"\s+MATCHES\s+"([^"]*)"', lambda m: " True " if re.search(m.group(2), m.group(1)) else " False ", expr)
        expr = expr.replace("NOT", " not ").replace("AND", " and ").replace("OR", " or ")
        expr = re.sub(r"\b(?!True\b|False\b|not\b|and\b|or\b)[A-Za-z_][A-Za-z0-9_]*\b", " False ", expr)
        expr = expr.replace("${", "(").replace("}", ")")
        try:
            return bool(eval(expr, {}, {}))
        except Exception:
            return False

    def add_paths(self, text, current_dir, project_dir):
        text = strip_comments(self.expand(text, current_dir, project_dir))
        # statements in order, with if/elseif/else/endif tracked
        stack = []   # (active, any_branch_taken)
        for m in re.finditer(r"\b([A-Za-z_]+)\s*\((.*?)\)\s*(?=\n|$)", text, re.S):
            name, args = m.group(1), m.group(2)
            active = all(level[0] for level in stack)
            if name == "if":
                taken = active and self.condition(args)
                stack.append([taken, taken])
                continue
            if name == "elseif" and stack:
                parent = all(level[0] for level in stack[:-1])
                taken = parent and not stack[-1][1] and self.condition(args)
                stack[-1] = [taken, stack[-1][1] or taken]
                continue
            if name == "else" and stack:
                parent = all(level[0] for level in stack[:-1])
                stack[-1] = [parent and not stack[-1][1], True]
                continue
            if name == "endif" and stack:
                stack.pop()
                continue
            if not active:
                continue
            args = self.substitute(args) if name != "if" else args
            if name == "set":
                t = tokens(args)
                if len(t) >= 2 and t[0] == "MCUX_DEVICE":
                    self.device = t[1]
                if len(t) >= 1:
                    self.variables[t[0]] = t[1] if len(t) >= 2 else ""
            elif name == "target_sources" or name == "add_executable":
                for t in tokens(args)[1:]:
                    if t not in ("PRIVATE", "PUBLIC", "INTERFACE") and t.endswith((".c", ".S", ".s")):
                        self.add_source(os.path.normpath(t))
            elif name == "target_include_directories":
                for t in tokens(args)[2:]:
                    if t not in ("PRIVATE", "PUBLIC", "INTERFACE"):
                        self.add_include(os.path.normpath(t))
            elif name == "include":
                for t in tokens(args):
                    self.include_module(t, project_dir)

    def add_source(self, path):
        # only the GNU startup files and sources
        if re.search(r"/(iar|arm|mdk|mcuxpresso)/", path):
            return
        if path not in self.sources:
            self.sources.append(path)

    def add_include(self, path):
        if path not in self.includes:
            self.includes.append(path)

    def include_module(self, name, project_dir):
        if name in self.seen:
            return
        self.seen.add(name)
        if name.startswith("CMSIS_"):
            self.add_include(self.cmsis)
            return
        path = self.modules.get(name)
        if not path:
            print("note: no module %s" % name, file=sys.stderr)
            return
        self.add_paths(open(path).read(), os.path.dirname(path), project_dir)


def cmake_flags(flags_text, name, project_dir):
    m = re.search(r'SET\(%s\s+"(.*?)"\)' % re.escape(name), flags_text, re.S)
    if not m:
        return []
    text = m.group(1).replace("\\\n", " ").replace("${ProjDirPath}", project_dir)
    return [t for t in tokens(text) if t]


def run(cmd):
    r = subprocess.run(cmd, capture_output=True, text=True)
    if r.returncode != 0:
        sys.stderr.write(" ".join(cmd)[:400] + " ...\n" + r.stdout + r.stderr)
        sys.exit(1)
    return r


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--sdk", required=True)
    ap.add_argument("--examples", required=True)
    ap.add_argument("--cmsis", required=True)
    ap.add_argument("--gcc", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--debug", action="store_true", help="use the Debug flags (-O0 -g) instead of Release")
    ap.add_argument("-D", dest="defines", action="append", default=[])
    ap.add_argument("--source", action="append", default=[], metavar="NAME=PATH",
                    help="build PATH in place of the project's source file NAME (a test program on an example's project)")
    ap.add_argument("project", help="the example's armgcc directory")
    a = ap.parse_args()

    project_dir = os.path.abspath(a.project)
    project = Project(os.path.abspath(a.sdk), os.path.abspath(a.examples), os.path.abspath(a.cmsis))
    config = os.path.join(project_dir, "config.cmake")
    if os.path.exists(config):
        m = re.search(r'set\(MCUX_DEVICE\s+"([^"]+)"', open(config).read())
        project.device = m.group(1) if m else ""
    project.add_paths(open(os.path.join(project_dir, "CMakeLists.txt")).read(), project_dir, project_dir)
    if os.path.exists(config):
        project.add_paths(open(config).read(), project_dir, project_dir)
    for replacement in a.source:
        name, path = replacement.split("=", 1)
        project.sources = [os.path.abspath(path) if os.path.basename(src) == name else src for src in project.sources]
    flags_text = open(os.path.join(project_dir, "flags.cmake")).read()
    kind = "DEBUG" if a.debug else "RELEASE"
    cflags = cmake_flags(flags_text, "CMAKE_C_FLAGS_" + kind, project_dir) + ["-D" + d for d in a.defines]
    asmflags = cmake_flags(flags_text, "CMAKE_ASM_FLAGS_" + kind, project_dir)
    ldflags = cmake_flags(flags_text, "CMAKE_EXE_LINKER_FLAGS_" + kind, project_dir)
    if "-g" not in cflags:
        cflags.append("-g")
    includes = ["-I" + i for i in project.includes]
    gcc = os.path.join(a.gcc, "bin", "arm-none-eabi-gcc")
    out = os.path.abspath(a.out)
    os.makedirs(out, exist_ok=True)
    cache = os.path.join(os.path.dirname(out), "mcux_objects")
    os.makedirs(cache, exist_ok=True)
    objects = []
    for src in project.sources:
        if not os.path.exists(src):
            sys.exit("missing source " + src)
        cmd = [gcc] + (asmflags if src.endswith((".S", ".s")) else cflags) + includes + ["-c"]
        key = hashlib.sha1((src + "\0" + " ".join(cmd) + str(os.path.getmtime(src))).encode()).hexdigest()[:16]
        obj = os.path.join(cache, os.path.basename(src) + "." + key + ".o")
        if not os.path.exists(obj):
            run(cmd + [src, "-o", obj])
        objects.append(obj)
    elf = os.path.join(out, "example.elf")
    run([gcc] + ldflags + objects + ["-o", elf, "-Wl,-Map=" + os.path.join(out, "example.map"),
                                     "-Wl,--start-group", "-lm", "-lc", "-lgcc", "-lnosys", "-Wl,--end-group"])
    size = run([os.path.join(a.gcc, "bin", "arm-none-eabi-size"), elf]).stdout.splitlines()[-1].split()
    print("%s: text %s, data %s, bss %s" % (elf, size[0], size[1], size[2]))


if __name__ == "__main__":
    main()
