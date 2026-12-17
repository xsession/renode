#!/usr/bin/env python3
"""Interrupts on the chips whose controller or timer model came with their platform file: serial echo and timer ticks on
the MSP430F1xx/F4xx/F5529/FR2433, a timer through the AM3358's INTC, the GD32VF103's ECLIC and the PFIC of the
CH32V307 and CH32V203. Same environment as uart.py. Prints what it sees; the expected values are beside each case."""
import os, re, struct, subprocess as s, sys, tempfile
HERE = os.path.dirname(os.path.abspath(__file__)); R = os.path.dirname(os.path.dirname(HERE))
A = os.environ.get('ARM_GCC', 'arm-none-eabi-gcc'); V = os.environ.get('RISCV_GCC', 'riscv-none-elf-gcc')
RENODE = os.path.abspath(os.environ.get('RENODE_BIN', os.path.join(R, 'renode')))
WORK = tempfile.mkdtemp(prefix='chip-files-'); os.chdir(WORK)
failed = []
def expect(name, ok, seen):
    print(f"{'OK ' if ok else 'BAD'} {name}: {seen}")
    if not ok: failed.append(name)
def ren(cmds,t=120):
    o=s.run([RENODE,'--disable-xwt','--console','--hide-log','-e','; '.join(cmds)+'; quit'],cwd=R,capture_output=True,text=True,timeout=t).stdout
    return re.sub(r'\x1b\[[0-9;]*m','',o)
def msp(chip,uart,code,vec,rxbuf,txbuf,setup,rxirq,tbase,tirq,ram,iv=None):
    w=[0x4031,ram+0x400]
    for op,v,a in setup: w+=[{'movb':0x40F2,'bisb':0xD0F2,'mov':0x40B2}[op],v,a]
    w+=[0x40B2,1000,tbase+0x12, 0x40B2,0x10,tbase+2, 0x40B2,0x210,tbase, 0xD232, 0x3FFF]
    echo=code+2*len(w); w+=([0x4292,iv,ram+0x102] if iv else [])+[0x42D2,rxbuf,txbuf,0x1300]
    tick=code+2*len(w); w+=[0x5392,ram+0x100,0x1300]
    f=f'{WORK}/{chip}.bin'; open(f,'wb').write(struct.pack(f'<{len(w)}H',*w))
    out=f'{WORK}/{chip}.txt'
    if os.path.exists(out): os.remove(out)
    v=lambda n,a:f'sysbus WriteWord 0x{0xFFFE-2*n:x} 0x{a:x}'
    o=ren(['mach create',f'machine LoadPlatformDescription @platforms/cpus/ti/{chip}.repl',f'sysbus LoadBinary @{f} 0x{code:x}',f'sysbus WriteWord 0x{ram+0x100:x} 0',v(0,code),v(rxirq,echo),v(tirq,tick),f'cpu PC 0x{code:x}',f'{uart} CreateFileBackend @{out} true','emulation RunFor "0.01"',f'{uart} WriteChar 0x41','emulation RunFor "0.01"',f'{uart} WriteChar 0x42','emulation RunFor "0.03"',f'sysbus ReadWord 0x{ram+0x100:x}','cpu PC'])
    got=open(out,'rb').read() if os.path.exists(out) else None
    seen=re.findall(r'^0x\w+',o,re.M); ticks=int(seen[0],16) if seen else 0
    expect(f'{chip} {uart}', got == b'AB' and 50 <= ticks <= 54, (got, ticks))
for c in('msp430f149','msp430f169','msp430f449'):
    msp(c,'usart0',0x1100,0,0x76,0x77,[('bisb',0xC0,4),('movb',0x10,0x70),('bisb',0x40,0)],6,0x160,9,0x200)
    msp(c,'usart1',0x1100,0,0x7E,0x7F,[('bisb',0x30,5),('movb',0x10,0x78),('bisb',0x10,1)],12,0x180,2,0x200)
msp('msp430f5529','usci_a0',0x4400,0,0x5CC,0x5CE,[('movb',0x80,0x5C1),('movb',0,0x5C1),('movb',1,0x5DC)],7,0x340,10,0x2400,0x5DE)
msp('msp430f5529','usci_a1',0x4400,0,0x60C,0x60E,[('movb',0,0x601),('movb',1,0x61C)],17,0x380,14,0x2400,0x61E)
msp('msp430fr2433','usart_a0',0xC400,0,0x50C,0x50E,[('mov',0x80,0x500),('mov',1,0x51A)],13,0x380,3,0x2000,0x51E)
def asm(name,cc,flags,at,src,repl,after,reads,low,high):
    open(name+'.s','w').write(src); e=os.path.abspath(name+'.elf')
    r=s.run([cc,*flags.split(),'-nostdlib','-nostartfiles',f'-Wl,-Ttext=0x{at:x}','-Wl,-e,_start',name+'.s','-o',e],capture_output=True,text=True)
    if 'error' in r.stderr.lower(): print(r.stderr); return
    o=ren(['mach create',f'machine LoadPlatformDescription @platforms/cpus/{repl}.repl',f'sysbus LoadELF @{e}',*after,'emulation RunFor "0.1"',*reads])
    seen=[x for x in o.splitlines() if x.startswith('0x')][-len(reads):]
    expect(name, bool(seen) and low <= int(seen[0],16) <= high, seen or o[-600:])
