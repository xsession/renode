#!/usr/bin/env python3
"""Generate dsPIC33E platform descriptions (platforms/cpus/microchip/dspic33ep*.repl).

The register layout, pin select tables, PMD bits and interrupt vectors come from the device's DFP
(p33EP*.h, the vector table and the .PIC pin table); they are copied into DEVICES below so the
script runs without the DFP. Usage: gen_platform33e.py [device ...] (default: all), run from the
repository root.
"""
import sys

# --- dsPIC33EP512GP806 (DS70616): 64 pins, 512 KB flash, 52 KB RAM --------------------------------
GP806 = dict(
    name="dspic33ep512gp806",
    title="Microchip dsPIC33EP512GP806 (DS70616)",
    summary=("16-bit DSC, 64 pins, 512 KB flash (+ 24 KB auxiliary), 52 KB RAM, 70 MIPS,\n"
             "// 15-channel DMA, 16 input capture / 16 output compare, 9 timers, 4 UART, 4 SPI, 2 I2C, 2 ECAN, DCI,\n"
             "// two ADCs (12-bit ADC1, 10-bit ADC2), 3 comparators, 32-bit CRC, PMP, RTCC, pin select RP64-RP120."),
    ram=(0x1000, 0xD000),
    flash_isa=0x55800,                      # 0x000000-0x0557FF
    aux_isa=(0x7FC000, 0x4000),
    y_note="Y RAM 0x9000-0xDFFF",
    sources=144, flag_registers=9, ipc_count=36,
    int_pins="0,20,29,53,54",
    ports=dict(            # port: (implemented, ansel reset, has ODC)
        b=(0xFFFF, 0xFFFF), c=(0xF000, 0x6000), d=(0x0FFF, 0x00C0), e=(0x00FF, 0x00FF),
        f=(0x007F, 0x0000), g=(0x03CC, 0x03C0)),
    rp_ports="bcdefg",
    pmd=dict(AD1=0, C1=1, C2=2, SPI1=3, SPI2=4, U1=5, U2=6, I2C1=7, DCI=8, T1=11, T2=12, T3=13, T4=14, T5=15,
             OC1=16, IC1=24, AD2=32, I2C2=33, U3=35, CRC=39, PMP=40, RTCC=41, CMP=42, T6=44, T7=45, T8=46,
             T9=47, U4=53, OC9=64, IC9=72, SPI3=80, SPI4=81),
    irq=dict(INT0=0, IC1=1, OC1=2, T1=3, DMA0=4, IC2=5, OC2=6, T2=7, T3=8, SPI1E=9, SPI1=10, U1RX=11, U1TX=12,
             AD1=13, DMA1=14, NVM=15, SI2C1=16, MI2C1=17, CMP=18, CN=19, INT1=20, AD2=21, IC7=22, IC8=23,
             DMA2=24, OC3=25, OC4=26, T4=27, T5=28, INT2=29, U2RX=30, U2TX=31, SPI2E=32, SPI2=33, C1RX=34,
             C1=35, DMA3=36, IC3=37, IC4=38, IC5=39, IC6=40, OC5=41, OC6=42, OC7=43, OC8=44, PMP=45, DMA4=46,
             T6=47, T7=48, SI2C2=49, MI2C2=50, T8=51, T9=52, INT3=53, INT4=54, C2RX=55, C2=56, DCIE=59, DCI=60,
             DMA5=61, RTCC=62, U1E=65, U2E=66, CRC=67, DMA6=68, DMA7=69, C1TX=70, C2TX=71, U3E=81, U3RX=82,
             U3TX=83, U4E=87, U4RX=88, U4TX=89, SPI3E=90, SPI3=91, OC9=92, IC9=93, DMA8=118, DMA9=119,
             DMA10=120, DMA11=121, SPI4E=122, SPI4=123, OC10=124, IC10=125, OC11=126, IC11=127, OC12=128,
             IC12=129, DMA12=130, DMA13=131, DMA14=132, OC13=134, IC13=135, OC14=136, IC14=137, OC15=138,
             IC15=139, OC16=140, IC16=141),
    rpor="0.L:64,0.H:65,1.L:66,1.H:67,2.L:68,2.H:69,3.L:70,3.H:71,4.H:80,5.L:82,5.H:84,6.L:85,6.H:87,"
         "7.L:96,7.H:97,8.L:98,8.H:99,9.L:100,9.H:101,10.L:102,13.H:118,14.L:120",
    rpinr="INT1=0.H,INT2=1.L,INT3=1.H,INT4=2.L,T2CK=3.L,T3CK=3.H,T4CK=4.L,T5CK=4.H,T6CK=5.L,T7CK=5.H,"
          "T8CK=6.L,T9CK=6.H,IC1=7.L,IC2=7.H,IC3=8.L,IC4=8.H,IC5=9.L,IC6=9.H,IC7=10.L,IC8=10.H,OCFA=11.L,"
          "OCFB=11.H,U1RX=18.L,U1CTS=18.H,U2RX=19.L,U2CTS=19.H,SDI1=20.L,SCK1=20.H,SS1=21.L,SS2=23.L,"
          "CSDI=24.L,CSCK=24.H,COFS=25.L,C1RX=26.L,C2RX=26.H,U3RX=27.L,U3CTS=27.H,U4RX=28.L,U4CTS=28.H,"
          "SDI3=29.L,SCK3=29.H,SS3=30.L,SDI4=31.L,SCK4=31.H,SS4=32.L,IC9=33.L,IC10=33.H,IC11=34.L,"
          "IC12=34.H,IC13=35.L,IC14=35.H,IC15=36.L,IC16=36.H,OCFC=37.L",
    # output function codes of OC1-OC16 and C1OUT-C3OUT
    oc_codes=[0x10 + i for i in range(8)] + [0x25 + i for i in range(8)],
    cmp_codes=[0x18, 0x19, 0x1A],
    timers=9, uarts=4, spis=4, i2cs=2, ecans=2, ics=16, ocs=16,
    int0_pin=("d", 0), t1ck_pin=("c", 14),
    # comparator inputs: ADC channels (AN numbers; 16-23 are spare ADC1 channels for pins without one)
    cmp_plus="5,3,20", cmp_minus="16,4,17;18,2,19;21,22,23",
    cmp_note=("C1IN1+ AN5, C1IN1- RG7 (channel 16), C1IN2- AN4, C1IN3- RG6 (17); C2IN1+ AN3, C2IN1- RG9 (18),\n"
              "// C2IN2- AN2, C2IN3- RG8 (19); C3IN1+ RD7 (20), C3IN1- RC14 (21), C3IN2- RD6 (22), C3IN3- RC13 (23)"),
    adc2=True, dci=True, pmp=True, dma_channels=15, adc_inputs=32,
    adc_note="10/12-bit ADC1: AN0-AN15 on RB0-RB15, AN24-AN31 on RE0-RE7 (channels 16-23: comparator pins, see cmp)",
)

