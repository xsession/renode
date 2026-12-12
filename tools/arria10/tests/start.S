/* Start-up for bare-metal tests on the Arria 10 HPS (CPU0, SVC mode, MMU and caches off).
   IRQs go to irq_handler(); everything else stops in a loop. */
    .section .vectors, "ax"
    .arm
    .global _start
vectors:
    b _start
    b .            /* undefined */
    b .            /* SVC */
    b .            /* prefetch abort */
    b .            /* data abort */
    b .
    b irq_entry
    b .            /* FIQ */

    .text
_start:
    mrc p15, 0, r0, c0, c0, 5      /* MPIDR: park every core but CPU0 */
    ands r0, r0, #3
    bne park
    ldr r0, =vectors
    mcr p15, 0, r0, c12, c0, 0     /* VBAR */
    mrc p15, 0, r0, c1, c0, 0
    bic r0, r0, #(1 << 13)         /* SCTLR.V = 0: vectors at VBAR */
    mcr p15, 0, r0, c1, c0, 0
    cps #0x12                      /* IRQ mode stack */
    ldr sp, =__irq_stack_top
    cps #0x13                      /* back to SVC */
    ldr sp, =__svc_stack_top
    ldr r0, =__bss_start
    ldr r1, =__bss_end
    mov r2, #0
1:  cmp r0, r1
    strlo r2, [r0], #4
    blo 1b
    bl main
park:
    wfi
    b park

irq_entry:
    sub lr, lr, #4
    push {r0-r3, r12, lr}
    bl irq_handler
    pop {r0-r3, r12, lr}
    movs pc, lr