asm('am335',A,'-march=armv7-a -marm',0x80000000,'''
.globl _start
_start: ldr sp,=0x80100000
 cps #0x12
 ldr sp,=0x80110000
 cps #0x13
 ldr r0,=vectors
 mcr p15,0,r0,c12,c0,0
 ldr r0,=0x48200000
 mov r1,#(1<<4)
 str r1,[r0,#0xC8]      @ unmask 68
 ldr r0,=0x48040000
 ldr r1,=0xFFFF0000     @ 2.7 ms
 str r1,[r0,#0x40]
 str r1,[r0,#0x3c]
 mov r1,#2
 str r1,[r0,#0x2c]
 mov r1,#3
 str r1,[r0,#0x38]
 cpsie i
1: b 1b
.align 5
vectors: b . 
 b .
 b .
 b .
 b .
 b .
 b irq
 b .
irq: push {r0-r2}
 ldr r0,=0x48200000
 ldr r1,[r0,#0x40]
 ldr r2,=0x80200000
 str r1,[r2,#4]
 ldr r1,[r2]
 add r1,r1,#1
 str r1,[r2]
 ldr r2,=0x48040000
 mov r1,#2
 str r1,[r2,#0x28]
 mov r1,#1
 str r1,[r0,#0x48]
 pop {r0-r2}
 subs pc,lr,#4
''','ti/am3358',[],['sysbus ReadDoubleWord 0x80200000','sysbus ReadDoubleWord 0x80200004'],35,38)
asm('eclic',V,'-march=rv32imac_zicsr -mabi=ilp32',0x08000000,'''
.globl _start
_start: li sp,0x20004000
 la t0,trap
 ori t0,t0,3
 csrw mtvec,t0
 la t0,table
 csrw 0x307,t0
 li t0,0xD200101C      # source 7
 li t1,0xC3            # attr: machine, vectored... edge
 li t1,0xC1
 sb t1,2(t0)
 li t1,0xFF
 sb t1,3(t0)
 li t1,1
 sb t1,1(t0)
 li t0,0xD1000000
 li t1,1000
 sw x0,0xC(t0)
 sw t1,8(t0)
 csrsi mstatus,8
1: j 1b
.align 6
trap: j trap
.align 6
table: .fill 7,4,0
 .word tick
 .fill 80,4,0
.align 2
tick: addi sp,sp,-16
 sw t0,0(sp)
 sw t1,4(sp)
 li t0,0x20000000
 lw t1,0(t0)
 addi t1,t1,1
 sw t1,0(t0)
 li t0,0xD1000000
 lw t1,8(t0)
 li t0,27000
 add t1,t1,t0
 li t0,0xD1000000
 sw t1,8(t0)
 lw t0,0(sp)
 lw t1,4(sp)
 addi sp,sp,16
 mret
''','gd/gd32vf103',[],['sysbus ReadDoubleWord 0x20000000','cpu PC'],98,101)
PFIC='''
.globl _start
_start: j go
.align 2
table: .fill 12,4,0
 .word tick
 .fill 100,4,0
go: li sp,0x20004000
 la t0,table
 ori t0,t0,3
 csrw mtvec,t0
 li t0,0xE000F000
 li t1,8000
 sw t1,0x10(t0)
 sw x0,0x14(t0)
 li t1,0xF
 sw t1,0(t0)
 li t0,0xE000E100
 li t1,1<<12
 sw t1,0(t0)
 csrsi mstatus,8
1: j 1b
tick: li t0,0xE000F000
 sw x0,4(t0)
 li t0,0x20000000
 lw t1,0(t0)
 addi t1,t1,1
 sw t1,0(t0)
 mret
'''
for chip in ('wch/ch32v307','wch/ch32v203c8'):
    asm('pfic_'+chip.split('/')[1],V,'-march=rv32imac_zicsr -mabi=ilp32',0,PFIC,chip,[],['sysbus ReadDoubleWord 0x20000000','cpu PC'],98,101)
sys.exit(bool(failed))
