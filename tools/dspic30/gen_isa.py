#!/usr/bin/env python3
"""Generate an assembly test that exercises every non-DSP dsPIC30 instruction form
with random operands, for difftest.py.

Before each instruction W0-W7 get random data, W8-W13 point into RAM
(0x0900-0x0AFE, even, so word accesses are aligned) and the RAM under test
holds random data; the instruction under test follows. Branches and skips
jump over an `inc w7, w7` marker so a wrong decision shows in W7.

    gen_isa.py [--count N] [--seed S] > tests/isa_random.s
"""
import argparse
import random

DATA = [f"w{i}" for i in range(8)]
PTR = [f"w{i}" for i in range(8, 14)]
MODES_SRC = ["{p}", "[{p}]", "[{p}++]", "[{p}--]", "[++{p}]", "[--{p}]"]
MODES_DST = ["{d}", "[{q}]", "[{q}++]", "[{q}--]", "[++{q}]", "[--{q}]"]
MATH = ["add", "addc", "sub", "subb", "subr", "subbr", "and", "ior", "xor"]
UNARY = ["inc", "inc2", "dec", "dec2", "neg", "com", "clr", "setm"]
SHIFT1 = ["sl", "lsr", "asr", "rlc", "rlnc", "rrc", "rrnc"]
CONDS = ["ov", "c", "z", "n", "le", "lt", "leu", "nov", "nc", "nz", "nn", "gt", "ge", "gtu", "geu", "ltu"]


def r(rng, n):
    return rng.randrange(n)


def operand(rng, pattern, size):
    p = rng.choice(PTR)
    q = rng.choice([x for x in PTR if x != p])
    return pattern.format(p=p if "[" in pattern else rng.choice(DATA), q=q, d=rng.choice(DATA))


def templates(rng):
    sz = rng.choice([".w", ".b"])
    a, b, d = rng.choice(DATA), rng.choice(DATA), rng.choice(DATA)
    f = 0x0900 + 2 * r(rng, 0x100) + (r(rng, 2) if sz == ".b" else 0)
    src = operand(rng, rng.choice(MODES_SRC), sz)
    dst = operand(rng, rng.choice(MODES_DST), sz)
    # Not generated: an indirect source with a post-modified destination ([Wd++], [Wd--]),
    # bit operations
    # (BSET/BCLR/BTG/BTSTS) through a modified pointer, and the same pointer modified in both
    # operands. sim30 skips the destination post-modification in the first
    # case, never post-modifies for bit operations and applies one modification in the last;
    # DS70157 applies every modification, source first.
    # The core follows DS70157; these forms are not compared against sim30.
    plain = rng.choice([rng.choice(DATA), f"[{rng.choice(PTR)}]"])   # bit ops: Wn or [Wn] only
    # shifts/rotates and unary ops: no post-modified destination (sim30 drops it)
    dst_plain = dst if not dst.endswith(("++]", "--]")) else rng.choice([rng.choice(DATA), f"[{rng.choice(PTR)}]"])
    src_ptr = src.strip("[]+-") if "[" in src else None
    dst_ptr = dst.strip("[]+-") if "[" in dst else None
    while (src_ptr and dst.endswith(("--]", "++]"))) or (src_ptr and src_ptr == dst_ptr):
        dst = operand(rng, rng.choice(MODES_DST), sz)
        dst_ptr = dst.strip("[]+-") if "[" in dst else None
    lit5, lit10, lit8 = r(rng, 32), r(rng, 1024), r(rng, 256)
    op = rng.choice(MATH)
    choices = [
        f"{op}{sz} {a}, {src}, {dst}",
        f"{op}{sz} {a}, #{lit5}, {dst}",
        f"{op}{sz} 0x{f:x}",
        f"{op}{sz} 0x{f:x}, wreg",
        f"{rng.choice(['add', 'addc', 'sub', 'subb', 'and', 'ior', 'xor'])}{sz} #{lit8 if sz == '.b' else lit10}, {d}",
        f"mov{sz} {src}, {dst}",
        f"mov{sz} [{rng.choice(PTR)}+{2 * (r(rng, 200) - 100) if sz == '.w' else r(rng, 200) - 100}], {d}",
        f"mov{sz} {a}, [{rng.choice(PTR)}+{2 * (r(rng, 200) - 100) if sz == '.w' else r(rng, 200) - 100}]",
        f"mov 0x{f & ~1:x}, {d}",
        f"mov {a}, 0x{f & ~1:x}",
        f"mov{sz} 0x{f:x}, wreg",
        f"mov{sz} wreg, 0x{f:x}",
        f"mov{sz} 0x{f:x}",
        f"mov.b #{lit8}, {d}",
        f"mov #{r(rng, 65536)}, {d}",
        f"{rng.choice(UNARY)}{sz} {src if True else ''}, {dst_plain}".replace("clr" + sz + " " + src + ",", "clr" + sz).replace("setm" + sz + " " + src + ",", "setm" + sz),
        f"{rng.choice(UNARY)}{sz} 0x{f:x}",
        f"{rng.choice(UNARY[:6])}{sz} 0x{f:x}, wreg",
        f"{rng.choice(SHIFT1)}{sz} {src}, {dst_plain}",
        f"{rng.choice(SHIFT1)}{sz} 0x{f:x}",
        f"{rng.choice(SHIFT1)}{sz} 0x{f:x}, wreg",
        f"{rng.choice(['sl', 'lsr', 'asr'])} {a}, #{r(rng, 16)}, {d}",
        f"mov #{r(rng, 16)}, {b}\n    {rng.choice(['sl', 'lsr', 'asr'])} {a}, {b}, {d}",   # count < 16
        f"{rng.choice(['bset', 'bclr', 'btg'])}{sz} {plain}, #{r(rng, 8 if sz == '.b' else 16)}",
        f"{rng.choice(['bset', 'bclr', 'btg', 'btst', 'btsts'])}.b 0x{f:x}, #{r(rng, 8)}",
        f"btst.{rng.choice('cz')} {src}, #{r(rng, 16)}",
        f"btsts.{rng.choice('cz')} {plain}, #{r(rng, 16)}",
        f"btst.{rng.choice('cz')} {a}, {b}",
        f"bsw.{rng.choice('cz')} {a}, {b}",
        f"cp{sz} {a}, {src}",
        f"cp{sz} {a}, #{lit5}",
        f"cpb{sz} {a}, {src}",
        f"cp0{sz} {src}",
        f"cp{sz} 0x{f:x}",
        f"cp0{sz} 0x{f:x}",
        f"cpb{sz} 0x{f:x}",
        f"mul.{rng.choice(['ss', 'su', 'us', 'uu'])} {a}, {src}, {rng.choice(['w2', 'w4', 'w6'])}",
        f"mul.{rng.choice(['su', 'uu'])} {a}, #{lit5}, {rng.choice(['w2', 'w4', 'w6'])}",
        f"mul{sz} 0x{f:x}",
        f"se {src}, {d}",
        f"ze {src}, {d}",
        f"swap{sz} {a}",
        f"exch {a}, {b}",
        f"add.b {a}, {b}, {a}\n    daw.b {a}",      # DAW follows a byte add, as in BCD code
        f"ff1l {src}, {d}",
        f"ff1r {src}, {d}",
        f"fbcl {src}, {d}",
        f"mov.d [{rng.choice(PTR)}{rng.choice(['', '++', '--'])}], {rng.choice(['w0', 'w2', 'w4', 'w6'])}",
        f"mov.d {rng.choice(['w0', 'w2', 'w4', 'w6'])}, [{rng.choice(PTR)}{rng.choice(['', '++', '--'])}]",
        f"push 0x{f & ~1:x}\n    pop {d}",
        f"push.d {rng.choice(['w0', 'w2', 'w4', 'w6'])}\n    pop.d {rng.choice(['w0', 'w2', 'w4', 'w6'])}",
        f"lnk #{2 * r(rng, 16)}\n    ulnk",
        f"push.s\n    mov #{r(rng, 65536)}, w0\n    pop.s",
    ]
    return rng.choice(choices)


