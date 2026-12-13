#!/usr/bin/env python3
#
# Copyright (c) 2026 embeddyn contributors
# This file is licensed under the MIT License.
#
"""Compare a real ATmega328P with Renode: compare.c runs on both, and every line they print is compared.

    RENODE_BIN=... AVR_GCC=<bin>/avr-gcc ./compare.py --build compare.elf       builds and runs it in Renode only
    ... ./compare.py compare.elf --serial /dev/ttyUSB0                                  and on the board (already programmed)
    ... ./compare.py compare.elf --board board.txt                                      and compares with a saved output

Program the board with any tool, e.g. `avrdude -c arduino -p m328p -P /dev/ttyUSB0 -b 57600 -U flash:w:compare.elf`; save
what is in it first. Opening the serial port resets an Arduino. board-atmega328p.txt is the output of a real chip
(ATmega328P on an Arduino Nano, 16 MHz crystal).
"""
import argparse
import os
import re
import socket
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))


def build(elf):
    gcc = os.environ.get('AVR_GCC', 'avr-gcc')         # the program, as for run_tests.py, or its folder
    if os.path.isdir(gcc):
        gcc = os.path.join(gcc, 'avr-gcc')
    subprocess.run([gcc, '-mmcu=atmega328p', '-DF_CPU=16000000UL', '-Os', '-o', elf, os.path.join(HERE, 'compare.c')], check=True)


def cut(text):
    """From BEGIN to END of the last run in the text."""
    runs = re.findall(r'BEGIN\r?\n(.*?)END', text, re.S)
    return runs[-1].splitlines() if runs else None


def renode(elf, seconds=1800):
    with socket.socket() as s:
        s.bind(('127.0.0.1', 0))
        port = s.getsockname()[1]
    script = ['mach create', 'machine LoadPlatformDescription @platforms/cpus/microchip/atmega328p.repl',
              'emulation CreateServerSocketTerminal %d "term" false' % port, 'connector Connect sysbus.usart0 term',
              'sysbus LoadELF @%s' % os.path.abspath(elf)]
    p = subprocess.Popen([os.environ.get('RENODE_BIN', 'renode'), '--disable-gui', '--plain', '--console'], stdin=subprocess.PIPE,
                         stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, text=True)
    try:
        p.stdin.write('\n'.join(script) + '\n')
        p.stdin.flush()
        for _ in range(600):
            try:
                s = socket.create_connection(('127.0.0.1', port), 1)
                break
            except OSError:
                time.sleep(0.2)
        else:
            sys.exit('Renode does not start')
        p.stdin.write('start\n')
        p.stdin.flush()
        return listen(s.recv, seconds)
    finally:
        p.kill()


def listen(read, seconds):
    text, until = b'', time.time() + seconds
    while time.time() < until:
        try:
            text += read(4096)
        except (TimeoutError, socket.timeout):
            pass
        if b'END' in text:
            return cut(text.decode('ascii', 'replace'))
    sys.exit('no END after %d s; the last of it:\n%s' % (seconds, text[-1500:].decode('ascii', 'replace')))


def serial_port(name, seconds=300):
    import serial
    with serial.Serial(name, 57600, timeout=0.5) as port:
        return listen(port.read, seconds)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('elf')
    ap.add_argument('--build', action='store_true')
    ap.add_argument('--serial')
    ap.add_argument('--board', default=None)
    ap.add_argument('--save', help="write the board's output here")
    args = ap.parse_args()
    if args.build:
        build(args.elf)
    if args.serial:
        board = serial_port(args.serial)
        if args.save:
            open(args.save, 'w').write('BEGIN\n' + '\n'.join(board) + '\nEND\n')
    else:
        board = cut(open(args.board or os.path.join(HERE, 'board-atmega328p.txt')).read())
    ours = renode(args.elf)
    different = 0
    if len(board) != len(ours):
        print('%d lines from the board, %d from Renode' % (len(board), len(ours)))
        different += 1
    for a, b in zip(board, ours):
        if a.startswith('~'):
            print('  board %-24s Renode %s' % (a[1:], b[1:]))
        elif a != b:
            different += 1
            print('DIFFERENT\n  board  %s\n  Renode %s' % (a, b))
    shown = sum(a.startswith('~') for a in board)
    print('%d of %d lines agree, %d are only shown' % (len(board) - shown - different, len(board) - shown, shown))
    return bool(different)


if __name__ == '__main__':
    sys.exit(main())
