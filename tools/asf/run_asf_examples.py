#!/usr/bin/env python3
"""Build and run Atmel Software Framework 3 (ASF3) examples of a spec file on a Renode board.

    ASF=<xdk-asf-3.52.0> GCC_ARM=<gcc with newlib> RENODE=<dir with Renode.dll> \
    python3 run_asf_examples.py [-j N] examples_samd10.txt [name ...]

The spec format and the checks are those of tools/mcux/run_mcux_examples.py, with these settings:
  part samd10d14am          build every example for this part (retargets e.g. SAMD11 Xplained Pro examples)
  board platforms/boards/microchip/samd10_xplained_mini.repl
  uart sysbus.sercom2
  port sysbus.port
  <path> | <seconds> | <checks...>   path of the example under the ASF root, without /gcc
A path tests/<name> builds tools/asf/tests/<name>.c on the DMA quick start's project (TESTS_BASE).
And one more setup item:
  define:HEADER:OLD:NEW     build with HEADER's '#define OLD' turned into '#define NEW' (an example's variant)
"""
import fcntl
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "mcux"))
import run_mcux_examples as runner  # noqa: E402

ASF = os.environ.get("ASF", "")
OUT = os.path.join(os.environ.get("TMPDIR", "/tmp"), "asf_examples")


def build(config, name, checks=None):
    swaps = [c[7:] for c in (checks or []) if c.startswith("define:")]
    out = os.path.join(OUT, name.replace("/", "_") + "".join("_" + s.split(":")[-1] for s in swaps))
    project = os.path.join(ASF, name, "gcc")
    extra = []
    if name.startswith("tests/"):
        # a test program of ours (tests/<name>.c) built on the project TESTS_BASE names
        base, main = TESTS_BASE
        project = os.path.join(ASF, base, "gcc")
        extra = ["--source", main + "=" + os.path.join(HERE, name + ".c")]
    cmd = [sys.executable, os.path.join(HERE, "build_asf.py"), "--asf", ASF, "--gcc", runner.GCC, "--out", out]
    if config.get("part"):
        cmd += ["--part", config["part"]]
    for swap in swaps:
        cmd += ["--swap-define", swap]
    cmd += extra
    # lines that use the same build wait for each other
    os.makedirs(OUT, exist_ok=True)
    with open(out + ".lock", "w") as lock:
        fcntl.flock(lock, fcntl.LOCK_EX)
        r = subprocess.run(cmd + [project], capture_output=True, text=True)
    if r.returncode != 0:
        return None, (r.stdout + r.stderr)[-1500:]
    return os.path.join(out, "example.elf"), ""


# test programs use the DMA quick start's project (system_init, DMA, events, EIC and port drivers), its main file
# replaced
TESTS_BASE = ("sam0/drivers/dma/quick_start/samd11_xplained_pro", "qs_dma_basic.c")

runner.build = build
runner.HERE = HERE

if __name__ == "__main__":
    runner.main()