# --- dsPIC33EP128GM604 (DS70000689): 44 pins, 128 KB flash, 16 KB RAM, motor control --------------
GM604 = dict(
    name="dspic33ep128gm604",
    title="Microchip dsPIC33EP128GM604 (DS70000689)",
    summary=("16-bit motor-control DSC, 44 pins, 128 KB flash, 16 KB RAM, 70 MIPS,\n"
             "// high-speed PWM (6 generators, 7.14 ns), two 32-bit QEIs, 4 op amps + 5 comparators, CTMU, PTG,\n"
             "// two 12/10-bit ADCs, 4-channel DMA, 8 IC / 8 OC, 9 timers, 4 UART, 3 SPI, 2 I2C, 2 ECAN, DCI, RTCC, CRC."),
    ram=(0x1000, 0x4000),
    flash_isa=0x15600,                      # 0x000000-0x0155FF (configuration words at the end)
    aux_isa=None,
    y_note="Y RAM 0x3000-0x4FFF",
    sources=151, flag_registers=10, ipc_count=38,
    int_pins="0,20,29,53,54",
    ports=dict(a=(0x079F, 0x021F), b=(0xFFFF, 0x038F), c=(0x03FF, 0x003F)),
    rp_ports="abc",
    config=dict(base=0x155F0, layout="FICD,FPOR,FWDT,FOSC,FOSCSEL,FGS", pwrt_ms=0),
    pmd=dict(AD1=0, C1=1, C2=2, SPI1=3, SPI2=4, U1=5, U2=6, I2C1=7, DCI=8, PWM=9, QEI1=10, T1=11, T2=12, T3=13,
             T4=14, T5=15, OC1=16, IC1=24, AD2=32, I2C2=33, U3=35, QEI2=37, CRC=39, RTCC=41, CMP=42, T6=44,
             T7=45, T8=46, T9=47, CTMU=50, U4=53, SPI3=80, PTG=99),
    irq=dict(INT0=0, IC1=1, OC1=2, T1=3, DMA0=4, IC2=5, OC2=6, T2=7, T3=8, SPI1E=9, SPI1=10, U1RX=11, U1TX=12,
             AD1=13, DMA1=14, SI2C1=16, MI2C1=17, CMP=18, CN=19, INT1=20, AD2=21, IC7=22, IC8=23, DMA2=24,
             OC3=25, OC4=26, T4=27, T5=28, INT2=29, U2RX=30, U2TX=31, SPI2E=32, SPI2=33, C1RX=34, C1=35,
             DMA3=36, IC3=37, IC4=38, IC5=39, IC6=40, OC5=41, OC6=42, OC7=43, OC8=44, T6=47, T7=48, SI2C2=49,
             MI2C2=50, T8=51, T9=52, INT3=53, INT4=54, C2RX=55, C2=56, PSEM=57, QEI1=58, DCIE=59, DCI=60,
             RTCC=62, U1E=65, U2E=66, CRC=67, C1TX=70, C2TX=71, PSESM=73, QEI2=75, CTMU=77, U3E=81, U3RX=82,
             U3TX=83, U4E=87, U4RX=88, U4TX=89, SPI3E=90, SPI3=91, PWM1=94, PWM2=95, PWM3=96, PWM4=97,
             PWM5=98, PWM6=99, PTGSTEP=145, PTGWDT=146, PTG0=147, PTG1=148, PTG2=149, PTG3=150),
    rpor="0.L:20,0.H:35,1.L:36,1.H:37,2.L:38,2.H:39,3.L:40,3.H:41,4.L:42,4.H:43,5.L:48,5.H:49,6.L:54,6.H:55,"
         "7.L:56,7.H:57,8.L:69,8.H:70,9.L:81,9.H:97,10.L:113,10.H:118,11.L:120,11.H:125,12.L:126,12.H:127",
    rpinr="INT1=0.H,INT2=1.L,T2CK=3.L,IC1=7.L,IC2=7.H,IC3=8.L,IC4=8.H,IC5=9.L,IC6=9.H,IC7=10.L,IC8=10.H,"
          "OCFA=11.L,FLT1=12.L,FLT2=12.H,QEA1=14.L,QEB1=14.H,INDX1=15.L,HOME1=15.H,QEA2=16.L,QEB2=16.H,"
          "INDX2=17.L,HOME2=17.H,U1RX=18.L,U2RX=19.L,SDI2=22.L,SCK2=22.H,SS2=23.L,CSDI=24.L,CSCK=24.H,"
          "COFS=25.L,C1RX=26.L,C2RX=26.H,U3RX=27.L,U3CTS=27.H,U4RX=28.L,U4CTS=28.H,SDI3=29.L,SCK3=29.H,"
          "SS3=30.L,SYNCI1=37.H,DTCMP1=38.H,DTCMP2=39.L,DTCMP3=39.H",
    oc_codes=[0x10 + i for i in range(8)],
    cmp_codes=[0x18, 0x19, 0x1A, 0x32, 0x33],
    timers=9, uarts=4, spis=3, i2cs=2, ecans=2, ics=8, ocs=8,
    int0_pin=("b", 7), t1ck_pin=("a", 4),
    # op amp/comparators (CMSTAT layout of the GM parts): VIN+ CxIN1+, VIN- CxIN1-..CxIN4- as ADC channels
    cmp_gm=True,
    cmp_plus="4,1,8,6,24", cmp_minus="5,-,4,3;2,-,1,0;7,-,8,6;7,3,0,6;27,-,24,25",
    opamp_outputs="3,0,6,-,25", vref_channel=3,
    cmp_note=("C1IN1+ AN4, C1IN1- AN5, C1IN3- AN4, C1IN4- AN3; C2IN1+ AN1, C2IN1- AN2, C2IN3- AN1, C2IN4- AN0;\n"
              "// C3IN1+ AN8, C3IN1- AN7, C3IN3- AN8, C3IN4- AN6; C4IN1+ AN6, C4IN1- AN7, C4IN2- AN3, C4IN3- AN0,\n"
              "// C4IN4- AN6; C5IN1+ AN24, C5IN1- AN27, C5IN3- AN24, C5IN4- AN25. Op amp outputs OA1OUT AN3,\n"
              "// OA2OUT AN0, OA3OUT AN6, OA5OUT AN25; VREF+ / CVREF+ AN3"),
    adc2=True, dci=True, pmp=False, dma_channels=4, adc_inputs=33,
    adc_note="10/12-bit ADC1: AN0-AN8, AN24-AN32 (op amp outputs on AN0, AN3, AN6, AN25)",
    pwm=dict(pins="B14,B15,B12,B13,B10,B11,A10,A7,C8,C9,C6,C7", flt32=("b", 4), flt3=("c", 2)),
    qei=2, ctmu=dict(cted1=("b", 1), cted2=("b", 0)), ptg=True,
)

