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

DEVICES = [ATMEGA328P, ATMEGA2560, ATMEGA32U4]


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
    for d in DEVICES:
        path = os.path.join(out, d["name"] + ".repl")
        with open(path, "w") as f:
            f.write(generate(d))
        print("wrote", os.path.relpath(path, root))


if __name__ == "__main__":
    sys.exit(main())
