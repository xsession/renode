#!/usr/bin/env python3
#
# Copyright (c) 2026 embeddyn contributors
# This file is licensed under the MIT License.
#
"""Compare Renode's AVR core with GDB's own AVR simulator (sim/avr), instruction by instruction.

One avr-gdb built with --enable-sim runs the same ELF twice: once on 'target sim', once on Renode's GDB server
('target remote'). Both stop at a breakpoint (main by default), then single-step N instructions and print PC, r0-r31,
SREG and SP after every step; the first difference is reported. The simulator stays an external program (GPL): it is
only run, never linked or copied.

Build the oracle gdb (no root, keep it off the root disk):
    <gdb source>/configure --target=avr --enable-sim --disable-gdbserver --with-expat ... && make all-gdb
(see embeddyn tools/gdb-mcu/build.sh for the source and options), then:
    RENODE_BIN=... ./compare_sim.py --gdb <build>/gdb/gdb program.elf
Programs should compute without peripherals: sim/avr has no timers/USART (I/O writes land in plain memory), so
anything that waits on a flag or takes an interrupt diverges. tests/isa_c.c is such a program.
"""
import argparse
import os
import re
import socket
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, '..', '..'))
REGS = ['pc'] + ['r%d' % i for i in range(32)] + ['SREG', 'SP']


def gdb_script(target, start, steps):
    fmt = 'T' + ' %x' * len(REGS) + '\\n'
    args = ', '.join('$' + r for r in REGS)
    return '\n'.join([
        'set pagination off', 'set confirm off', 'set tcp connect-timeout 120',
        target,
        'load' if target == 'target sim' else '',
        'break %s' % start,
        'run' if target == 'target sim' else 'continue',
        'delete',
        'set $i = 0',
        'while $i < %d' % steps,
        '  printf "%s", %s' % (fmt, args),
        '  stepi',
        '  set $i = $i + 1',
        'end',
        '  printf "%s", %s' % (fmt, args),
        'detach' if target != 'target sim' else 'kill',
    ]) + '\n'


def trace(gdb, data_dir, elf, script, tmp, name):
    path = os.path.join(tmp, name + '.gdb')
    with open(path, 'w') as f:
        f.write(script)
    cmd = [gdb, '-nx', '-batch'] + (['--data-directory', data_dir] if data_dir else []) + ['-x', path, elf]
    r = subprocess.run(cmd, capture_output=True, text=True, timeout=3600)
    rows = [l.split()[1:] for l in r.stdout.splitlines() if l.startswith('T ')]
    if not rows:
        sys.exit('%s: no trace\n%s' % (name, (r.stdout + r.stderr)[-2000:]))
    return rows


def free_port():
    with socket.socket() as s:
        s.bind(('127.0.0.1', 0))
        return s.getsockname()[1]


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('elf')
    ap.add_argument('--gdb', required=True, help='avr-gdb built with --enable-sim')
    ap.add_argument('--data-directory', help="the gdb's data directory, for a gdb run from its build tree")
    ap.add_argument('--platform', default='platforms/cpus/microchip/atmega328p.repl')
    ap.add_argument('--start', default='main', help='breakpoint both runs stop at before stepping')
    ap.add_argument('--steps', type=int, default=3000)
    args = ap.parse_args()
    renode = os.environ.get('RENODE_BIN')
    if not renode:
        sys.exit('set RENODE_BIN')
    elf = os.path.abspath(args.elf)
    data_dir = args.data_directory or os.path.join(os.path.dirname(args.gdb), 'data-directory')
    data_dir = data_dir if os.path.isdir(data_dir) else None
    with tempfile.TemporaryDirectory(prefix='avr-compare-') as tmp:
        sim = trace(args.gdb, data_dir, elf, gdb_script('target sim', args.start, args.steps), tmp, 'sim')
        port = free_port()
        resc = os.path.join(tmp, 'r.resc')
        with open(resc, 'w') as f:
            # the core waits at the reset vector until gdb attaches
            f.write('mach create "m"\nmachine LoadPlatformDescription @%s\nsysbus LoadELF @%s\n'
                    'cpu ExecutionMode SingleStep\nmachine StartGdbServer %d true\n' % (args.platform, elf, port))
        proc = subprocess.Popen([renode, '--disable-xwt', '--console', '--plain', '-e', 'include @' + resc], cwd=ROOT,
                                stdin=subprocess.PIPE, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        try:
            emu = trace(args.gdb, data_dir, elf, gdb_script('target remote :%d' % port, args.start, args.steps), tmp,
                        'renode')
        finally:
            try:
                proc.communicate(b'quit\n', timeout=30)
            except subprocess.TimeoutExpired:
                proc.kill()
    for n, (a, b) in enumerate(zip(sim, emu)):
        diff = [(REGS[i], x, y) for i, (x, y) in enumerate(zip(a, b)) if int(x, 16) != int(y, 16)]
        if diff:
            print('step %d differs (sim / renode): %s' % (n, ', '.join('%s %s/%s' % d for d in diff)))
            if n:
                print('previous pc %s' % sim[n - 1][0])
            return 1
    if len(sim) != len(emu):
        print('traces differ in length: sim %d, renode %d' % (len(sim), len(emu)))
        return 1
    print('%d steps identical (pc, r0-r31, SREG, SP)' % (len(sim) - 1))
    return 0


if __name__ == '__main__':
    sys.exit(main())
