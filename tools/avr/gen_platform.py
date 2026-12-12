#!/usr/bin/env python3
"""Generate the classic megaAVR platform descriptions (platforms/cpus/microchip/<device>.repl) from the
device tables below: register addresses (data space), interrupt vectors and pin functions from the
ATmega328P (DS40002061) and ATmega640/1280/2560 (DS40002211) datasheets.

Copyright (c) 2026 embeddyn contributors
This file is licensed under the MIT License.
"""
import os
import sys

DATA = 0x800000

ATMEGA328P = dict(
    name="atmega328p", title="ATmega328P: 32 KB flash, 2 KB SRAM, 1 KB EEPROM",
    flash=0x8000, sram=(0x100, 0x800), eeprom=1024, boot_start=0x7000,
    ports=[("b", 0x23, 8), ("c", 0x26, 7), ("d", 0x29, 8)],
    sys=dict(SMCR=0x53, MCUSR=0x54, MCUCR=0x55, SPMCSR=0x57, WDTCSR=0x60, CLKPR=0x61, PRR=0x64, OSCCAL=0x66,
             GPIOR0=0x3E, GPIOR1=0x4A, GPIOR2=0x4B, GTCCR=0x43, ACSR=0x50),
    wdt_vector=6,
    extint=dict(regs=dict(EICRA=0x69, EIMSK=0x3D, EIFR=0x3C, PCICR=0x68, PCIFR=0x3B, PCMSK0=0x6B, PCMSK1=0x6C, PCMSK2=0x6D),
                int_pins="portd.2 portd.3", int_vector=1, pcint_vector=3,
                pcint="portb.0 portb.1 portb.2 portb.3 portb.4 portb.5 portb.6 portb.7; "
                      "portc.0 portc.1 portc.2 portc.3 portc.4 portc.5 portc.6; "
                      "portd.0 portd.1 portd.2 portd.3 portd.4 portd.5 portd.6 portd.7"),
    timers=[
        dict(name="timer0", base=0x44, bits=8, tifr=0x35, timsk=0x6E, ovf=16, a=14, b=15, oca="portd.6", ocb="portd.5", t="portd.4"),
        dict(name="timer1", base=0x80, bits=16, tifr=0x36, timsk=0x6F, ovf=13, a=11, b=12, capt=10, oca="portb.1", ocb="portb.2", t="portd.5", icp="portb.0"),
        dict(name="timer2", base=0xB0, bits=8, tifr=0x37, timsk=0x70, ovf=9, a=7, b=8, oca="portb.3", ocb="portd.3", asynchronous=True, assr=0xB6),
    ],
    usarts=[dict(name="usart0", base=0xC0, rx=18, udre=19, tx=20)],
    spi=dict(base=0x4C, vector=17),
    twi=dict(base=0xB8, vector=24),
    adc=dict(base=0x78, vector=21, channels=8, temp8=True, mux5=False),
    eeprom_ctl=dict(base=0x3F, vector=22),
)

