/* Bare-metal RP2040 start-up without the Pico SDK (for tools/rp2040/tests and the agent kit's build_firmware):
 * a minimal boot stage 2 (no flash setup is needed in Renode: XIP is mapped directly) that sets VTOR to the
 * vector table at 0x10000100 and enters the program like the SDK's boot2 does, then the vector table and a
 * reset handler that copies .data, clears .bss and calls main. Interrupt handlers: define irqN_handler
 * (N = 0..31, e.g. irq0_handler for TIMER_IRQ_0) or isr_systick / isr_hardfault. */
    .syntax unified
    .cpu cortex-m0plus
    .thumb

    .section .boot2, "ax"
    .thumb_func
boot2:
    ldr r0, =0x10000100
    ldr r1, =0xe000ed08
    str r0, [r1]
    ldmia r0!, {r1, r2}
    msr msp, r1
    bx r2
    .ltorg
    .balign 256, 0

    .section .vectors, "ax"
    .word __stack_top
    .word reset_handler
    .word isr_nmi
    .word isr_hardfault
    .word isr_invalid, isr_invalid, isr_invalid, isr_invalid, isr_invalid, isr_invalid, isr_invalid
    .word isr_svcall
    .word isr_invalid, isr_invalid
    .word isr_pendsv
    .word isr_systick
    .irp n, 0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31
    .word irq\n\()_handler
    .endr

    .text
    .thumb_func
    .global reset_handler
reset_handler:
    ldr r0, =__data_load
    ldr r1, =__data_start
    ldr r2, =__data_end
1:  cmp r1, r2
    bhs 2f
    ldmia r0!, {r3}
    stmia r1!, {r3}
    b 1b
2:  ldr r1, =__bss_start
    ldr r2, =__bss_end
    movs r3, #0
3:  cmp r1, r2
    bhs 4f
    stmia r1!, {r3}
    b 3b
4:  bl main
5:  wfi
    b 5b

    .thumb_func
    .weak isr_nmi, isr_hardfault, isr_invalid, isr_svcall, isr_pendsv, isr_systick
isr_nmi:
isr_hardfault:
isr_invalid:
isr_svcall:
isr_pendsv:
isr_systick:
    .irp n, 0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31
    .weak irq\n\()_handler
irq\n\()_handler:
    .endr
    .thumb_func
default_handler:
    bkpt #0
    b default_handler
