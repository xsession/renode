; dsPIC33E instruction-set additions (ISA3): DO/REPEAT
; with 15-bit counts, CALL.L
; and GOTO.L, MULW, MOVPAG, EDS paging (DSRPAG/DSWPAG) and PSV reads of
; program memory through DSRPAG >= 0x200. Results at 0x1800.
    .text
    .global __reset
__reset:
    mov #0x1100, w15
    mov #0x17F0, w0
    mov w0, SPLIM
    mov #0x1800, w1
    ; nested DO loops are not compared: sim30's dspic33epsuper loses the outer loop when an inner one
    ; ends (DS70157 2.19 specifies a four-level DO stack); tests/dspic33e/cpu33e.c checks them in Renode
    clr w2
    do #4, l2
    inc w2, w2
l2: nop
    mov w2, [w1++]                      ; 5
    ; DO and REPEAT with counts above 14 bits of the 33F
    clr w3
    repeat #17000
    inc w3, w3
    mov w3, [w1++]                      ; 17001 (0x4269)
    clr w4
    do #16999, l5
    inc w4, w4
l5: nop
    mov w4, [w1++]                      ; 17000 (0x4268)
    ; CP Wb, #lit8 is not compared: sim30's flags for it are wrong (Z = 0 for 200 - #200, no DC);
    ; tests/dspic33e/cpu33e.c checks it in Renode
    ; CPBEQ/CPBNE/CPBGT/CPBLT are not compared: sim30 branches one instruction past the target
    ; ((PC + 4) + 2 * Expr), against DS70157 ((PC + 2) + 2 * Expr, and the examples) and the
    ; assembler's offsets; tests/dspic33e/cpu33e.c checks them in Renode
    ; CALL.L / GOTO.L through W registers
    mov #tbloffset(sub1), w10
    mov #tblpage(sub1), w11
    call.l w10
    mov w12, [w1++]                     ; 0x1234
    mov #tbloffset(after_goto), w10
    mov #tblpage(after_goto), w11
    goto.l w10
    mov #0xDEAD, w12
after_goto:
    mov w12, [w1++]                     ; still 0x1234
    ; MULW (MUL to an accumulator is checked in Renode only: sim30 loads ACCA = 0xFF00000000)
    mov #0x1234, w6
    mov #0x0100, w7
    mulw.uu w6, w7, w8
    mov w8, [w1++]                      ; low word only: 0x3400
    ; MOVPAG and EDS: page 1 is the plain upper 32 KB
    movpag #1, DSWPAG
    movpag #1, DSRPAG
    mov #0x9000, w2
    mov #0x5AA5, w3
    mov w3, [w2]
    mov [w2], w4
    mov w4, [w1++]
    ; PSV through DSRPAG (page 0x200 + program address bits 22:15)
    movpag #psvpage(ptab), DSRPAG
    mov #psvoffset(ptab), w5
    mov [w5++], w6
    mov w6, [w1++]
    mov.b [w5++], w6
    mov w6, [w1++]
    mov.b [w5], w6
    mov w6, [w1++]
    movpag #1, DSRPAG
    ; MOVPAG Wn, TBLPAG, then a table read through the new page (sim30 reads the page registers
    ; themselves as their reset values, so they are not read back here)
    mov #tblpage(ptab), w0
    movpag w0, TBLPAG
    mov #tbloffset(ptab), w5
    tblrdl [w5], w6
    mov w6, [w1++]
done:
    bra done

sub1:
    mov #0x1234, w12
    return

    .section .const_psv, psv
ptab:
    .word 0xBEEF, 0x4321
