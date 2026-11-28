#!/usr/bin/env python3
"""Build and run StellarisWare board examples of a spec file on a Renode board.

    STELLARISWARE=<StellarisWare> GCC_ARM=<gcc with newlib> RENODE=<dir with Renode.dll> \
    python3 run_stellaris_examples.py [-j N] examples_ek-lm3s2965.txt [name ...]

The spec format and the checks are those of tools/mcux/run_mcux_examples.py, with these settings:
  boards ek-lm3s2965          the folder under StellarisWare/boards
  board platforms/boards/ti/ek-lm3s2965.repl
  uart sysbus.uart0
  port sysbus.gpioPortG       the port the pin checks (duty:, pinedges:) watch
  <example> | <seconds> | <checks...>      a board example, or peripherals/<folder>/<name> (examples/peripherals)
"""
import fcntl
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "mcux"))
import run_mcux_examples as runner  # noqa: E402

SW = os.environ.get("STELLARISWARE", "")
OUT = os.path.join(os.environ.get("TMPDIR", "/tmp"), "stellaris_examples")


def build(config, name, checks=None):
    out = os.path.join(OUT, config.get("boards", "") + "_" + name.replace("/", "_"))
    os.makedirs(OUT, exist_ok=True)
    with open(out + ".lock", "w") as lock:
        fcntl.flock(lock, fcntl.LOCK_EX)
        # peripherals/<folder>/<file>: one of examples/peripherals, built as a program of its own
        target = (os.path.join(SW, "examples", name + ".c") if name.startswith("peripherals/")
                  else os.path.join(SW, "boards", config.get("boards", ""), name))
        r = subprocess.run([sys.executable, os.path.join(HERE, "build_stellaris.py"), "--sw", SW, "--gcc", runner.GCC,
                            "--out", out, target], capture_output=True, text=True)
    if r.returncode != 0:
        return None, (r.stdout + r.stderr)[-1500:]
    return os.path.join(out, "example.elf"), ""


runner.build = build
runner.HERE = HERE

if __name__ == "__main__":
    runner.main()
