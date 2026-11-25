; DO loops (nested one level), REPEAT, table reads and PSV reads.
    .text
    .global __reset
__reset:
    mov #0x0C00, w15
    mov #0x0FF0, w0
    mov w0, SPLIM
    mov #0x0900, w1
    clr w2
    do #9, outer_end
    inc w2, w2
    do #4, inner_end
    add w2, #3, w3
inner_end:
    mov w3, [w1++]
outer_end:
    nop
    mov #5, w4
    do w4, l2
    sl w2, w2
l2: nop
    mov #tblpage(table), w0
    mov w0, TBLPAG
    mov #tbloffset(table), w5
    mov #0x0980, w6
    repeat #7
    tblrdl [w5++], [w6++]
    mov #tbloffset(table), w5
    tblrdh [w5], w7
    tblrdh.b [w5++], w8
    tblrdl.b [w5++], w9
    tblrdl.b [w5], w10
    mov #psvpage(ptab), w0
    mov w0, PSVPAG
    bset CORCON, #2
    mov #psvoffset(ptab), w5
    mov [w5++], w11
    mov.b [w5++], w12
    mov.b [w5++], w13
    mov [w5], w0
    mov #0x09C0, w6
    mov #3, w7
    repeat w7
    mov [w5++], [w6++]
done:
    bra done
    .section .const_tab, code
table:
    .pword 0x123456, 0xABCDEF, 0x000001, 0xFEDCBA, 0x55AA55, 0x00FFFF, 0x808080, 0x7F7F7F
    .section .const, psv
ptab:
    .word 0x1111, 0x2233, 0x4455, 0x6677, 0x8899, 0xAABB, 0xCCDD, 0xEEFF