ATMEGA2560 = dict(
    name="atmega2560", title="ATmega2560: 256 KB flash, 8 KB SRAM, 4 KB EEPROM",
    flash=0x40000, sram=(0x200, 0x2000), eeprom=4096, boot_start=0x3E000,
    ports=[("a", 0x20, 8), ("b", 0x23, 8), ("c", 0x26, 8), ("d", 0x29, 8), ("e", 0x2C, 8), ("f", 0x2F, 8), ("g", 0x32, 6),
           ("h", 0x100, 8), ("j", 0x103, 8), ("k", 0x106, 8), ("l", 0x109, 8)],
    sys=dict(SMCR=0x53, MCUSR=0x54, MCUCR=0x55, SPMCSR=0x57, WDTCSR=0x60, CLKPR=0x61, PRR0=0x64, PRR1=0x65, OSCCAL=0x66,
             GPIOR0=0x3E, GPIOR1=0x4A, GPIOR2=0x4B, GTCCR=0x43, ACSR=0x50, XMCRA=0x74, XMCRB=0x75),
    wdt_vector=12,
    extint=dict(regs=dict(EICRA=0x69, EICRB=0x6A, EIMSK=0x3D, EIFR=0x3C, PCICR=0x68, PCIFR=0x3B, PCMSK0=0x6B, PCMSK1=0x6C, PCMSK2=0x6D),
                int_pins="portd.0 portd.1 portd.2 portd.3 porte.4 porte.5 porte.6 porte.7", int_vector=1, pcint_vector=9,
                pcint="portb.0 portb.1 portb.2 portb.3 portb.4 portb.5 portb.6 portb.7; "
                      "porte.0 portj.0 portj.1 portj.2 portj.3 portj.4 portj.5 portj.6; "
                      "portk.0 portk.1 portk.2 portk.3 portk.4 portk.5 portk.6 portk.7"),
    timers=[
        dict(name="timer0", base=0x44, bits=8, tifr=0x35, timsk=0x6E, ovf=23, a=21, b=22, oca="portb.7", ocb="portg.5", t="portd.7"),
        dict(name="timer1", base=0x80, bits=16, ch=3, tifr=0x36, timsk=0x6F, ovf=20, a=17, b=18, c=19, capt=16,
             oca="portb.5", ocb="portb.6", occ="portb.7", t="portd.6", icp="portd.4"),
        dict(name="timer2", base=0xB0, bits=8, tifr=0x37, timsk=0x70, ovf=15, a=13, b=14, oca="portb.4", ocb="porth.6", asynchronous=True, assr=0xB6),
        dict(name="timer3", base=0x90, bits=16, ch=3, tifr=0x38, timsk=0x71, ovf=35, a=32, b=33, c=34, capt=31,
             oca="porte.3", ocb="porte.4", occ="porte.5", t="porte.6", icp="porte.7"),
        dict(name="timer4", base=0xA0, bits=16, ch=3, tifr=0x39, timsk=0x72, ovf=45, a=42, b=43, c=44, capt=41,
             oca="porth.3", ocb="porth.4", occ="porth.5", t="porth.7", icp="portl.0"),
        dict(name="timer5", base=0x120, bits=16, ch=3, tifr=0x3A, timsk=0x73, ovf=50, a=47, b=48, c=49, capt=46,
             oca="portl.3", ocb="portl.4", occ="portl.5", t="portl.2", icp="portl.1"),
    ],
    usarts=[dict(name="usart0", base=0xC0, rx=25, udre=26, tx=27), dict(name="usart1", base=0xC8, rx=36, udre=37, tx=38),
            dict(name="usart2", base=0xD0, rx=51, udre=52, tx=53), dict(name="usart3", base=0x130, rx=54, udre=55, tx=56)],
    spi=dict(base=0x4C, vector=24),
    twi=dict(base=0xB8, vector=39),
    adc=dict(base=0x78, vector=29, channels=16, temp8=False, mux5=True),
    eeprom_ctl=dict(base=0x3F, vector=30),
)

ATMEGA32U4 = dict(
    name="atmega32u4", title="ATmega32U4: 32 KB flash, 2.5 KB SRAM, 1 KB EEPROM, full-speed USB device",
    flash=0x8000, sram=(0x100, 0xA00), eeprom=1024, boot_start=0x7000,
    ports=[("b", 0x23, 8), ("c", 0x26, 8), ("d", 0x29, 8), ("e", 0x2C, 8), ("f", 0x2F, 8)],
    sys=dict(SMCR=0x53, MCUSR=0x54, MCUCR=0x55, SPMCSR=0x57, WDTCSR=0x60, CLKPR=0x61, PRR0=0x64, PRR1=0x65, OSCCAL=0x66,
             RCCTRL=0x67, GPIOR0=0x3E, GPIOR1=0x4A, GPIOR2=0x4B, GTCCR=0x43, ACSR=0x50, OCDR=0x51,
             CLKSEL0=0xC5, CLKSEL1=0xC6, CLKSTA=0xC7),
    wdt_vector=12,
    extint=dict(regs=dict(EICRA=0x69, EICRB=0x6A, EIMSK=0x3D, EIFR=0x3C, PCICR=0x68, PCIFR=0x3B, PCMSK0=0x6B),
                int_pins="portd.0 portd.1 portd.2 portd.3 - - porte.6", int_vector=1, pcint_vector=9,
                pcint="portb.0 portb.1 portb.2 portb.3 portb.4 portb.5 portb.6 portb.7"),
    timers=[
        dict(name="timer0", base=0x44, bits=8, tifr=0x35, timsk=0x6E, ovf=23, a=21, b=22, oca="portb.7", ocb="portd.0", t="portd.7"),
        dict(name="timer1", base=0x80, bits=16, ch=3, tifr=0x36, timsk=0x6F, ovf=20, a=17, b=18, c=19, capt=16,
             oca="portb.5", ocb="portb.6", occ="portb.7", t="portd.6", icp="portd.4"),
        dict(name="timer3", base=0x90, bits=16, ch=3, tifr=0x38, timsk=0x71, ovf=35, a=32, b=33, c=34, capt=31,
             oca="portc.6", icp="portc.7"),
    ],
    usarts=[dict(name="usart1", base=0xC8, rx=25, udre=26, tx=27)],
    spi=dict(base=0x4C, vector=24),
    twi=dict(base=0xB8, vector=36),
    adc=dict(base=0x78, vector=29, channels=14, temp8=False, mux5=True, mux5_bit=5),
    eeprom_ctl=dict(base=0x3F, vector=30),
    extra="""timer4: AVR.AVR_Timer4 @ sysbus <0x8000BE, +0x7>
    outputA: "portc.7"
    outputB: "portb.6"
    outputD: "portd.7"
    0 -> cpu@41
    1 -> cpu@38
    2 -> cpu@39
    3 -> cpu@40

""" + "".join("""%s: AVR.AVR_RegisterAlias @ sysbus 0x%06X
    owner: timer4
    register: "%s"

""" % (r.lower(), 0x800000 + a, r) for r, a in (("OCR4A", 0xCF), ("OCR4B", 0xD0), ("OCR4C", 0xD1), ("OCR4D", 0xD2),
                                                ("DT4", 0xD4), ("TIMSK4", 0x72), ("TIFR4", 0x39))) + """usb: AVR.AVR_USB @ sysbus <0x8000D7, +0x1E>
    0 -> cpu@10
    1 -> cpu@11

pllcsr: AVR.AVR_RegisterAlias @ sysbus 0x800049
    owner: usb
    register: "PLLCSR"

pllfrq: AVR.AVR_RegisterAlias @ sysbus 0x800052
    owner: usb
    register: "PLLFRQ"
""",
)


