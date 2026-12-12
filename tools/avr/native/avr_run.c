/*
 * Native runner for the AVR interpreter (avr_core.c): loads an Intel HEX file into flash and runs it on a
 * flat 64 KB data space. A byte written to the "console" address (default 0xC6, ATmega328P UDR0) goes to
 * stdout; the run ends at SLEEP with SREG.I clear, BREAK, or after the cycle limit.
 *
 *   avr_run [-d device] [-c console_addr] [-n max_cycles] [-t] file.hex
 *
 * Copyright (c) 2026 embeddyn contributors
 * This file is licensed under the MIT License.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#include "avr_core.h"

static uint8_t flash[0x40000];
static uint8_t data[0x10000];
static uint32_t console = 0xC6;
static uint32_t console_status = 0xC0;  /* UCSR0A: UDRE (bit 5) always set */

static uint8_t rd8(void *ctx, uint32_t a)
{
    if(a == console_status) {
        return 0x20 | 0x40;
    }
    return data[a & 0xFFFF];
}

static void wr8(void *ctx, uint32_t a, uint8_t v)
{
    if(a == console) {
        putchar(v);
        return;
    }
    data[a & 0xFFFF] = v;
}

static uint16_t flash_rd16(void *ctx, uint32_t a)
{
    a %= sizeof(flash);
    return (uint16_t)(flash[a] | (flash[(a + 1) % sizeof(flash)] << 8));
}

static int hexval(const char *p, int n)
{
    int v = 0;
    for(int i = 0; i < n; i++) {
        char c = p[i];
        v = v * 16 + (c >= 'a' ? c - 'a' + 10 : c >= 'A' ? c - 'A' + 10 : c - '0');
    }
    return v;
}

static int load_hex(const char *path)
{
    FILE *f = fopen(path, "r");
    char line[600];
    uint32_t base = 0;
    if(!f) {
        perror(path);
        return -1;
    }
    while(fgets(line, sizeof(line), f)) {
        if(line[0] != ':') {
            continue;
        }
        int n = hexval(line + 1, 2), addr = hexval(line + 3, 4), type = hexval(line + 7, 2);
        if(type == 0) {
            for(int i = 0; i < n; i++) {
                flash[(base + addr + i) % sizeof(flash)] = (uint8_t)hexval(line + 9 + 2 * i, 2);
            }
        } else if(type == 2) {
            base = (uint32_t)hexval(line + 9, 4) << 4;
        } else if(type == 4) {
            base = (uint32_t)hexval(line + 9, 4) << 16;
        }
    }
    fclose(f);
    return 0;
}

int main(int argc, char **argv)
{
    const char *device = "atmega328p", *file = NULL;
    unsigned long long max_cycles = 2000000000ULL, cycles = 0, insns = 0;
    int trace = 0;
    for(int i = 1; i < argc; i++) {
        if(!strcmp(argv[i], "-d") && i + 1 < argc) {
            device = argv[++i];
        } else if(!strcmp(argv[i], "-c") && i + 1 < argc) {
            console = (uint32_t)strtoul(argv[++i], NULL, 0);
        } else if(!strcmp(argv[i], "-n") && i + 1 < argc) {
            max_cycles = strtoull(argv[++i], NULL, 0);
        } else if(!strcmp(argv[i], "-t")) {
            trace = 1;
        } else {
            file = argv[i];
        }
    }
    if(!file || load_hex(file)) {
        fprintf(stderr, "usage: avr_run [-d device] [-c console] [-n cycles] [-t] file.hex\n");
        return 2;
    }
    avr_state s;
    memset(&s, 0, sizeof(s));
    s.io_base = 0x20;
    s.vector_size = 4;
    s.flash_size = 0x8000;
    uint32_t ramend = 0x08FF;
    if(!strcmp(device, "atmega2560")) {
        s.pc22 = s.has_rampz = s.has_eind = 1;
        s.flash_size = 0x40000;
        ramend = 0x21FF;
    } else if(!strcmp(device, "atmega4809")) {
        s.xt = 1;
        s.io_base = 0;
        s.flash_size = 0xC000;
        s.flash_data_base = 0x4000;
        s.flash_data_size = 0xC000;
        ramend = 0x3FFF;
        console = console == 0xC6 ? 0x0802 : console;   /* USART0 TXDATAL */
        console_status = 0x0804;                        /* USART0 STATUS: DREIF (bit 5) */
    } else if(!strcmp(device, "attiny85")) {
        console_status = 0xFFFFFFFF;                    /* no UART: 0xC0 is SRAM */
        s.vector_size = 2;
        s.flash_size = 0x2000;
        ramend = 0x025F;
    } else if(!strcmp(device, "attiny1614")) {
        s.xt = 1;
        s.io_base = 0;
        s.flash_size = 0x4000;
        s.flash_data_base = 0x8000;
        s.flash_data_size = 0x4000;
        ramend = 0x3FFF;
        console = console == 0xC6 ? 0x0802 : console;   /* USART0 TXDATAL */
        console_status = 0x0804;
    } else if(!strcmp(device, "attiny40")) {        /* AVRrc */
        s.rc = 1;
        console_status = 0xFFFFFFFF;
        s.io_base = 0;
        s.vector_size = 2;
        s.flash_size = 0x1000;
        s.flash_data_base = 0x4000;
        s.flash_data_size = 0x1000;
        ramend = 0x013F;
    }
    avr_reset(&s);
    s.sp = ramend;
    avr_bus bus = { NULL, rd8, wr8, flash_rd16, NULL };
    for(;;) {
        if(trace) {
            fprintf(stderr, "%06X %04X SREG=%02X SP=%04X\n", s.pc, flash_rd16(NULL, s.pc), s.sreg, s.sp);
        }
        uint32_t ev = avr_step(&s, &bus);
        cycles += s.cycles;
        insns++;
        if(ev & AVR_EV_UNDEF) {
            fprintf(stderr, "\nundefined opcode %04X at %06X\n", s.last_insn, s.pc);
            return 3;
        }
        if((ev & AVR_EV_BREAK) || ((ev & AVR_EV_SLEEP) && !(s.sreg & AVR_SREG_I))) {
            break;
        }
        if(cycles >= max_cycles) {
            fprintf(stderr, "\ncycle limit reached at %06X\n", s.pc);
            return 4;
        }
    }
    fflush(stdout);
    fprintf(stderr, "[%llu instructions, %llu cycles]\n", insns, cycles);
    return 0;
}
