/* Host harness for the RL78 core (tlib/arch/rl78/rl78_core.c): a flat 1 MB memory.
 *   host decode <bin> <stride>         disassemble cases of <stride> bytes: "offset length text"
 *   host run <elf> <steps> [trace|pcs]  run an ELF; registers after each step (trace) or each PC (pcs)
 * Copyright (c) 2026 embeddyn contributors. MIT License. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "rl78_core.h"

static uint8_t mem[0x100000];

/* the RL78/G13 multiplier/divider (MDU): MDUC 0xF00E8 (DIVMODE 0x80, MACMODE 0x40, MDSM 0x08 signed, DIVST 0x01),
 * MDAL 0xFFFF0, MDAH 0xFFFF2, MDBH 0xFFFF4, MDBL 0xFFFF6, MDCL 0xF00E0, MDCH 0xF00E2. A multiplication runs when
 * MDAL and MDAH are both written; a division (32/32 unsigned) runs when DIVST is set and ends at once here. */
static int mda_written;
static uint16_t g16(uint32_t a) { return mem[a] | (mem[a + 1] << 8); }
static void p16(uint32_t a, uint16_t v) { mem[a] = (uint8_t)v; mem[a + 1] = v >> 8; }

static void mdu_after_write(uint32_t a)
{
    if(a == 0xF00E8 && (mem[a] & 0x81) == 0x81) {
        uint32_t x = g16(0xFFFF0) | (uint32_t)g16(0xFFFF2) << 16, y = g16(0xFFFF6) | (uint32_t)g16(0xFFFF4) << 16;
        uint32_t q = y ? x / y : 0xFFFFFFFF, r = y ? x % y : 0xFFFFFFFF;
        if(getenv("MDU_TRACE")) fprintf(stderr, "MDUC: %u / %u = q %u, r %u\n", x, y, q, r);
        p16(0xFFFF0, (uint16_t)q); p16(0xFFFF2, q >> 16); p16(0xF00E0, (uint16_t)r); p16(0xF00E2, r >> 16);
        mem[a] &= 0xFE;
    }
    if(a >= 0xFFFF0 && a <= 0xFFFF3) {
        mda_written |= 1 << (a & 3);
        if(mda_written == 0xF) {
            mda_written = 0;
            uint8_t mode = mem[0xF00E8] & 0xC8;
            if(mode & 0x80) return;
            int32_t p = (mode & 0x08) ? (int32_t)(int16_t)g16(0xFFFF0) * (int16_t)g16(0xFFFF2)
                                      : (int32_t)((uint32_t)g16(0xFFFF0) * g16(0xFFFF2));
            p16(0xFFFF6, (uint16_t)p); p16(0xFFFF4, (uint32_t)p >> 16);
            if(mode & 0x40) {
                uint32_t c = g16(0xF00E0) | (uint32_t)g16(0xF00E2) << 16;
                c += (uint32_t)p;
                p16(0xF00E0, (uint16_t)c); p16(0xF00E2, c >> 16);
            }
        }
    }
}

/* the flash mirror: 0xF1000-0xFEEFF reads 0x01000-0x0EEFF (0x11000.. with PMC.MAA) */
static uint32_t mirror(uint32_t a)
{
    a &= 0xFFFFF;
    if(a >= 0xF1000 && a <= 0xFEEFF) {
        return (a - 0xF0000) | ((mem[0xFFFFE] & 1) ? 0x10000 : 0);
    }
    return a;
}

static uint8_t r8(void *c, uint32_t a) { return mem[mirror(a)]; }
static void w8(void *c, uint32_t a, uint8_t v)
{
    if(mirror(a) != (a & 0xFFFFF)) return;          /* the mirror is read-only */
    mem[a & 0xFFFFF] = v;
    mdu_after_write(a & 0xFFFFF);
}
static uint16_t r16(void *c, uint32_t a) { return r8(c, a) | (r8(c, a + 1) << 8); }
static void w16(void *c, uint32_t a, uint16_t v) { w8(c, a, (uint8_t)v); w8(c, a + 1, v >> 8); }
static const rl78_bus bus = { NULL, r8, w8, r16, w16, r8 };

static uint32_t le32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }

int main(int argc, char **argv)
{
    if(argc >= 4 && !strcmp(argv[1], "decode")) {
        FILE *f = fopen(argv[2], "rb");
        if(!f) { perror(argv[2]); return 2; }
        size_t n = fread(mem, 1, sizeof(mem), f);
        fclose(f);
        int stride = atoi(argv[3]);
        char text[96];
        for(size_t off = 0; off + stride <= n; off += stride) {
            int len = rl78_disasm(&bus, off, text, sizeof(text));
            rl78_insn in;
            int ok = rl78_decode(&bus, off, &in);
            printf("%zu %d %s\n", off, ok ? len : 0, text);
        }
        return 0;
    }
    if(argc >= 4 && !strcmp(argv[1], "run")) {
        FILE *f = fopen(argv[2], "rb");
        if(!f) { perror(argv[2]); return 2; }
        static uint8_t e[1 << 20];
        size_t n = fread(e, 1, sizeof(e), f);
        fclose(f);
        uint32_t entry = le32(e + 24), phoff = le32(e + 28);
        int phnum = e[44] | e[45] << 8;
        for(int i = 0; i < phnum; i++) {
            const uint8_t *ph = e + phoff + 32 * i;
            if(le32(ph) != 1) continue;
            uint32_t off = le32(ph + 4), pa = le32(ph + 12), fsz = le32(ph + 16);
            if(off + fsz <= n) memcpy(mem + (pa & 0xFFFFF), e + off, fsz);
        }
        rl78_state s;
        rl78_reset(&s, &bus);
        s.pc = entry;
        long steps = atol(argv[3]);
        int trace = argc > 4 && !strcmp(argv[4], "trace");
        int pcs = argc > 4 && !strcmp(argv[4], "pcs");
        for(long i = 0; i < steps; i++) {
            uint32_t pc = s.pc;
            if(pcs) {
                printf("%06x\n", pc);
            }
            uint32_t ev = rl78_step(&s, &bus);
            if(trace) {
                uint8_t *r = rl78_regs(&s);
                printf("%05x ax=%04x bc=%04x de=%04x hl=%04x sp=%04x psw=%02x\n", pc, r[1] << 8 | r[0], r[3] << 8 | r[2],
                       r[5] << 8 | r[4], r[7] << 8 | r[6], s.sp, s.psw);
            }
            if(ev & (RL78_EV_HALT | RL78_EV_STOP | RL78_EV_BRK | RL78_EV_ILLEGAL)) {
                const char *dump = getenv("DUMP");         /* DUMP=<address>:<bytes>: 32-bit words after the end */
                if(dump) {
                    uint32_t at = strtoul(dump, NULL, 16), n = strtoul(strchr(dump, ':') + 1, NULL, 0);
                    for(uint32_t k = 0; k + 4 <= n; k += 4) {
                        printf("%08x\n", r8(NULL, at + k) | r8(NULL, at + k + 1) << 8 | r8(NULL, at + k + 2) << 16
                               | (uint32_t)r8(NULL, at + k + 3) << 24);
                    }
                }
                printf("end %s at %05x after %ld, a=%d\n", ev & RL78_EV_ILLEGAL ? "illegal" : ev & RL78_EV_BRK ? "brk" : "halt",
                       pc, i + 1, rl78_regs(&s)[1]);
                return 0;
            }
        }
        printf("steps done, pc=%05x\n", s.pc);
        return 0;
    }
    fprintf(stderr, "usage: host decode <bin> <stride> | host run <elf> <steps> [trace]\n");
    return 2;
}
