/*
 * CPU32 instructions on the MC68331 platform without the C start-up: a loop, TBLU.W (CPU32RM 4.6.1 example),
 * MULU.L/DIVS.L, TRAP #0 and a zero divide through their vectors, STOP. Own vector table; results at 0x100000.
 *
 * Copyright (c) 2026 embeddyn contributors
 * This file is licensed under the MIT License.
 *
 * standalone
 * run: 0.001
 * expect: 0x100000=0x37
 * expect: 0x100004=0x68A
 * expect: 0x100008=0x11E1A300
 * expect: 0x10000C=0xFD720D4A
 * expect: 0x100010=0x12345678
 * expect: 0x100014=0xC0DE
 * expect: 0x100018=0xDEADBEEF
 * expect: 0x10001C=0x0
 * expect: 0x100020=0x0
 */
        .section .vectors,"a"
        .long   0x00140000              | SSP: top of RAM
        .long   _start                  | PC
        .long   bad, bad                | bus, address error
        .long   bad                     | illegal
        .long   zdiv                    | zero divide
        .fill   26, 4, 0
        .long   trap0                   | vector 32
        .text
        .globl  _start
_start:
        lea     0x100000, %a5
        moveq   #10, %d0
        moveq   #0, %d1
1:      add.l   %d0, %d1
        subq.l  #1, %d0
        bne.s   1b
        move.l  %d1, (%a5)              | 55
        move.l  #0xA380, %d2
        lea     table - 163*2, %a0
        tblu.w  (%a0), %d2
        move.l  %d2, 4(%a5)             | 1674
        move.l  #100000, %d3
        mulu.l  #3000, %d4:%d3
        move.l  %d3, 8(%a5)             | 300000000
        divs.l  #-7, %d3
        move.l  %d3, 12(%a5)            | remainder:quotient form of DIVS.L #-7 on 300000000 (low long = quotient)
        trap    #0
        move.l  %d5, 16(%a5)            | 0x12345678 from the trap handler
        moveq   #0, %d6
        divu.w  %d6, %d0
        move.l  %d7, 20(%a5)            | 0xC0DE from the zero-divide handler
        move.l  #0xDEADBEEF, 24(%a5)
        stop    #0x2700
9:      addq.l  #1, 32(%a5)             | must not run: STOP halts
        bra.s   9b
trap0:  move.l  #0x12345678, %d5
        rte
zdiv:   move.l  #0xC0DE, %d7
        rte
bad:    move.l  #0xBAD, 28(%a5)
        stop    #0x2700
table:  .word   1669, 1679