def mxx4(name, flash, sram, eeprom, boot_start, timer3=False, usart1=True):
    """ATmega164P/324P/644P/1284P (DS40002070, DS40002071): ports A-D, INT0-2, four PCINT groups."""
    d = dict(
        name=name, title="%s: %d KB flash, %s KB SRAM, %s KB EEPROM" % (
            name.replace("atmega", "ATmega").upper().replace("ATMEGA", "ATmega"), flash // 1024,
            ("%g" % (sram / 1024.0)), ("%g" % (eeprom / 1024.0))),
        flash=flash, sram=(0x100, sram), eeprom=eeprom, boot_start=boot_start,
        ports=[("a", 0x20, 8), ("b", 0x23, 8), ("c", 0x26, 8), ("d", 0x29, 8)],
        sys=dict(SMCR=0x53, MCUSR=0x54, MCUCR=0x55, SPMCSR=0x57, WDTCSR=0x60, CLKPR=0x61, PRR0=0x64, OSCCAL=0x66,
                 GPIOR0=0x3E, GPIOR1=0x4A, GPIOR2=0x4B, GTCCR=0x43, ACSR=0x50, OCDR=0x51),
        wdt_vector=8,
        extint=dict(regs=dict(EICRA=0x69, EIMSK=0x3D, EIFR=0x3C, PCICR=0x68, PCIFR=0x3B, PCMSK0=0x6B, PCMSK1=0x6C,
                              PCMSK2=0x6D, PCMSK3=0x73),
                    int_pins="portd.2 portd.3 portb.2", int_vector=1, pcint_vector=4,
                    pcint="; ".join(" ".join("port%s.%d" % (p, i) for i in range(8)) for p in "abcd")),
        timers=[
            dict(name="timer0", base=0x44, bits=8, tifr=0x35, timsk=0x6E, ovf=18, a=16, b=17, oca="portb.3", ocb="portb.4", t="portb.0"),
            dict(name="timer1", base=0x80, bits=16, tifr=0x36, timsk=0x6F, ovf=15, a=13, b=14, capt=12,
                 oca="portd.5", ocb="portd.4", t="portb.1", icp="portd.6"),
            dict(name="timer2", base=0xB0, bits=8, tifr=0x37, timsk=0x70, ovf=11, a=9, b=10, oca="portd.7", ocb="portd.6",
                 asynchronous=True, assr=0xB6),
        ],
        usarts=[dict(name="usart0", base=0xC0, rx=20, udre=21, tx=22)],
        spi=dict(base=0x4C, vector=19),
        twi=dict(base=0xB8, vector=26),
        adc=dict(base=0x78, vector=24, channels=8, temp8=False, mux5=False),
        eeprom_ctl=dict(base=0x3F, vector=25),
    )
    if usart1:
        d["usarts"].append(dict(name="usart1", base=0xC8, rx=28, udre=29, tx=30))
    if timer3:
        d["sys"]["PRR1"] = 0x65
        d["timers"].append(dict(name="timer3", base=0x90, bits=16, tifr=0x38, timsk=0x71, ovf=34, a=32, b=33, capt=31,
                                oca="portb.6", ocb="portb.7", icp="portb.5"))
    return d


