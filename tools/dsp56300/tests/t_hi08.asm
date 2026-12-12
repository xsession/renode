; HI08 host interface: the host (monitor commands) sends a word, the DSP's receive interrupt returns it plus one;
; then a host command with HV = $40 runs the fast interrupt at VBA + $80. Host flags go both ways.
; run: 0.00001
; check: hi08 HostRead 2 = $06             ISR: TXDE and TRDY
; monitor: hi08 HostWriteWord 0x123455
; run: 0.00001
; check: hi08 HostRead 2 = $0f             RXDF, TXDE, TRDY and HF2: the answer is waiting
; check: hi08 HostReadWord = $123456
; check: hi08 HostRead 2 = $0e             TXDE, TRDY and HF2 once the host has read it
; monitor: hi08 HostWrite 1 0xc0
; monitor: hi08 HostWrite 0 0x08
; run: 0.00001
; check: hi08 HostRead 1 = $40             HC cleared when the DSP took the command
; expect: x:$20=$000001                    receive interrupts
; expect: x:$21=$000001                    host commands
; expect: x:$22=$00000a                    HSR seen by the DSP: HTDE, and HF0 from the host

        org     p:$0
        jmp     start
        org     p:$60
        jsr     rx_isr                  ; host receive data full
        org     p:$80
        move    (r7)+                   ; host command HV = $40: fast interrupt
        nop

        org     p:$100
start
        move    #0,r6
        move    #0,r7
        movep   #$000001,x:$fffffe      ; IPR-P: HI08 at IPL 0
        movep   #$000040,x:$ffffc4      ; HPCR: HEN
        movep   #$000005,x:$ffffc2      ; HCR: HRIE, HCIE
        andi    #$fc,mr
loop    wait
        move    r6,x:$20
        move    r7,x:$21
        movep   x:$ffffc3,x0
        move    x0,x:$22
        jmp     loop

rx_isr  movep   x:$ffffc6,x0            ; HRX
        move    x0,a
        add     #1,a
        movep   a1,x:$ffffc7            ; HTX
        movep   #$00000d,x:$ffffc2      ; HCR: HF2 too
        move    (r6)+
        rti
