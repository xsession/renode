#!/usr/bin/env python3
#
# Copyright (c) 2026 embeddyn contributors
# This file is licensed under the MIT License.
#
"""Build the CPU32 test programs (tests/t_*.c, tests/t_*.S) with a GNU m68k toolchain and run them on
platforms/cpus/mc68331.repl in Renode.

C programs are linked with tests/crt0.S; a program whose header has the word `standalone` brings its own vector
table. Both use tests/link.ld (512 Kbytes ROM at 0, 256 Kbytes RAM at 0x100000). Header directives:
`run: <seconds>`, `expect: 0xADDR=0xVALUE` (a 32-bit read), `expect-min: 0xADDR=<n>` (at least n),
`expect-uart: <text>` (what the SCI sent, with \\n escapes).

    RENODE=<renode launcher> CPU32_CC=m68k-linux-gnu-gcc ./run_tests.py [tests...]

CPU32_CC defaults to m68k-linux-gnu-gcc (-mcpu=cpu32 is added); CPU32_CFLAGS adds options (e.g. -B<dir> for a
toolchain unpacked without its driver paths).
"""

import glob
import os
import re
import shlex
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, '..', '..'))
TESTS = os.path.join(HERE, 'tests')


def build(path, out):
    cc = shlex.split(os.environ.get('CPU32_CC', 'm68k-linux-gnu-gcc'))
    flags = shlex.split(os.environ.get('CPU32_CFLAGS', ''))
    source = open(path).read()
    files = [path] if 'standalone' in source.split('*/')[0] else [os.path.join(TESTS, 'crt0.S'), path]
    cmd = cc + ['-mcpu=cpu32', '-msoft-float', '-O2', '-g', '-ffreestanding', '-fno-builtin', '-nostdlib', '-static',
                '-fno-pic', '-Wl,--no-warn-execstack', '-Wl,--build-id=none', '-T', os.path.join(TESTS, 'link.ld'),
                '-I', TESTS] + flags + files + ['-o', out]
    subprocess.run(cmd, check=True)


def run_one(path, renode, work):
    source = open(path).read()
    elf = os.path.join(work, os.path.basename(path) + '.elf')
    build(path, elf)
    m = re.search(r'run:\s*([0-9.]+)', source)
    seconds = float(m.group(1)) if m else 0.01
    expects = [(int(a, 16), int(v, 16), False) for a, v in re.findall(r'expect:\s*(0x[0-9a-fA-F]+)=(0x[0-9a-fA-F]+)', source)]
    expects += [(int(a, 16), int(v, 0), True) for a, v in re.findall(r'expect-min:\s*(0x[0-9a-fA-F]+)=(\S+)', source)]
    m = re.search(r'expect-uart:\s*(.*?)\s*$', source, re.M)
    uart = m.group(1).encode().decode('unicode_escape') if m else None
    lines = ['mach create "m68k"', f'machine LoadPlatformDescription @{ROOT}/platforms/cpus/mc68331.repl',
             f'sysbus LoadELF @{elf}', f'emulation RunFor "{seconds:.6f}"']
    for i, (address, _, _) in enumerate(expects):
        lines += [f'echo "@r{i}"', f'sysbus ReadDoubleWord {address:#x}']
    lines += ['echo "@uart"', 'qsm Transmitted', 'echo "@end"', 'quit']
    script = os.path.join(work, 'run.resc')
    with open(script, 'w') as f:
        f.write('\n'.join(lines) + '\n')
    p = subprocess.run([renode, '--disable-gui', '--console', '-e', f'include @{script}'],
                       capture_output=True, text=True, timeout=600)
    out = re.sub(r'\x1b\[[0-9;]*m', '', p.stdout).replace('\r', '').replace('\ufeff', '')
    # drop the log lines, which may come between an echo and the value it labels
    out = '\n'.join(line for line in out.split('\n')
                    if line.strip() and (not re.match(r'^\[\d\d:\d\d:', line) or 'ERROR' in line))
    if os.environ.get('CPU32_DEBUG'):
        print(out)
    failures = []
    for i, (address, want, at_least) in enumerate(expects):
        m = re.search(rf'^@r{i}\n(0x[0-9A-Fa-f]+)', out, re.M)
        got = int(m.group(1), 16) if m else None
        if got is None or (got < want if at_least else got != want):
            failures.append(f'{address:#x}: got {got if got is None else hex(got)}, want {"at least " if at_least else ""}{want:#x}')
    if uart is not None:
        m = re.search(r'^@uart\n(.*?)^@end', out, re.M | re.S)
        got = m.group(1) if m else None
        if got is None or not (got.rstrip('\n') + '\n').startswith(uart):
            failures.append(f'SCI: got {got!r}, want {uart!r}')
    for line in out.splitlines():
        if 'ERROR' in line or 'abort' in line:
            failures.append(line.strip())
    return failures


def main():
    renode = os.environ.get('RENODE', os.path.join(ROOT, 'renode'))
    tests = sys.argv[1:] or sorted(glob.glob(os.path.join(TESTS, 't_*.c')) + glob.glob(os.path.join(TESTS, 't_*.S')))
    failed = 0
    with tempfile.TemporaryDirectory() as work:
        for t in tests:
            failures = run_one(t, renode, work)
            name = os.path.basename(t)
            if failures:
                failed += 1
                print(f'FAIL {name}')
                for f in failures:
                    print('    ' + f)
            else:
                print(f'PASS {name}')
    print(f'{len(tests) - failed}/{len(tests)} passed')
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