ATMEGA164P = mxx4("atmega164p", 0x4000, 0x400, 512, 0x3800)
ATMEGA324P = mxx4("atmega324p", 0x8000, 0x800, 1024, 0x7000)
ATMEGA644P = mxx4("atmega644p", 0x10000, 0x1000, 2048, 0xE000)
ATMEGA1284P = mxx4("atmega1284p", 0x20000, 0x4000, 4096, 0x1E000, timer3=True)

DEVICES = [ATMEGA328P, ATMEGA2560, ATMEGA32U4, ATMEGA164P, ATMEGA324P, ATMEGA644P, ATMEGA1284P]

# The older megaAVR generation (ATmega16/32, DS2466/DS2503): the newer-layout models live in a hidden shadow block at
# data 0xF000 + (their ATmega644P address); the old register addresses forward to them (AVR_ByteForward) or remap their
# bits (AVR_BitMapRegister). Vectors from avr-libc's iom16.h / iom32.h.
SHADOW = 0xF000


def legacy(name, title, flash, sram, eeprom, boot_start, v, se_bit=6, sm2_bit=7):
    return dict(name=name, title=title, flash=flash, sram=(0x60, sram), eeprom=eeprom, boot_start=boot_start, v=v,
                se_bit=se_bit, sm2_bit=sm2_bit)


ATMEGA16 = legacy("atmega16", "ATmega16/16A: 16 KB flash, 1 KB SRAM, 512 B EEPROM (older megaAVR register map)",
                  0x4000, 0x400, 512, 0x3800,
                  dict(INT0=1, INT1=2, INT2=18, T2COMP=3, T2OVF=4, T1CAPT=5, T1COMPA=6, T1COMPB=7, T1OVF=8, T0OVF=9,
                       SPI=10, RXC=11, UDRE=12, TXC=13, ADC=14, EE=15, ANA=16, TWI=17, T0COMP=19, SPM=20))
ATMEGA32 = legacy("atmega32", "ATmega32/32A: 32 KB flash, 2 KB SRAM, 1 KB EEPROM (older megaAVR register map)",
                  0x8000, 0x800, 1024, 0x7000,
                  dict(INT0=1, INT1=2, INT2=3, T2COMP=4, T2OVF=5, T1CAPT=6, T1COMPA=7, T1COMPB=8, T1OVF=9, T0COMP=10,
                       T0OVF=11, SPI=12, RXC=13, UDRE=14, TXC=15, ADC=16, EE=17, ANA=18, TWI=19, SPM=20),
                  se_bit=7, sm2_bit=6)     # the ATmega32 swaps SE and SM2 in MCUCR

LEGACY_DEVICES = [ATMEGA16, ATMEGA32]


