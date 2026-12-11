/* Reset and exception vectors for the MPC5200B bare-metal test (runs from flash at 0xFFF00000,
 * MSR[IP] = 1 so exceptions vector to 0xFFF00xxx). */
    .section .vectors, "ax"
    .globl _start
    .org 0x100
_start:
    /* move MBAR from its reset address 0x80000000 to 0xF0000000 */
    lis   %r3, 0x8000
    lis   %r4, 0xF000
    mtspr 311, %r4          /* MBAR SPR */
    srwi  %r4, %r4, 16
    stw   %r4, 0(%r3)
    lis   %r1, 0x0100       /* stack at the top of the first 16 MB of SDRAM */
    subi  %r1, %r1, 16
    /* copy .data to SDRAM and clear .bss */
    lis   %r3, __data_load@h
    ori   %r3, %r3, __data_load@l
    lis   %r4, __data_start@h
    ori   %r4, %r4, __data_start@l
    lis   %r5, __data_end@h
    ori   %r5, %r5, __data_end@l
1:  cmplw %r4, %r5
    bge   2f
    lwz   %r6, 0(%r3)
    stw   %r6, 0(%r4)
    addi  %r3, %r3, 4
    addi  %r4, %r4, 4
    b     1b
2:  lis   %r4, __bss_start@h
    ori   %r4, %r4, __bss_start@l
    lis   %r5, __bss_end@h
    ori   %r5, %r5, __bss_end@l
    li    %r6, 0
3:  cmplw %r4, %r5
    bge   4f
    stw   %r6, 0(%r4)
    addi  %r4, %r4, 4
    b     3b
4:  bl    main
5:  b     5b

/* save volatile registers, call handler(kind), restore, rfi */
    .macro VECTOR addr, kind
    .org \addr
    stwu  %r1, -96(%r1)
    stw   %r0, 8(%r1)
    stw   %r3, 12(%r1)
    li    %r3, \kind
    b     common_exception
    .endm

    VECTOR 0x500, 5
    VECTOR 0x900, 9

    .org 0x1000
common_exception:
    stw   %r4, 16(%r1)
    stw   %r5, 20(%r1)
    stw   %r6, 24(%r1)
    stw   %r7, 28(%r1)
    stw   %r8, 32(%r1)
    stw   %r9, 36(%r1)
    stw   %r10, 40(%r1)
    stw   %r11, 44(%r1)
    stw   %r12, 48(%r1)
    mflr  %r0
    stw   %r0, 52(%r1)
    mfctr %r0
    stw   %r0, 56(%r1)
    mfxer %r0
    stw   %r0, 60(%r1)
    mfcr  %r0
    stw   %r0, 64(%r1)
    bl    exception
    lwz   %r0, 64(%r1)
    mtcr  %r0
    lwz   %r0, 60(%r1)
    mtxer %r0
    lwz   %r0, 56(%r1)
    mtctr %r0
    lwz   %r0, 52(%r1)
    mtlr  %r0
    lwz   %r4, 16(%r1)
    lwz   %r5, 20(%r1)
    lwz   %r6, 24(%r1)
    lwz   %r7, 28(%r1)
    lwz   %r8, 32(%r1)
    lwz   %r9, 36(%r1)
    lwz   %r10, 40(%r1)
    lwz   %r11, 44(%r1)
    lwz   %r12, 48(%r1)
    lwz   %r3, 12(%r1)
    lwz   %r0, 8(%r1)
    addi  %r1, %r1, 96
    rfi
