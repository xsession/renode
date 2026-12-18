#!/usr/bin/env python3
"""Runs a program that sends "OK" through a serial port on each of the chips below, without a vendor SDK.

    RENODE_BIN=./renode python3 tests/chip-files/uart.py [chip ...]

Needs ARM_GCC (arm-none-eabi-gcc) and RISCV_GCC (riscv-none-elf-gcc), or both on the PATH. interrupts.py beside it checks
the interrupt controllers and timers. Files that cannot run a program yet say so in their first line ("// UNFINISHED").
"""
import concurrent.futures as cf, os, subprocess as s, sys, tempfile
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.dirname(os.path.dirname(HERE))
A = os.environ.get('ARM_GCC', 'arm-none-eabi-gcc'); V = os.environ.get('RISCV_GCC', 'riscv-none-elf-gcc')
RENODE = os.path.abspath(os.environ.get('RENODE_BIN', os.path.join(ROOT, 'renode')))
os.chdir(tempfile.mkdtemp(prefix='chip-files-'))
M='-mcpu=cortex-m0plus -mthumb'
T={ # file: (flags, code addr, stack, uart name, uart base, mode, init)
'nxp/mk64f12':(M,0,0x20020000,'uart0',0x4006A000,3,'*(volatile unsigned char*)(U+3)=0x0C'),
'nxp/mkl25z128':(M,0,0x20002000,'uart0',0x4006A000,3,'W(0x40048034)|=1<<10;W(0x40048038)|=1<<9;W(0x40048004)|=1<<26;W(0x4004A004)=0x200;W(0x4004A008)=0x200;*(volatile unsigned char*)(U+3)=0x0C'),
'nxp/lpc1114':(M,0,0x10001000,'uart',0x40008000,2,'W(U+0xC)=3'),
'nxp/lpc1768':(M,0,0x10004000,'uart0',0x4000C000,2,'W(U+0xC)=3'),
'nxp/lpc845':(M,0,0x10002000,'usart0',0x40064000,4,'W(U)=1|(1<<2)'),
'nxp/lpc55s69':(M,0,0x20010000,'usart0',0x40086000,5,'W(U+0xFF8)=1;W(U+0xE00)=1;W(U)=1|(1<<2)'),
'nxp/mimxrt1176':(M,0x30000000,0x20010000,'lpuart1',0x4007C000,6,'W(U+0x18)=0xC0000'),
'ti/tm4c123gh6pm':(M,0,0x20004000,'uart0',0x4000C000,1,'W(U+0x2C)=0x70;W(U+0x30)=0x301'),
'ti/tm4c1294ncpdt':(M,0,0x20004000,'uart7',0x40013000,1,'W(U+0x2C)=0x70;W(U+0x30)=0x301'),
'ti/cc2652r':(M,0,0x20004000,'uart0',0x40001000,1,'W(U+0x2C)=0x70;W(U+0x30)=0x301'),
'ti/cc3220sf':(M,0x01000000,0x20004000,'uart0',0x4000C000,1,'W(U+0x2C)=0x70;W(U+0x30)=0x301'),
'ti/msp432p401r':(M,0,0x20004000,'usart_a0',0x40001000,7,'*(volatile unsigned short*)U=0x80'),
'ti/mspm0l1306':(M,0,0x20001000,'uart0',0x40108000,9,'W(0x40428000+4+4*8)=0x81|2;W(U+0x804)=0xB1000001;W(U+0x800)=0x26000001;W(U+0x1008)=8;W(U+0x1110)=2;W(U+0x1114)=0;W(U+0x1104)=0x30;W(U+0x1100)=0x19'),
'ti/mspm0l2228':(M,0,0x20202000,'uart0',0x40108000,9,'W(U+0x804)=0xB1000001;W(U+0x800)=0x26000001;W(U+0x1008)=8;W(U+0x1110)=2;W(U+0x1114)=0;W(U+0x1104)=0x30;W(U+0x1100)=0x19'),
'ti/am3358':('-march=armv7-a -marm -mfloat-abi=soft',0x80000000,0x80100000,'uart0',0x44E09000,2,'W(U+0xC)=3'),
'nordic/nrf9160':(M,0,0x20004000,'uart0',0x50008000,8,'W(U+0x508)=0;W(U+0x50C)=1;W(U+0x500)=8'),
'nordic/nrf5340':(M,0,0x20004000,'uart0',0x40008000,8,'W(U+0x508)=0;W(U+0x50C)=1;W(U+0x500)=8'),
'raspberrypi/rp2350':(M,0x10000000,0x20004000,'uart0',0x40070000,1,'W(0x40020000)=0;W(0x40010048)=0x800;W(U+0x24)=78;W(U+0x2C)=0x70;W(U+0x30)=0x301'),
'infineon/xmc4500':(M,0x08000000,0x20004000,'usic0ch0',0x40030000,12,'W(U+0x40)=2'),
'maxim/max78000':(M,0x10000000,0x20004000,'uart0',0x40042000,13,'W(U)=0x8C00'),
'wch/ch32v307':('-march=rv32imac_zicsr -mabi=ilp32',0,0x20004000,'usart1',0x40013800,10,'W(0x40021018)|=0x4004;W(U+8)=0x45;W(U+0xC)=0x200C'),
'wch/ch32v203c8':('-march=rv32imac_zicsr -mabi=ilp32',0,0x20004000,'usart1',0x40013800,10,'W(0x40021018)|=0x4004;W(U+8)=0x45;W(U+0xC)=0x200C'),
'st/stm32h723zg':(M,0x08000000,0x20008000,'usart1',0x40011000,14,'W(U)=0xD'),
'nordic/nrf54l15':(M,0,0x20004000,'uart00',0x5004A000,15,'W(U+0x500)=8'),
'gd/gd32vf103':('-march=rv32imac_zicsr -mabi=ilp32',0x08000000,0x20004000,'usart0',0x40013800,10,'W(U+8)=0x45;W(U+0xC)=0x200C'),
'st/stm32f722ze':(M,0x08000000,0x20040000,'usart3',0x40004800,14,'W(U)=0xD'),
'nxp/mk20dx256':(M,0,0x20008000,'uart0',0x4006A000,3,'*(volatile unsigned char*)(U+3)=0x0C'),
'nxp/mkl26z64':(M,0,0x20001800,'uart0',0x4006A000,3,'W(0x40048034)|=1<<10;W(0x40048038)|=1<<9;W(0x40048004)|=1<<26;*(volatile unsigned char*)(U+3)=0x0C'),
'renesas/renesas-r7fa6m4af':(M,0,0x20040000,'sci0',0x40118000,18,'*(volatile unsigned char*)(U+2)=0x30'),
'artery/at32f435rg':(M,0x08000000,0x20060000,'usart1',0x40011000,10,'W(U+0xC)=0x200C'),
'infineon/xmc1100':(M,0x10001000,0x20004000,'usic0ch0',0x48000000,12,'W(U+0xC)=3;W(U+0x34)=0x07070102;W(U+0x38)=0x400;W(U+0x40)=2'),
'st/stm32c031c6':(M,0x08000000,0x20003000,'usart2',0x40004400,14,'W(U)=0xD'),
'st/stm32c071rb':(M,0x08000000,0x20006000,'usart2',0x40004400,14,'W(U)=0xD'),
'st/stm32u083rc':(M,0x08000000,0x2000A000,'usart2',0x40004400,14,'W(U)=0xD'),
'ambiq/ambiq-apollo3':(M,0,0x10060000,'uart0',0x4001C000,1,'W(U+0x2C)=0x70;W(U+0x30)=0x301'),
'winnermicro/w600':(M,0x08000000,0x20028000,'uart0',0x40010800,21,'W(U)=0xC3'),
'espressif/esp32c3':('-march=rv32imc_zicsr -mabi=ilp32',0x42000000,0x3FC90000,'uart0',0x60000000,11,None),
'espressif/esp32c6':('-march=rv32imac_zicsr -mabi=ilp32',0x42000000,0x40840000,'uart0',0x60000000,11,None),
'espressif/esp32h2':('-march=rv32imac_zicsr -mabi=ilp32',0x42000000,0x40840000,'uart0',0x60000000,11,None),
}
def go(k):
    fl,at,sp,name,u,mode,init=T[k]; b=k.replace('/','_')
    rv='rv32' in fl; a7='armv7-a' in fl
    if rv or a7:
        st='.section .text.start,"ax"\n.globl _entry\n_entry:\n'+(f'li sp,{sp}\nj start\n' if rv else f'ldr sp,={sp}\nb start\n.ltorg\n')
    else: st=f'.syntax unified\n.section .text.start,"ax"\n.word {sp}\n.word _entry+1\n.fill 62,4,0\n.globl _entry\n.thumb_func\n_entry: ldr r0,=start\nbx r0\n.ltorg\n'
    open(b+'.s','w').write(st)
    open(b+'.ld','w').write('ENTRY(_entry)\nSECTIONS{ . = 0x%x; .text : { *(.text.start) *(.text*) *(.rodata*) } . = 0x%x; .bss : { *(.data*) *(.bss*) *(COMMON) } }'%(at,sp-0x800))
    r=s.run([V if rv else A,*fl.split(),'-nostdlib','-nostartfiles','-Os','-ffreestanding',f'-DU=0x{u:x}u',f'-DMODE={mode}',*([f'-DINIT={init}'] if init else []),'-T',b+'.ld',b+'.s',os.path.join(HERE,'uart.c'),'-o',b+'.elf','-Wl,--no-warn-rwx-segments'],capture_output=True,text=True)
    if r.returncode: return k,'COMPILE '+r.stderr[-400:]
    cpu='cpu0' if 'lpc55' in k else 'cpu'
    vt='' if rv or a7 else f'cpu0 VectorTableOffset 0x{at:x};'.replace('cpu0',cpu)
    f=os.path.abspath(b+'.txt'); 
    if os.path.exists(f): os.remove(f)
    cmd=f'mach create; machine LoadPlatformDescription @platforms/cpus/{k}.repl; sysbus LoadELF @{os.path.abspath(b)}.elf; {vt} {name} CreateFileBackend @{f} true; emulation RunFor "0.02"; {cpu} PC; quit'
    o=s.run([RENODE,'--disable-xwt','--console','--hide-log','-e',cmd],cwd=ROOT,capture_output=True,text=True,timeout=120)
    got=open(f,'rb').read() if os.path.exists(f) else None
    return k,('OK' if got==b'OK\n' else f'BAD {got!r} '+' '.join(o.stdout.split())[-300:])
ks=sys.argv[1:] or list(T)
with cf.ThreadPoolExecutor(6) as e:
    results = list(e.map(go,ks))
for k,v in results: print(f'{k:28} {v}')
sys.exit(any(v != 'OK' for _,v in results))
