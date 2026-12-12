#!/usr/bin/env python3
#
# Copyright (c) 2026 embeddyn contributors
# This file is licensed under the MIT License.
#
"""A small DSP56300 assembler for test programs (encodings from the DSP56300 Family Manual, appendix A).

Syntax: one instruction per line, Motorola style; `;` starts a comment; a label is a word in column 0 or a word
followed by `:`. Numbers: $hex, %binary, decimal, 'c'; expressions with + - * and labels. `<`, `>` and `<<` before an
operand are accepted and select the short or long form where both exist.

Directives: `org p:$100` (also x:, y:), `dc v[,v...]`, `ds n`, `name equ value`.

Supported (no parallel moves except the single moves listed):
  data ALU (no move): add sub cmp cmpm tfr and or eor adc sbc addl addr subl subr max maxm  S,D;
                      clr inc dec tst not neg abs rnd asl asr lsl lsr rol ror  D;  mpy mpyr mac macr (+-)S1,S2,D;
                      add sub cmp and or eor #imm,D;  asl asr #n,S,D;  div S,D;  norm Rn,D
  moves: move #imm,D  move S,D (registers)  move X:/Y:/L: ea or absolute  move (Rn)+ etc. (lua forms)
         movec (and move to/from control registers)  movep (pp, qq, #imm)  lua ea,D
  bit ops: bset bclr bchg btst  #n,X:/Y:aa|pp|qq|absolute|register;  jset jclr jsset jsclr #n,...,target
  program control: jmp jsr Jcc JScc (absolute or (Rn)), bra bsr Bcc (long relative), do #n|S,end  rep #n|S,
                   rts rti nop wait stop reset enddo trap illegal debug ori andi #imm,mr|ccr|omr
Output: {space: {address: word}}.
"""

import re
import sys

REG6 = {'x0': 0x04, 'x1': 0x05, 'y0': 0x06, 'y1': 0x07, 'a0': 0x08, 'b0': 0x09, 'a2': 0x0A, 'b2': 0x0B,
        'a1': 0x0C, 'b1': 0x0D, 'a': 0x0E, 'b': 0x0F}
for i in range(8):
    REG6[f'r{i}'] = 0x10 + i
    REG6[f'n{i}'] = 0x18 + i
    REG6[f'm{i}'] = 0x20 + i
REG6.update({'ep': 0x2A, 'vba': 0x30, 'sc': 0x31, 'sz': 0x38, 'sr': 0x39, 'omr': 0x3A, 'sp': 0x3B, 'ssh': 0x3C,
             'ssl': 0x3D, 'la': 0x3E, 'lc': 0x3F})
CONTROL = {k for k, v in REG6.items() if v >= 0x20}
CC = {'cc': 0, 'hs': 0, 'ge': 1, 'ne': 2, 'pl': 3, 'nn': 4, 'ec': 5, 'lc': 6, 'gt': 7, 'cs': 8, 'lo': 8, 'lt': 9,
      'eq': 10, 'mi': 11, 'nr': 12, 'es': 13, 'ls': 14, 'le': 15}
QQQ = {('x0', 'x0'): 0, ('y0', 'y0'): 1, ('x1', 'x0'): 2, ('y1', 'y0'): 3, ('x0', 'y1'): 4, ('y0', 'x0'): 5,
       ('x1', 'y0'): 6, ('y1', 'x1'): 7}
SIMPLE = {'nop': 0x000000, 'rti': 0x000004, 'illegal': 0x000005, 'trap': 0x000006, 'rts': 0x00000C,
          'reset': 0x000084, 'wait': 0x000086, 'stop': 0x000087, 'enddo': 0x00008C, 'debug': 0x000200}
LLL = {'a10': 0, 'b10': 1, 'x': 2, 'y': 3, 'a': 4, 'b': 5, 'ab': 6, 'ba': 7}


class AsmError(Exception):
    pass


def acc(name):
    if name not in ('a', 'b'):
        raise AsmError(f'accumulator expected: {name}')
    return 1 if name == 'b' else 0


