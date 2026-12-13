#!/usr/bin/env python3
"""
Check the C28x decoder against TI's disassembler (dis2000).

Builds dischk (the decoder from tlib/arch/c2000 compiled natively), assembles
`.word` streams covering every first instruction word with several second words,
disassembles them with dis2000 and compares instruction lengths and texts.

Usage: check_decoder.py [--cgt <TI C2000 code generation tools dir>] [--words N]
         [--only HEX-PREFIX] [--show N]
The TI tools default to $C2000_CGT. Text comparison ignores whitespace, '@' before
register names and leading zeros of hexadecimal numbers.
"""
import argparse
import os
import random
import re
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
CORE = os.path.join(ROOT, 'src/Infrastructure/src/Emulator/Cores/tlib/arch/c2000')


def build(tmp):
    subprocess.check_call([sys.executable, os.path.join(HERE, 'gen.py'), CORE])
    exe = os.path.join(tmp, 'dischk')
    subprocess.check_call(['cc', '-O2', '-I', CORE, '-o', exe, os.path.join(HERE, 'dischk.c'),
                           os.path.join(CORE, 'c28x_decode.c')])
    return exe


def ti_disassemble(cgt, tmp, pairs, amode=False):
    """pairs: list of (w1, w2); returns list of (words, text) for each pair."""
    asm = os.path.join(tmp, 'w.asm')
    with open(asm, 'w') as f:
        f.write(' .text\n')
        for w1, w2 in pairs:
            f.write(' .word 0x%04x,0x%04x,0x7700,0x7700\n' % (w1, w2))
    subprocess.check_call([os.path.join(cgt, 'bin', 'cl2000'), '-v28', '--float_support=fpu32',
                           '--vcu_support=vcu0', '--tmu_support=tmu0', '--abi=eabi', '-q', '--obj_directory=' + tmp, asm],
                          cwd=tmp)
    args = [os.path.join(cgt, 'bin', 'dis2000'), '-qq', '-i']
    if amode:
        args.append('--amode')
    out = subprocess.check_output(args + [os.path.join(tmp, 'w.obj')], text=True)
    lines = []
    for l in out.splitlines():
        if re.match(r'^[0-9a-f]{8} ', l):
            lines.append(l)
        elif l.strip().startswith('||') and lines:
            lines[-1] += ' ' + l.strip()
    by = {}
    for i, l in enumerate(lines):
        p = l.split(None, 3)
        addr = int(p[0], 16)
        if addr % 4 == 0:
            nxt = lines[i + 1].split(None, 3)
            n = 2 if len(nxt) == 2 else 1
            by[addr // 4] = (n, (p[2] + ' ' + (p[3] if len(p) > 3 else '')).strip())
    return [by[i] for i in range(len(pairs))]


def ours(exe, pairs, amode=False):
    inp = ''.join('%x %x\n' % p for p in pairs)
    out = subprocess.run([exe] + (['amode'] if amode else []), input=inp, capture_output=True, text=True).stdout
    res = []
    for l in out.splitlines():
        n, _, t = l.partition(' ')
        res.append((int(n), t))
    return res


# instructions TI's disassembler knows but the F28069 lacks (FPU64, TMU, VCU-II, VCRC, FINTDIV)
NOT_F28069 = re.compile(r'^(\S*F64\b|\S*F64 |MOV64|F32TOF64|F64TO|UI32TOF64|I32TOF64|UI16TOF64|F32DTOF64|MOVDD32|'
                        r'MPY2PIF32|DIV2PIF32|LOG2F32|IEXP2F32|DIVF32|SQRTF32|SINPUF32|COSPUF32|ATANPUF32|QUADF32|'
                        r'ABSI|NEGI|ENEGI|MNEGI|SUBC\dUI|SUBC3F64|PREDIVF64|POSTDIVF64|'
                        r'VCFLIP|VCCON|VBITFLIP|VCFFT|VGF|VINC|VPACK4|VCCMPY|VCCMAC|VCLRDIVE|VSETCPACK|VCLRCPACK|'
                        r'VSETOPACK|VCLROPACK|VITSTAGE|VSETCRCMSGFLIP|VCLRCRCMSGFLIP|VSWAPCRC|VMOD32|VCSHL16|'
                        r'VTRACE @|VMOV32 \S+, VSM|VSETCRCSIZE|VCRC24|VCRC32P2|VCRCL|VCRCH|VCMAC VR7, VR6, VR5, VR4, VR3|'
                        r'VMOVZI VCRCPOLY|VMOVIX VCRCPOLY|VMOV32 VSM|VDEC|VMOV16 VCRC|VMOV32 VCRC(POLY|SIZE)|VMOV32 \\S+, VCRC(POLY|SIZE))')


def got_illegal_ok(t):
    t = t.replace('ZERO R', 'ZERO R')
    return bool(NOT_F28069.match(t)) or bool(re.search(r'\bR\dL\b|\bR\d\b(?!H)', t) and not t.startswith(('MOVIZ', 'SWAPF', 'ZERO')))


def norm(t):
    t = re.sub(r'0x0*([0-9a-f]+)', r'0x\1', t.lower())
    t = re.sub(r'@(?=[a-z])', '', t)
    return re.sub(r'\s+', '', t)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--cgt', default=os.environ.get('C2000_CGT'))
    ap.add_argument('--words', type=int, default=4, help='random second words per first word')
    ap.add_argument('--only', default='', help='hex prefix of first words to check')
    ap.add_argument('--show', type=int, default=40)
    ap.add_argument('--amode', action='store_true')
    a = ap.parse_args()
    if not a.cgt:
        sys.exit('set --cgt or C2000_CGT')
    rnd = random.Random(1)
    with tempfile.TemporaryDirectory(dir=os.environ.get('TMPDIR')) as tmp:
        exe = build(tmp)
        seconds = [0x0000, 0xFFFF, 0xA5C3, 0x0084] + [rnd.randrange(65536) for _ in range(a.words)]
        pairs = [(w1, w2) for w1 in range(65536) if ('%04x' % w1).startswith(a.only) for w2 in seconds]
        ref = ti_disassemble(a.cgt, tmp, pairs, a.amode)
        got = ours(exe, pairs, a.amode)
        bad = 0
        ops = {}
        for (w1, w2), (rn, rt), (gn, gt) in zip(pairs, ref, got):
            # an illegal first word, or a two-word form whose second word is illegal
            ref_illegal = rt.startswith('.word') or (got_illegal_ok(rt) and gt.startswith('.word'))
            got_illegal = gt.startswith('.word')
            if 0xe598 <= w1 <= 0xe59f and got_illegal:   # ZERO Rn (FPU64)
                continue
            if ref_illegal and got_illegal:
                continue
            if rn != gn or norm(rt) != norm(gt):
                bad += 1
                key = rt.split()[0]
                ops[key] = ops.get(key, 0) + 1
                if bad <= a.show:
                    print('%04x %04x  ti: %d %-40s ours: %d %s' % (w1, w2, rn, rt, gn, gt))
        print('%d pairs, %d mismatches' % (len(pairs), bad))
        if ops:
            print('by TI mnemonic:', sorted(ops.items(), key=lambda kv: -kv[1])[:40])
        return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main())
