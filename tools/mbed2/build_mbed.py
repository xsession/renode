#!/usr/bin/env python3
"""Build a bare-metal Mbed OS 5 program for one target with plain GCC (no mbed-cli).

    build_mbed.py --mbed <mbed-os root> --target KL05Z --gcc <gcc with newlib> --out <dir> <program sources...>

What mbed-cli would do, cut to what a bare-metal build needs:
  * labels from targets.json (inherits, core, extra_labels, device_has, macros) select the TARGET_x,
    TOOLCHAIN_GCC_ARM and FEATURE_x directories of cmsis/, hal/, platform/, drivers/ and targets/;
  * mbed_config.h from the "config" and "target_overrides" of platform/ and drivers/ mbed_lib.json files,
    the target's targets.json config, and the program's own mbed_app.json (optional, next to the first source);
  * the GCC_ARM release profile (tools/profiles/release.json), newlib-nano, the target's linker script run
    through the C preprocessor;
  * link options a program asks for in a "// mbed-build: ..." line (e.g. -Wl,--wrap,SystemInit).
Objects are cached per source and command line under <out>/../mbed_objects/<target>.
"""
import argparse
import hashlib
import json
import os
import re
import subprocess
import sys

CORE_LABELS = {
    "Cortex-M0": (["M0", "CORTEX_M", "LIKE_CORTEX_M0", "CORTEX"], ["__CORTEX_M0", "ARM_MATH_CM0"], "cortex-m0"),
    "Cortex-M0+": (["M0P", "CORTEX_M", "LIKE_CORTEX_M0", "CORTEX"], ["__CORTEX_M0PLUS", "ARM_MATH_CM0PLUS"], "cortex-m0plus"),
    "Cortex-M3": (["M3", "CORTEX_M", "LIKE_CORTEX_M3", "CORTEX"], ["__CORTEX_M3", "ARM_MATH_CM3"], "cortex-m3"),
    "Cortex-M4F": (["M4", "CORTEX_M", "RTOS_M4_M7", "LIKE_CORTEX_M4", "CORTEX"], ["__CORTEX_M4", "ARM_MATH_CM4", "__FPU_PRESENT=1"], "cortex-m4"),
}
SOURCE_DIRS = ["cmsis", "hal", "platform", "drivers", "targets"]
SKIP_DIRS = {"TESTS", "TESTS_COMMON", "usb", "mpu"}


def target_chain(targets, name):
    chain = [name]
    for parent in targets[name].get("inherits", []):
        chain += target_chain(targets, parent)
    return chain


def target_value(targets, chain, key, default=None):
    for t in chain:
        if key in targets[t]:
            return targets[t][key]
    return default


def resolve_target(targets, name):
    chain = target_chain(targets, name)
    labels = [t for t in chain if t != "Target"]
    for t in reversed(chain):
        labels += targets[t].get("extra_labels", [])
        labels += targets[t].get("extra_labels_add", [])
        for x in targets[t].get("extra_labels_remove", []):
            if x in labels:
                labels.remove(x)
    core = target_value(targets, chain, "core")
    core_labels, core_macros, cpu = CORE_LABELS[core]
    device_has = set()
    macros = []
    for t in reversed(chain):
        device_has |= set(targets[t].get("device_has", []))
        device_has |= set(targets[t].get("device_has_add", []))
        device_has -= set(targets[t].get("device_has_remove", []))
        macros += targets[t].get("macros", []) + targets[t].get("macros_add", [])
    config = {}
    for t in reversed(chain):
        for k, v in targets[t].get("config", {}).items():
            config[k] = v.get("value") if isinstance(v, dict) else v
        for k, v in targets[t].get("overrides", {}).items():
            config[k] = v
    return {
        "chain": chain, "labels": set(labels + core_labels), "core_macros": core_macros, "cpu": cpu,
        "device_has": sorted(device_has), "macros": macros, "config": config,
        "device_name": target_value(targets, chain, "device_name"),
    }


def config_value(v):
    if isinstance(v, bool):
        return "1" if v else "0"
    return str(v)


