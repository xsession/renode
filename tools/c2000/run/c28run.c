/*
 * c28run: run a TI C2000 EABI ELF on the C28x core natively (flat 4M-word memory).
 *
 *   c28run [-n max_steps] [-t] [-d sym:count]... program.out
 *
 * Starts at the ELF entry point with SP = 0x400 and runs until ESTOP0/ESTOP1, IDLE, an
 * illegal instruction or max_steps. -d prints `count` 16-bit words at symbol `sym`
 * (hex); -t traces every instruction. Exit code 0 when stopped by ESTOP0.
 *
 * Copyright (c) 2026 embeddyn contributors
 * This file is licensed under the MIT License.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "c28x_core.h"

#define MEM_WORDS 0x400000

static uint16_t *mem;

static uint16_t rd16(void *c, uint32_t a) { return mem[a & (MEM_WORDS - 1)]; }
static void wr16(void *c, uint32_t a, uint16_t v) { mem[a & (MEM_WORDS - 1)] = v; }
static uint32_t rd32(void *c, uint32_t a) { return rd16(c, a) | ((uint32_t)rd16(c, a + 1) << 16); }
static void wr32(void *c, uint32_t a, uint32_t v) { wr16(c, a, (uint16_t)v); wr16(c, a + 1, (uint16_t)(v >> 16)); }

typedef struct { char name[64]; uint32_t addr; } sym;
static sym *syms;
static int nsyms;

static uint32_t le32(const uint8_t *p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24); }
static uint16_t le16(const uint8_t *p) { return (uint16_t)(p[0] | (p[1] << 8)); }

static uint32_t load_elf(const char *path)
{
    FILE *f = fopen(path, "rb");
    if(!f) {
        perror(path);
        exit(2);
    }
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t *e = malloc(size);
    if(fread(e, 1, size, f) != (size_t)size) {
        exit(2);
    }
    fclose(f);
    if(memcmp(e, "\x7f" "ELF", 4)) {
        fprintf(stderr, "not an ELF file\n");
        exit(2);
    }
    uint32_t entry = le32(e + 24), phoff = le32(e + 28), shoff = le32(e + 32);
    int phnum = le16(e + 44), shnum = le16(e + 48), shentsize = le16(e + 46);
    for(int i = 0; i < phnum; i++) {
        const uint8_t *ph = e + phoff + 32 * i;
        if(le32(ph) != 1) {
            continue;   /* PT_LOAD */
        }
        uint32_t off = le32(ph + 4), paddr = le32(ph + 12), filesz = le32(ph + 16);
        for(uint32_t k = 0; k + 1 < filesz; k += 2) {
            mem[(paddr + k / 2) & (MEM_WORDS - 1)] = le16(e + off + k);
        }
    }
    /* symbols */
    for(int i = 0; i < shnum; i++) {
        const uint8_t *sh = e + shoff + shentsize * i;
        if(le32(sh + 4) != 2) {
            continue;   /* SHT_SYMTAB */
        }
        const uint8_t *strsh = e + shoff + shentsize * le32(sh + 24);
        const char *str = (const char *)e + le32(strsh + 16);
        uint32_t off = le32(sh + 16), n = le32(sh + 20) / 16;
        syms = realloc(syms, sizeof(sym) * (nsyms + n));
        for(uint32_t k = 0; k < n; k++) {
            const uint8_t *st = e + off + 16 * k;
            snprintf(syms[nsyms].name, sizeof(syms[nsyms].name), "%s", str + le32(st));
            syms[nsyms].addr = le32(st + 4);
            nsyms++;
        }
    }
    free(e);
    return entry;
}

static int find_sym(const char *name, uint32_t *addr)
{
    for(int i = 0; i < nsyms; i++) {
        if(!strcmp(syms[i].name, name)) {
            *addr = syms[i].addr;
            return 1;
        }
    }
    return 0;
}

