#!/usr/bin/env python3
"""CLA (type 0, TMS320F2806x) instruction table.

Every instruction is 32 bits: LSW at the even word, MSW at the odd word. Patterns are
written MSW then LSW, 16 characters each, most significant bit first:
  0/1  fixed bit
  -    ignored bit
  a..f 2-bit register field MRa..MRf
  n    4-bit condition (CNDF)
  m    4-bit addressing mode (with the 16-bit LSW 'I' as address or post increment)
  I    16-bit immediate / address / branch offset
  s    4-bit shift (value + 1)
  x    1-bit auxiliary register select (MAR0/MAR1)
  F,V  MSETFLG flag mask and values
Sources: SPRUH18 section 10.6 (operation, flags) and the TI disassembler (dis2000) over the
whole MSW space, which fixed the ignored bits (see check_cla_decoder.py).
"""

# (op id, assembler text template, MSW pattern, LSW pattern)
# templates: {a}..{f} -> MRn, {mem} -> addressing, {I} -> #0x..., {dst} -> 0x..., {n} -> condition,
# {sh} -> shift count, {x} -> MAR0/1, {flags} -> MSETFLG list
CLA = [
    # parallel group: MSW = oooo ffee ddaa mmmm, LSW = address / post increment
    ("MPY_LD",    "MMPYF32 {d}, {e}, {f} ||MMOV32 {a}, {mem}",              "0000ffeeddaammmm", "IIIIIIIIIIIIIIII"),
    ("ADD_LD",    "MADDF32 {d}, {e}, {f} ||MMOV32 {a}, {mem}",              "0001ffeeddaammmm", "IIIIIIIIIIIIIIII"),
    ("SUB_LD",    "MSUBF32 {d}, {e}, {f} ||MMOV32 {a}, {mem}",              "0010ffeeddaammmm", "IIIIIIIIIIIIIIII"),
    ("MAC_LD",    "MMACF32 MR3, MR2, {d}, {e}, {f} ||MMOV32 {a}, {mem}",    "0011ffeeddaammmm", "IIIIIIIIIIIIIIII"),
    ("MPY_ST",    "MMPYF32 {d}, {e}, {f} ||MMOV32 {mem}, {a}",              "0100ffeeddaammmm", "IIIIIIIIIIIIIIII"),
    ("ADD_ST",    "MADDF32 {d}, {e}, {f} ||MMOV32 {mem}, {a}",              "0101ffeeddaammmm", "IIIIIIIIIIIIIIII"),
    ("SUB_ST",    "MSUBF32 {d}, {e}, {f} ||MMOV32 {mem}, {a}",              "0110ffeeddaammmm", "IIIIIIIIIIIIIIII"),
    # memory moves and conversions
    ("MOV32_LD",  "MMOV32 {a}, {mem}, {n}",                                 "011100nnnnaammmm", "IIIIIIIIIIIIIIII"),
    ("MOVD32",    "MMOVD32 {a}, {mem}",                                     "0111010000aammmm", "IIIIIIIIIIIIIIII"),
    ("I32TOF32_M","MI32TOF32 {a}, {mem}",                                   "0111010001aammmm", "IIIIIIIIIIIIIIII"),
    ("UI32TOF32_M","MUI32TOF32 {a}, {mem}",                                 "0111010010aammmm", "IIIIIIIIIIIIIIII"),
    ("MOV32_ST",  "MMOV32 {mem}, {a}",                                      "0111010011aammmm", "IIIIIIIIIIIIIIII"),
    ("I16TOF32_M","MI16TOF32 {a}, {mem}",                                   "0111010100aammmm", "IIIIIIIIIIIIIIII"),
    ("UI16TOF32_M","MUI16TOF32 {a}, {mem}",                                 "0111010101aammmm", "IIIIIIIIIIIIIIII"),
    ("MOVZ16",    "MMOVZ16 {a}, {mem}",                                     "0111010110aammmm", "IIIIIIIIIIIIIIII"),
    ("MOV16_ST",  "MMOV16 {mem}, {a}",                                      "0111010111aammmm", "IIIIIIIIIIIIIIII"),
    ("MAR_LD",    "MMOV16 {x}, {mem}",                                      "011101100x00mmmm", "IIIIIIIIIIIIIIII"),
    ("MAR_ST",    "MMOV16 {mem}, {x}",                                      "011101101x00mmmm", "IIIIIIIIIIIIIIII"),
    ("MSTF_LD",   "MMOV32 MSTF, {mem}",                                     "011101110000mmmm", "IIIIIIIIIIIIIIII"),
    ("MSTF_ST",   "MMOV32 {mem}, MSTF",                                     "011101110100mmmm", "IIIIIIIIIIIIIIII"),
    # 16-bit float immediates
    ("MPYF_I",    "MMPYF32 {a}, {I}, {b}",                                  "011101111000bbaa", "IIIIIIIIIIIIIIII"),
    ("ADDF_I",    "MADDF32 {a}, {I}, {b}",                                  "011101111100bbaa", "IIIIIIIIIIIIIIII"),
    ("SUBF_I",    "MSUBF32 {a}, {I}, {b}",                                  "011110000000bbaa", "IIIIIIIIIIIIIIII"),
    ("MOVIZ",     "MMOVIZ {a}, {I}",                                        "01111000010000aa", "IIIIIIIIIIIIIIII"),
    ("MOVXI",     "MMOVXI {a}, {I}",                                        "01111000100000aa", "IIIIIIIIIIIIIIII"),
    ("CMPF_I",    "MCMPF32 {a}, {I}",                                       "01111000110000aa", "IIIIIIIIIIIIIIII"),
    ("MAXF_I",    "MMAXF32 {a}, {I}",                                       "01111001000000aa", "IIIIIIIIIIIIIIII"),
    ("MINF_I",    "MMINF32 {a}, {I}",                                       "01111001010000aa", "IIIIIIIIIIIIIIII"),
    # flow
    ("BCNDD",     "MBCNDD {dst}, {n}",                                      "011110011000nnnn", "IIIIIIIIIIIIIIII"),
    ("CCNDD",     "MCCNDD {dst}, {n}",                                      "011110011001nnnn", "IIIIIIIIIIIIIIII"),
    ("RCNDD",     "MRCNDD {n}",                                             "011110011010nnnn", "----------------"),
    ("SETFLG",    "MSETFLG {flags}",                                        "0111100111000000", "FFFFFFFFVVVVVVVV"),
    # register forms
    ("MPY_ADD",   "MMPYF32 {a}, {b}, {c} ||MADDF32 {d}, {e}, {f}",          "0111101000000000", "0000ffeeddccbbaa"),
    ("MPY_SUB",   "MMPYF32 {a}, {b}, {c} ||MSUBF32 {d}, {e}, {f}",          "0111101001000000", "0000ffeeddccbbaa"),
    ("NEGF",      "MNEGF32 {a}, {b}, {n}",                                  "0111101010000000", "00000000nnnnbbaa"),
    ("MOV32_RR",  "MMOV32 {a}, {b}, {n}",                                   "0111101011000000", "00000000nnnnbbaa"),
    ("SWAPF",     "MSWAPF {a}, {b}, {n}",                                   "0111101100000000", "00000000nnnnbbaa"),
    ("ASR",       "MASR32 {a}, {sh}",                                       "0111101101000000", "0000000000ssssaa"),
    ("LSR",       "MLSR32 {a}, {sh}",                                       "0111101110000000", "0000000000ssssaa"),
    ("LSL",       "MLSL32 {a}, {sh}",                                       "0111101111000000", "0000000000ssssaa"),
    ("MPYF",      "MMPYF32 {a}, {b}, {c}",                                  "0111110000000000", "0000000000ccbbaa"),
    ("ADDF",      "MADDF32 {a}, {b}, {c}",                                  "0111110000100000", "0000000000ccbbaa"),
    ("SUBF",      "MSUBF32 {a}, {b}, {c}",                                  "0111110001000000", "0000000000ccbbaa"),
    ("AND",       "MAND32 {a}, {b}, {c}",                                   "0111110001100000", "0000000000ccbbaa"),
    ("OR",        "MOR32 {a}, {b}, {c}",                                    "0111110010000000", "0000000000ccbbaa"),
    ("XOR",       "MXOR32 {a}, {b}, {c}",                                   "0111110010100000", "0000000000ccbbaa"),
    ("ADD",       "MADD32 {a}, {b}, {c}",                                   "0111110011000000", "0000000000ccbbaa"),
    ("SUB",       "MSUB32 {a}, {b}, {c}",                                   "0111110011100000", "0000000000ccbbaa"),
    ("CMPF",      "MCMPF32 {a}, {b}",                                       "0111110100000000", "000000000000bbaa"),
    ("MAXF",      "MMAXF32 {a}, {b}",                                       "0111110100100000", "000000000000bbaa"),
    ("MINF",      "MMINF32 {a}, {b}",                                       "0111110101000000", "000000000000bbaa"),
    ("F32TOI32",  "MF32TOI32 {a}, {b}",                                     "0111110101100000", "000000000000bbaa"),
    ("I32TOF32",  "MI32TOF32 {a}, {b}",                                     "0111110110000000", "000000000000bbaa"),
    ("F32TOUI32", "MF32TOUI32 {a}, {b}",                                    "0111110110100000", "000000000000bbaa"),
    ("UI32TOF32", "MUI32TOF32 {a}, {b}",                                    "0111110111000000", "000000000000bbaa"),
    ("F32TOI16",  "MF32TOI16 {a}, {b}",                                     "0111110111100000", "000000000000bbaa"),
    ("FRACF",     "MFRACF32 {a}, {b}",                                      "0111111000000000", "000000000000bbaa"),
    ("ABSF",      "MABSF32 {a}, {b}",                                       "0111111000100000", "000000000000bbaa"),
    ("EISQRTF",   "MEISQRTF32 {a}, {b}",                                    "0111111001000000", "000000000000bbaa"),
    ("F32TOI16R", "MF32TOI16R {a}, {b}",                                    "0111111001100000", "000000000000bbaa"),
    ("I16TOF32",  "MI16TOF32 {a}, {b}",                                     "0111111010000000", "000000000000bbaa"),
    ("F32TOUI16", "MF32TOUI16 {a}, {b}",                                    "0111111010100000", "000000000000bbaa"),
    ("F32TOUI16R","MF32TOUI16R {a}, {b}",                                   "0111111011000000", "000000000000bbaa"),
    ("UI16TOF32", "MUI16TOF32 {a}, {b}",                                    "0111111011100000", "000000000000bbaa"),
    ("EINVF",     "MEINVF32 {a}, {b}",                                      "0111111100000000", "000000000000bbaa"),
    ("CMP",       "MCMP32 {a}, {b}",                                        "0111111100100000", "000000000000bbaa"),
    ("TESTTF",    "MTESTTF {n}",                                            "0111111101000000", "000000000000nnnn"),
    ("SETC_BG",   "MSETC BGINTM",                                           "011111110101----", "----------------"),
    ("DEBUGSTOP", "MDEBUGSTOP",                                             "0111111101100000", "0000000000000000"),
    ("CLRC_BG",   "MCLRC BGINTM",                                           "011111110111----", "----------------"),
    ("STOP",      "MSTOP",                                                  "0111111110000000", "0000000000000000"),
    ("EALLOW",    "MEALLOW",                                                "0111111110010000", "0000000000000000"),
    ("NOP",       "MNOP",                                                   "0111111110100000", "0000000000000000"),
    ("EDIS",      "MEDIS",                                                  "0111111110110000", "0000000000000000"),
    ("MARI",      "MMOV16 {x}, {I}",                                        "0111111111x00000", "IIIIIIIIIIIIIIII"),
    ("MAR_RI",    "MMOV16 {x}, {a}, {I}",                                   "0111111111x100aa", "IIIIIIIIIIIIIIII"),
]