def generate_legacy(d):
    v = d["v"]
    S = lambda a: h(SHADOW + a)  # noqa: E731
    L = []
    L.append("// %s" % d["title"])
    L.append("// Generated by tools/avr/gen_platform.py; edit the device table there.")
    L.append("//")
    L.append("// Bus: program memory at 0x000000 (byte addresses), data-space address a at 0x800000 + a.")
    L.append("// The peripheral models use the newer megaAVR register layout; they sit in a hidden shadow block at")
    L.append("// data 0x%04X + (ATmega644P address), and the old register addresses forward to them. The debugger" % SHADOW)
    L.append("// sees both. Not modelled: PINx writes toggle the pin here (the older parts ignore them).")
    L.append("// GPIO input n of the CPU is interrupt vector n. CPU clock: 16 MHz (PerformanceInMips 16).")
    L.append("")
    L.append("cpu: CPU.AVR @ sysbus")
    L.append('    cpuType: "%s"' % d["name"])
    L.append("    PerformanceInMips: 16")
    L.append("    SleepControlAddress: %s" % S(0x53))
    L.append("")
    L.append("flash: Memory.MappedMemory @ sysbus 0x000000")
    L.append("    size: 0x%X" % d["flash"])
    L.append("")
    # mapped memory must start and end on a 256-byte page: the first 0xA0 bytes of SRAM (0x60-0xFF) are an array memory
    L.append("sram_low: Memory.ArrayMemory @ sysbus %s" % h(0x60))
    L.append("    size: 0xA0")
    L.append("")
    end = 0x60 + d["sram"][1]          # first address after SRAM (0x460 on the ATmega16)
    L.append("sram: Memory.MappedMemory @ sysbus %s" % h(0x100))
    L.append("    size: 0x%X" % ((end & ~0xFF) - 0x100))
    L.append("")
    if end & 0xFF:                      # and so must its end: the last bytes are an array memory too
        L.append("sram_high: Memory.ArrayMemory @ sysbus %s" % h(end & ~0xFF))
        L.append("    size: 0x%X" % (end & 0xFF))
        L.append("")
    for (p, base) in (("a", 0x39), ("b", 0x36), ("c", 0x33), ("d", 0x30)):
        L.append("port%s: AVR.AVR_Port @ sysbus <%s, +0x3>" % (p, h(base)))
        L.append("")
    L.append("syscon: AVR.AVR_SystemControl @ sysbus")
    L.append("    cpu: cpu")
    L.append('    ports: "porta portb portc portd"')
    L.append("    bootStart: 0x%X" % d["boot_start"])
    L.append("")
    for reg, a in dict(SMCR=0x53, MCUSR=0x54, MCUCR=0x55, SPMCSR=0x57, WDTCSR=0x60, OSCCAL=0x66, GTCCR=0x43,
                       ACSR=0x50).items():
        alias(L, "shadow_" + reg.lower(), "syscon", reg, SHADOW + a)
    L.append("extint: AVR.AVR_ExternalInterrupts @ sysbus")
    L.append('    intPins: "portd.2 portd.3 portb.2"')
    L.append('    pcintPins: ""')
    L.append('    intVectors: "%d %d %d"' % (v["INT0"], v["INT1"], v["INT2"]))
    L.append("    pcintVector: -1")
    L.append("    0 -> cpu@%d" % v["INT0"])
    L.append("    1 -> cpu@%d" % v["INT1"])
    L.append("    2 -> cpu@%d" % v["INT2"])
    L.append("")
    for reg, a in dict(EICRA=0x69, EIMSK=0x3D, EIFR=0x3C).items():
        alias(L, "shadow_" + reg.lower(), "extint", reg, SHADOW + a)
    timers = [
        ("timer0", 0x44, 8, 0x35, 0x6E, dict(overflowVector=v["T0OVF"], compareAVector=v["T0COMP"]),
         dict(outputA="portb.3", clockPin="portb.0"), {0: v["T0OVF"], 1: v["T0COMP"]}),
        ("timer1", 0x80, 16, 0x36, 0x6F, dict(overflowVector=v["T1OVF"], compareAVector=v["T1COMPA"],
                                             compareBVector=v["T1COMPB"], captureVector=v["T1CAPT"]),
         dict(outputA="portd.5", outputB="portd.4", clockPin="portb.1", capturePin="portd.6"),
         {0: v["T1OVF"], 1: v["T1COMPA"], 2: v["T1COMPB"], 4: v["T1CAPT"]}),
        ("timer2", 0xB0, 8, 0x37, 0x70, dict(overflowVector=v["T2OVF"], compareAVector=v["T2COMP"]),
         dict(outputA="portd.7"), {0: v["T2OVF"], 1: v["T2COMP"]}),
    ]
    for name, base, bits, tifr, timsk, vec, pins, irq in timers:
        L.append("%s: AVR.AVR_Timer @ sysbus <%s, +0x%X>" % (name, S(base), 5 if bits == 8 else 14))
        L.append("    bits: %d" % bits)
        if name == "timer2":
            L.append("    asynchronous: true")
        for k, x in vec.items():
            L.append("    %s: %d" % (k, x))
        for k, x in pins.items():
            L.append('    %s: "%s"' % (k, x))
        for o, x in irq.items():
            L.append("    %d -> cpu@%d" % (o, x))
        L.append("")
        alias(L, "shadow_tifr" + name[-1], name, "TIFR", SHADOW + tifr)
        alias(L, "shadow_timsk" + name[-1], name, "TIMSK", SHADOW + timsk)
    alias(L, "shadow_assr", "timer2", "ASSR", SHADOW + 0xB6)
    L.append("usart: AVR.AVR_USART @ sysbus <%s, +0x7>" % S(0xC0))
    L.append("    rxVector: %d" % v["RXC"])
    L.append("    udreVector: %d" % v["UDRE"])
    L.append("    txVector: %d" % v["TXC"])
    L.append("    0 -> cpu@%d" % v["RXC"])
    L.append("    1 -> cpu@%d" % v["UDRE"])
    L.append("    2 -> cpu@%d" % v["TXC"])
    L.append("")
    L.append("spi: AVR.AVR_SPI @ sysbus <%s, +0x3>" % h(0x2D))
    L.append("    vector: %d" % v["SPI"])
    L.append("    IRQ -> cpu@%d" % v["SPI"])
    L.append("")
    L.append("twi: AVR.AVR_TWI @ sysbus <%s, +0x6>" % S(0xB8))
    L.append("    IRQ -> cpu@%d" % v["TWI"])
    L.append("")
    L.append("adc: AVR.AVR_ADC @ sysbus <%s, +0x8>" % S(0x78))
    L.append("    vector: %d" % v["ADC"])
    L.append("    channels: 8")
    L.append("    temperatureChannel8: false")
    L.append("    IRQ -> cpu@%d" % v["ADC"])
    L.append("")
    L.append("eeprom: AVR.AVR_EEPROM @ sysbus <%s, +0x4>" % S(0x3F))
    L.append("    size: %d" % d["eeprom"])
    L.append("    IRQ -> cpu@%d" % v["EE"])
    L.append("")
    L.append("// ---- the older register map, forwarded to the shadow block ----")
    L.append("")
    forwards = [("twbr", 0x20, 0xB8), ("twsr", 0x21, 0xB9), ("twar", 0x22, 0xBA), ("twdr", 0x23, 0xBB),
                ("adcl", 0x24, 0x78), ("adch", 0x25, 0x79), ("adcsra", 0x26, 0x7A), ("admux", 0x27, 0x7C),
                ("acsr", 0x28, 0x50), ("ubrrl", 0x29, 0xC4), ("ucsrb", 0x2A, 0xC1), ("ucsra", 0x2B, 0xC0),
                ("udr", 0x2C, 0xC6), ("eecr", 0x3C, 0x3F), ("eedr", 0x3D, 0x40), ("eearl", 0x3E, 0x41),
                ("eearh", 0x3F, 0x42), ("wdtcr", 0x41, 0x60), ("ocr2", 0x43, 0xB3), ("tcnt2", 0x44, 0xB2),
                ("icr1l", 0x46, 0x86), ("icr1h", 0x47, 0x87), ("ocr1bl", 0x48, 0x8A), ("ocr1bh", 0x49, 0x8B),
                ("ocr1al", 0x4A, 0x88), ("ocr1ah", 0x4B, 0x89), ("tcnt1l", 0x4C, 0x84), ("tcnt1h", 0x4D, 0x85),
                ("tccr1b", 0x4E, 0x81), ("osccal", 0x51, 0x66), ("tcnt0", 0x52, 0x46), ("twcr", 0x56, 0xBC),
                ("spmcr", 0x57, 0x57), ("ocr0", 0x5C, 0x47)]
    for name, a, t in forwards:
        L.append("%s: AVR.AVR_ByteForward @ sysbus %s" % (name, h(a)))
        L.append("    target: %s" % S(t))
        L.append("")
    L.append("ubrrh_ucsrc: AVR.AVR_UrselRegister @ sysbus %s" % h(0x40))
    L.append("    ubrrh: %s" % S(0xC5))
    L.append("    ucsrc: %s" % S(0xC2))
    L.append("")

    def bitmap(name, address, items):
        L.append("%s: AVR.AVR_BitMapRegister @ sysbus %s" % (name, h(address)))
        L.append('    map: "%s"' % " ".join(items))
        L.append("")

    def m(src, target, bit, w1c=False):
        return "%d:0x%06X%s.%d" % (src, DATA + SHADOW + target, "!" if w1c else "", bit)

    # ASSR: AS2 (bit 3) is AS2 of the newer ASSR (bit 5); the update-busy flags read 0
    bitmap("assr", 0x42, [m(3, 0xB6, 5)])
    # TCCR2/TCCR0: FOC b7, WGMn0 b6, COMn1:0 b5:4, WGMn1 b3, CS b2:0 -> TCCRnA (COM b7:6, WGM b1:0) + TCCRnB (FOC b7, CS)
    for name, address, a, b in (("tccr2", 0x45, 0xB0, 0xB1), ("tccr0", 0x53, 0x44, 0x45)):
        bitmap(name, address, [m(7, b, 7), m(6, a, 0), m(5, a, 7), m(4, a, 6), m(3, a, 1),
                               m(2, b, 2), m(1, b, 1), m(0, b, 0)])
    # TCCR1A: COM1A b7:6, COM1B b5:4, FOC1A b3, FOC1B b2, WGM11:10 b1:0 -> TCCR1A + TCCR1C (FOC1A b7, FOC1B b6)
    bitmap("tccr1a", 0x4F, [m(7, 0x80, 7), m(6, 0x80, 6), m(5, 0x80, 5), m(4, 0x80, 4), m(3, 0x82, 7), m(2, 0x82, 6),
                            m(1, 0x80, 1), m(0, 0x80, 0)])
    # SFIOR: ADTS2:0 b7:5 -> ADCSRB b2:0, ACME b3 -> ADCSRB b6, PUD b2 -> MCUCR b4, PSR2 b1 -> GTCCR b1, PSR10 b0 -> GTCCR b0
    bitmap("sfior", 0x50, [m(7, 0x7B, 2), m(6, 0x7B, 1), m(5, 0x7B, 0), m(3, 0x7B, 6), m(2, 0x55, 4),
                           m(1, 0x43, 1), m(0, 0x43, 0)])
    # MCUCSR: JTD b7 -> MCUCR b7, ISC2 b6 -> EICRA ISC20 (ISC21 always 1: INT2 is edge-only), reset flags b4:0
    bitmap("mcucsr", 0x54, [m(7, 0x55, 7), m(6, 0x69, 4), "+0x%06X.5" % (DATA + SHADOW + 0x69)] +
           [m(i, 0x54, i) for i in range(5)])
    # MCUCR: SM2 b7, SE b6 (ATmega32: SE b7, SM2 b6), SM1 b5, SM0 b4 -> SMCR (SM2:0 b3:1, SE b0);
    # ISC11:00 b3:0 -> EICRA b3:0
    bitmap("mcucr", 0x55, [m(d["sm2_bit"], 0x53, 3), m(d["se_bit"], 0x53, 0), m(5, 0x53, 2), m(4, 0x53, 1)] +
           [m(i, 0x69, i) for i in range(4)])
    # TIFR / TIMSK: one register for three timers
    pos = [(0, 0x35, 0), (1, 0x35, 1), (2, 0x36, 0), (3, 0x36, 2), (4, 0x36, 1), (5, 0x36, 5), (6, 0x37, 0), (7, 0x37, 1)]
    bitmap("tifr", 0x58, [m(s_, t, b, True) for s_, t, b in pos])
    bitmap("timsk", 0x59, [m(s_, t + 0x39, b) for s_, t, b in pos])
    # GIFR / GICR (GIMSK on the ATmega32): INT1 b7, INT0 b6, INT2 b5; GICR IVSEL b1, IVCE b0 -> MCUCR
    bitmap("gifr", 0x5A, [m(7, 0x3C, 1, True), m(6, 0x3C, 0, True), m(5, 0x3C, 2, True)])
    bitmap("gicr", 0x5B, [m(7, 0x3D, 1), m(6, 0x3D, 0), m(5, 0x3D, 2), m(1, 0x55, 1), m(0, 0x55, 0)])
    return "\n".join(L)



