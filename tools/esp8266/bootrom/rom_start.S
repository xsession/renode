/*
 * Behavioural ESP8266 boot ROM for Renode: vectors, reset entry and the ROM entry points the
 * ESP8266 RTOS/NONOS SDKs link against (esp8266.rom.ld, esp8266.bootloader.rom.ld), each placed at
 * its real address as a jump to the C implementation in rom.c.
 * Copyright (c) 2026 embeddyn contributors. MIT License.
 */
    .section .rom_vectors, "ax"
    .global _rom_vectors
    .literal_position
    .align 4
_rom_vectors:
/* VECBASE = 0x40000000 until the program moves it */
    .org 0x10                   /* debug */
1:  j 1b
    .org 0x20                   /* NMI */
    rfi 3
    .org 0x30                   /* kernel exception */
    j rom_exception
    .org 0x50                   /* user exception */
    j rom_exception
    .org 0x70                   /* double exception */
1:  j 1b
    .org 0x80                   /* reset vector, also rom_software_reboot */
    .global rom_software_reboot_entry
rom_software_reboot_entry:
    j rom_reset

    .macro ROMFN addr, target
    .org \addr - 0x40000000
    j \target
    .endm

    .text
    .align 4
    .literal_position
rom_reset:
    movi a0, 0
    wsr a0, intenable
    movi a1, 0x3fffe000         /* ROM stack, below the ROM data the real chip keeps at the top of DRAM */
    movi a2, 0x40000000
    wsr a2, vecbase
    movi a2, 0x20               /* PS: UM (bit 5), EXCM 0, INTLEVEL 0; INTENABLE stays 0 */
    wsr a2, ps
    rsync
    call0 rom_main
1:  j 1b

rom_exception:
    rsr a2, exccause
    rsr a3, epc1
    rsr a4, excvaddr
    call0 rom_fatal
1:  j 1b

    .global rom_jump
rom_jump:                       /* rom_jump(entry): enter the loaded program with a fresh stack */
    mov a0, a2
    movi a1, 0x3fffe000
    jx a0

    .section .rom_table, "ax"
    .align 4