class Assembler:
    def __init__(self):
        self.symbols = {}
        self.equs = set()
        self.out = {}

    # ---- expressions ----
    def value(self, text, final):
        t = text.strip().lstrip('<>').strip()
        t = re.sub(r"'(.)'", lambda m: str(ord(m.group(1))), t)
        t = re.sub(r'\$([0-9a-fA-F]+)', lambda m: str(int(m.group(1), 16)), t)
        t = re.sub(r'%([01]+)', lambda m: str(int(m.group(1), 2)), t)

        def sym(m):
            name = m.group(0)
            if name in self.symbols:
                return str(self.symbols[name])
            if final:
                raise AsmError(f'undefined symbol {name}')
            return '0'
        t = re.sub(r'[A-Za-z_][A-Za-z0-9_]*', sym, t)
        if not re.fullmatch(r'[0-9+\-*/() ]+', t):
            raise AsmError(f'bad expression {text}')
        return int(eval(t, {}, {}))

    def known(self, text):
        """Short forms only for numbers and `equ` symbols: label values may still move between the passes."""
        names = re.findall(r'[A-Za-z_][A-Za-z0-9_]*', re.sub(r'\$[0-9a-fA-F]+', '', text))
        return all(n in self.equs for n in names)

    # ---- effective addresses: (mode MMMRRR, extension word or None) ----
    def ea(self, text, final):
        t = text.strip().lower()
        m = re.fullmatch(r'\(r(\d)\)', t)
        if m:
            return 0b100000 | int(m.group(1)), None
        m = re.fullmatch(r'\(r(\d)\)\+', t)
        if m:
            return 0b011000 | int(m.group(1)), None
        m = re.fullmatch(r'\(r(\d)\)-', t)
        if m:
            return 0b010000 | int(m.group(1)), None
        m = re.fullmatch(r'\(r(\d)\)\+n(\d)', t)
        if m:
            return 0b001000 | int(m.group(1)), None
        m = re.fullmatch(r'\(r(\d)\)-n(\d)', t)
        if m:
            return 0b000000 | int(m.group(1)), None
        m = re.fullmatch(r'\(r(\d)\+n(\d)\)', t)
        if m:
            return 0b101000 | int(m.group(1)), None
        m = re.fullmatch(r'-\(r(\d)\)', t)
        if m:
            return 0b111000 | int(m.group(1)), None
        if t.startswith('#'):
            return 0b110100, self.value(t[1:], final) & 0xFFFFFF
        return 0b110000, self.value(t, final) & 0xFFFFFF

    @staticmethod
    def memref(text):
        m = re.fullmatch(r'([xyl]):(.*)', text.strip().lower())
        return (m.group(1), m.group(2).strip()) if m else (None, None)

    # ---- one instruction: list of words ----
    def encode(self, mn, ops, pc, final):
        mn = mn.lower()
        o = [x.strip() for x in ops]
        ol = [x.lower() for x in o]
        if mn in SIMPLE:
            return [SIMPLE[mn]]
        if mn in ('ori', 'andi'):
            ee = {'mr': 0, 'ccr': 1, 'com': 2, 'eom': 3, 'omr': 2}[ol[1]]
            return [(self.value(o[0][1:], final) & 0xFF) << 8 | (0xF8 if mn == 'ori' else 0xB8) | ee]
        if mn in ('jmp', 'jsr') or (mn.startswith('js') and mn[2:] in CC) or (mn.startswith('j') and mn[1:] in CC):
            return self.jump(mn, ol[0], o[0], final)
        if mn in ('bra', 'bsr') or (mn.startswith('b') and mn[1:] in CC):
            disp = (self.value(o[0], final) - pc) & 0xFFFFFF
            base = {'bra': 0x0D10C0, 'bsr': 0x0D1080}.get(mn)
            return [base if base else 0x0D1040 | CC[mn[1:]], disp]
        if mn in ('do', 'rep'):
            return self.loop(mn, o, final)
        if mn in ('bset', 'bclr', 'bchg', 'btst', 'jset', 'jclr', 'jsset', 'jsclr'):
            return self.bitop(mn, o, final)
        if mn == 'movep':
            return self.movep(o, final)
        if mn == 'movec' or (mn == 'move' and len(ol) == 2 and (ol[0] in CONTROL or ol[1] in CONTROL)):
            return self.movec(o, final)
        if mn == 'move':
            return self.move(o, final)
        if mn == 'lua':
            mode, ext = self.ea(o[0], final)
            d = REG6[ol[1]]
            if mode >> 5 or ext is not None:
                raise AsmError('lua takes (Rn)+, (Rn)-, (Rn)+Nn or (Rn)-Nn')
            return [0x044000 | (mode << 8) | (d & 0x1F)]
        if mn in ('asl', 'asr') and len(o) == 3:
            n = self.value(o[0][1:], final)
            return [(0x0C1D00 if mn == 'asl' else 0x0C1C00) | acc(ol[1]) << 7 | (n & 0x3F) << 1 | acc(ol[2])]
        if mn == 'div':
            return [0x018040 | ['x0', 'y0', 'x1', 'y1'].index(ol[0]) << 4 | acc(ol[1]) << 3]
        if mn == 'norm':
            r = int(ol[0][1])
            return [0x01D815 | r << 8 | acc(ol[1]) << 3]
        if mn in ('inc', 'dec'):
            return [(0x000008 if mn == 'inc' else 0x00000A) | acc(ol[0])]
        if mn in ('add', 'sub', 'cmp', 'and', 'or', 'eor') and o[0].startswith('#'):
            k = {'add': 0, 'or': 2, 'eor': 3, 'sub': 4, 'cmp': 5, 'and': 6}[mn]
            text = o[0][1:].strip()
            v = self.value(text, final)
            d = acc(ol[1])
            if not text.startswith('>') and self.known(text) and 0 <= v < 64:
                return [0x014080 | v << 8 | d << 3 | k]
            return [0x0140C0 | d << 3 | k, v & 0xFFFFFF]
        return [0x200000 | self.alu(mn, ol)]

    def jump(self, mn, opl, op, final):
        if mn in ('jmp', 'jsr'):
            jsr = mn == 'jsr'
            cc = None
        else:
            jsr = mn.startswith('js')
            cc = CC[mn[2:] if jsr else mn[1:]]
        mode, ext = self.ea(opl, final)
        if ext is None:
            if cc is None:
                return [(0x0BC080 if jsr else 0x0AC080) | mode << 8]
            return [(0x0BC0A0 if jsr else 0x0AC0A0) | mode << 8 | cc]
        if op.strip().startswith('<') and ext < 0x1000:
            if cc is None:
                return [(0x0D0000 if jsr else 0x0C0000) | ext]
            return [(0x0F0000 if jsr else 0x0E0000) | cc << 12 | ext]
        if cc is None:
            return [0x0BF080 if jsr else 0x0AF080, ext]
        return [(0x0BF0A0 if jsr else 0x0AF0A0) | cc, ext]

    def loop(self, mn, o, final):
        src = o[0].lower()
        words = []
        if src.startswith('#'):
            n = self.value(src[1:], final) & 0xFFF
            words.append(0x060000 | (n & 0xFF) << 8 | (0x80 if mn == 'do' else 0xA0) | n >> 8)
        elif src in REG6:
            words.append(0x06C000 | REG6[src] << 8 | (0x00 if mn == 'do' else 0x20))
        else:
            raise AsmError(f'{mn}: #n or register expected')
        if mn == 'do':
            words.append((self.value(o[1], final) - 1) & 0xFFFFFF)
        return words

    def bitop(self, mn, o, final):
        n = self.value(o[0].lstrip('#'), final)
        if not 0 <= n < 24:
            raise AsmError('bit number 0..23')
        target = o[2] if len(o) > 2 else None
        tgt = [self.value(target, final) & 0xFFFFFF] if target is not None else []
        low = {'bclr': 0x00, 'bset': 0x20, 'bchg': 0x00, 'btst': 0x20,
               'jclr': 0x80, 'jset': 0xA0, 'jsclr': 0x80, 'jsset': 0xA0}[mn]
        second = mn in ('bchg', 'btst', 'jsclr', 'jsset')            # 0x0B.. instead of 0x0A..
        dst = o[1].strip()
        if dst.lower() in REG6:
            regform = {'bclr': (0x0AC040, 0), 'bset': (0x0AC060, 0), 'bchg': (0x0BC040, 0), 'btst': (0x0BC060, 0),
                       'jclr': (0x0AC000, 1), 'jset': (0x0AC020, 1), 'jsclr': (0x0BC000, 1), 'jsset': (0x0BC020, 1)}
            return [regform[mn][0] | REG6[dst.lower()] << 8 | n] + tgt
        space, addr = self.memref(dst)
        if space not in ('x', 'y'):
            raise AsmError(f'{mn}: X: or Y: operand expected')
        s = 1 if space == 'y' else 0
        if re.match(r'^[-(]', addr):
            mode, _ = self.ea(addr, final)
            return [(0x0B4000 if second else 0x0A4000) | mode << 8 | low | s << 6 | n] + tgt
        a = self.value(addr, final) & 0xFFFFFF
        if a >= 0xFFFFC0:
            return [(0x0B8000 if second else 0x0A8000) | (a & 0x3F) << 8 | low | s << 6 | n] + tgt
        if a >= 0xFFFF80:
            mid = {'bclr': 0x00, 'bset': 0x00, 'bchg': 0x40, 'btst': 0x40,
                   'jclr': 0x80, 'jset': 0x80, 'jsclr': 0xC0, 'jsset': 0xC0}[mn]
            return [0x010000 | (mid | (a & 0x3F)) << 8 | low | s << 6 | n] + tgt
        if a < 0x40 and not addr.startswith('>'):
            return [(0x0B0000 if second else 0x0A0000) | a << 8 | low | s << 6 | n] + tgt
        if mn.startswith('j'):
            raise AsmError(f'{mn}: no absolute long form (its code is MOVE X/Y:(Rn+xxxx)); use (Rn)')
        return [(0x0B7000 if second else 0x0A7000) | low | s << 6 | n, a] + tgt

    def movep(self, o, final):
        src, dst = o[0].strip(), o[1].strip()
        sspace, saddr = self.memref(src)
        dspace, daddr = self.memref(dst)
        def peripheral(addr):
            return addr is not None and not re.match(r'^[-(#]', addr) and self.value(addr, final) & 0xFFFFFF >= 0xFFFF80
        periph_write = peripheral(daddr)
        if not periph_write and not peripheral(saddr):
            raise AsmError('movep needs a peripheral address ($FFFF80-$FFFFFF)')
        if periph_write:
            space, addr, other = dspace, self.value(daddr, final) & 0xFFFFFF, src
        else:
            space, addr, other = sspace, self.value(saddr, final) & 0xFFFFFF, dst
        w = 1 if periph_write else 0
        s = 1 if space == 'y' else 0
        if other.lower() in REG6:
            d = REG6[other.lower()]
            if addr >= 0xFFFFC0:
                return [0x084000 | s << 16 | w << 15 | d << 8 | (addr & 0x3F)]
            q = addr & 0x3F                             # X:qq 1q0qqqqq, Y:qq 0q1qqqqq
            return [0x044000 | w << 15 | d << 8 | (0x20 if s else 0x80) | (q & 0x20) << 1 | (q & 0x1F)]
        ospace, oaddr = self.memref(other)
        mode, ext = self.ea(oaddr if ospace else other, final)
        es = 1 if ospace == 'y' else 0
        if ospace == 'p':
            raise AsmError('movep P: forms are not supported')
        if addr >= 0xFFFFC0:
            words = [0x084080 | s << 16 | w << 15 | mode << 8 | es << 6 | (addr & 0x3F)]
        elif s == 0:
            words = [0x074000 | w << 15 | mode << 8 | es << 6 | (addr & 0x3F)]
        else:
            words = [0x070080 | w << 15 | mode << 8 | es << 6 | (addr & 0x3F)]
        return words + ([ext] if ext is not None else [])

    def movec(self, o, final):
        src, dst = o[0].strip().lower(), o[1].strip().lower()
        if dst in CONTROL:
            c = REG6[dst] & 0x1F
            if src.startswith('#'):
                text = o[0].strip()[1:].strip()
                v = self.value(text, final)
                if not text.startswith('>') and self.known(text) and 0 <= v < 256:
                    return [0x0500A0 | v << 8 | c]                  # MOVEC #xx,D1
                return [0x05F420 | c, v & 0xFFFFFF]                 # MOVEC ea (immediate),D1
            if src in REG6:
                return [0x04C0A0 | REG6[src] << 8 | c]
            space, addr = self.memref(src)
            return self.movec_mem(1, space, addr, c, final)
        c = REG6[src] & 0x1F
        if dst in REG6:
            return [0x0440A0 | REG6[dst] << 8 | c]
        space, addr = self.memref(dst)
        return self.movec_mem(0, space, addr, c, final)

    def movec_mem(self, w, space, addr, c, final):
        s = (space == 'y') << 6
        if not re.match(r'^[-(#]', addr) and not addr.startswith('>') and self.known(addr) \
                and self.value(addr, final) < 0x40:
            return [0x050020 | w << 15 | self.value(addr, final) << 8 | s | c]
        mode, ext = self.ea(addr, final)
        return [0x054020 | w << 15 | mode << 8 | s | c] + ([ext] if ext is not None else [])

    def move(self, o, final):
        if len(o) == 1:                                   # move (Rn)+ etc.: address update only
            mode, ext = self.ea(o[0], final)
            if mode >> 5 or ext is not None:
                raise AsmError('move (Rn)+, (Rn)-, (Rn)+Nn or (Rn)-Nn')
            return [0x204000 | mode << 8]
        src, dst = o[0].strip(), o[1].strip()
        sl, dl = src.lower(), dst.lower()
        if sl.startswith('#'):
            text = src[1:].strip()
            d = REG6[dl]
            v = self.value(text, final)
            if text.startswith('<'):
                return [0x200000 | (d & 0x1F) << 16 | (v & 0xFF) << 8]
            return [0x40F400 | (d & 0x18) << 17 | (d & 7) << 16, v & 0xFFFFFF]
        if sl in REG6 and dl in REG6:
            return [0x200000 | (REG6[sl] & 0x1F) << 13 | (REG6[dl] & 0x1F) << 8]
        sspace, saddr = self.memref(src)
        dspace, daddr = self.memref(dst)
        read = sspace is not None
        space, addr, reg = (sspace, saddr, dl) if read else (dspace, daddr, sl)
        w = 1 if read else 0
        if space == 'l':
            l = LLL[reg]
            pre = 0x400000 | (l & 4) << 17 | (l & 3) << 16
            if not re.match(r'^[-(#]', addr) and not addr.startswith('>') and self.known(addr) \
                    and self.value(addr, final) < 0x40:
                return [pre | w << 15 | self.value(addr, final) << 8]
            mode, ext = self.ea(addr, final)
            return [pre | w << 15 | 0x4000 | mode << 8] + ([ext] if ext is not None else [])
        d = REG6[reg]
        pre = 0x400000 | (d & 0x18) << 17 | (d & 7) << 16 | (0x080000 if space == 'y' else 0)
        if not re.match(r'^[-(#]', addr) and not addr.startswith('>') and self.known(addr) \
                and self.value(addr, final) < 0x40:
            return [pre | w << 15 | self.value(addr, final) << 8]
        mode, ext = self.ea(addr, final)
        return [pre | w << 15 | 0x4000 | mode << 8] + ([ext] if ext is not None else [])

    def alu(self, mn, ol):
        if mn in ('mpy', 'mpyr', 'mac', 'macr'):
            neg = ol[0].startswith('-')
            s1, s2 = ol[0].lstrip('+-'), ol[1]
            q = QQQ.get((s1, s2), QQQ.get((s2, s1)))
            if q is None:
                raise AsmError(f'{mn}: no parallel form for {s1},{s2}')
            tt = {'mpy': 0, 'mpyr': 1, 'mac': 2, 'macr': 3}[mn]
            return 0x80 | q << 4 | acc(ol[2]) << 3 | neg << 2 | tt
        one = {'clr': (1, 3), 'tst': (0, 3), 'not': (1, 7), 'rnd': (1, 1), 'asr': (2, 2), 'asl': (3, 2),
               'lsr': (2, 3), 'lsl': (3, 3), 'abs': (2, 6), 'neg': (3, 6), 'ror': (2, 7), 'rol': (3, 7)}
        if mn in one and len(ol) == 1:
            j, k = one[mn]
            return j << 4 | acc(ol[0]) << 3 | k
        s, d = ol[0], acc(ol[1])
        if mn in ('max', 'maxm'):
            return 0x1D if mn == 'max' else 0x15
        if s in ('a', 'b'):
            if acc(s) == d:
                raise AsmError(f'{mn}: source and destination are the same accumulator')
            table = {'tfr': (0, 1), 'addr': (0, 2), 'cmp': (0, 5), 'subr': (0, 6), 'cmpm': (0, 7),
                     'add': (1, 0), 'addl': (1, 2), 'sub': (1, 4), 'subl': (1, 6)}
            j, k = table[mn]
            return j << 4 | d << 3 | k
        if s in ('x', 'y'):
            k = {'add': 0, 'adc': 1, 'sub': 4, 'sbc': 5}[mn]
            return (2 if s == 'x' else 3) << 4 | d << 3 | k
        j = {'x0': 4, 'y0': 5, 'x1': 6, 'y1': 7}[s]
        k = {'add': 0, 'tfr': 1, 'or': 2, 'eor': 3, 'sub': 4, 'cmp': 5, 'and': 6, 'cmpm': 7}[mn]
        return j << 4 | d << 3 | k

    # ---- passes ----
    def lines(self, source):
        for number, raw in enumerate(source.splitlines(), 1):
            line = raw.split(';', 1)[0].rstrip()
            if not line.strip():
                continue
            label = None
            m = re.match(r'^([A-Za-z_][A-Za-z0-9_]*):?(\s+|$)', line)
            if m and (not raw[0].isspace() or line.split()[0].endswith(':')):
                label = m.group(1)
                line = line[m.end():]
            parts = line.strip().split(None, 1)
            yield number, label, (parts[0] if parts else ''), (parts[1] if len(parts) > 1 else '')

    @staticmethod
    def split_ops(text):
        ops, depth, cur = [], 0, ''
        for ch in text:
            if ch == '(':
                depth += 1
            elif ch == ')':
                depth -= 1
            if ch == ',' and depth == 0:
                ops.append(cur)
                cur = ''
            else:
                cur += ch
        if cur.strip():
            ops.append(cur)
        return ops

    def run(self, source):
        for final in (False, True):
            space, pc = 'p', 0
            self.out = {}
            for number, label, mn, rest in self.lines(source):
                try:
                    if mn.lower() == 'equ':
                        self.symbols[label] = self.value(rest, final)
                        self.equs.add(label)
                        continue
                    if label:
                        if not final and label in self.symbols:
                            raise AsmError(f'label {label} defined twice')
                        self.symbols[label] = pc
                    if not mn:
                        continue
                    if mn.lower() == 'org':
                        m = re.fullmatch(r'([pxy]):(.*)', rest.strip().lower())
                        space, pc = m.group(1), self.value(m.group(2), final)
                        continue
                    if mn.lower() == 'ds':
                        pc += self.value(rest, final)
                        continue
                    if mn.lower() == 'dc':
                        words = [self.value(v, final) & 0xFFFFFF for v in self.split_ops(rest)]
                    else:
                        words = self.encode(mn, self.split_ops(rest), pc, final)
                except (AsmError, KeyError, ValueError, IndexError, AttributeError) as e:
                    raise AsmError(f'line {number}: {mn} {rest}: {e}') from None
                mem = self.out.setdefault(space, {})
                for w in words:
                    mem[pc] = w
                    pc += 1
        return self.out


