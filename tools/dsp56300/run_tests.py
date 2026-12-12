#!/usr/bin/env python3
#
# Copyright (c) 2026 embeddyn contributors
# This file is licensed under the MIT License.
#
"""Run the DSP56300 test programs (tests/*.asm) on the DSP56303 platform in Renode.

Each program is assembled with asm56.py and loaded into the P/X/Y RAM of platforms/cpus/<platform>.repl
(`; platform: dsp56362`; default dsp56303). Then its directive comments run in
order: `; run: <seconds>` runs the emulation, `; monitor: <command>` sends a monitor command (e.g. the host side of
the HI08), `; check: <command> = <value>` compares the number a monitor command prints, `; check-text: <command> = <text>`
the text it prints. At the end the
`; expect: x:$addr=$value` lines are checked.

    RENODE=<renode launcher> ./run_tests.py [tests...]
"""

import os
import re
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, '..', '..'))
sys.path.insert(0, HERE)
from asm56 import assemble  # noqa: E402

BASE = {'p': 0x00000000, 'x': 0x04000000, 'y': 0x08000000}


def bus(space, address):
    return BASE[space] + (address << 2)


def run_one(path, renode):
    source = open(path).read()
    image = assemble(source)
    expects = [(s.lower(), int(a, 16), int(v, 16))
               for s, a, v in re.findall(r'^;\s*expect:\s*([pxy]):\$([0-9a-fA-F]+)=\$([0-9a-fA-F]+)', source, re.M)]
    m = re.search(r'^;\s*platform:\s*(\S+)', source, re.M)
    platform = m.group(1) if m else 'dsp56303'
    lines = ['mach create "dsp"', f'machine LoadPlatformDescription @{ROOT}/platforms/cpus/{platform}.repl']
    for space, mem in image.items():
        for address, word in sorted(mem.items()):
            lines.append(f'sysbus WriteDoubleWord {bus(space, address):#x} {word:#x}')
    lines.append('cpu PC 0')
    checks = []
    steps = re.findall(r'^;\s*(run|monitor|check|check-text):\s*(.*?)\s*$', source, re.M)
    if not any(kind == 'run' for kind, _ in steps):
        steps.insert(0, ('run', '0.0001'))
    for kind, arg in steps:
        if kind == 'run':
            lines.append(f'emulation RunFor "{float(arg.split()[0]):.6f}"')
        elif kind == 'monitor':
            lines.append(arg)
        elif kind == 'check':                   # check: <monitor command> = <value> [comment]
            command, want = arg.rsplit('=', 1)
            lines += [f'echo "@check{len(checks)}"', command.strip()]
            checks.append((command.strip(), int(want.split()[0].replace('$', '0x'), 0)))
        else:                                   # check-text: <monitor command> = <text>
            command, want = arg.split('=', 1)
            lines += [f'echo "@check{len(checks)}"', command.strip()]
            checks.append((command.strip(), want.strip()))
    lines.append('echo "@end"')
    for space, address, _ in expects:
        lines += [f'echo "@{space}:{address:x}"', f'sysbus ReadDoubleWord {bus(space, address):#x}']
    lines.append('quit')
    with tempfile.NamedTemporaryFile('w', suffix='.resc', delete=False) as f:
        f.write('\n'.join(lines) + '\n')
        script = f.name
    try:
        out = subprocess.run([renode, '--disable-gui', '--console', '-e', f'include @{script}'],
                             capture_output=True, text=True, timeout=120).stdout
    except subprocess.TimeoutExpired as e:
        # a failing monitor command stops the script before `quit`
        out = e.stdout.decode(errors='replace') if isinstance(e.stdout, bytes) else (e.stdout or '')
        errors = [l for l in out.splitlines() if 'error' in l.lower() or 'no such' in l.lower()]
        return ['Renode did not finish the script (a monitor command failed?)'] + errors[-3:]
    finally:
        os.unlink(script)
    text = re.sub(r'\x1b\[[0-9;]*m', '', out).replace('\ufeff', '')
    blocks = {}
    for key, body in re.findall(r'^@([a-z0-9:]+)\s*\n(.*?)(?=^@|\Z)', text, re.M | re.S):
        blocks[key] = '\n'.join(l for l in body.splitlines() if l.strip() and not l.startswith('['))
    values = {k: int(m.group(0), 16) for k, v in blocks.items() for m in [re.search(r'0x[0-9A-Fa-f]+', v)] if m}
    failures = []
    for i, (command, want) in enumerate(checks):
        if isinstance(want, str):
            got = blocks.get(f'check{i}', '').strip()
            if got != want:
                failures.append(f'{command} = {got!r}, expected {want!r}')
            continue
        got = values.get(f'check{i}')
        if got != want:
            failures.append(f'{command} = {"-" if got is None else "0x%x" % got}, expected 0x{want:x}')
    for space, address, want in expects:
        got = values.get(f'{space}:{address:x}')
        if got != want:
            failures.append(f'{space}:${address:x} = {"-" if got is None else "$%06x" % got}, expected ${want:06x}')
    return failures


def main():
    renode = os.environ.get('RENODE', os.path.join(ROOT, 'renode'))
    tests = sys.argv[1:] or sorted(os.path.join(HERE, 'tests', t) for t in os.listdir(os.path.join(HERE, 'tests'))
                                   if t.endswith('.asm'))
    failed = 0
    for t in tests:
        failures = run_one(t, renode)
        print(f'{"PASS" if not failures else "FAIL"} {os.path.basename(t)}')
        for f in failures:
            print('    ' + f)
        failed += bool(failures)
    print(f'{len(tests) - failed}/{len(tests)} passed')
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