COND = {0: "NEQ", 1: "EQ", 2: "GT", 3: "GEQ", 4: "LT", 5: "LEQ", 10: "TF", 11: "NTF",
        12: "LU", 13: "LV", 14: "UNC", 15: "UNCF"}
FLAGS = ["LVF", "LUF", "NF", "ZF", "NI", "ZI", "TF", "RNDF32"]


def masks(pat):
    mask = val = 0
    for ch in pat:
        mask <<= 1
        val <<= 1
        if ch in "01":
            mask |= 1
            val |= int(ch)
    return mask, val


def field(word32, pattern32, letter):
    """Concatenate the bits of `letter` in a 32-bit pattern (MSW pattern + LSW pattern)."""
    v = 0
    for i, ch in enumerate(pattern32):
        if ch == letter:
            v = (v << 1) | ((word32 >> (31 - i)) & 1)
    return v


TABLE = []
for op, text, msw, lsw in CLA:
    assert len(msw) == 16 and len(lsw) == 16, op
    mm, mv = masks(msw)
    lm, lv = masks(lsw)
    TABLE.append((op, text, msw + lsw, (mm << 16) | lm, (mv << 16) | lv))


def decode(lsw, msw):
    w = (msw << 16) | lsw
    hits = [t for t in TABLE if (w & t[3]) == t[4]]
    return hits


