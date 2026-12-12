; DSP56362 platform: ESAI in network mode (2 slots of 32 bits, 24-bit words, internal clocks), transmitters 0 and 1
; fed by the transmit interrupt, receiver 0 read by the receive interrupt; the timer at its DSP56362 vectors
; (compare 0 at VBA + $54); an HDI08 host command.
; platform: dsp56362
; monitor: esai QueueSample 0xabcdef
; monitor: esai QueueSample 0x123456
; run: 0.00002
; check: esai GetTransmitted 6 0 = $000005
; check: esai GetTransmitted 6 1 = $800005
; monitor: hdi08 HostWrite 1 0xc0
; run: 0.00002
; check: hdi08 HostRead 1 = $40
; expect: x:$300=$abcdef
; expect: x:$301=$123456
; expect: x:$302=$000000
; expect: x:$10=$000007         timer 0 compare interrupts in 40 us (one per 5 us, the first after 5 us + 1 count)
; expect: x:$11=$000001         host commands

        org     p:$0
        jmp     start
        org     p:$30
        jsr     rx_isr                  ; ESAI receive data
        org     p:$38
        jsr     tx_isr                  ; ESAI transmit data
        org     p:$54
        jsr     t0_isr                  ; timer 0 compare
        org     p:$80
        move    (r7)+                   ; host command HV = $40
        nop

        org     p:$100
start
        move    #0,r4
        move    #0,r7
        move    #$300,r3
        clr     a
        move    a1,x:$10
        movep   #$000111,x:$fffffe      ; IPR-P: ESAI, HDI08 and timer at IPL 0
        movep   #$000300,x:$ffffb6      ; TCCR: TDC = 1 (2 slots), TPSR, TPM = 0
        movep   #$000300,x:$ffffb8      ; RCCR: the same
        movep   #$407d03,x:$ffffb5      ; TCR: TIE, TSWS = 11111 (32/24), TMOD = 01, TE1, TE0
        movep   #$407d01,x:$ffffb7      ; RCR: RIE, RSWS = 11111, RMOD = 01, RE0
        movep   #0,x:$ffff8e            ; TLR0
        movep   #249,x:$ffff8d          ; TCPR0: 250 counts of 50 MHz
        movep   #$000205,x:$ffff8f      ; TCSR0: TRM, TCIE, TE
        movep   #$000040,x:$ffffc4      ; HPCR: HEN
        movep   #$000004,x:$ffffc2      ; HCR: HCIE
        andi    #$fc,mr
loop    wait
        move    r7,x:$11
        jmp     loop

tx_isr  movep   r4,x:$ffffa0            ; TX0
        move    r4,a
        or      #$800000,a
        movep   a1,x:$ffffa1            ; TX1
        move    (r4)+
        rti
rx_isr  movep   x:$ffffa8,x0            ; RX0
        move    x0,x:(r3)+
        rti
t0_isr  move    x:$10,r1
        move    (r1)+
        move    r1,x:$10
        rti
