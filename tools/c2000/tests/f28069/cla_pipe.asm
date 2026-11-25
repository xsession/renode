; CLA task 2: pipeline effects. Results in cla_out.pipe[]:
;  0  branch uses the flags of the instruction four slots back (taken: GT from I1) -> 2.0
;  1  delay slot after a taken branch executed -> 3.0
;  2  MAR0 load: the next instruction still uses the old MAR0 -> src[1] (22.0)
;  3  four instructions later the new MAR0 is used -> src[0] (11.0)
;  4  read right after a write sees the old value -> 0.0
;  5  read four instructions after the write sees the new value -> 5.0
;  6  call/return through RPC -> 7.0
;  7  RNDF32 = 0: 1.0 + 0.75 ulp truncates -> 0x3F800000
;  8  RNDF32 = 1: rounds to nearest -> 0x3F800001
;  9  MCMP32 flags of the wrapped difference (NF of 0x80000000 - 1 = 0x7FFFFFFF: 0) -> 0
        .cdecls C, LIST, "cla_shared.h"
        .sect "Cla1Prog"
        .global Cla1Task2
; cla_out word offsets: f[] 0, i[] 16, ticks 32, pipe[] 36, x 60; cla_in: src[] 26
Cla1Task2:
        ; ---- branch flag timing and delay slots
        MMOVIZ  MR0, #0.0
        MMOVIZ  MR1, #1.0
        MMOVIZ  MR2, #99.0
        MMOVIZ  MR3, #99.0
        MCMPF32 MR1, MR0                ; I1: 1.0 vs 0.0 -> GT
        MCMPF32 MR0, MR1                ; I2: LT, too late for the branch
        MNOP                            ; I3
        MNOP                            ; I4
        MBCNDD  skip1, GT
        MMOVIZ  MR2, #2.0               ; I5 always
        MMOVIZ  MR3, #3.0               ; I6 always
        MNOP                            ; I7 always
        MMOVIZ  MR2, #98.0              ; skipped when taken
        MMOVIZ  MR3, #98.0
skip1:
        MMOV32  @cla_out+36, MR2        ; pipe[0]
        MMOV32  @cla_out+38, MR3        ; pipe[1]
        ; ---- MAR0 load latency
        MMOVI16 MAR0, #cla_in+28        ; &src[1]
        MNOP
        MNOP
        MNOP
        MMOVI16 MAR0, #cla_in+26        ; &src[0]
        MMOV32  MR0, *MAR0              ; old MAR0 -> src[1]
        MNOP
        MNOP
        MMOV32  MR1, *MAR0              ; new MAR0 -> src[0]
        MMOV32  @cla_out+40, MR0        ; pipe[2]
        MMOV32  @cla_out+42, MR1        ; pipe[3]
        ; ---- write followed by read
        MMOVIZ  MR0, #0.0
        MMOV32  @cla_out+60, MR0        ; x = 0
        MNOP
        MNOP
        MNOP
        MMOVIZ  MR1, #5.0
        MMOV32  @cla_out+60, MR1        ; x = 5.0
        MMOV32  MR2, @cla_out+60        ; reads before the write lands -> 0.0
        MNOP
        MNOP
        MMOV32  MR3, @cla_out+60        ; -> 5.0
        MMOV32  @cla_out+44, MR2        ; pipe[4]
        MMOV32  @cla_out+46, MR3        ; pipe[5]
        ; ---- call and return
        MMOVIZ  MR0, #1.0
        MNOP
        MNOP
        MNOP
        MCCNDD  sub7, UNC
        MNOP
        MNOP
        MNOP
        MMOV32  @cla_out+48, MR0        ; pipe[6]
        ; ---- rounding modes
        MMOVIZ  MR0, #1.0
        MMOVIZ  MR1, #0x33C0            ; 0.75 ulp of 1.0
        MSETFLG RNDF32=0
        MADDF32 MR2, MR0, MR1
        MSETFLG RNDF32=1
        MADDF32 MR3, MR0, MR1
        MMOV32  @cla_out+50, MR2        ; pipe[7]
        MMOV32  @cla_out+52, MR3        ; pipe[8]
        ; ---- MCMP32 on the wrapped difference
        MMOVIZ  MR0, #0x8000
        MMOVXI  MR0, #0x0000
        MMOVIZ  MR1, #0x0000
        MMOVXI  MR1, #0x0001
        MCMP32  MR0, MR1
        MMOVIZ  MR2, #0.0
        MMOVIZ  MR3, #1.0
        MNOP
        MMOV32  MR2, MR3, LT            ; taken only if NF
        MMOV32  @cla_out+54, MR2        ; pipe[9]
        ; ---- overflow -> LVF interrupt
        MMOVIZ  MR0, #0x7F00
        MMPYF32 MR0, MR0, MR0
        MNOP
        MNOP
        MNOP
        MSTOP
        MNOP
        MNOP
        MNOP
sub7:
        MMOVIZ  MR0, #7.0
        MNOP
        MNOP
        MNOP
        MRCNDD  UNC
        MNOP
        MNOP
        MNOP
