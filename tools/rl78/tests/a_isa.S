/* expect: 0 - every check passes (GDB's simulator stops at 25: it does not set CY for MOVS) */
/* RL78 core test: instructions compilers rarely emit, each checked against the value the RL78 software manual
 * (R01US0015) gives. Ends with HALT and A = 0 when all pass, otherwise A = the number of the first failing check. */
    .macro  CHECKB  n, expect          /* A must equal expect */
    cmp     a, #\expect
    bz      $1f
    mov     a, #\n
    br      !!fail
1:
    .endm
    .macro  CHECKW  n, expect          /* AX must equal expect */
    cmpw    ax, #\expect
    bz      $1f
    mov     a, #\n
    br      !!fail
1:
    .endm
    .macro  CHECKCY n, want            /* CY must be want */
    .if \want
    bc      $1f
    .else
    bnc     $1f
    .endif
    mov     a, #\n
    br      !!fail
1:
    .endm

    .section .vec,"a"
    .short  _start
    .section .callt0,"a"
    .short  callt_target                /* CALLT [0x80] */
    .section .brkvec,"a"
    .short  brk_handler                 /* BRK vector at 0x7E */

    .text
    .global _start
_start:
    movw    sp, #0xfe20
    /* 1-4: SET1/CLR1/MOV1 on saddr, sfr, A and [HL] */
    mov     0xffe20, #0x00
    set1    0xffe20.3
    mov     a, 0xffe20
    CHECKB  1, 0x08
    mov     a, #0xff
    clr1    a.6
    CHECKB  2, 0xbf
    movw    hl, #0xfe30
    mov     [hl+0], #0x00
    set1    cy
    mov1    [hl].7, cy
    mov     a, [hl]
    CHECKB  3, 0x80
    mov1    cy, a.0
    CHECKCY 4, 0
    /* 5-7: AND1/OR1/XOR1/NOT1 */
    set1    cy
    and1    cy, a.7
    CHECKCY 5, 1
    or1     cy, a.0
    CHECKCY 6, 1
    xor1    cy, a.7
    CHECKCY 7, 0
    not1    cy
    CHECKCY 8, 1
    /* 9-10: BT, BF, BTCLR on saddr */
    mov     0xffe21, #0x10
    bf      0xffe21.4, $bad9
    btclr   0xffe21.4, $1f
bad9:
    mov     a, #9
    br      !!fail
1:  mov     a, 0xffe21
    CHECKB  10, 0x00
    /* 11-12: XCH and XCHW */
    mov     a, #0x12
    mov     x, #0x34
    xch     a, x
    CHECKB  11, 0x34
    movw    bc, #0xbeef
    movw    ax, #0x1234
    xchw    ax, bc
    CHECKW  12, 0xbeef
    /* 13: MULU */
    mov     a, #200
    mov     x, #201
    mulu    x
    CHECKW  13, 40200
    /* 14-15: SKZ/SKNZ skip the next instruction (of any length) */
    clrw    ax
    cmpw    ax, #0
    skz
    br      !!skipfail
    movw    ax, #0x5555
    cmpw    ax, #0
    sknz
    movw    ax, #0x1111
    CHECKW  15, 0x5555
    /* 16-17: ROL, RORC, ROLWC, SAR, SHRW */
    mov     a, #0x81
    rol     a, 1
    CHECKB  16, 0x03
    clr1    cy
    mov     a, #0x01
    rorc    a, 1
    CHECKCY 17, 1
    CHECKB  18, 0x00
    set1    cy
    movw    ax, #0x8000
    rolwc   ax, 1
    CHECKCY 20, 1
    CHECKW  19, 0x0001
    mov     a, #0x80
    sar     a, 3
    CHECKB  21, 0xf0
    movw    ax, #0x8001
    shrw    ax, 4
    CHECKW  22, 0x0800
    /* 23-24: PUSH/POP PSW, SEL RBn (the banks are memory) */
    mov     psw, #0x46
    push    psw
    mov     psw, #0x06
    pop     psw
    mov     a, psw
    CHECKB  23, 0x46
    mov     psw, #0x06
    sel     rb1
    mov     a, #0x77
    sel     rb0
    mov     a, 0xffef1              /* bank 1's A */
    CHECKB  24, 0x77
    /* 25-26: MOVS and CMPS */
    movw    hl, #0xfe40
    mov     x, #0
    mov     a, #5
    movs    [hl+2], x
    CHECKCY 25, 1                   /* X = 0: CY and Z set */
    mov     x, #9
    mov     [hl+3], #9
    cmps    x, [hl+3]
    bz      $1f
    mov     a, #26
    br      !!fail
1:
    /* 27: CALLT through the table at 0x80 */
    clrw    ax
    callt   [0x80]
    CHECKW  27, 0xca11
    /* 28: BRK pushes PSW and PC, RETB returns */
    clrw    ax
    brk
    CHECKW  28, 0xb7e4
    /* 29-30: ES: with [HL+B] and word[BC] (far data at 0x20000) */
    mov     es, #2
    movw    hl, #0x0000
    mov     b, #3
    mov     a, es:[hl+b]
    CHECKB  29, 0x44
    movw    bc, #1
    mov     a, es:0x0002[bc]
    CHECKB  30, 0x44
    /* 31: ADDC/SUBC with carry and AC */
    mov     a, #0x0f
    set1    cy
    addc    a, #0x00
    mov     x, a
    mov     a, psw
    and     a, #0x10                /* AC set */
    CHECKB  32, 0x10
    mov     a, x
    CHECKB  31, 0x10
    /* 33: BH/BNH (CY = 0 and Z = 0) */
    mov     a, #5
    cmp     a, #3
    bh      $1f
    mov     a, #33
    br      !!fail
1:  clrb    a
    halt

skipfail:
    mov     a, #14
fail:
    halt

callt_target:
    movw    ax, #0xca11
    ret
brk_handler:
    movw    ax, #0xb7e4
    retb

    .section .frodata,"a"
    .byte   0x11, 0x22, 0x33, 0x44
