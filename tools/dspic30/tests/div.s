; DIV.SW/UW/SD/UD flag and result survey: many operand pairs, results stored to RAM.
    .text
    .global __reset
__reset:
    mov #0x900, w15
    mov #0xA00, w14
    mov #0x1234, w8
    mov #37, w9
loop:
    ; next pseudo-random operands: w8 = w8*25173+13849, divisor from w8>>?
    mov #25173, w2
    mul.uu w8, w2, w2
    mov #13849, w3
    add w2, w3, w8
    lsr w8, #7, w9
    btsc w8, #3
    neg w9, w9
    cp0 w9
    bra nz, 1f
    mov #3, w9
1:  mov w8, w0
    repeat #17
    div.sw w0, w9
    mov w8, w0
    repeat #17
    div.uw w0, w9
    mov w8, w0
    mov w9, w1
    repeat #17
    div.sd w0, w9
    mov w8, w0
    mov #0x12, w1
    repeat #17
    div.ud w0, w9
    bra loop
