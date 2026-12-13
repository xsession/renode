"""
C28x FPU32 instructions (SPRUHS1C chapter 1), appended to c28x_isa.E.

Register fields: A..F are RaH..RfH (3 bits). L is mem32/mem16 (loc field), I a 16-bit
immediate (upper half of a float, or a raw half for MOVXI), K a condition.
Parallel instructions print as 'OP1 ... ||OP2 ...' like dis2000.

The FPU registers are also reachable by the 0xBD/0xBF moves (VMOV32 *(0:addr), loc32 and
VMOV32 loc32, *(0:addr)) with addr 0x0F12 + 4n (RnH); dis2000 prints those as
MOV32 RnH, loc32 / MOV32 loc32, RnH. They decode as the base VMOV32 forms and the
executor routes the special addresses to the register file.
"""
from c28x_isa import e

W2M = '---- -AAA LLLL LLLL'
W2R = '---- ---- --BB BAAA'

# special forms of the 0xBD / 0xBF moves (more specific than the generic ones)
for n in range(8):
    for k in range(4):
        addr = 0x0F10 + 4 * n + k
        name = ('R%dL' if k == 0 else 'R%dH') % n
        bits = ' '.join(format(addr, '016b')[i:i + 4] for i in range(0, 16, 4))
        if k == 0:
            continue    # RnL: FPU64 only
        e('1011 1101 LLLL LLLL | ' + bits, 'MOV32 %s, {L:l32}' % name, 'VMOV32_ABS_L32')
        e('1011 1111 LLLL LLLL | ' + bits, 'MOV32 {L:l32}, %s' % name, 'VMOV32_L32_ABS')

e('1110 0110 1001 0101 | 0000 0000 00BB BAAA', 'ABSF32 {A:rh}, {B:rh}', 'ABSF32')
e('1110 1000 10II IIII | IIII IIII IIBB BAAA', 'ADDF32 {A:rh}, #{I:x}, {B:rh}', 'ADDF32_I')
e('1110 0111 0001 0000 | ---- ---C CCBB BAAA', 'ADDF32 {A:rh}, {B:rh}, {C:rh}', 'ADDF32')
e('1110 0000 0001 FFFE | EEDD DAAA LLLL LLLL',
  'ADDF32 {D:rh}, {E:rh}, {F:rh} ||MOV32 {L:l32}, {A:rh}', 'ADDF32_ST')
e('1110 0011 0001 FFFE | EEDD DAAA LLLL LLLL',
  'ADDF32 {D:rh}, {E:rh}, {F:rh} ||MOV32 {A:rh}, {L:l32}', 'ADDF32_LD')
e('1110 0110 1001 0100 | 0000 0000 00BB BAAA', 'CMPF32 {A:rh}, {B:rh}', 'CMPF32')
e('1110 1000 0001 0III | IIII IIII IIII IAAA', 'CMPF32 {A:rh}, #{I:x}', 'CMPF32_I')
e('1110 0101 1010 0AAA', 'CMPF32 {A:rh}, #0.0', 'CMPF32_0')
e('1110 0110 1001 0011 | -000 0000 00BB BAAA', 'EINVF32 {A:rh}, {B:rh}', 'EINVF32')
e('1110 0110 1001 0010 | -000 0000 00BB BAAA', 'EISQRTF32 {A:rh}, {B:rh}', 'EISQRTF32')
e('1110 0110 1000 1100 | -000 0000 00BB BAAA', 'F32TOI16 {A:rh}, {B:rh}', 'F32TOI16')
e('1110 0110 1000 1100 | 1000 0000 00BB BAAA', 'F32TOI16R {A:rh}, {B:rh}', 'F32TOI16R')
e('1110 0110 1000 1000 | 0000 0000 00BB BAAA', 'F32TOI32 {A:rh}, {B:rh}', 'F32TOI32')
e('1110 0110 1000 1110 | -000 0000 00BB BAAA', 'F32TOUI16 {A:rh}, {B:rh}', 'F32TOUI16')
e('1110 0110 1000 1110 | 1000 0000 00BB BAAA', 'F32TOUI16R {A:rh}, {B:rh}', 'F32TOUI16R')
e('1110 0110 1000 1010 | 0000 0000 00BB BAAA', 'F32TOUI32 {A:rh}, {B:rh}', 'F32TOUI32')
e('1110 0110 1111 0001 | -000 0000 00BB BAAA', 'FRACF32 {A:rh}, {B:rh}', 'FRACF32')
e('1110 0110 1000 1101 | 0000 0000 00BB BAAA', 'I16TOF32 {A:rh}, {B:rh}', 'I16TOF32')
e('1110 0010 1100 1000 | 0000 0AAA LLLL LLLL', 'I16TOF32 {A:rh}, {L:l16}', 'I16TOF32_M')
e('1110 0010 1000 1000 | 0000 0AAA LLLL LLLL', 'I32TOF32 {A:rh}, {L:l32}', 'I32TOF32_M')
e('1110 0110 1000 1001 | 0000 0000 00BB BAAA', 'I32TOF32 {A:rh}, {B:rh}', 'I32TOF32')
e('1110 0011 0011 FFFE | EEDD DAAA LLLL LLLL',
  'MACF32 R3H, R2H, {D:rh}, {E:rh}, {F:rh} ||MOV32 {A:rh}, {L:l32}', 'MACF32_R3_LD')