int main(int argc, char **argv)
{
    long max = 200000000;
    int trace = 0;
    const char *dumps[32];
    int ndumps = 0;
    const char *path = NULL;
    const char *tsym = NULL;
    long tcount = 0;
    for(int i = 1; i < argc; i++) {
        if(!strcmp(argv[i], "-n") && i + 1 < argc) {
            max = atol(argv[++i]);
        } else if(!strcmp(argv[i], "-t")) {
            trace = 1;
        } else if(!strcmp(argv[i], "-T") && i + 1 < argc) {
            /* -T sym:count: trace count instructions from the first time PC reaches sym */
            static char tb[64];
            snprintf(tb, sizeof(tb), "%s", argv[++i]);
            char *c = strchr(tb, ':');
            tcount = c ? atol(c + 1) : 200;
            if(c) {
                *c = 0;
            }
            tsym = tb;
        } else if(!strcmp(argv[i], "-d") && i + 1 < argc) {
            dumps[ndumps++] = argv[++i];
        } else {
            path = argv[i];
        }
    }
    if(!path) {
        fprintf(stderr, "usage: c28run [-n steps] [-t] [-d sym:count] prog.out\n");
        return 2;
    }
    mem = calloc(MEM_WORDS, sizeof(uint16_t));
    uint32_t entry = load_elf(path);
    c28_state s;
    memset(&s, 0, sizeof(s));
    s.has_fpu = s.has_vcu = s.has_tmu = 1;
    c28_reset(&s);
    s.pc = entry;
    s.st1 &= ~0x0008;   /* VMAP irrelevant here */
    c28_bus bus = { NULL, rd16, wr16, rd32, wr32, rd16, NULL, NULL, NULL };
    long steps = 0;
    uint32_t taddr = 0xFFFFFFFF;
    if(tsym && !find_sym(tsym, &taddr)) {
        fprintf(stderr, "%s: not found\n", tsym);
    }
    uint32_t ev = 0;
    for(; steps < max; steps++) {
        if(s.pc == taddr && tcount > 0) {
            trace = 1;
            taddr = 0xFFFFFFFF;
        }
        if(trace && tsym && tcount-- <= 0) {
            trace = 0;
        }
        if(trace) {
            c28_insn d;
            char buf[128];
            c28_decode(rd16(NULL, s.pc), rd16(NULL, s.pc + 1), &d);
            c28_disassemble(&d, 0, buf, sizeof(buf));
            printf("%06X  %-34s ACC=%08X P=%08X XT=%08X SP=%04X ST0=%04X XAR4=%08X XAR5=%08X XAR6=%08X XAR7=%08X R0H=%08X R1H=%08X STF=%X\n",
                   s.pc, buf, s.acc, s.p, s.xt, s.sp, s.st0, s.xar[4], s.xar[5], s.xar[6], s.xar[7], s.rh[0], s.rh[1], s.stf);
        }
        ev = c28_step(&s, &bus);
        if(ev & (C28_EV_BREAK | C28_EV_IDLE | C28_EV_ILLEGAL | C28_EV_RESET)) {
            break;
        }
    }
    const char *why = (ev & C28_EV_BREAK) ? "ESTOP" : (ev & C28_EV_IDLE) ? "IDLE" : (ev & C28_EV_ILLEGAL) ? "ILLEGAL" :
                      (ev & C28_EV_RESET) ? "RESET" : "MAXSTEPS";
    printf("stop: %s after %ld steps at PC=0x%06X (insn %04X %04X)\n", why, steps, s.pc, s.last_w1, s.last_w2);
    for(int i = 0; i < ndumps; i++) {
        char name[64];
        int count = 1;
        snprintf(name, sizeof(name), "%s", dumps[i]);
        char *c = strchr(name, ':');
        if(c) {
            *c = 0;
            count = atoi(c + 1);
        }
        uint32_t a;
        if(!find_sym(name, &a)) {
            printf("%s: not found\n", name);
            continue;
        }
        printf("%s @%06X:", name, a);
        for(int k = 0; k < count; k++) {
            printf(" %04X", mem[a + k]);
        }
        printf("\n");
    }
    return (ev & C28_EV_BREAK) ? 0 : 1;
}
