/* RL78 core tests: start-up. Copies .data from flash (through ES = 0), clears .bss, runs main, then puts main's
 * value (GCC's r8, 0xFFEF0) in A and halts. */
    .section .vec,"a"
    .short _start
    .text
    .global _start
_start:
    movw sp, #0xfe20
    mov es, #0
    movw de, #%lo16(__data_load)
    movw hl, #%lo16(__data_start)
1:  movw ax, hl
    cmpw ax, #%lo16(__data_end)
    bz $2f
    mov a, es:[de]
    mov [hl], a
    incw de
    incw hl
    br $1b
2:  movw hl, #%lo16(__bss_start)
3:  movw ax, hl
    cmpw ax, #%lo16(__bss_end)
    bz $4f
    clrb a
    mov [hl], a
    incw hl
    br $3b
4:  call !!_main
    mov a, !0xffef0
    halt