e('1110 0010 0101 0000 | --BB BAAA LLLL LLLL', 'MACF32 {A:rh}, {B:rh}, {L:l32}, *XAR7++', 'MACF32_XAR7')
e('1110 0011 1100 FFFE | EEDD DAAA LLLL LLLL',
  'MACF32 R7H, R6H, {D:rh}, {E:rh}, {F:rh} ||MOV32 {A:rh}, {L:l32}', 'MACF32_R7_LD')
e('1110 0110 1001 0110 | 0000 0000 00BB BAAA', 'MAXF32 {A:rh}, {B:rh}', 'MAXF32')
e('1110 1000 0010 0III | IIII IIII IIII IAAA', 'MAXF32 {A:rh}, #{I:x}', 'MAXF32_I')
e('1110 0110 1001 1100 | ---- DDDC CCBB BAAA', 'MAXF32 {A:rh}, {B:rh} ||MOV32 {C:rh}, {D:rh}', 'MAXF32_MOV')
e('1110 0110 1001 0111 | 0000 0000 00BB BAAA', 'MINF32 {A:rh}, {B:rh}', 'MINF32')
e('1110 1000 0011 0III | IIII IIII IIII IAAA', 'MINF32 {A:rh}, #{I:x}', 'MINF32_I')
e('1110 0110 1001 1101 | ---- DDDC CCBB BAAA', 'MINF32 {A:rh}, {B:rh} ||MOV32 {C:rh}, {D:rh}', 'MINF32_MOV')
e('1110 0010 0001 0011 | 0000 0AAA LLLL LLLL', 'MOV16 {L:l16}, {A:rh}', 'MOV16_M_R')
e('1110 0010 0000 0011 | ---- -AAA LLLL LLLL', 'MOV32 {L:l32}, {A:rh}', 'MOV32_M_R')
e('1110 0010 0000 0000 | ---- ---- LLLL LLLL', 'MOV32 {L:l32}, STF', 'MOV32_M_STF')
e('1110 0010 1010 KKKK | ---- -AAA LLLL LLLL', 'MOV32 {A:rh}, {L:l16}, {K:fcond}', 'MOV32_R_M_COND')
e('1110 0110 1100 KKKK | ---- ---- --BB BAAA', 'MOV32 {A:rh}, {B:rh}, {K:fcond}', 'MOV32_R_R_COND')
e('1110 0010 1000 0000 | 0000 0000 LLLL LLLL', 'MOV32 STF, {L:l32}', 'MOV32_STF_M')
e('1110 0010 0010 0011 | ---- -AAA LLLL LLLL', 'MOVD32 {A:rh}, {L:l32}', 'MOVD32')
e('1110 1000 0000 0III | IIII IIII IIII IAAA', 'MOVIZ {A:r}, #{I:x}', 'MOVIZ')
e('1110 1000 0000 1III | IIII IIII IIII IAAA', 'MOVXI {A:rh}, #{I:x}', 'MOVXI')
e('1110 0111 0000 0000 | ---- ---C CCBB BAAA', 'MPYF32 {A:rh}, {B:rh}, {C:rh}', 'MPYF32')
e('1110 1000 01II IIII | IIII IIII IIBB BAAA', 'MPYF32 {A:rh}, #{I:x}, {B:rh}', 'MPYF32_I')
e('1110 0111 0100 00FF | FEEE DDDC CCBB BAAA',
  'MPYF32 {A:rh}, {B:rh}, {C:rh} ||ADDF32 {D:rh}, {E:rh}, {F:rh}', 'MPYF32_ADDF32')
