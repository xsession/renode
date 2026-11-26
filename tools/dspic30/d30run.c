/*
 * Native runner for the dsPIC30 core (tlib/arch/dspic33/dspic30_core.c).
 * Loads an Intel HEX file from xc16-bin2hex and executes it on flat memories,
 * printing the CPU state before every step in the format difftest.py compares.
 *
 *   d30run program.hex steps [FAMILY=33e] [YDATA=start:end] [W0=hex ...]
 * FAMILY=33e: dsPIC33E core settings (INTCON1 at 0x08C0, stack and RAM from 0x1000, DSRPAG/DSWPAG 1);
 * the final RAM dump then covers 0x1000-0x1FFF instead of 0x0800-0x17FF.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "dspic30_core.h"

static uint32_t prog[0x40000];   /* 24-bit words by program address / 2 */
static uint8_t data[0x10000];

static uint8_t rd8(void *ctx, uint32_t a) { (void)ctx; return data[a & 0xFFFF]; }
static uint16_t rd16(void *ctx, uint32_t a) { (void)ctx; a &= 0xFFFE; return (uint16_t)(data[a] | (data[a + 1] << 8)); }
static void wr8(void *ctx, uint32_t a, uint8_t v) { (void)ctx; data[a & 0xFFFF] = v; }
static void wr16(void *ctx, uint32_t a, uint16_t v) { (void)ctx; a &= 0xFFFE; data[a] = (uint8_t)v; data[a + 1] = (uint8_t)(v >> 8); }
static uint32_t prog_rd(void *ctx, uint32_t pa) { (void)ctx; return prog[(pa >> 1) & 0x3FFFF]; }

static int load_hex(const char *path)
{
    FILE *f = fopen(path, "r");
    char line[600];
    uint32_t base = 0;
    if(!f) return -1;
    while(fgets(line, sizeof line, f)) {
        unsigned n, addr, type, b;
        if(line[0] != ':' || sscanf(line + 1, "%2x%4x%2x", &n, &addr, &type) != 3) continue;
        if(type == 4) { unsigned hi; sscanf(line + 9, "%4x", &hi); base = hi << 16; continue; }
        if(type != 0) continue;
        for(unsigned i = 0; i < n; i++) {
            sscanf(line + 9 + 2 * i, "%2x", &b);
            uint32_t byte_addr = base + addr + i;          /* = 2 * program address + byte lane */
            uint32_t word = byte_addr >> 2, lane = byte_addr & 3;
            if(word < 0x40000 && lane < 3) prog[word] = (prog[word] & ~(0xFFu << (8 * lane))) | (b << (8 * lane));
        }
    }
    fclose(f);
    return 0;
}

int main(int argc, char **argv)
{
    if(argc < 3) { fprintf(stderr, "usage: d30run file.hex steps [Wn=hex|RAM=fill]...\n"); return 2; }
    if(load_hex(argv[1])) { perror(argv[1]); return 1; }
    long steps = strtol(argv[2], NULL, 0);
    dspic30_state s;
    dspic30_reset(&s);
    uint32_t ram_base = 0x0800;
    for(int i = 3; i < argc; i++) {
        if(!strcmp(argv[i], "FAMILY=33e")) {
            s.family33e = 1;
            s.intcon1_addr = 0x08C0;
            s.stack_base = 0x1000;
            s.w[15] = 0x1000;
            s.dsrpag = 0x001;
            s.dswpag = 0x001;
            ram_base = 0x1000;
        }
    }
    for(int i = 3; i < argc; i++) {
        unsigned n, v;
        if(sscanf(argv[i], "W%u=%x", &n, &v) == 2 && n < 16) s.w[n] = (uint16_t)v;
        if(sscanf(argv[i], "YDATA=%x:%x", &n, &v) == 2) { s.ydata_start = (uint16_t)n; s.ydata_end = (uint16_t)v; }
    }
    dspic30_bus bus = { NULL, rd8, rd16, wr8, wr16, prog_rd, NULL };
    for(long k = 0; k < steps; k++) {
        printf("%06X %06X", s.pc, prog_rd(NULL, s.pc) & 0xFFFFFF);
        for(int r = 0; r < 16; r++) printf(" %04X", s.w[r]);
        printf(" %04X\n", s.sr);
        uint32_t ev = dspic30_step(&s, &bus);
        if(ev & D30_EV_TRAP) dspic30_service_traps(&s, &bus);
        if(ev & D30_EV_UNDEF) { printf("UNDEF %06X at %06X\n", s.last_insn, s.pc); return 3; }
    }
    printf("RAM");
    for(uint32_t a = ram_base; a < ram_base + 0x1000; a += 2) printf(" %04X", rd16(NULL, a));
    printf("\n");
    return 0;
}
