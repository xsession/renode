#!/usr/bin/env python3
#
# Copyright (c) 2026 embeddyn contributors
# This file is licensed under the MIT License.
#
"""Build the bare-metal ATmega test programs (*.c here) with avr-gcc and run them on the ATmega platforms.

Every program is built for every part in PARTS (or the parts named with --parts) and run in one Renode process per
part. Directive comments in the source drive the run, in order:

    run: <seconds>               run the emulation
    monitor: <command>           a monitor command; {adc}, {uart}, {int0port}, {int0bit} name the part's blocks
    uart-in: <text>              send the text to the UART, byte by byte
    expect: <symbol> = <value> [+- <tolerance>]   a global variable after the run (size from avr-nm)
    expect-uart: <regex>         the UART output must match (re.search, DOTALL; CR removed, write \n)
    families: classic old xt     only on these families (default: all)

    AVR_GCC=<avr-gcc> RENODE_BIN=<renode> ./run_tests.py [--parts atmega328p,atmega16] [tests...]

AVR_GCC defaults to avr-gcc on PATH; avr-nm is taken from the same directory.
"""

import argparse
import os
import re
import shutil
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, '..', '..', '..'))
PLATFORMS = os.path.join(ROOT, 'platforms', 'cpus', 'microchip')

# part: (family, uart, adc, int0 port, int0 bit)
PARTS = {
    'atmega48': None, 'atmega88': None, 'atmega8': None,     # core only (no platform description yet)
    'atmega328p': ('classic', 'usart0', 'adc', 'portd', 2),
    'atmega32u4': ('classic', 'usart1', 'adc', 'portd', 0),
    'atmega2560': ('classic', 'usart0', 'adc', 'portd', 0),
    'atmega164p': ('classic', 'usart0', 'adc', 'portd', 2),
    'atmega324p': ('classic', 'usart0', 'adc', 'portd', 2),
    'atmega644p': ('classic', 'usart0', 'adc', 'portd', 2),
    'atmega1284p': ('classic', 'usart0', 'adc', 'portd', 2),
    'atmega16': ('old', 'usart', 'adc', 'portd', 2),
    'atmega32': ('old', 'usart', 'adc', 'portd', 2),
    'atmega4809': ('xt', 'usart0', 'adc0', 'portd', 2),
    'atmega4808': ('xt', 'usart0', 'adc0', 'portd', 2),
    'atmega3209': ('xt', 'usart0', 'adc0', 'portd', 2),
    'atmega3208': ('xt', 'usart0', 'adc0', 'portd', 2),
    'atmega1609': ('xt', 'usart0', 'adc0', 'portd', 2),
    'atmega1608': ('xt', 'usart0', 'adc0', 'portd', 2),
    'atmega809': ('xt', 'usart0', 'adc0', 'portd', 2),
    'atmega808': ('xt', 'usart0', 'adc0', 'portd', 2),
}
DEFAULT_PARTS = [p for p, v in PARTS.items() if v]


def tool(name):
    gcc = os.environ.get('AVR_GCC') or shutil.which('avr-gcc')
    if not gcc:
        sys.exit('avr-gcc not found: set AVR_GCC')
    return gcc if name == 'gcc' else os.path.join(os.path.dirname(gcc), 'avr-' + name)


def build(source, part, out):
    elf = os.path.join(out, '%s-%s.elf' % (os.path.splitext(os.path.basename(source))[0], part))
    subprocess.run([tool('gcc'), '-mmcu=' + part, '-DF_CPU=16000000UL', '-Os', '-g', '-std=gnu99', '-Wall',
                    '-I', HERE, '-o', elf, source], check=True)
    symbols = {}
    for line in subprocess.run([tool('nm'), '-S', elf], check=True, capture_output=True, text=True).stdout.splitlines():
        f = line.split()
        if len(f) == 4 and f[2] in 'bBdD':
            symbols[f[3]] = (int(f[0], 16), int(f[1], 16))
    return elf, symbols


def directives(source):
    text = open(source).read()
    return re.findall(r'^\s*\*?\s*(run|monitor|uart-in|expect|expect-uart|families):\s*(.*?)\s*$', text, re.M)