def mem_text(m, i):
    if m == 0:
        return "0x%x" % i
    reg = {0: "", 1: "MAR0", 2: "MAR1", 3: ""}[m & 3]
    if m & 4:
        return "*%s+[0x%x]" % (reg, i)
    if i == 0:
        return "*" + reg
    if i == 1:
        return "*%s++" % reg
    if i == 0xFFFF:
        return "*%s--" % reg
    return "*%s[0x%x]++" % (reg, i)


def disasm(lsw, msw):
    hits = decode(lsw, msw)
    if not hits:
        return None
    assert len(hits) == 1, [h[0] for h in hits]
    op, text, pat, _, _ = hits[0]
    w = (msw << 16) | lsw
    f = lambda ch: field(w, pat, ch)
    r = {}
    for ch in "abcdef":
        r[ch] = "MR%d" % f(ch)
    r["n"] = COND.get(f("n"), "")
    r["mem"] = mem_text(f("m"), f("I"))
    r["I"] = "#0x%x" % f("I")
    r["dst"] = "0x%x" % f("I")
    r["sh"] = str(f("s") + 1)
    r["x"] = "MAR%d" % f("x")
    fm, fv = f("F"), f("V")
    r["flags"] = ",".join("%s=%d" % (FLAGS[k], (fv >> k) & 1) for k in range(8) if (fm >> k) & 1)
    s = text.format(**r)
    return " ".join(s.split()).rstrip(",").rstrip()
