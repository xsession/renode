/*
 * Minimal bare-metal start-up for ESP8266 test programs (call0 ABI): vectors at 0x40100000, a level-1
 * interrupt handler that saves the caller-saved registers and calls isr(EXCCAUSE), and _start, which sets
 * up the stack, clears .bss and calls main(). Load the ELF directly (no boot ROM needed).
 * Copyright (c) 2026 embeddyn contributors. MIT License.
 */
    .section .vectors, "ax"
    .global _vectors
    .align 4
_vectors:
    .org 0x10
1:  j 1b                        /* debug */
    .org 0x20
    rfi 3                       /* NMI: ignored */
    .org 0x30
    j kernel_vector
    .org 0x50
    j user_vector               /* level-1 interrupts and exceptions with PS.UM = 1 */
    .org 0x70
1:  j 1b                        /* double exception */

    .text
    .literal_position
    .align 4
user_vector:
    addi a1, a1, -80
    s32i a0, a1, 0
    s32i a2, a1, 4
    s32i a3, a1, 8
    s32i a4, a1, 12
    s32i a5, a1, 16
    s32i a6, a1, 20
    s32i a7, a1, 24
    s32i a8, a1, 28
    s32i a9, a1, 32
    s32i a10, a1, 36
    s32i a11, a1, 40
    s32i a12, a1, 44
    s32i a13, a1, 48
    s32i a14, a1, 52
    s32i a15, a1, 56
    rsr a2, sar
    s32i a2, a1, 60
    rsr a2, exccause
    call0 isr
    l32i a2, a1, 60
    wsr a2, sar
    l32i a0, a1, 0
    l32i a2, a1, 4
    l32i a3, a1, 8
    l32i a4, a1, 12
    l32i a5, a1, 16
    l32i a6, a1, 20
    l32i a7, a1, 24
    l32i a8, a1, 28
    l32i a9, a1, 32
    l32i a10, a1, 36
    l32i a11, a1, 40
    l32i a12, a1, 44
    l32i a13, a1, 48
    l32i a14, a1, 52
    l32i a15, a1, 56
    addi a1, a1, 80
    rfe

kernel_vector:
1:  j 1b

    .global _start
_start:
    movi a1, _stack_top
    movi a2, _vectors
    wsr a2, vecbase
    movi a2, 0x1F               /* PS: EXCM (bit 4) and INTLEVEL 15 while starting */
    wsr a2, ps
    rsync
    movi a2, _bss_start
    movi a3, _bss_end
    movi a4, 0
1:  bgeu a2, a3, 2f
    s32i a4, a2, 0
    addi a2, a2, 4
    j 1b
2:  movi a2, 0x20               /* PS: UM (bit 5) so level-1 interrupts use the user vector; EXCM 0, INTLEVEL 0 */
    wsr a2, ps
    rsync
    call0 main
3:  j 3b