def h(v):
    return "0x%06X" % (DATA + v)


def alias(lines, name, owner, register, address):
    lines.append('%s: AVR.AVR_RegisterAlias @ sysbus %s' % (name, h(address)))
    lines.append('    owner: %s' % owner)
    lines.append('    register: "%s"' % register)
    lines.append('')


def generate(d):
    L = []
    L.append("// %s" % d["title"])
    L.append("// Generated by tools/avr/gen_platform.py; edit the device table there.")
    L.append("//")
    L.append("// Bus: program memory at 0x000000 (byte addresses), data-space address a at 0x800000 + a.")
    L.append("// GPIO input n of the CPU is interrupt vector n. CPU clock: 16 MHz (PerformanceInMips 16, one")
    L.append("// \"instruction\" per AVR cycle); change frequency/PerformanceInMips together for other clocks.")
    L.append("")
    L.append("cpu: CPU.AVR @ sysbus")
    L.append('    cpuType: "%s"' % d["name"])
    L.append("    PerformanceInMips: 16")
    L.append("")
    L.append("flash: Memory.MappedMemory @ sysbus 0x000000")
    L.append("    size: 0x%X" % d["flash"])
    L.append("")
    L.append("sram: Memory.MappedMemory @ sysbus %s" % h(d["sram"][0]))
    L.append("    size: 0x%X" % d["sram"][1])
    L.append("")
    for (p, base, width) in d["ports"]:
        L.append("port%s: AVR.AVR_Port @ sysbus <%s, +0x3>" % (p, h(base)))
        if width != 8:
            L.append("    width: %d" % width)
        L.append("")
    ports = " ".join("port" + p for (p, _, _) in d["ports"])
    L.append("syscon: AVR.AVR_SystemControl @ sysbus")
    L.append("    cpu: cpu")
    L.append('    ports: "%s"' % ports)
    L.append("    watchdogVector: %d" % d["wdt_vector"])
    L.append("    bootStart: 0x%X" % d["boot_start"])
    L.append("    IRQ -> cpu@%d" % d["wdt_vector"])
    L.append("")
    for reg, a in d["sys"].items():
        alias(L, reg.lower(), "syscon", reg, a)
    e = d["extint"]
    L.append("extint: AVR.AVR_ExternalInterrupts @ sysbus")
    L.append('    intPins: "%s"' % e["int_pins"])
    L.append('    pcintPins: "%s"' % e["pcint"])
    L.append("    intVector: %d" % e["int_vector"])
    L.append("    pcintVector: %d" % e["pcint_vector"])
    nint = len(e["int_pins"].split())
    for i in range(nint):
        L.append("    %d -> cpu@%d" % (i, e["int_vector"] + i))
    for g in range(len(e["pcint"].split(";"))):
        L.append("    %d -> cpu@%d" % (8 + g, e["pcint_vector"] + g))
    L.append("")
    for reg, a in e["regs"].items():
        alias(L, reg.lower(), "extint", reg, a)
    for t in d["timers"]:
        size = 5 if t["bits"] == 8 else 14
        L.append("%s: AVR.AVR_Timer @ sysbus <%s, +0x%X>" % (t["name"], h(t["base"]), size))
        L.append("    bits: %d" % t["bits"])
        if t.get("ch", 2) != 2:
            L.append("    channels: %d" % t["ch"])
        if t.get("asynchronous"):
            L.append("    asynchronous: true")
        L.append("    overflowVector: %d" % t["ovf"])
        L.append("    compareAVector: %d" % t["a"])
        L.append("    compareBVector: %d" % t["b"])
        if "c" in t:
            L.append("    compareCVector: %d" % t["c"])
        if "capt" in t:
            L.append("    captureVector: %d" % t["capt"])
        for key, param in (("oca", "outputA"), ("ocb", "outputB"), ("occ", "outputC"), ("t", "clockPin"), ("icp", "capturePin")):
            if key in t:
                L.append('    %s: "%s"' % (param, t[key]))
        L.append("    0 -> cpu@%d" % t["ovf"])
        L.append("    1 -> cpu@%d" % t["a"])
        L.append("    2 -> cpu@%d" % t["b"])
        if "c" in t:
            L.append("    3 -> cpu@%d" % t["c"])
        if "capt" in t:
            L.append("    4 -> cpu@%d" % t["capt"])
        L.append("")
        n = t["name"][-1]
        alias(L, "tifr" + n, t["name"], "TIFR", t["tifr"])
        alias(L, "timsk" + n, t["name"], "TIMSK", t["timsk"])
        if "assr" in t:
            alias(L, "assr", t["name"], "ASSR", t["assr"])
    for u in d["usarts"]:
        L.append("%s: AVR.AVR_USART @ sysbus <%s, +0x7>" % (u["name"], h(u["base"])))
        L.append("    rxVector: %d" % u["rx"])
        L.append("    udreVector: %d" % u["udre"])
        L.append("    txVector: %d" % u["tx"])
        L.append("    0 -> cpu@%d" % u["rx"])
        L.append("    1 -> cpu@%d" % u["udre"])
        L.append("    2 -> cpu@%d" % u["tx"])
        L.append("")
    s = d["spi"]
    L.append("spi: AVR.AVR_SPI @ sysbus <%s, +0x3>" % h(s["base"]))
    L.append("    vector: %d" % s["vector"])
    L.append("    IRQ -> cpu@%d" % s["vector"])
    L.append("")
    t = d["twi"]
    L.append("twi: AVR.AVR_TWI @ sysbus <%s, +0x6>" % h(t["base"]))
    L.append("    IRQ -> cpu@%d" % t["vector"])
    L.append("")
    a = d["adc"]
    L.append("adc: AVR.AVR_ADC @ sysbus <%s, +0x8>" % h(a["base"]))
    L.append("    vector: %d" % a["vector"])
    L.append("    channels: %d" % a["channels"])
    if not a["temp8"]:
        L.append("    temperatureChannel8: false")
    if a["mux5"]:
        L.append("    mux5: true")
    if a.get("mux5_bit", 3) != 3:
        L.append("    mux5Bit: %d" % a["mux5_bit"])
    L.append("    IRQ -> cpu@%d" % a["vector"])
    L.append("")
    ee = d["eeprom_ctl"]
    L.append("eeprom: AVR.AVR_EEPROM @ sysbus <%s, +0x4>" % h(ee["base"]))
    L.append("    size: %d" % d["eeprom"])
    L.append("    IRQ -> cpu@%d" % ee["vector"])
    L.append("")
    if "extra" in d:
        L.append(d["extra"])
    return "\n".join(L)


def main():
    root = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..")
    out = os.path.join(root, "platforms", "cpus", "microchip")
    for d in DEVICES + LEGACY_DEVICES:
        path = os.path.join(out, d["name"] + ".repl")
        with open(path, "w") as f:
            f.write(generate_legacy(d) if d in LEGACY_DEVICES else generate(d))
        print("wrote", os.path.relpath(path, root))


if __name__ == "__main__":
    sys.exit(main())
