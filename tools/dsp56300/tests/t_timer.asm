; DSP56303 triple timer and interrupt controller: timer 0 compare as a long interrupt (JSR at its vector) every 100
; counts of CLK/2 (50 MHz), timer 1 compare as a fast interrupt (two words at its vector) every 250 counts; the main
; program sleeps in WAIT. After 1 ms: 500 and 200 periods, the first of each including the load count.
; run: 0.001
; expect: x:$10=$0001f3    timer 0 interrupts (long)
; expect: x:$11=$0000c7    timer 1 interrupts (fast, R5 counts)
; expect: x:$12=$000000    the fast interrupt left SR's mask at 0

        org     p:$0
        jmp     start
        org     p:$24
        jsr     t0_isr                  ; timer 0 compare: long interrupt
        org     p:$28
        move    (r5)+                   ; timer 1 compare: fast interrupt
        nop

        org     p:$100
start
        move    #0,r5
        clr     a
        move    a1,x:$10
        movep   #$000100,x:$fffffe      ; IPR-P: timers at IPL 0
        movep   #0,x:$ffff8e            ; TLR0
        movep   #99,x:$ffff8d           ; TCPR0
        movep   #$000205,x:$ffff8f      ; TCSR0: TRM, TCIE, TE
        movep   #0,x:$ffff8a            ; TLR1
        movep   #249,x:$ffff89          ; TCPR1
        movep   #$000205,x:$ffff8b      ; TCSR1
        andi    #$fc,mr                 ; unmask
loop    wait
        move    r5,x:$11
        movec   sr,x0
        move    #$000300,a
        and     x0,a
        move    a1,x:$12
        jmp     loop

t0_isr  move    x:$10,r1
        move    (r1)+
        move    r1,x:$10
        rti
