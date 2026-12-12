; SCI: the DSP prints "OK" polling TDRE, then its receive interrupt echoes each received character plus one.
; run: 0.001
; check-text: sci Transmitted = OK
; monitor: sci WriteChar 0x41
; monitor: sci WriteChar 0x48
; run: 0.002
; check-text: sci Transmitted = OKBI
; expect: x:$30=$000002                        characters received
; expect: x:$31=$000048                        the last one

        org     p:$0
        jmp     start
        org     p:$50
        jsr     rx_isr                  ; SCI receive data

        org     p:$100
start
        move    #0,r6
        movep   #$000040,x:$fffffe      ; IPR-P: SCI at IPL 0 (SCL = 01)
        movep   #$000035,x:$ffff9b      ; SCCR: CD = 53 (about 28.9 kbaud at 100 MHz)
        movep   #$000b02,x:$ffff9c      ; SCR: WDS = 010 (8-bit async), RE, TE, RIE
        move    #'O',x0
        jsr     putc
        move    #'K',x0
        jsr     putc
        andi    #$fc,mr
loop    wait
        jmp     loop

putc    jclr    #1,x:$ffff93,putc       ; wait for TDRE
        movep   x0,x:$ffff95            ; STXL
        rts

rx_isr  movep   x:$ffff98,x1            ; SRXL
        move    x1,x:$31
        move    x1,a
        add     #1,a
        movep   a1,x:$ffff95
        move    (r6)+
        move    r6,x:$30
        rti
