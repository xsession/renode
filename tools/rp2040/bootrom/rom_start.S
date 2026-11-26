/* RP2040 behavioural boot ROM for Renode: entry points and the fixed header the Pico SDK reads.
 * Written from the RP2040 datasheet's description of the ROM interface; contains no Raspberry Pi ROM code.
 *   0x00 initial SP, reset, NMI, HardFault vectors
 *   0x10 'M' 'u' 0x01, ROM version (3 = B2)
 *   0x14 u16 pointer to the function table, 0x16 to the data table, 0x18 to the lookup function */
    .syntax unified
    .cpu cortex-m0plus
    .thumb

    .section .vectors, "ax"
    .word 0x20042000
    .word _reset
    .word _nmi
    .word _hardfault
    .byte 'M', 'u', 0x01, 0x03
    .hword rom_func_table
    .hword rom_data_table
    .hword rom_table_lookup + 1
    .hword 0

    .text
    .thumb_func
    .global _reset
_reset:
    ldr r0, =0xd0000000             /* SIO CPUID */
    ldr r0, [r0]
    cmp r0, #0
    bne 1f
    ldr r0, =0x20041f00             /* below the 256 bytes boot2 is copied to */
    mov sp, r0
    bl core0_boot                   /* returns the boot2 entry (or the watchdog reboot target) in r0, SP in r1 */
    mov sp, r1
    movs r1, #0
    mov lr, r1                      /* boot2: lr = 0 means "entered from the ROM" */
    bx r0
1:  b core1_wait

/* core 1: announce the reset with a 0, then take 0, 0, 1, VTOR, SP, entry from core 0, echoing each word.
 * Registers only: the SDK puts core 1's first stack words in RAM before launching, so no stack is touched.
 * r7 SIO, r4 index, r5 VTOR, r6 SP, r3 entry. */
    .thumb_func
core1_wait:
    ldr r7, =0xd0000000
    movs r0, #0
    bl c1_push
c1_restart:
    movs r4, #0
c1_next:
    bl c1_pop
    cmp r4, #3
    bhs c1_store
    movs r1, #0                     /* expected: 0, 0, 1 */
    cmp r4, #2
    bne 2f
    movs r1, #1
2:  cmp r0, r1
    beq c1_ack
    bl c1_push                      /* echo the stray word and start over */
    b c1_restart
c1_store:
    cmp r4, #3
    bne 3f
    mov r5, r0
    b c1_ack
3:  cmp r4, #4
    bne 4f
    mov r6, r0
    b c1_ack
4:  mov r3, r0
    bl c1_push
    ldr r1, =0xe000ed08             /* VTOR */
    str r5, [r1]
    mov sp, r6
    bx r3
c1_ack:
    bl c1_push
    adds r4, #1
    b c1_next

    .thumb_func
c1_push:                            /* r0 to the FIFO (waits for RDY), clobbers r1 */
    ldr r1, [r7, #0x50]
    lsrs r1, r1, #2
    bcc c1_push
    str r0, [r7, #0x54]
    sev
    bx lr

    .thumb_func
c1_pop:                             /* r0 from the FIFO (WFE while not VLD) */
    ldr r0, [r7, #0x50]
    lsrs r0, r0, #1
    bcs 1f
    wfe
    b c1_pop
1:  ldr r0, [r7, #0x58]
    bx lr
    .ltorg

    .thumb_func
_nmi:
    bx lr

    .thumb_func
_hardfault:
    bkpt #0
    b _hardfault

/* double sincos: sin in r0:r1, cos in r2:r3 */
    .thumb_func
    .global rom_dsincos
rom_dsincos:
    push {r4, lr}
    sub sp, #16
    mov r2, sp
    bl dsincos_c
    ldr r0, [sp, #0]
    ldr r1, [sp, #4]
    ldr r2, [sp, #8]
    ldr r3, [sp, #12]
    add sp, #16
    pop {r4, pc}

/* compare a, b and return the result in the flags (Z: equal, C: a >= b, N: a < b), registers preserved */
    .thumb_func
    .global rom_fcmp_flags
rom_fcmp_flags:
    push {r0-r3, lr}
    bl rom_fcmp
    cmp r0, #0
    pop {r0-r3, pc}

    .thumb_func
    .global rom_dcmp_flags
rom_dcmp_flags:
    push {r0-r3, lr}
    bl rom_dcmp
    cmp r0, #0
    pop {r0-r3, pc}

/* lookup tables: (two-character code, 16-bit address) pairs ending with a zero code. R_ARM_ABS16 carries no
 * Thumb bit, so function entries add it explicitly. */
    .macro fn c1, c2, f
    .byte \c1, \c2
    .hword \f + 1
    .endm
    .macro dat c1, c2, d
    .byte \c1, \c2
    .hword \d
    .endm

    .section .rodata.tables, "a"
    .balign 2
    .global rom_func_table
rom_func_table:
    fn 'P', '3', rom_popcount32
    fn 'R', '3', rom_reverse32
    fn 'L', '3', rom_clz32
    fn 'T', '3', rom_ctz32
    fn 'M', 'S', rom_memset
    fn 'S', '4', rom_memset4
    fn 'M', 'C', rom_memcpy
    fn 'C', '4', rom_memcpy44
    fn 'U', 'B', rom_reset_usb_boot
    fn 'D', 'T', rom_debug_trampoline
    fn 'D', 'E', rom_debug_trampoline
    fn 'I', 'F', rom_flash_exit_xip
    fn 'E', 'X', rom_flash_exit_xip
    fn 'R', 'E', rom_flash_range_erase
    fn 'R', 'P', rom_flash_range_program
    fn 'F', 'C', rom_flash_nop
    fn 'C', 'X', rom_flash_nop
    .hword 0
    .global rom_data_table
rom_data_table:
    dat 'C', 'R', rom_copyright
    dat 'G', 'R', rom_git_revision
    dat 'S', 'F', rom_sf_table + 4
    dat 'S', 'D', rom_sd_table + 4
    .hword 0