def build_config(mbed, target, app_json):
    """The defines of mbed_config.h: library and target configuration, overrides, app configuration."""
    params = {}   # name -> [macro, value]
    libs = []
    for path in ["platform/mbed_lib.json", "drivers/mbed_lib.json", "platform/bare_metal/mbed_lib.json"]:
        full = os.path.join(mbed, path)
        if os.path.exists(full):
            libs.append(json.load(open(full)))
    for k, v in target["config"].items():
        params["target." + k] = ["MBED_CONF_TARGET_" + k.upper().replace("-", "_").replace(".", "_"), v]
    extra_macros = []
    for lib in libs:
        name = lib["name"]
        for k, v in lib.get("config", {}).items():
            value = v.get("value") if isinstance(v, dict) else v
            macro = v.get("macro_name") if isinstance(v, dict) and v.get("macro_name") else \
                "MBED_CONF_%s_%s" % (name.upper().replace("-", "_"), k.upper().replace("-", "_"))
            params["%s.%s" % (name, k)] = [macro, value]
        extra_macros += lib.get("macros", [])

    def apply(overrides, owner):
        for selector, values in overrides.items():
            if selector != "*" and selector not in target["labels"] and selector not in target["chain"]:
                continue
            for k, v in values.items():
                key = k if "." in k else "%s.%s" % (owner, k)
                if key in params:
                    params[key][1] = v
                elif key.startswith("target."):
                    params[key] = ["MBED_CONF_TARGET_" + key[7:].upper().replace("-", "_"), v]
    for lib in libs:
        apply(lib.get("target_overrides", {}), lib["name"])
    if app_json:
        app = json.load(open(app_json))
        for k, v in app.get("config", {}).items():
            value = v.get("value") if isinstance(v, dict) else v
            macro = v.get("macro_name") if isinstance(v, dict) and v.get("macro_name") else \
                "MBED_CONF_APP_" + k.upper().replace("-", "_")
            params["app." + k] = [macro, value]
        apply(app.get("target_overrides", {}), "app")
        extra_macros += app.get("macros", [])
    lines = ["// generated by build_mbed.py", "#ifndef __MBED_CONFIG_DATA__", "#define __MBED_CONFIG_DATA__"]
    for key in sorted(params):
        macro, value = params[key]
        if value is None:
            continue
        lines.append("#define %-60s %s // %s" % (macro, config_value(value), key))
    for m in extra_macros:
        name, _, value = m.partition("=")
        lines.append("#define %s %s" % (name, value or "1"))
    lines.append("#endif")
    return "\n".join(lines) + "\n", params


def wanted_dir(name, labels):
    for prefix, allowed in (("TARGET_", labels), ("TOOLCHAIN_", {"GCC_ARM", "GCC"}), ("FEATURE_", set()),
                            ("COMPONENT_", set())):
        if name.startswith(prefix):
            return name[len(prefix):] in allowed
    return name not in SKIP_DIRS


def collect(mbed, labels):
    sources, includes = [], [mbed]
    for top in SOURCE_DIRS:
        for root, dirs, files in os.walk(os.path.join(mbed, top)):
            dirs[:] = sorted(d for d in dirs if wanted_dir(d, labels))
            if top == "targets" and root == os.path.join(mbed, "targets"):
                pass
            includes.append(root)
            for f in sorted(files):
                if f.endswith((".c", ".cpp", ".S", ".s")):
                    sources.append(os.path.join(root, f))
    return sources, includes


