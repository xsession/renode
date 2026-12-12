; DSP56300 core checks on the DSP56303 platform: data ALU, loops, address modes, stack, bit operations, TRAP and
; illegal instruction interrupts. Each check stores a result in X:$100-$10F.
; run: 0.0001
; expect: x:$100=$300000   MPY + MAC: 0.5 x 0.5 + 0.5 x 0.25
; expect: x:$101=$00000a   DO #10: sum of 1 ten times
; expect: x:$102=$00000f   REP #5: 5 x 3
; expect: x:$103=$001010   ASL #4,A,B
; expect: x:$104=$000202   modulo 4 addressing, six (R0)+
; expect: x:$105=$0000c0   bit-reverse addressing, three (R1)+N1 with N1 = $80
; expect: x:$106=$5a5a5a   nested subroutines
; expect: x:$107=$000000   SP back to 0 after them
; expect: x:$108=$111111   TRAP: long interrupt at VBA + $08
; expect: x:$109=$222222   ILLEGAL: long interrupt at VBA + $04
; expect: x:$10a=$800000   BSET/BCLR/BTST on X memory
; expect: x:$10b=$400000   24 x DIV: 0.25 / 0.5
; expect: x:$10c=$000000   SP after the interrupts
; expect: x:$1ff=$c0ffee   reached the end

        org     p:$0
        jmp     start
        org     p:$4
        jsr     illegal_isr             ; illegal instruction
        org     p:$8
        jsr     trap_isr                ; TRAP

        org     p:$40
start
        move    #$400000,x0             ; MPY/MAC
        move    #$200000,y0
        mpy     x0,x0,a
        mac     y0,x0,a
        move    a1,x:$100

        clr     b                       ; DO
        move    #1,x0
        do      #10,sum_end
        add     x0,b
sum_end
        move    b1,x:$101

        clr     a                       ; REP
        move    #3,x1
        rep     #5
        add     x1,a
        move    a1,x:$102

        move    #$101,a                 ; ASL #n
        asl     #4,a,b
        move    b1,x:$103

        move    #$200,r0                ; modulo addressing
        movec   #3,m0
        rep     #6
        move    (r0)+
        move    r0,x:$104

        move    #0,r1                   ; bit-reverse addressing
        movec   #0,m1
        move    #$80,n1
        move    (r1)+n1
        move    (r1)+n1
        move    (r1)+n1
        move    r1,x:$105
        movec   #$ffffff,m1
        movec   #$ffffff,m0

        jsr     sub1                    ; stack
        movec   sp,x:$107

        trap
        illegal
        movec   sp,x:$10c

        clr     a                       ; bit operations
        move    a1,x:$10a
        bset    #3,x:$10a
        bset    #23,x:$10a
        bclr    #3,x:$10a
        btst    #23,x:$10a
        jcs     bits_ok
        move    #$bad,x0
        move    x0,x:$10a
bits_ok

        move    #$200000,a              ; division
        move    #$400000,x0
        andi    #$fe,ccr
        rep     #24
        div     x0,a
        move    a0,x:$10b

        move    #$c0ffee,x0
        move    x0,x:$1ff
done    jmp     done

sub1    jsr     sub2
        rts
sub2    move    #$5a5a5a,x0
        move    x0,x:$106
        rts

trap_isr
        move    #$111111,x1
        move    x1,x:$108
        rti
illegal_isr
        move    #$222222,x1
        move    x1,x:$109
        rti