DEVICES = {d["name"]: d for d in (GP806, GM604)}

TIMER_PAIRS = [(0x106, 2), (0x114, 4), (0x122, 6), (0x130, 8)]
UART_BASE = [0x220, 0x230, 0x250, 0x2B0]
SPI_BASE = [0x240, 0x260, 0x2A0, 0x2C0]
PORT_BASE = dict(a=0xE00, b=0xE10, c=0xE20, d=0xE30, e=0xE40, f=0xE50, g=0xE60)
PORT_INDEX = dict(a=1, b=2, c=3, d=4, e=5, f=6, g=7)
INT_PIN_BASE = 256


def gen(d):
    o = []
    w = o.append
    irq, pmd = d["irq"], d["pmd"]

    def pmdline(key, bit_offset=0):
        if key in pmd:
            w("    Pmd: system")
            w("    PmdBit: %d" % (pmd[key] + bit_offset))

    vectors = ", ".join("%d %s" % (v, k) for k, v in sorted(irq.items(), key=lambda kv: kv[1]))
    w("// %s: %s" % (d["title"], d["summary"]))
    w("// Generated by tools/dspic30/gen_platform33e.py from the device DFP (p33E*.h, vector table, pin table);")
    w("// edit the generator, not this file.")
    w("//")
    w("// dsPIC33E CPU (CPU.dsPIC33 with the 33E family settings: EDS/PSV paging with DSRPAG/DSWPAG, %s," % d["y_note"])
    w("// INTCON1 at 0x08C0, stack from 0x1000, 4-level DO stack, the 33E instruction additions).")
    w("// Bus layout: data space 0x0000-0xFFFF (SFRs below 0x1000, RAM 0x%04X-0x%04X); program word at ISA"
      % (d["ram"][0], d["ram"][0] + d["ram"][1] - 1))
    w("// address a at 0x01000000 + 2*a (tools/dspic30/hex2prog.py). Fcy = Fosc / 2 (`system`).")
    w("//")
    w("// Interrupt sources (vector order, intc inputs): " + vectors + ".")
    w("// INT0-INT4 pin inputs of intc: %d-%d (INT0 is R%s%d, INT1-INT4 come through the pin select)."
      % (INT_PIN_BASE, INT_PIN_BASE + 4, d["int0_pin"][0].upper(), d["int0_pin"][1]))
    w("// Pin select: RP/RPI n = 16 x port + pin (port A = 1 ... G = 7); `pps` inputs 0-127 are those pin levels,")
    w("// its outputs are the input functions in RPINR order, its inputs 128 + code the output functions.")
    w("")
    w("cpu: CPU.dsPIC33 @ sysbus")
    w('    cpuType: "%s"' % d["name"])
    w("")
    w("ram: Memory.MappedMemory @ sysbus 0x%04X" % d["ram"][0])
    w("    size: 0x%X" % d["ram"][1])
    w("")
    w("flash: Memory.MappedMemory @ sysbus 0x01000000")
    w("    size: 0x%X" % (2 * d["flash_isa"]))
    w("")
    if d.get("aux_isa"):
        aux, auxsize = d["aux_isa"]
        w("// auxiliary flash: ISA 0x%06X-0x%06X" % (aux, aux + auxsize - 1))
        w("auxflash: Memory.MappedMemory @ sysbus 0x%08X" % (0x01000000 + 2 * aux))
        w("    size: 0x%X" % (2 * auxsize))
        w("")
    if d.get("config"):
        w("// configuration words %s: the last flash words from ISA 0x%X (erased 0xFF..: the" % (
            d["config"]["layout"].replace(",", ", "), d["config"]["base"]))
        w("// words read 0 until the firmware's HEX file sets them: FRC, watchdog off, PWMLOCK off)")
        w("// FUID0-3: ISA 0x800FF8")
        w("fuid: Memory.ArrayMemory @ sysbus 0x%08X" % (0x01000000 + 2 * 0x800FF8))
        w("    size: 0x10")
        w("    initialValue: 0xFF")
        w("")
    else:
        w("// configuration words FGS..FICD: ISA 0xF80000-0xF8000F")
        w("config: Memory.ArrayMemory @ sysbus 0x02F00000")
        w("    size: 0x400")
        w("    initialValue: 0xFF")
        w("")
    w("// device ID: ISA 0xFF0000")
    w("devid: Memory.MappedMemory @ sysbus 0x02FE0000")
    w("    size: 0x400")
    w("")
    w("intc: dsPIC30.dsPIC30_InterruptController @ sysbus 0x0800")
    w("    cpu: cpu")
    w("    sources: %d" % d["sources"])
    w("    flagRegisters: %d" % d["flag_registers"])
    w("    ifsOffset: 0")
    w("    iecOffset: 0x20")
    w("    ipcOffset: 0x40")
    w("    ipcCount: %d" % d["ipc_count"])
    w("    intcon2Offset: 0xC2")
    w("    inttregOffset: 0xC8")
    w('    intPins: "%s"' % d["int_pins"])
    w("    pinInputBase: %d" % INT_PIN_BASE)
    w("    size: 0xCA")
    w("    IRQ -> cpu@0")
    w("")
    w("system: dsPIC30.dsPIC33F_SystemControl @ sysbus 0x0740")
    w("    cpu: cpu")
    w("    oscillatorFrequency: 8000000")
    w("    layout33e: true")
    if d.get("config"):
        cfg = d["config"]
        w("    configBase: 0x%X" % cfg["base"])
        w('    configLayout: "%s"' % cfg["layout"])
        w("    powerUpTimerMs: %d" % cfg["pwrt_ms"])
    w("")
    w("// NVM controller (NVMCON, NVMADR/U, NVMKEY, NVMSRCADR): register storage only")
    w("nvm: Memory.ArrayMemory @ sysbus 0x0728")
    w("    size: 0x10")
    w("")
    # timers
    w("timer1: dsPIC30.dsPIC30_Timer1 @ sysbus 0x0100")
    w("    system: system")
    w("    intc: intc")
    w("    source: %d" % irq["T1"])
    pmdline("T1")
    w("    IRQ -> intc@%d" % irq["T1"])
    w("")
    for base, n in TIMER_PAIRS[: d["timers"] // 2]:
        name = "timer%d%d" % (n, n + 1)
        w("%s: dsPIC30.dsPIC30_TimerPair @ sysbus 0x%04X" % (name, base))
        w("    system: system")
        w("    intc: intc")
        w('    name: "%s"' % name)
        w("    sourceB: %d" % irq["T%d" % n])
        w("    sourceC: %d" % irq["T%d" % (n + 1)])
        pmdline("T%d" % n)
        w("    [0, 1] -> intc@[%d, %d]" % (irq["T%d" % n], irq["T%d" % (n + 1)]))
        w("")
    # input capture / output compare
    for i in range(1, d["ics"] + 1):
        w("ic%d: dsPIC30.dsPIC33E_InputCapture @ sysbus 0x%04X" % (i, 0x140 + 8 * (i - 1)))
        w("    system: system")
        w("    timer23: timer23")
        w("    timer45: timer45")
        pmdline("IC1" if i <= 8 else "IC9", (i - 1) % 8)
        w("    IRQ -> intc@%d" % irq["IC%d" % i])
        w("")
    for i in range(1, d["ocs"] + 1):
        w("oc%d: dsPIC30.dsPIC33E_OutputCompare @ sysbus 0x%04X" % (i, 0x900 + 10 * (i - 1)))
        w("    system: system")
        w("    timer23: timer23")
        w("    timer45: timer45")
        pmdline("OC1" if i <= 8 else "OC9", (i - 1) % 8)
        w("    IRQ -> intc@%d" % irq["OC%d" % i])
        w("    Pin -> pps@%d" % (128 + d["oc_codes"][i - 1]))
        w("")
    # serial
    for i in range(1, d["i2cs"] + 1):
        w("i2c%d: dsPIC30.dsPIC30_I2C @ sysbus 0x%04X" % (i, 0x200 + 0x10 * (i - 1)))
        w("    system: system")
        w("    family33f: true")
        pmdline("I2C%d" % i)
        w("    MasterIRQ -> intc@%d" % irq["MI2C%d" % i])
        w("    SlaveIRQ -> intc@%d" % irq["SI2C%d" % i])
        w("")
    for i in range(1, d["uarts"] + 1):
        w("uart%d: dsPIC30.dsPIC30_UART @ sysbus 0x%04X" % (i, UART_BASE[i - 1]))
        w("    system: system")
        w("    family33f: true")
        pmdline("U%d" % i)
        w("    RxIRQ -> intc@%d" % irq["U%dRX" % i])
        w("    TxIRQ -> intc@%d" % irq["U%dTX" % i])
        w("    ErrIRQ -> intc@%d" % irq["U%dE" % i])
        w("")
    for i in range(1, d["spis"] + 1):
        w("spi%d: dsPIC30.dsPIC30_SPI @ sysbus 0x%04X" % (i, SPI_BASE[i - 1]))
        w("    system: system")
        w("    bufferOffset: 8")
        pmdline("SPI%d" % i)
        w("    IRQ -> intc@%d" % irq["SPI%d" % i])
        w("    ErrIRQ -> intc@%d" % irq["SPI%dE" % i])
        w("")
    # ports
    for p, (impl, ansel) in d["ports"].items():
        w("port%s: dsPIC30.dsPIC30_GPIOPort @ sysbus 0x%04X" % (p, PORT_BASE[p]))
        w("    implementedPins: 0x%04X" % impl)
        w("    layout33e: true")
        w("    analogPinsMask: 0x%04X" % ansel)
        w("    CnIRQ -> intc@%d" % irq["CN"])
        first = 16 * PORT_INDEX[p]
        hi = max(i for i in range(16) if impl >> i & 1)
        lo = min(i for i in range(16) if impl >> i & 1)
        if p in d["rp_ports"]:
            w("    [%d-%d] -> pps@[%d-%d]" % (48 + lo, 48 + hi, first + lo, first + hi))
        if p == d["int0_pin"][0]:
            w("    %d -> intc@%d" % (16 + d["int0_pin"][1], INT_PIN_BASE))
        if p == d["t1ck_pin"][0]:
            w("    %d -> timer1@0" % (16 + d["t1ck_pin"][1]))
        if d.get("pwm"):
            if p == d["pwm"]["flt32"][0]:
                w("    %d -> pwm@32" % (16 + d["pwm"]["flt32"][1]))
            if p == d["pwm"]["flt3"][0]:
                w("    %d -> pwm@3" % (16 + d["pwm"]["flt3"][1]))
        if d.get("ctmu"):
            for name, code in (("cted1", 3), ("cted2", 2)):
                if p == d["ctmu"][name][0]:
                    w("    %d -> ctmu@%d" % (16 + d["ctmu"][name][1], code))
        w("")
    # ADC
    w("// " + d["adc_note"])
    w("adc1: dsPIC30.dsPIC33F_ADC1 @ sysbus 0x0300")
    w("    system: system")
    w("    referenceVoltage: 3.3")
    w("    timer23: timer23")
    w("    timer45: timer45")
    w("    inputs: %d" % d["adc_inputs"])
    w("    layout33e: true")
    pmdline("AD1")
    w("    IRQ -> intc@%d" % irq["AD1"])
    w("")
    if d.get("adc2"):
        w("// 10-bit ADC2: AN0-AN15 (its own inputs: set the same voltages on adc1 and adc2)")
        w("adc2: dsPIC30.dsPIC33F_ADC1 @ sysbus 0x0340")
        w("    system: system")
        w("    referenceVoltage: 3.3")
        w("    timer23: timer23")
        w("    timer45: timer45")
        w("    layout33e: true")
        pmdline("AD2")
        w("    IRQ -> intc@%d" % irq["AD2"])
        w("")
    nd = d["dma_channels"]
    dma_irqs = [irq["DMA%d" % i] for i in range(nd)]
    w("// %d DMA channels (the model has 15; DMA%d and up are not on this device)" % (nd, nd) if nd < 15 else "// 15 DMA channels")
    w("dma: dsPIC30.dsPIC33F_DMA @ sysbus 0x0B00")
    w("    intc: intc")
    w("    layout33e: true")
    w("    [0-%d] -> intc@[%s]" % (nd - 1, ", ".join(str(x) for x in dma_irqs)))
    w("")
    for i in range(1, d["ecans"] + 1):
        w("ecan%d: dsPIC30.dsPIC33F_ECAN @ sysbus 0x%04X" % (i, 0x400 + 0x100 * (i - 1)))
        w("    dma: dma")
        w("    system: system")
        pmdline("C%d" % i)
        w("    IRQ -> intc@%d" % irq["C%d" % i])
        w("")
    if d.get("dci"):
        w("dci: dsPIC30.dsPIC30_DCI @ sysbus 0x0280")
        w("    system: system")
        pmdline("DCI")
        w("    IRQ -> intc@%d" % irq["DCI"])
        w("")
    if d.get("pmp"):
        w("pmp: dsPIC30.dsPIC33F_PMP @ sysbus 0x0600")
        w("    system: system")
        pmdline("PMP")
        w("    IRQ -> intc@%d" % irq["PMP"])
        w("")
    w("rtcc: dsPIC30.dsPIC33F_RTCC @ sysbus 0x0620")
    pmdline("RTCC")
    w("    IRQ -> intc@%d" % irq["RTCC"])
    w("")
    w("crc: dsPIC30.dsPIC33E_CRC @ sysbus 0x0640")
    pmdline("CRC")
    w("    IRQ -> intc@%d" % irq["CRC"])
    w("")
    ncmp = len(d["cmp_codes"])
    w("// comparators: " + d["cmp_note"])
    w("cmp: dsPIC30.dsPIC33E_Comparator @ sysbus 0x0A80")
    w("    adc: adc1")
    w("    count: %d" % ncmp)
    w('    inputPlus: "%s"' % d["cmp_plus"])
    w('    inputMinus: "%s"' % d["cmp_minus"])
    if d.get("cmp_gm"):
        w("    layoutGM: true")
        w('    opampOutputs: "%s"' % d["opamp_outputs"])
        w("    vrefChannel: %d" % d["vref_channel"])
    pmdline("CMP")
    w("    IRQ -> intc@%d" % irq["CMP"])
    for i, code in enumerate(d["cmp_codes"]):
        # CMP1-CMP4 are also PTG inputs 10-13
        extra = " | ptg@%d" % (10 + i) if d.get("ptg") and i < 4 else ""
        w("    %d -> pps@%d%s" % (i, 128 + code, extra))
    w("")
    if d.get("pwm"):
        pw = d["pwm"]
        w("// high-speed PWM: PWM1H/L ... PWM6H/L on " + pw["pins"].replace(",", ", "))
        w("pwm: dsPIC30.dsPIC33E_HSPWM @ sysbus 0x0C00")
        w("    system: system")
        w("    adc: adc1")
        w("    comparators: cmp")
        w('    pins: "%s"' % pw["pins"])
        for p in sorted(set(x[0].lower() for x in pw["pins"].split(","))):
            w("    port%s: port%s" % (p.upper(), p))
        pmdline("PWM")
        for g in range(6):
            dest = "intc@%d" % irq["PWM%d" % (g + 1)]
            if d.get("ptg") and g < 5:
                dest += " | ptg@%d" % (2 + g)
            w("    %d -> %s" % (12 + g, dest))
        w("    18 -> intc@%d" % irq["PSEM"])
        w("    19 -> intc@%d" % irq["PSESM"])
        if d.get("ptg"):
            w("    20 -> ptg@0")
        w("")
    for q in range(1, d.get("qei", 0) + 1):
        w("qei%d: dsPIC30.dsPIC33E_QEI @ sysbus 0x%04X" % (q, 0x1C0 if q == 1 else 0x5C0))
        w("    system: system")
        pmdline("QEI%d" % q)
        w("    IRQ -> intc@%d" % irq["QEI%d" % q])
        w("")
    if d.get("ctmu"):
        w("// CTMU: charges the ADC1 CH0 input; CTED1 = RB1, CTED2 = RB0 (edge source codes 3 and 2)")
        w("ctmu: dsPIC30.dsPIC33E_CTMU @ sysbus 0x033A")
        w("    adc: adc1")
        w("    capacitance: 5.0")
        w("")
    if d.get("ptg"):
        w("ptg: dsPIC30.dsPIC33E_PTG @ sysbus 0x0AC0")
        w("    system: system")
        w("    adc: adc1")
        w("    timer23: timer23")
        pmdline("PTG")
        w("    [32-37] -> intc@[%d, %d, %d, %d, %d, %d]" % (irq["PTG0"], irq["PTG1"], irq["PTG2"], irq["PTG3"],
                                                         irq["PTGSTEP"], irq["PTGWDT"]))
        w("")
    # pin select
    inputs = [kv.split("=")[0] for kv in d["rpinr"].split(",")]
    w("pps: dsPIC30.dsPIC33E_PPS @ sysbus 0x0680")
    w('    outputs: "%s"' % d["rpor"])
    w('    inputs: "%s"' % d["rpinr"])
    w("    system: system")
    for p in d["rp_ports"]:
        w("    port%s: port%s" % (p.upper(), p))
    targets = {"INT1": "intc@%d" % (INT_PIN_BASE + 1), "INT2": "intc@%d" % (INT_PIN_BASE + 2),
               "INT3": "intc@%d" % (INT_PIN_BASE + 3), "INT4": "intc@%d" % (INT_PIN_BASE + 4)}
    for n in range(2, d["timers"] + 1):
        pair = "timer%d%d" % (n - (n % 2 == 1), n - (n % 2 == 1) + 1)
        targets["T%dCK" % n] = "%s@%d" % (pair, 0 if n % 2 == 0 else 1)
    for i in range(1, d["ics"] + 1):
        targets["IC%d" % i] = "ic%d@0" % i
    for i in range(1, d["spis"] + 1):
        targets["SS%d" % i] = "spi%d@0" % i
    if d.get("ptg"):
        targets["INT2"] += " | ptg@15"
    if d.get("pwm"):
        targets["FLT1"] = "pwm@1"
        targets["FLT2"] = "pwm@2"
    for q in range(1, d.get("qei", 0) + 1):
        for k, name in enumerate(("QEA", "QEB", "INDX", "HOME")):
            targets["%s%d" % (name, q)] = "qei%d@%d" % (q, k)
    for idx, name in enumerate(inputs):
        if name in targets:
            w("    %d -> %s" % (idx, targets[name]))
    w("")
    w("// PADCFG1 (RTSECSEL): stored only")
    w("padcfg: Memory.ArrayMemory @ sysbus 0x0EFE")
    w("    size: 0x2")
    w("")
    return "\n".join(o)


def main():
    names = sys.argv[1:] or list(DEVICES)
    for n in names:
        path = "platforms/cpus/microchip/%s.repl" % n
        with open(path, "w") as f:
            f.write(gen(DEVICES[n]))
        print("wrote", path)


if __name__ == "__main__":
    main()