def run(cmd):
    r = subprocess.run(cmd, capture_output=True, text=True)
    if r.returncode != 0:
        sys.stderr.write(" ".join(cmd)[:400] + " ...\n" + r.stdout + r.stderr)
        sys.exit(1)
    return r


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--mbed", required=True)
    ap.add_argument("--target", default="KL05Z")
    ap.add_argument("--gcc", required=True, help="GCC toolchain root (bin/arm-none-eabi-gcc)")
    ap.add_argument("--out", required=True)
    ap.add_argument("-D", dest="defines", action="append", default=[])
    ap.add_argument("--newlib-printf", action="store_true",
                    help="use newlib-nano printf instead of Mbed's minimal-printf (which small parts need)")
    ap.add_argument("sources", nargs="+")
    a = ap.parse_args()

    mbed = os.path.abspath(a.mbed)
    targets = json.load(open(os.path.join(mbed, "targets", "targets.json")))
    target = resolve_target(targets, a.target)
    app_json = os.path.join(os.path.dirname(os.path.abspath(a.sources[0])), "mbed_app.json")
    config_h, params = build_config(mbed, target, app_json if os.path.exists(app_json) else None)
    os.makedirs(a.out, exist_ok=True)
    open(os.path.join(a.out, "mbed_config.h"), "w").write(config_h)

    defines = ["TARGET_" + l for l in sorted(target["labels"])] + ["DEVICE_%s=1" % d for d in target["device_has"]]
    defines += target["core_macros"] + target["macros"] + ["TOOLCHAIN_GCC_ARM", "TOOLCHAIN_GCC", "__MBED__=1",
                                                          "MBED_BUILD_TIMESTAMP=0", "TARGET_LIKE_MBED"]
    if target["device_name"]:
        defines.append("TARGET_" + a.target)
    defines += a.defines
    wraps = []
    if not a.newlib_printf:
        defines.append("MBED_MINIMAL_PRINTF")
        wraps = ["-Wl,--wrap," + f for f in ("printf", "sprintf", "snprintf", "vprintf", "vsprintf", "vsnprintf",
                                             "fprintf", "vfprintf")]
    sources, includes = collect(mbed, target["labels"])
    sources = [s for s in sources if not s.endswith(("mbed_lp_ticker_wrapper.cpp", "LowPowerTickerWrapper.cpp"))]
    program = [os.path.abspath(s) for s in a.sources]
    # a program can ask for link options in a "// mbed-build: <options>" line (e.g. -Wl,--wrap,SystemInit)
    extra_link = []
    for line in open(program[0], errors="replace"):
        if line.startswith("// mbed-build:"):
            extra_link += line.split(":", 1)[1].split()
    includes = [a.out, os.path.dirname(program[0])] + includes

    profile = json.load(open(os.path.join(mbed, "tools", "profiles", "release.json")))["GCC_ARM"]
    gcc = os.path.join(a.gcc, "bin", "arm-none-eabi-")
    cpu = ["-mcpu=" + target["cpu"], "-mthumb"]
    common = profile["common"] + cpu + ["-include", os.path.join(a.out, "mbed_config.h")] + \
        ["-D" + d for d in defines] + ["-I" + i for i in includes]
    cache = os.path.join(os.path.dirname(os.path.abspath(a.out)), "mbed_objects", a.target)
    os.makedirs(cache, exist_ok=True)
    objects = []
    for src in sources + program:
        if src.endswith(".cpp"):
            cmd = [gcc + "g++"] + common + profile["cxx"]
        elif src.endswith((".S", ".s")):
            cmd = [gcc + "gcc"] + common + profile["asm"]
        else:
            cmd = [gcc + "gcc"] + common + profile["c"]
        key = hashlib.sha1((src + "\0" + " ".join(cmd) + "\0" + config_h + "\0" +
                            str(os.path.getmtime(src))).encode()).hexdigest()[:16]
        obj = os.path.join(cache, os.path.basename(src) + "." + key + ".o")
        if not os.path.exists(obj):
            run(cmd + [src, "-o", obj, "-MF", obj + ".d"])
        objects.append(obj)

    # the target's linker script through the preprocessor
    ld = [s for s in collect_linker(mbed, target["labels"])]
    if not ld:
        sys.exit("no GCC linker script for " + a.target)
    stack = params.get("target.boot-stack-size", [None, None])[1]
    script = os.path.join(a.out, "linker.ld")
    run([gcc + "gcc", "-E", "-P", "-x", "c"] + (["-DMBED_BOOT_STACK_SIZE=" + str(stack)] if stack else []) +
        [ld[0], "-o", script])
    # newer GNU ld reads ".=" inside an output section as a file name: write it as ". ="
    text = open(script).read()
    open(script, "w").write(re.sub(r"(^|\s)\.=", r"\1. =", text, flags=re.M))
    elf = os.path.join(a.out, "program.elf")
    # the gcc driver: g++ would add -lstdc++, which nano.specs turns into a library this newlib lacks
    run([gcc + "gcc"] + cpu + profile["ld"] + wraps + extra_link + ["--specs=nano.specs", "-T", script, "-o", elf,
         "-Wl,-Map=" + os.path.join(a.out, "program.map"), "-Wl,--start-group"] + objects +
        ["-l:libsupc++.a", "-lm", "-lc", "-lgcc", "-lnosys", "-Wl,--end-group"])
    size = run([gcc + "size", elf]).stdout.splitlines()[-1].split()
    print("%s: text %s, data %s, bss %s" % (elf, size[0], size[1], size[2]))


def collect_linker(mbed, labels):
    found = []
    for root, dirs, files in os.walk(os.path.join(mbed, "targets")):
        dirs[:] = sorted(d for d in dirs if wanted_dir(d, labels))
        found += [os.path.join(root, f) for f in files if f.endswith(".ld")]
    return found


if __name__ == "__main__":
    main()
