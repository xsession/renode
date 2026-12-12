; ESSI0 in network mode, two 24-bit slots per frame on the internal clock (PM = 0, PSR set: Fcore / 4 / 24 words a
; second). The transmit interrupt writes a counter to TX0 every slot; the receive interrupt stores RX in X:$300...
; slot (the first slot sends TX0 before any interrupt wrote it, so the sequence is 0, 0, 1, 2...).
; monitor: essi0 QueueSample 0x111111
; monitor: essi0 QueueSample 0x222222
; monitor: essi0 QueueSample 0x333333
; run: 0.00002
; check: essi0 GetTransmitted 1 = $000000
; check: essi0 GetTransmitted 6 = $000005
; expect: x:$300=$111111
; expect: x:$301=$222222
; expect: x:$302=$333333
; expect: x:$303=$000000

        org     p:$0
        jmp     start
        org     p:$30
        jsr     rx_isr                  ; ESSI0 receive data
        org     p:$36
        jsr     tx_isr                  ; ESSI0 transmit data

        org     p:$100
start
        move    #0,r4
        move    #$300,r3
        movep   #$000004,x:$fffffe      ; IPR-P: ESSI0 at IPL 0 (S0L = 01)
        movep   #$181800,x:$ffffb5      ; CRA: WL = 011 (24 bits), DC = 1 (2 slots), PSR, PM = 0
        movep   #$0f2000,x:$ffffb6      ; CRB: RIE, TIE, RE, TE0, MOD (network)
        andi    #$fc,mr
loop    wait
        jmp     loop

tx_isr  movep   r4,x:$ffffbc            ; TX0
        move    (r4)+
        rti
rx_isr  movep   x:$ffffb8,x0            ; RX
        move    x0,x:(r3)+
        rti