def assemble(source):
    return Assembler().run(source)


BASE = {'p': 0x00000000, 'x': 0x04000000, 'y': 0x08000000}


def write_images(image, stem):
    """One binary per space (each 24-bit word as a 32-bit little-endian word, from the lowest address used, gaps 0)
    at the Renode bus address of CPU.DSP56300; returns (file, bus address) pairs."""
    out = []
    for space, mem in sorted(image.items()):
        if not mem:
            continue
        lo, hi = min(mem), max(mem)
        data = bytearray()
        for a in range(lo, hi + 1):
            data += (mem.get(a, 0)).to_bytes(4, 'little')
        path = f'{stem}.{space}.bin'
        with open(path, 'wb') as f:
            f.write(data)
        out.append((path, BASE[space] + (lo << 2)))
    return out


if __name__ == '__main__':
    args = sys.argv[1:]
    if not args or args[0] in ('-h', '--help'):
        print('usage: asm56.py file.asm               print space:address word\n'
              '       asm56.py file.asm -o stem       write stem.p.bin / stem.x.bin / stem.y.bin and print the\n'
              '                                       Renode load commands')
        sys.exit(1)
    try:
        result = assemble(open(args[0]).read())
    except AsmError as e:
        print(f'{args[0]}: error: {e}', file=sys.stderr)
        sys.exit(1)
    if len(args) >= 3 and args[1] == '-o':
        for path, address in write_images(result, args[2]):
            print(f'sysbus LoadBinary @{path} {address:#x}')
    else:
        for space, mem in result.items():
            for a in sorted(mem):
                print(f'{space}:{a:06x} {mem[a]:06x}')