e('1110 0111 0101 00FF | FEEE DDDC CCBB BAAA',
  'MPYF32 {A:rh}, {B:rh}, {C:rh} ||SUBF32 {D:rh}, {E:rh}, {F:rh}', 'MPYF32_SUBF32')
e('1110 0011 0000 FFFE | EEDD DAAA LLLL LLLL',
  'MPYF32 {D:rh}, {E:rh}, {F:rh} ||MOV32 {A:rh}, {L:l32}', 'MPYF32_LD')
e('1110 0000 0000 FFFE | EEDD DAAA LLLL LLLL',
  'MPYF32 {D:rh}, {E:rh}, {F:rh} ||MOV32 {L:l32}, {A:rh}', 'MPYF32_ST')
e('1110 0110 1010 KKKK | ---- ---- --BB BAAA', 'NEGF32 {A:rh}, {B:rh}, {K:fcond}', 'NEGF32')
e('1110 0101 0110 0010', 'RESTORE', 'RESTORE')
e('1110 0110 01FF FFFF | FFFF FVVV VVVV VVVV', 'SAVE {F:flags}', 'SAVE')
e('1110 0110 00FF FFFF | FFFF FVVV VVVV VVVV', 'SETFLG {F:flags}', 'SETFLG')
e('1110 0111 0010 0000 | ---- ---C CCBB BAAA', 'SUBF32 {A:rh}, {B:rh}, {C:rh}', 'SUBF32')
e('1110 1000 11II IIII | IIII IIII IIBB BAAA', 'SUBF32 {A:rh}, #{I:x}, {B:rh}', 'SUBF32_I')
e('1110 0011 0010 FFFE | EEDD DAAA LLLL LLLL',
  'SUBF32 {D:rh}, {E:rh}, {F:rh} ||MOV32 {A:rh}, {L:l32}', 'SUBF32_LD')
e('1110 0000 0010 FFFE | EEDD DAAA LLLL LLLL',
  'SUBF32 {D:rh}, {E:rh}, {F:rh} ||MOV32 {L:l32}, {A:rh}', 'SUBF32_ST')
e('1110 0110 1110 KKKK | ---- ---- --BB BAAA', 'SWAPF {A:r}, {B:r}, {K:fcond}', 'SWAPF')
e('1110 0101 1000 KKKK', 'TESTTF {K:fcond}', 'TESTTF')
e('1110 0010 1100 0100 | 0000 0AAA LLLL LLLL', 'UI16TOF32 {A:rh}, {L:l16}', 'UI16TOF32_M')
e('1110 0110 1000 1111 | 0000 0000 00BB BAAA', 'UI16TOF32 {A:rh}, {B:rh}', 'UI16TOF32')
e('1110 0010 1000 0100 | 0000 0AAA LLLL LLLL', 'UI32TOF32 {A:rh}, {L:l32}', 'UI32TOF32_M')
e('1110 0110 1000 1011 | 0000 0000 00BB BAAA', 'UI32TOF32 {A:rh}, {B:rh}', 'UI32TOF32')
e('1110 0101 1001 0AAA', 'ZERO {A:r}', 'ZERO')
e('1110 0101 0110 0011', 'ZEROA', 'ZEROA')

# Trigonometric math unit (TMU type 0: F28004x, F2837xD and later), part of the FPU table
e('1110 0010 0111 0000 | 0000 0000 00BB BAAA', 'MPY2PIF32 {A:rh}, {B:rh}', 'MPY2PIF32')
e('1110 0010 0111 0001 | 0000 0000 00BB BAAA', 'DIV2PIF32 {A:rh}, {B:rh}', 'DIV2PIF32')
e('1110 0010 0111 0100 | 0000 000C CCBB BAAA', 'DIVF32 {A:rh}, {B:rh}, {C:rh}', 'DIVF32')
e('1110 0010 0111 0111 | 0000 0000 00BB BAAA', 'SQRTF32 {A:rh}, {B:rh}', 'SQRTF32')
e('1110 0010 0111 1000 | 0000 0000 00BB BAAA', 'SINPUF32 {A:rh}, {B:rh}', 'SINPUF32')
e('1110 0010 0111 1001 | 0000 0000 00BB BAAA', 'COSPUF32 {A:rh}, {B:rh}', 'COSPUF32')
e('1110 0010 0111 1010 | 0000 0000 00BB BAAA', 'ATANPUF32 {A:rh}, {B:rh}', 'ATANPUF32')
e('1110 0010 0111 1100 | 0000 DDDC CCBB BAAA', 'QUADF32 {A:rh}, {B:rh}, {C:rh}, {D:rh}', 'QUADF32')