def skips(rng, label):
    a, b = rng.choice(DATA), rng.choice(DATA)
    f = 0x0900 + r(rng, 0x200)
    form = rng.choice([
        f"btsc {a}, #{r(rng, 16)}", f"btss {a}, #{r(rng, 16)}",
        f"btsc.b 0x{f:x}, #{r(rng, 8)}", f"btss.b 0x{f:x}, #{r(rng, 8)}",
        f"cpseq {a}, {b}", f"cpsne {a}, {b}", f"cpsgt {a}, {b}", f"cpslt {a}, {b}",
    ])
    return f"    {form}\n    inc w7, w7\n"


def branch(rng, label):
    a, b = rng.choice(DATA), rng.choice(DATA)
    return (f"    cp {a}, {b}\n    bra {rng.choice(CONDS)}, {label}\n    inc w7, w7\n{label}:\n")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--count", type=int, default=1500)
    ap.add_argument("--seed", type=int, default=1)
    args = ap.parse_args()
    rng = random.Random(args.seed)
    print("; generated by gen_isa.py: random operands for every non-DSP instruction form")
    print("    .text\n    .global __reset\n__reset:")
    print("    mov #0x0C00, w15\n    mov #0x0FF0, w0\n    mov w0, SPLIM")
    print("    mov #0x0900, w0\n    repeat #255\n    clr [w0++]")
    for k in range(args.count):
        seed_ram = 0x0900 + 2 * r(rng, 0x100)
        lines = [f"    mov #0x{seed_ram:x}, w8", f"    mov #0x{r(rng, 65536):x}, w0", "    mov w0, [w8]"]
        lines += [f"    mov #0x{r(rng, 65536):x}, w{i}" for i in range(8)]
        lines += [f"    mov #0x{0x0940 + 2 * r(rng, 0x60):x}, w{i}" for i in range(8, 14)]
        kind = r(rng, 10)
        print("\n".join(lines))
        if kind == 0:
            print(skips(rng, f"s{k}"), end="")
        elif kind == 1:
            print(branch(rng, f"b{k}"), end="")
        else:
            print("    " + templates(rng))
    print("done:\n    bra done")


if __name__ == "__main__":
    main()