def run_part(part, sources, out, renode):
    family, uart, adc, int0port, int0bit = PARTS[part]
    names = dict(adc=adc, uart=uart, int0port=int0port, int0bit=int0bit)
    lines, plan, build_failures = [], [], []
    for source in sources:
        steps = directives(source)
        fams = [a.split() for k, a in steps if k == 'families']
        if fams and family not in fams[0]:
            continue
        test = os.path.splitext(os.path.basename(source))[0]
        try:
            elf, symbols = build(source, part, out)
        except subprocess.CalledProcessError:
            build_failures.append((part, test, ['build failed']))
            continue
        uart_file = os.path.join(out, '%s-%s.uart' % (test, part))
        if os.path.exists(uart_file):
            os.remove(uart_file)
        lines += ['mach create "%s"' % test,
                  'machine LoadPlatformDescription @%s' % os.path.join(PLATFORMS, part + '.repl'),
                  'sysbus LoadELF @%s' % elf,
                  '%s CreateFileBackend @%s true' % (uart, uart_file)]
        checks = []
        for kind, arg in steps:
            arg = arg.format(**names)
            if kind == 'run':
                lines.append('emulation RunFor "%.6f"' % float(arg))
            elif kind == 'monitor':
                lines.append(arg)
            elif kind == 'uart-in':
                lines += ['%s WriteChar %d' % (uart, ord(c)) for c in arg]
            elif kind == 'expect':
                m = re.match(r'(\w+)\s*=\s*(\S+)(?:\s*\+-\s*(\S+))?', arg)
                symbol, want, tol = m.group(1), int(m.group(2), 0), int(m.group(3) or '0', 0)
                address, size = symbols[symbol]
                read = {1: 'ReadByte', 2: 'ReadWord', 4: 'ReadDoubleWord'}[size]
                tag = '@%s.%d' % (test, len(checks))
                lines += ['echo "%s"' % tag, 'sysbus %s 0x%X' % (read, 0x800000 | (address & 0xFFFF))]
                checks.append(('value', tag, symbol, want, tol))
            elif kind == 'expect-uart':
                checks.append(('uart', arg))
        lines += ['mach clear', 'mach rem "%s"' % test]
        plan.append((test, uart_file, checks))
    if not plan:
        return build_failures
    lines.append('quit')
    script = os.path.join(out, part + '.resc')
    with open(script, 'w') as f:
        f.write('\n'.join(lines) + '\n')
    r = subprocess.run([renode, '--disable-xwt', '--console', '--plain', '-e', 'include @' + script],
                       capture_output=True, text=True, timeout=600, stdin=subprocess.DEVNULL)
    log = r.stdout + r.stderr
    with open(os.path.join(out, part + '.log'), 'w') as f:
        f.write(log)
    results = list(build_failures)
    for test, uart_file, checks in plan:
        failures = []
        for c in checks:
            if c[0] == 'value':
                _, tag, symbol, want, tol = c
                # Renode's log lines may run into the echoed tag: take the first line after it that is only a number
                m = re.search(re.escape(tag) + r'.*?^\s*(0x[0-9A-Fa-f]+|\d+)\s*$', log, re.M | re.S)
                got = int(m.group(1), 0) if m else None
                if got is None or abs(got - want) > tol:
                    failures.append('%s = %s, want %d%s' % (symbol, got, want, ' +- %d' % tol if tol else ''))
            else:
                text = open(uart_file, errors='replace').read().replace('\r', '') if os.path.exists(uart_file) else ''
                if not re.search(c[1], text, re.S):
                    failures.append('uart %r does not match %r' % (text[-200:], c[1]))
        m = re.search(r'There was an error executing command.*\n.*', log)
        if m and not failures:
            failures.append('monitor: ' + m.group(0).strip())
        results.append((part, test, failures))
    return results


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--parts', default=','.join(DEFAULT_PARTS))
    ap.add_argument('--keep', action='store_true', help='keep the build directory')
    ap.add_argument('tests', nargs='*')
    args = ap.parse_args()
    renode = os.environ.get('RENODE_BIN') or os.environ.get('RENODE') or shutil.which('renode')
    if not renode:
        sys.exit('set RENODE_BIN')
    sources = sorted(os.path.join(HERE, t if t.endswith('.c') else t + '.c') for t in args.tests) or \
        sorted(os.path.join(HERE, f) for f in os.listdir(HERE) if f.endswith('.c'))
    out = tempfile.mkdtemp(prefix='avrtest-')
    failed = 0
    total = 0
    for part in args.parts.split(','):
        for part_, test, failures in run_part(part, sources, out, renode):
            total += 1
            print('%-5s %-12s %-10s %s' % ('ok' if not failures else 'FAIL', part_, test, '; '.join(failures)))
            failed += bool(failures)
    print('%d/%d passed%s' % (total - failed, total, '' if not args.keep else ' (build files in %s)' % out))
    if not args.keep:
        shutil.rmtree(out, ignore_errors=True)
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
