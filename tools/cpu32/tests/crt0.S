/*
 * Start-up for bare-metal CPU32 programs on platforms/cpus/mc68331.repl: the vector table at 0 (reset SSP and PC,
 * every other vector to `exception`, which calls exception_handler(vector) when the program defines it), .data
 * copied from ROM, .bss cleared, then main().
 *
 * Copyright (c) 2026 embeddyn contributors
 * This file is licensed under the MIT License.
 */
        .section .vectors, "a"
        .long   __stack_top
        .long   _start
        .rept   254
        .long   exception
        .endr

        .text
        .globl  _start
_start:
        move.w  #0x2700, %sr
        lea     __stack_top, %sp
        lea     __data_load, %a0
        lea     __data_start, %a1
        lea     __data_end, %a2
1:      cmp.l   %a2, %a1
        bcc.s   2f
        move.l  (%a0)+, (%a1)+
        bra.s   1b
2:      lea     __bss_start, %a1
        lea     __bss_end, %a2
3:      cmp.l   %a2, %a1
        bcc.s   4f
        clr.l   (%a1)+
        bra.s   3b
4:      jsr     main
5:      stop    #0x2700
        bra.s   5b

/* every exception: save the scratch registers, pass the vector number (frame format/offset word) */
        .globl  exception
        .weak   exception_handler
exception:
        movem.l %d0-%d1/%a0-%a1, -(%sp)
        move.w  22(%sp), %d0            | format/vector offset word
        and.l   #0x0FFF, %d0
        lsr.l   #2, %d0
        move.l  %d0, -(%sp)
        lea     exception_handler, %a0
        cmp.l   #0, %a0
        beq.s   6f
        jsr     (%a0)
6:      addq.l  #4, %sp
        movem.l (%sp)+, %d0-%d1/%a0-%a1
        rte
