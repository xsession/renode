/*
 * Behavioural ESP32 (ESP32-D0WD) boot ROM for Renode: exception vectors, the reset entry of both cores and
 * the window-spill handlers the second-stage bootloader relies on while VECBASE still points at the ROM.
 * The ROM entry points ESP-IDF links against are in rom_table.S; their implementations are in rom.c.
 * Copyright (c) 2026 embeddyn contributors. MIT License.
 */
#define PS_WOE      0x40000
#define PS_UM       0x20
#define PS_EXCM     0x10
#define PRO_STACK   0x3ffe3f00      /* top of the PRO CPU's ROM stack (IDF keeps 0x3ffe0440..0x3ffe4000 for it) */
#define APP_STACK   0x3ffe7f00      /* top of the APP CPU's ROM stack (0x3ffe4350..0x3ffe8000) */

    .section .rom_vectors, "ax"
    .global _rom_vectors
    .align 4
_rom_vectors:
/* ---- window overflow/underflow handlers (standard Xtensa sequences) ---- */
    .org 0x0
_WindowOverflow4:
    s32e a0, a5, -16
    s32e a1, a5, -12
    s32e a2, a5, -8
    s32e a3, a5, -4
    rfwo
    .org 0x40
_WindowUnderflow4:
    l32e a0, a5, -16
    l32e a1, a5, -12
    l32e a2, a5, -8
    l32e a3, a5, -4
    rfwu
    .org 0x80
_WindowOverflow8:
    s32e a0, a9, -16
    l32e a0, a1, -12
    s32e a1, a9, -12
    s32e a2, a9, -8
    s32e a3, a9, -4
    s32e a4, a0, -32
    s32e a5, a0, -28
    s32e a6, a0, -24
    s32e a7, a0, -20
    rfwo
    .org 0xc0
_WindowUnderflow8:
    l32e a1, a9, -12
    l32e a0, a9, -16
    l32e a7, a1, -12
    l32e a2, a9, -8
    l32e a4, a7, -32
    l32e a3, a9, -4
    l32e a5, a7, -28
    l32e a6, a7, -24
    l32e a7, a7, -20
    rfwu
    .org 0x100
_WindowOverflow12:
    s32e a0, a13, -16
    l32e a0, a1, -12
    s32e a1, a13, -12
    s32e a2, a13, -8
    s32e a3, a13, -4
    s32e a4, a0, -48
    s32e a5, a0, -44
    s32e a6, a0, -40
    s32e a7, a0, -36
    s32e a8, a0, -32
    s32e a9, a0, -28
    s32e a10, a0, -24
    s32e a11, a0, -20
    rfwo
    .org 0x140
_WindowUnderflow12:
    l32e a1, a13, -12
    l32e a0, a13, -16
    l32e a11, a1, -12
    l32e a2, a13, -8
    l32e a4, a11, -48
    l32e a8, a11, -32
    l32e a3, a13, -4
    l32e a5, a11, -44
    l32e a6, a11, -40
    l32e a7, a11, -36
    l32e a9, a11, -28
    l32e a10, a11, -24
    l32e a11, a11, -20
    rfwu
/* ---- interrupt and exception vectors: the ROM runs with interrupts masked, so any of these is fatal ---- */
    .org 0x180                  /* level 2 */
    j rom_vec_fatal
    .org 0x1c0                  /* level 3 */
    j rom_vec_fatal
    .org 0x200                  /* level 4 */
    j rom_vec_fatal
    .org 0x240                  /* level 5 */
    j rom_vec_fatal
    .org 0x280                  /* debug */
1:  j 1b
    .org 0x2c0                  /* NMI */
    rfi 7
    .org 0x300                  /* kernel exception */
    j rom_vec_fatal
    .org 0x340                  /* user exception */
    j rom_vec_fatal
    .org 0x3c0                  /* double exception */
1:  j 1b
    .org 0x400                  /* reset vector of both cores */
    .global rom_reset_entry
rom_reset_entry:
    j rom_reset

    .section .rom_lo.text, "ax"
    .align 4
    .literal_position
rom_reset:
    movi a0, 0
    wsr a0, intenable
    movi a2, 0x40000000
    wsr a2, vecbase
    movi a2, 1
    wsr a2, windowstart
    movi a2, 0
    wsr a2, windowbase
    rsync
    movi a2, PS_WOE | PS_UM | 15     /* windowed calls, all interrupts masked */
    wsr a2, ps
    rsync
    rsr a3, prid
    movi a4, 0xabab
    beq a3, a4, 2f
    movi a1, PRO_STACK
    call0 rom_base_frame
    movi a0, 0
    call8 rom_main_pro
1:  j 1b
2:  movi a1, APP_STACK
    call0 rom_base_frame
    movi a0, 0
    call8 rom_main_app
1:  j 1b

/* rom_base_frame: a1 is the stack pointer of a base frame (one without a caller). The call8 window-overflow
   handler fetches the caller's stack pointer from [a1 - 12] and spills a4..a7 below it, so point it at a scratch
   area. Clobbers a4, a5 (call0: return address in a0). */
    .align 4
rom_base_frame:
    addi a5, a1, -16
    movi a4, rom_spill_scratch + 32
    s32i a4, a5, 4
    ret

rom_vec_fatal:
    rsr a2, exccause
    rsr a3, epc1
    rsr a4, excvaddr
    movi a1, PRO_STACK - 0x400
    movi a0, PS_WOE | PS_UM | 15
    wsr a0, ps
    movi a0, 1
    wsr a0, windowstart
    movi a0, 0
    wsr a0, windowbase
    rsync
    mov a10, a2
    mov a11, a3
    mov a12, a4
    movi a0, 0
    call8 rom_fatal
1:  j 1b

    /* rom_jump(entry, sp): enter loaded code, the way the mask ROM calls the bootloader's entry */
    .global rom_jump
    .align 4
rom_jump:
    entry a1, 32
    mov a1, a3
    movi a0, 0
    wsr a0, windowstart        /* forget the ROM's frames: the loaded code never returns into them */
    rsr a0, windowbase
    ssl a0
    movi a0, 1
    sll a0, a0
    wsr a0, windowstart
    rsync
    call0 rom_base_frame
    movi a0, 0
    callx8 a2
1:  j 1b

    /* _xtos_set_intlevel(level): returns the previous PS */
    .global _xtos_set_intlevel
    .align 4
_xtos_set_intlevel:
    entry a1, 32
    rsr a3, ps
    extui a4, a2, 0, 4
    movi a5, ~15
    and a5, a3, a5
    or a5, a5, a4
    wsr a5, ps
    rsync
    mov a2, a3
    retw

    .section .bss
    .align 4
rom_spill_scratch:
    .space 48
