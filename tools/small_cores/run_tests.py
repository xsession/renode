#!/usr/bin/env python3
#
# Copyright (c) 2026 embeddyn contributors
# This file is licensed under the MIT License.
#
"""Programs for the small processor cores (PIC12, PIC16, PIC18, dsPIC30, 8051, STM8) and the ColdFire, compiled and run in Renode.

Each program exercises the chip's peripherals and tells its results on the UART; a case below says what to do from outside
(bytes to the UART, levels at pins) and which lines must come back. For the ColdFire a second program does some thousand integer
operations, and its checksums must be those of the same source compiled for this PC.

    RENODE=<renode launcher> XC8=<xc8-cc> XC16=<xc16-gcc> SDCC=<sdcc> COLDFIRE_CC=<m68k gcc> ./run_tests.py [case...]

The cases whose compiler is not set are skipped. XC8_PACKS is the folder with Microchip's device packs (PIC16Fxxx_DFP ...). SDCC_FLAGS adds options (include and library folders of an unpacked SDCC).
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


def run(seconds):
    return f'emulation RunFor "{seconds:.6f}"'


def typed(text, uart='uart'):
    return [f'sysbus.{uart} WriteChar {ord(c)}' for c in text]


def pulse(pin, low, after, port):
    return [f'sysbus.{port} OnGPIO {pin} false', run(low), f'sysbus.{port} OnGPIO {pin} true', run(after)]


def pic(chip, defines, wants, port='portb', pin=0):
    return dict(tool='XC8', chip=f'microchip/{chip}', source='t_pic.c', uart='uart', define=defines,
                steps=['sysbus.adc SetVoltage 0 1.25', f'sysbus.{port} OnGPIO {pin} false', run(1.0), f'sysbus.{port} OnGPIO {pin} true', run(0.3),
                       f'sysbus.{port} OnGPIO {pin} false', *typed('ABCDE'), run(0.3), f'sysbus.{port} OnGPIO {pin} true', run(0.3)], wants=wants)


def pic18(chip, define, pwm_hz, more=()):
    """t_pic18x.c: the steps of pic() and then the CCP1 PWM (25 %, PR2 = 199 at prescale 1) read from the monitor."""
    case = pic(chip, define, ['START', r'T0=\d+', r'T1=\d+', r'T2=\d+', 'ADC=256', 'EE=220', 'EE255=90', 'PWM', 'READY', 'RX=5', 'LAST=69',
                              'EXT=1', 'SLEEP', 'WOKE=1', 'RST', 'START'])
    case.update(source='t_pic18x.c', more=list(more), numbers=[(0.25, 1e-3), (pwm_hz, 1.0)])
    case['steps'] += ['sysbus.ccp1 DutyCycle', 'sysbus.ccp1 Frequency']
    return case


def pic16x(chip, define, port, pin):
    """t_pic16x.c (PIC16F887 / PIC16F690): the steps of pic(), interrupt-on-change on RB4 and the CCP1 PWM (25 %, 10 kHz at Fosc
    8 MHz). In the same time Timer 0 overflows every 256 cycles, Timer 2 (PR2 99, postscale 2) every 200 and Timer 1 every 65536,
    so T2/T0 = 1.28 and T1 = T0 * 256 / 65536."""
    case = pic(chip, define, ['START', 'OSC=112', r'T0=(\d+)', r'T1=(\d+)', r'T2=(\d+)', 'ADC=256', 'EE=220', 'EE255=90', 'PWM', 'READY',
                              'RX=5', 'LAST=69', 'EXT=1', 'SLEEP', 'WOKE=1', 'IOCREADY', 'IOC=2', 'END'], port, pin)
    case.update(source='t_pic16x.c', numbers=[(0.25, 1e-3), (10000.0, 1.0)], timers=True)
    case['steps'] += ['sysbus.portb OnGPIO 4 true', run(0.05), 'sysbus.portb OnGPIO 4 false', run(0.05), 'sysbus.portb OnGPIO 4 true', run(0.1),
                      'sysbus.ccp1 DutyCycle', 'sysbus.ccp1 Frequency']
    return case


def pic16b(chip, define, int_port, int_pin, pwm, pwm_hz, middle, ioc):
    """t_pic16b.c (PIC16F628A / PIC16F1459): the steps of pic() (an ADC input only on the 1459), interrupt-on-change on RB4 and
    the PWM (CCP1 / PWM1: PR2 99, prescale 1, 25 %); the timers are checked against each other as in pic16x()."""
    steps = (['sysbus.adc SetVoltage 4 1.25'] if chip == 'pic16f1459' else []) + [
        f'sysbus.{int_port} OnGPIO {int_pin} false', 'sysbus.portb OnGPIO 4 true', run(1.0), f'sysbus.{int_port} OnGPIO {int_pin} true', run(0.3),
        f'sysbus.{int_port} OnGPIO {int_pin} false', *typed('ABCDE'), run(0.3), f'sysbus.{int_port} OnGPIO {int_pin} true', run(0.3),
        'sysbus.portb OnGPIO 4 false', run(0.05), 'sysbus.portb OnGPIO 4 true', run(0.3), f'sysbus.{pwm} DutyCycle', f'sysbus.{pwm} Frequency']
    wants = ['START', r'T0=(\d+)', r'T1=(\d+)', r'T2=(\d+)', *middle, 'PWM', 'READY', 'RX=5', 'LAST=69', 'EXT=1', 'SLEEP', 'WOKE=1',
             'IOCREADY', ioc, 'END']
    return dict(tool='XC8', chip=f'microchip/{chip}', source='t_pic16b.c', uart='uart', define=define, steps=steps, wants=wants,
                numbers=[(0.25, 1e-3), (pwm_hz, 1.0)], timers=True)


def pic16e(chip, define, int_port, int_pin, adc_channel):
    """t_enh.c (PIC16F1827 / PIC16F1829): the steps of pic16b() with the ADC on AN<adc_channel>, Timer 4 beside Timer 2 (both PR 99,
    postscale 2: T4 = T2), interrupt-on-change on RB4 (IOCBP4: rising edges only) and the CCP1 PWM (25 %, 40 kHz at Fosc 32 MHz)."""
    steps = [f'sysbus.adc SetVoltage {adc_channel} 1.25', f'sysbus.{int_port} OnGPIO {int_pin} false', 'sysbus.portb OnGPIO 4 false', run(1.0),
             f'sysbus.{int_port} OnGPIO {int_pin} true', run(0.3), f'sysbus.{int_port} OnGPIO {int_pin} false', *typed('ABCDE'), run(0.3),
             f'sysbus.{int_port} OnGPIO {int_pin} true', run(0.3), 'sysbus.portb OnGPIO 4 true', run(0.3), 'sysbus.ccp1 DutyCycle', 'sysbus.ccp1 Frequency']
    # ADC: 1.25 V of 5 V = 256; EE: sum of i*7+3 for i < 8 = 220, EE255 erased
    wants = ['START', r'T0=(\d+)', r'T1=(\d+)', r'T2=(\d+)', r'T4=(\d+)', 'ADC=256', 'EE=220', 'EE255=255', 'PWM', 'READY', 'RX=5', 'LAST=69',
             'EXT=1', 'SLEEP', 'WOKE=1', 'IOCREADY', 'IOC=1', 'END']

    def same_t4(stdout, got, counts):
        return [] if abs(counts.get('T4', -9) - counts.get('T2', 0)) <= 1 else [f'T4={counts.get("T4")} differs from T2={counts.get("T2")}']
    return dict(tool='XC8', chip=f'microchip/{chip}', source='t_enh.c', uart='uart', define=define, steps=steps, wants=wants,
                numbers=[(0.25, 1e-3), (40000.0, 1.0)], timers=True, check=same_t4)


def pic_ram(chip, define, int_pin, change_pin, ram, fcy, pwm_hz=None):
    """t_small.c (PIC16F84A / PIC12F683, no UART): the results are 16 bytes of RAM at <ram>, read through the monitor. INT wakes the
    wait loop and then SLEEP; the pin-change flag on both edges = 2; EE: sum of i*7+3 for i < 8 = 220, the last byte erased."""
    (ip, ib), (cp, cb) = int_pin, change_pin
    steps = [f'sysbus.{ip} OnGPIO {ib} false', f'sysbus.{cp} OnGPIO {cb} true', *(['sysbus.adc SetVoltage 0 1.25'] if pwm_hz else []), run(0.3),
             f'sysbus.{ip} OnGPIO {ib} true', run(0.05), f'sysbus.{ip} OnGPIO {ib} false', run(0.05), f'sysbus.{ip} OnGPIO {ib} true', run(0.05),
             f'sysbus.{cp} OnGPIO {cb} false', run(0.05), f'sysbus.{cp} OnGPIO {cb} true', run(0.3),
             *[f'sysbus ReadByte {hex(0x200000 + ram + i)}' for i in range(16)], *(['sysbus.ccp1 DutyCycle', 'sysbus.ccp1 Frequency'] if pwm_hz else [])]

    def check(stdout, got, counts):
        b = [int(line.strip(), 16) for line in stdout.splitlines() if re.fullmatch(r'\s*0x[0-9A-Fa-f]{2}\s*', line)]
        if len(b) < 16:
            return [f'RAM not read: {b}']
        w = lambda i: b[i] | b[i + 1] << 8
        r = dict(done=b[0], T0=w(1), INT=b[3], PC=b[4], EE=b[5], EELAST=b[6], WOKE=b[7], T1=w(8), T2=w(10), ADC=w(12))
        want = dict(done=0xA5, INT=1, PC=2, EE=220, EELAST=255, WOKE=1, **({'ADC': 256} if pwm_hz else {}))
        failures = [f'{k}={r[k]} (want {v})' for k, v in want.items() if r[k] != v]
        if pwm_hz and (abs(r['T2'] / max(1, r['T0']) - 1.28) > 0.01 or abs(r['T1'] - r['T0'] * 256 / 65536) > 1):
            failures.append(f'timers disagree: T0={r["T0"]} T1={r["T1"]} T2={r["T2"]}')
        # Timer 0 alone (PIC16F84A): its count against the 100 ms delay loop, which the interrupt time stretches (about 16 % at 1 MHz)
        if not pwm_hz and not 100 <= r['T0'] * 256 / fcy * 1000 <= 125:
            failures.append(f'Timer 0 counted {r["T0"] * 256 / fcy * 1000:.1f} ms in a 100 ms delay (want 100 plus the interrupt time)')
        return failures
    return dict(tool='XC8', chip=f'microchip/{chip}', source='t_small.c', uart=None, define=define, steps=steps, wants=[],
                numbers=[(0.25, 1e-3), (pwm_hz, 1.0)] if pwm_hz else [], check=check)


def quadrature(port, a, b, cycles):
    """QEA leading: (A, B) = 10, 11, 01, 00 per cycle - four counts each in x4 mode."""
    return [step for _ in range(cycles) for va, vb in ((1, 0), (1, 1), (0, 1), (0, 0))
            for step in (f'sysbus.{port} OnGPIO {a} {str(bool(va)).lower()}', f'sysbus.{port} OnGPIO {b} {str(bool(vb)).lower()}', run(0.001))]


def dspic30f4011():
    """t4011.c: timers, data EEPROM, QEI, CN, MCPWM and OC1, echo, INT0, sleep. Fcy = 7.3728 MHz x PLL 8 / 4."""
    fcy = 7372800 * 8 / 4
    steps = ['sysbus.porte OnGPIO 8 false', 'sysbus.portb OnGPIO 0 false', 'sysbus.portb OnGPIO 4 false', 'sysbus.portb OnGPIO 5 false', run(0.3),
             *quadrature('portb', 4, 5, 2), run(0.05), 'sysbus.porte OnGPIO 8 true', run(0.01), 'sysbus.porte OnGPIO 8 false', run(0.01),
             'sysbus.portb OnGPIO 0 true', run(0.01), 'sysbus.portb OnGPIO 0 false', run(0.01),
             *[x for c in 'ABCDE' for x in (f'sysbus.uart1 WriteChar {ord(c)}', run(0.002))], run(0.05),   # 4-deep RX FIFO: one at a time
             'sysbus.porte OnGPIO 8 true', run(0.05),
             'sysbus.pwm DutyCycle 1', 'sysbus.pwm DutyCycle 2', 'sysbus.pwm Frequency', 'sysbus.oc1 DutyCycle', 'sysbus.oc1 PwmFrequency',
             'sysbus ReadWord 0x0A00']

    def check(stdout, got, counts):
        failures = [] if abs(counts.get('T1', 0) / max(1, counts.get('T2', 0)) - 2.0) <= 0.02 else [f'T1/T2 = {counts.get("T1")}/{counts.get("T2")}, want 2']
        return failures + ([] if '0x0D0E' in stdout else ['r[0] is not 0xD0E'])
    # EE: 0x1234 from the image, 0xFFFF erased, 0xBEEF written; POS: 2 quadrature cycles x 4; CN: RB0 up and down.
    # MCPWM: PDC1 737 / (2 * 737) = 0.5, PDC2 368 / 1474, Fcy / 737; OC1: 500 / 2000 at Fcy / 2000
    return dict(tool='XC16', chip='microchip/dspic30f4011', source='t4011.c', uart='uart1', define='30F4011', gld='dsPIC30F/gld/p30F4011.gld',
                steps=steps, wants=['START', r'T1=(\d+)', r'T2=(\d+)', 'EE0=4660', 'EEERASED=65535', 'EE=48879', 'PWM', 'QEIREADY', 'POS=8',
                                    'UPDN=1', 'READY', 'RX=5', 'LAST=69', 'EXT=1', 'CN=2', 'SLEEP', 'WOKE=1', 'END'],
                numbers=[(v, max(1e-3, v * 1e-4)) for v in (0.5, 368 / 1474, fcy / 737, 0.25, fcy / 2000)], check=check)


def stm8s105():
    """t_stm8s105.c, after stm8s003: TIM4 100 updates against TIM2 at 20 kHz, ADC, EEPROM, echo, EXTI, HALT wake-up, TIM3 PWM.
    The TIM4 prescaler is buffered until the first update event (RM0016), so its first period is 125 cycles of 16 MHz and the
    100th update comes after 99 ms: TIM2 counts 1980 (+-2 for the start). ADC: 1.25 V of 5 V = 256; EE: sum of i*7+1 for i < 8 = 204."""
    steps = ['sysbus.adc SetVoltage 4 1.25', 'sysbus.portd OnGPIO 3 true', run(0.5), *[x for c in 'ABC' for x in (f'sysbus.uart2 WriteChar {ord(c)}', run(0.001))],
             run(0.1), 'sysbus.portd OnGPIO 3 false', run(0.05), 'sysbus.portd OnGPIO 3 true', run(0.05), 'sysbus.portd OnGPIO 3 false', run(0.1),
             'sysbus.tim3 DutyCycle 1', 'sysbus.tim3 Frequency']

    def check(stdout, got, counts):
        m = re.search(r'T4=100 T2=(\d+)', got)
        return [] if m and 1978 <= int(m[1]) <= 1982 else [f'T2 for 100 TIM4 ticks: {m and m[1]} (want 1980 +- 2)']
    return dict(tool='SDCC', chip='st/stm8s105k4', source='t_stm8s105.c', uart='uart2', flags='-mstm8 --std-sdcc11', steps=steps,
                wants=['START', r'T4=100 T2=\d+', 'ADC=256', 'EE=204', 'READY', 'RX=3 C', 'EXT=1', 'WOKE=1', 'END'],
                numbers=[(0.25, 1e-3), (1000.0, 0.5)], check=check)


EE = 'ee: Miscellaneous.AT24Cxx @ i2c 0x50 {{ sizeKbits: {} }}\nflashchip: Miscellaneous.W25Qxx @ spi {}\n'
COMMON = [r'EE=220', 'READY', 'RX=5', 'LAST=69', 'SLEEP', 'WOKE=1']
CASES = {
    'pic16f877a': pic('pic16f877a', '16F877A', ['START', 'T0=33\\d\\d', 'T1=13', 'T2=42\\d\\d', 'ADC=256', *COMMON, 'END']),
    'pic16f887': pic16x('pic16f887', '16F887', 'portb', 0),
    'pic16f690': pic16x('pic16f690', '16F690', 'porta', 2),
    # EE: sum of i*7+3 for i < 8 = 220, EE127 erased; IOC: RBIF on both edges (RB4 high -> low -> high) = 2
    'pic16f628a': pic16b('pic16f628a', '16F628A', 'portb', 0, 'ccp1', 10000.0, ['EE=220', 'EE127=255'], 'IOC=2'),
    # ADC: 1.25 V of 5 V = 256; an erased flash row reads 0x3FFF; FLASH = 3 * (0 + ... + 31) = 1488; IOCBP4: rising edges only = 1
    'pic16f1459': pic16b('pic16f1459', '16F1459', 'portc', 1, 'pwm1', 40000.0, ['ADC=256', 'ERASED=16383', 'FLASH=1488'], 'IOC=1'),
    'pic12f1822': pic('pic12f1822', '12F1822', ['START', 'ADC=256', *COMMON, 'RST', 'START'], 'porta', 2),
    'pic18f4520': pic('pic18f4520', '18F4520', ['START', 'ADC=256', *COMMON, 'RST', 'START']),
    'pic18f4550': pic18('pic18f4550', '18F4550', 10000.0),
    'pic18f45k22': pic18('pic18f45k22', '18F45K22', 20000.0, [('uart2', ['EUSART2 OK', 'EUSART2 OK'])]),
    # popular parts batch 4
    'pic16f1827': pic16e('pic16f1827', '16F1827', 'portb', 0, 0),
    'pic16f1829': pic16e('pic16f1829', '16F1829', 'porta', 2, 4),
    'pic18f2550': pic18('pic18f2550', '18F2550', 10000.0),
    'pic16f84a': pic_ram('pic16f84a', '16F84A', ('portb', 0), ('portb', 4), 0x30, 1e6),
    'pic12f683': pic_ram('pic12f683', '12F683', ('gpio', 2), ('gpio', 4), 0x40, 2e6, 20000.0),
    'dspic30f4011': dspic30f4011(),
    'stm8s105k4': stm8s105(),
    'pic16f877a-bus': dict(tool='XC8', chip='microchip/pic16f877a', source='t_pic_bus.c', uart='uart', define='16F877A', extra=EE.format(256, 8),
                           steps=[run(0.3)], wants=['00 00 CA FE 01 EF 40 18']),
    'pic18f4520-bus': dict(tool='XC8', chip='microchip/pic18f4520', source='t_pic_bus.c', uart='uart', define='18F4520', extra=EE.format(256, 8),
                           steps=[run(0.3)], wants=['00 00 CA FE 01 EF 40 18']),
    'at89s52': dict(tool='SDCC', chip='microchip/at89s52', source='t_at89s52.c', uart='uart', flags='-mmcs51 --iram-size 256 --xram-size 1024',
                    extra='xram: Memory.MappedMemory @ sysbus 0x200000 { size: 0x8000 }\n',
                    steps=['sysbus.port1 OnGPIO 3 false', run(0.3), *typed('ABC'), run(0.1), *pulse(2, 0.0201, 0.00005, 'port3'), *pulse(2, 0.05, 0.1, 'port3'),
                           *pulse(2, 0.01, 0.1, 'port3'), *pulse(2, 0.01, 0.1, 'port3')],
                    wants=['T0=92\\d T2=100', 'P1=f6 P1=e6', 'X=5a M=6170 D=8571', 'READY', 'RX=3 C', 'EXT=1', 'NEST=1', 'CNT=5', 'IDLE', 'WOKE=\\d+', 'PD',
                           'WOKE2=1', 'WDT']),
    'stm8s003': dict(tool='SDCC', chip='st/stm8s003f3', source='t_stm8s003.c', uart='uart1', flags='-mstm8 --std-sdcc11', extra=EE.format(2, 3),
                     steps=['sysbus.adc SetVoltage 4 1.25', 'sysbus.portd OnGPIO 2 false', run(0.5), *typed('ABC', 'uart1'), run(0.1),
                            'sysbus.portd OnGPIO 2 true', run(0.0201), *pulse(2, 0.001, 0.05, 'portd'), *pulse(2, 0.05, 0.05, 'portd'),
                            *pulse(2, 0.1, 0.6, 'portd')],
                     wants=['T4=100 T2=19\\d\\d', 'ADC=256', 'EE=204', 'SPI=ef 40 18', 'I2C=ca fe 42 fe', 'NAK', 'READY', 'RX=3 C', 'EXT=1', 'NEST=1',
                            'M=370370367 D=8571', 'WOKE=1', 'AWU=1', 'RST=2', 'RST=1']),
    'mcf5206e': dict(tool='COLDFIRE_CC', chip='mcf5206e', source='coldfire/t_mcf5206e.c', uart='uart1', extra=EE.split('\n')[0].format(2) + '\n',
                     steps=[run(2.5), *typed('ABC', 'uart1'), run(0.01), 'sysbus.sim OnGPIO 1 true', run(0.001), 'sysbus.sim OnGPIO 1 false', run(0.0115),
                            'sysbus.sim OnGPIO 4 true', run(0.0002), 'sysbus.sim OnGPIO 4 false', run(0.3)],
                     wants=['MAC fffff452/00000008 00000bc2/00000000 0919edcc/00000000 0000001f/00000000 00000008/00000000 7fffffff/00000082 '
                            '80000000/0000008a 00000010/00000042 20000000/00000020 20000000/00000020 00000046',
                            'ILL=4010\\w+ DIV0=00000005 TRAP=00000023 ADDW=00000004 EXG=00000004 A=0000000a N=00000006 FMT=00000006 SPOK=00000001',
                            'T1=00000064 T2=0000000a READY', 'RX=00414243 EXT1=00000001 NEST=00000003 STOP=\\w+',
                            'ACK=00000000 I2C=0000cafe NAK=00000001 BUSY=00000000 DMA=00000001 DMA!dma!0123456 CE=00000041 PP=00000005 DOG',
                            'RSR=00000020 WATCHDOG']),
}


def build(case, work):
    """The firmware file and, for the ColdFire, the lines this PC computes."""
    cc = shlex.split(os.environ[case['tool']])
    source = os.path.join(HERE, case['source'])
    if case['tool'] == 'XC8':
        out = os.path.join(work, 'pic.elf')
        family = {'16': 'PIC16Fxxx_DFP', '12': 'PIC12-16F1xxx_DFP', '18': 'PIC18Fxxxx_DFP'}[case['define'][:2]]
        if re.match(r'12F6\d\d', case['define']):
            family = 'PIC10-12Fxxx_DFP'
        if re.match(r'1[26]F1\d{3}', case['define']):
            family = 'PIC12-16F1xxx_DFP'
        if re.match(r'18F\d+K', case['define']):
            family = 'PIC18F-K_DFP'
        packs = sorted(glob.glob(os.path.join(os.environ.get('XC8_PACKS', ''), family, '*', 'xc8')))
        cc += [f'-mdfp={packs[-1]}'] if packs else []
        subprocess.run([*cc, f'-mcpu={case["define"]}', '-O1', '-w', source, '-o', out], check=True, cwd=work, stdout=subprocess.DEVNULL)
        return os.path.join(work, 'pic.hex'), []
    if case['tool'] == 'XC16':
        elf = os.path.join(work, 't.elf')
        support = os.path.join(os.path.dirname(cc[0]), '..', 'support')
        subprocess.run([*cc, f'-mcpu={case["define"]}', '-O1', '-o', elf, source, f'-Wl,--script={support}/{case["gld"]}'], check=True, capture_output=True)
        subprocess.run([os.path.join(os.path.dirname(cc[0]), 'xc16-bin2hex'), elf], check=True, capture_output=True)
        loads = subprocess.run([sys.executable, os.path.join(ROOT, 'tools/dspic30/hex2prog.py'), elf[:-4] + '.hex', os.path.join(work, 'out')],
                               check=True, capture_output=True, text=True).stdout
        return [line.strip() for line in loads.splitlines() if 'LoadBinary' in line], []
    if case['tool'] == 'SDCC':
        out = os.path.join(work, 't.ihx')
        subprocess.run([*cc, *case['flags'].split(), *shlex.split(os.environ.get('SDCC_FLAGS', '')), source, '-o', out], check=True, cwd=work,
                       stderr=subprocess.DEVNULL)
        return out, []
    folder = os.path.dirname(source)
    files = [os.path.join(folder, f) for f in ('start.S', 't_mcf5206e.c', 'calc.c', 'rt.c')]
    out = os.path.join(work, 'cf.elf')
    subprocess.run([*cc, '-mcpu=5206e', '-msoft-float', '-O2', '-w', '-fwrapv', '-nostdlib', '-ffreestanding', '-fno-tree-loop-distribute-patterns',
                    '-fno-pic', '-static', '-Wl,--build-id=none', '-Wl,--no-warn-execstack', '-T', os.path.join(folder, 'cf.ld'), *files, '-o', out], check=True)
    here = os.path.join(work, 'host')
    subprocess.run([*shlex.split(os.environ.get('CC', 'cc')), '-O1', '-w', '-fwrapv', os.path.join(folder, 'calc.c'), os.path.join(folder, 'host.c'), '-o', here],
                   check=True)
    return out, subprocess.run([here], capture_output=True, text=True, check=True).stdout.split()


def run_case(case, renode, work):
    firmware, wants = build(case, work)
    wants = wants + case['wants']
    uart = os.path.join(work, 'uart.txt')
    more = [(name, os.path.join(work, name + '.txt'), more_wants) for name, more_wants in case.get('more', [])]
    lines = ['mach create', f'machine LoadPlatformDescription @{ROOT}/platforms/cpus/{case["chip"]}.repl']
    if case.get('extra'):
        with open(os.path.join(work, 'extra.repl'), 'w') as f:
            f.write(case['extra'])
        lines.append(f'machine LoadPlatformDescription @{work}/extra.repl')
    lines += [f'sysbus.{name} CreateFileBackend @{path} true' for name, path, _ in more]
    lines += [f'sysbus.{case["uart"]} CreateFileBackend @{uart} true'] if case['uart'] else []
    if isinstance(firmware, list):          # dsPIC: program memory images loaded by the monitor
        lines += firmware
    else:
        load = 'LoadELF' if firmware.endswith('.elf') else 'LoadHEX'
        lines += [f'macro reset "sysbus {load} @{firmware}"', 'runMacro $reset']
    lines += [*case['steps'], 'quit']
    script = os.path.join(work, 'run.resc')
    with open(script, 'w') as f:
        f.write('\n'.join(lines) + '\n')
    p = subprocess.run([renode, '--disable-gui', '--console', '--plain', '-e', f'include @{script}'], capture_output=True, text=True, timeout=600)
    got = open(uart, encoding='latin1').read() if os.path.exists(uart) else ''
    at, failures = 0, []
    counts = {}
    for want in wants:
        m = re.compile(want).search(got, at)
        if m:
            at = m.end()
            if m.groups():
                counts[want[:2]] = int(m[1])
        else:
            failures.append(f'no {want!r} from character {at} on')
    if case.get('timers') and len(counts) >= 3:
        t0, t1, t2 = counts['T0'], counts['T1'], counts['T2']
        if abs(t2 / t0 - 1.28) > 0.01 or abs(t1 - t0 * 256 / 65536) > 1:
            failures.append(f'timers disagree: T2/T0 = {t2 / t0:.3f} (want 1.28), T1 = {t1} (want {t0 * 256 / 65536:.1f})')
    for name, path, more_wants in more:
        text, at = open(path, encoding='latin1').read() if os.path.exists(path) else '', 0
        for want in more_wants:
            m = re.compile(want).search(text, at)
            if m:
                at = m.end()
            else:
                failures.append(f'no {want!r} on {name} from character {at} on (it said {text!r})')
    # numbers the monitor printed (one per line, in step order) against (value, tolerance)
    printed = [float(line) for line in p.stdout.splitlines() if re.fullmatch(r'\s*[0-9]+(\.[0-9]+)?(E[-+]?\d+)?\s*', line)]
    for k, (value, tolerance) in enumerate(case.get('numbers', [])):
        if k >= len(printed) or abs(printed[k] - value) > tolerance:
            failures.append(f'monitor number {k}: {printed[k] if k < len(printed) else None}, want {value} +- {tolerance}')
    if case.get('check'):
        failures += case['check'](p.stdout, got, counts)
    failures += [line.strip() for line in p.stdout.splitlines() if 'ERROR' in line or 'There was an error' in line]
    if failures:
        failures.append('the UART said: ' + repr(got))
    return failures


def main():
    renode = os.environ.get('RENODE', os.path.join(ROOT, 'renode'))
    failed = 0
    for name in sys.argv[1:] or CASES:
        case = CASES[name]
        if not os.environ.get(case['tool']):
            print(f'SKIP {name}: {case["tool"]} is not set')
            continue
        with tempfile.TemporaryDirectory() as work:
            failures = run_case(case, renode, work)
        print(f'{"FAIL" if failures else "PASS"} {name}')
        for f in failures:
            print('    ' + f)
        failed += bool(failures)
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
