#!/usr/bin/env python3
# Copyright (c) 2026 embeddyn contributors
# This file is licensed under the MIT License.
"""Writes platforms/cpus/microchip/pic*.repl from Microchip's device packs (the EDC files edc/<PART>.PIC).

    python3 tools/pic/gen_platforms.py --packs <folder with unpacked PIC10-12Fxxx_DFP, PIC16Fxxx_DFP, ...> [part ...]

Register names, addresses, power-on values, writable bits and memory sizes come from the packs; which pins the peripherals
use is in CHIPS below, from the data sheets.
"""
import argparse
import re
import xml.etree.ElementTree as ET
from pathlib import Path

NS = "{http://crownking/edc}"
ROOT = Path(__file__).resolve().parents[2]

MID40 = dict(
    sheet="DS39582", core="midrange", watchdog="option-bit2", oscillator="fixed", frequency=20000000,
    ports={"A": dict(width=6, openDrain=0x10, analog="0:0 1:1 2:2 3:3 5:4"), "B": dict(interrupts="0:INT", changeMask=0xF0), "C": {}, "D": {},
           "E": dict(width=3, analog="0:5 1:6 2:7")},
    timer0="A4", timer1=dict(pin="C0"), timer2={}, ccp={1: "C2", 2: "C1"}, uart=1, mssp=1, adc=dict(family="pcfg8", ports="A E"), nvm=dict(row=4),
    missing="parallel slave port, comparators, SPI and I2C slave modes, synchronous USART")
MID28 = dict(MID40, ports={"A": MID40["ports"]["A"], "B": MID40["ports"]["B"], "C": {}}, adc=dict(family="pcfg8", ports="A"),
             missing="comparators, SPI and I2C slave modes, synchronous USART")
SMALL = dict(
    sheet="DS41190", core="midrange", watchdog="option-bit3", oscillator="12f675", frequency=4000000,
    ports={"GPIO": dict(width=6, inputOnly=8, analog="0:0 1:1 2:2 4:3", interrupts="2:INT", changeMask=0x3F)},
    timer0="GPIO2", timer1=dict(pin="GPIO5", gatePin="GPIO4"), adc=dict(family="ansel", ports="GPIO"), nvm={}, missing="the comparator")
PIC18X = dict(
    sheet="DS39631", core="pic18", watchdog="pic18", oscillator="18f4520", frequency=8000000,
    ports={"A": dict(analog="0:0 1:1 2:2 3:3 5:4"), "B": dict(analog="2:8 3:9 1:10 4:11 0:12", interrupts="0:INT0 1:INT1 2:INT2", changeMask=0xF0), "C": {}, "D": {},
           "E": dict(width=4, inputOnly=8, analog="0:5 1:6 2:7")},
    timer0="A4", timer1=dict(pin="C0"), timer2={}, timer3=dict(pin="C0"), ccp={1: "C2", 2: "C1"}, uart=1, mssp=1,
    adc=dict(family="pcfg4", ports="A B E"), nvm=dict(row=32, erase=64),
    missing="comparators, low-voltage detection, parallel slave port, the bridge modes of ECCP1, SPI and I2C slave modes, synchronous USART")
PIC18X28 = dict(PIC18X, ports={"A": PIC18X["ports"]["A"], "B": PIC18X["ports"]["B"], "C": {}, "E": dict(width=4, inputOnly=8)}, adc=dict(family="pcfg4", ports="A B"))
F1822 = dict(
    sheet="DS41413", core="enhanced", watchdog="wdtcon", oscillator="12f1822", frequency=32000000,
    ports={"A": dict(width=6, inputOnly=8, analog="0:0 1:1 2:2 4:3", interrupts="2:INT", changeMask=0x3F)},
    timer0="A2", timer1=dict(pin="A5", gatePin="A4"), timer2=dict(lastPrescale=64), ccp={1: "A2 CCP1SEL:A5"}, uart=1, mssp=1,
    adc=dict(inputs="29:temperature 30:dac 31:reference"), nvm=dict(row=16, erase=16),
    missing="comparator, DAC output, touch sensing, SR latch, modulator, the bridge modes of ECCP1, SPI and I2C slave modes, synchronous USART")
F1823 = dict(F1822, ports={**F1822["ports"], "C": dict(width=6, analog="0:4 1:5 2:6 3:7")}, ccp={1: "C5"})
F322 = dict(
    sheet="DS40001585", core="midrange", watchdog="wdtcon", oscillator="10f322", frequency=16000000,
    ports={"A": dict(width=4, inputOnly=8, analog="0:0 1:1 2:2", interrupts="2:INT", changeMask=0xF)},
    timer0="A2", timer2=dict(lastPrescale=64), pwm={1: "A0", 2: "A1"}, adc=dict(inputs="6:temperature 7:reference"), nvm=dict(row=16, erase=16),
    missing="the configurable logic cell, the numerically controlled oscillator and the complementary waveform generator")
BASE = dict(
    sheet="DS40001239", core="baseline", watchdog="option-bit2", oscillator="fixed", frequency=4000000,
    ports={"GPIO": dict(width=4, inputOnly=8, changeMask=0xB)}, timer0="GPIO2", missing="nothing but analog effects")

PIC18F4550 = dict(PIC18X, sheet="DS39632",
    ports={"A": dict(width=7, analog="0:0 1:1 2:2 3:3 5:4"), "B": PIC18X["ports"]["B"],
           "C": dict(inputOnly=0x30), "D": {}, "E": dict(width=4, inputOnly=8, analog="0:5 1:6 2:7")},
    missing="USB (the SIE, its SFRs keep what is written; the 1 KB USB RAM at 0x400-0x7FF is plain RAM), the streaming parallel port, "
            "comparators, low-voltage detection, the bridge modes of ECCP1, SPI and I2C slave modes, synchronous USART, the 96 MHz PLL "
            "and CPUDIV (HSPLL/ECPLL modes: set `frequency` to the CPU clock, e.g. 48000000)",
    post=lambda t: _access_bank(re.sub(r'    ram: "([^"]+)"', lambda m: f'    ram: "{m[1]} 400-7FF"' if "400-7FF" not in m[1] else m[0], t)
                                .replace("1024 bytes of RAM", "2048 bytes of RAM (1 KB of it the USB RAM)")))
PIC18F45K22 = dict(PIC18X, sheet="DS40001412", oscillator="fixed", frequency=16000000, watchdog="",
    ports={"A": dict(analog="0:0 1:1 2:2 3:3 5:4"),
           "B": dict(analog="0:12 1:10 2:8 3:9 4:11 5:13", interrupts="0:INT0 1:INT1 2:INT2", changeMask=0xF0),
           "C": dict(analog="2:14 3:15 4:16 5:17 6:18 7:19"),
           "D": dict(analog="0:20 1:21 2:22 3:23 4:24 5:25 6:26 7:27"),
           "E": dict(width=4, inputOnly=8, analog="0:5 1:6 2:7")},
    timer0="A4", timer1=dict(pin="C0"), timer3=dict(pin="C0"), ccp={1: "C2", 2: "C1"}, uart=1, mssp=1,
    adc=dict(inputs="29:dac 30:reference"), nvm=dict(row=64, erase=64),
    missing="the watchdog (CONFIG2H has WDTEN<1:0> and WDTPS at bits 5:2, the model's \"pic18\" reads the PIC18F4520 layout), the clock "
            "tree (the core runs at `frequency`, 16 MHz = HFINTOSC; OSCCON/PLLEN are storage), CCPTMRS timer selection (the "
            "CCPs use Timer 1/2), CTMU, comparators, DAC output, SR latch, HLVD, the bridge modes of the ECCPs, SPI and I2C slave modes, "
            "synchronous EUSART",
    post=lambda t: _access_bank(t.replace("uart: PIC.PIC_USART @ sysbus\n    dataspace: dataspace\n",
                                          "uart: PIC.PIC_USART @ sysbus\n    dataspace: dataspace\n    number: 1\n")).rstrip() + "\n\n" + _k22_extra())


# PIC16F628A (DS40044): 18 pins. RA4 = T0CKI, open drain; RA5 = MCLR, input only; RB0 = INT; RB4-RB7 interrupt on change;
# RB1 = RX, RB2 = TX; RB3 = CCP1; RB6 = T1CKI (T1OSO), RB7 = T1OSI. No A/D converter, no MSSP, no self-write of the
# program memory (EECON1 has no EEPGD: it serves the 128-byte data EEPROM only). CONFIG: WDTE = bit 2.
PIC16F628A = dict(sheet="DS40044", core="midrange", watchdog="option-bit2", oscillator="fixed", frequency=4000000,
    ports={"A": dict(inputOnly=0x20, openDrain=0x10),
           "B": dict(interrupts="0:INT", changeMask=0xF0)},
    timer0="A4", timer1=dict(pin="B6"), timer2={}, ccp={1: "B3"}, uart=1, nvm=dict(row=1),
    missing="the comparators (CMCON keeps what is written; C1OUT/C2OUT read 0) and the voltage reference VRCON, "
            "the clock selection (the core runs at `frequency`: 4 MHz = INTOSC or a 4 MHz crystal; PCON.OSCF = 0, the 48 kHz "
            "mode, is not followed), synchronous USART, the Timer 1 oscillator as a crystal (T1OSCEN: RB6 counts)",
    post=lambda t: t.replace("16 pins.", "16 I/O pins (18-pin package)."))

# PIC16F1459 (DS40001639): 20 pins. RA0 = D+, RA1 = D- (input only when the USB module is off: digital inputs),
# RA3 = MCLR (input only), RA4 = AN3/T1G, RA5 = T1CKI; RB4 = AN10/SDI/SDA, RB5 = AN11/RX, RB6 = SCK/SCL, RB7 = TX;
# RC0-RC3 = AN4-AN7, RC1 = INT, RC5 = T0CKI/PWM1, RC6 = AN8/PWM2, RC7 = AN9/SDO. Interrupt on change: ports A and B.
# ADC channels 29 temperature, 30 DAC, 31 FVR (as the PIC12F1822). No data EEPROM, PWM1/PWM2 instead of CCPs, 32-word rows.
PIC16F1459 = dict(F1822, sheet="DS40001639", oscillator="fixed", frequency=16000000,
    ports={"A": dict(width=6, inputOnly=0x0B, analog="4:3", changeMask=0x3B),
           "B": dict(analog="4:10 5:11", changeMask=0xF0),
           "C": dict(analog="0:4 1:5 2:6 3:7 6:8 7:9", interrupts="1:INT")},
    timer0="C5", timer1=dict(pin="A5", gatePin="A4"), timer2=dict(lastPrescale=64), pwm={1: "C5", 2: "C6"}, ccp={}, uart=1, mssp=1,
    adc=dict(inputs="29:temperature 30:dac 31:reference"), nvm=dict(row=32, erase=32),
    missing="the USB module (its SFRs keep what is written; the 512-byte dual-port USB RAM is RAM), the active clock tuning, "
            "the clock selection (the core runs at `frequency`: 16 MHz = HFINTOSC with OSCCON.IRCF = 1111, which programs set; "
            "the power-on 500 kHz, IRCF/SCS switching, the 3x/4x PLL (48 MHz for USB: set `frequency` to 48000000) are not "
            "followed; OSCSTAT reads stable), the complementary waveform generator CWG1, the comparators C1/C2, the DAC output, "
            "the reference clock output, SPI and I2C slave modes, synchronous EUSART, the alternate pins of APFCON",
    post=lambda t: _f1459(t))


def _f1459(text):
    """The device file lists banks 0-6 (0x20-0x32F, shared with the USB module) as dual-port RAM (DPRDataSector), which the
    generator does not count: 512 bytes there + 512 bytes of GPR = the data sheet's 1024 bytes."""
    text, n = re.subn(r'(?m)^    ram: "330-36F ', '    ram: "20-7F A0-EF 120-16F 1A0-1EF 220-26F 2A0-2EF 320-36F ', text)
    assert n == 1
    return (text.replace("512 bytes of RAM, 22 pins.", "1024 bytes of RAM (512 of them dual-port, shared with USB), 17 I/O pins "
                         "(20-pin package: RA0, RA1, RA3-RA5, RB4-RB7, RC0-RC7).")
            .replace("and the EEPROM. `frequency`", "and the EEPROM (none on this part). `frequency`"))



def _access_bank(text):
    """Access bank 0x00-0x5F and 0xF60-0xFFF (PIC18F4550, PIC18F45K22; the PIC18 default is the 4520's 0x80)."""
    return re.sub(r'(cpu: CPU.PIC18 @ sysbus\n    cpuType: "[^"]+"\n)', lambda m: m[1] + "    accessSplit: 0x60\n", text)


def _k22_extra():
    """The PIC18F45K22's second set of timers, CCPs, EUSART and MSSP (DS40001412), which the table above cannot express."""
    o = []

    def add(name, kind, **values):
        o.append(f"{name}: {kind} @ sysbus")
        o.extend(f"    {k}: {v}" for k, v in values.items())
        o.append("")
    add("timer5", "PIC.PIC_Timer1", dataspace="dataspace", number=5, pin='"C2"')
    for n in (4, 6):
        add(f"timer{n}", "PIC.PIC_Timer2", dataspace="dataspace", number=n)
    for n, pin in ((3, "B5"), (4, "D1"), (5, "E2")):
        add(f"ccp{n}", "PIC.PIC_CCP", dataspace="dataspace", timer2="timer2", number=n, timer1="timer1", pin=f'"{pin}"')
    add("uart2", "PIC.PIC_USART", dataspace="dataspace", number=2)
    add("spi2", "PIC.PIC_SPI", dataspace="dataspace", timer2="timer2", number=2)
    add("i2c2", "PIC.PIC_I2C", dataspace="dataspace", number=2)
    return "\n".join(o)



# ---- popular parts batch 4 ----
CLOCK8 = ("the clock tree (the core runs at `frequency`, 8 MHz = the internal oscillator with OSCCON.IRCF = 111, which programs set; "
          "the power-on 4 MHz, IRCF/SCS switching, the 31 kHz LFINTOSC, two-speed start-up and the fail-safe monitor are not followed; "
          "OSCCON keeps what is written)")

# PIC16F84A (DS35007): 18 pins, 13 I/O. RA0-RA4 (RA4 = T0CKI, open drain), RB0 = INT, RB4-RB7 interrupt on change. No Timer 1/2,
# no USART, no A/D converter; 64-byte data EEPROM through EECON1 (no EEPGD); crystal/RC oscillator only, up to 20 MHz.
# CONFIG: FOSC1:0 = bits 1:0, WDTE = bit 2, nPWRTE = bit 3, CP = bits 13:4.
PIC16F84A = dict(sheet="DS35007", core="midrange", watchdog="option-bit2", oscillator="fixed", frequency=4000000,
    ports={"A": dict(width=5, openDrain=0x10), "B": dict(interrupts="0:INT", changeMask=0xF0)},
    timer0="A4", nvm=dict(row=1),
    missing="the EEPROM write interrupt (EEIE is INTCON bit 6, where the later parts have PEIE: EECON1.EEIF is set, no interrupt "
            "is taken), the oscillator modes (the core runs at `frequency`: 4 MHz, the crystal of most boards; up to 20 MHz)")

# PIC12F683 (DS41211): 8 pins. GP0 AN0, GP1 AN1, GP2 AN2/T0CKI/INT/CCP1, GP3 MCLR (input only), GP4 AN3/T1G, GP5 T1CKI.
# Timer 2 and CCP1 (on GP2) over the PIC12F675; OSCCON with IRCF (8 MHz internal) instead of OSCCAL; WDTCON; CMCON0/CMCON1.
PIC12F683 = dict(SMALL, sheet="DS41211", watchdog="option-bit3", oscillator="fixed", frequency=8000000,
    timer2={}, ccp={1: "GPIO2"},
    missing="the comparator (CMCON0/CMCON1 keep what is written), " + CLOCK8 + ", WDTCON (SWDTEN and the WDTPS prescaler: the "
            "watchdog is CONFIG.WDTE with the OPTION postscaler, about 18 ms), the ultra low-power wake-up, the Timer 1 gate source "
            "CMCON1.T1GSS",
    post=lambda t: _eedata(t))


def _eedata(t):
    """EEDAT is listed as EEDATA too, the name the NVM model reads (as batch 2 did for the PIC16F690)."""
    t, n = re.subn(r'(?m)^EEDAT ([^\n]*)EEDAT:0:8$', r'EEDATA \1EEDAT:0:8 EEDATA:0:8', t); assert n == 1
    return t.replace("\ncpu: CPU.PIC", "// EEDAT is listed as EEDATA (the name the NVM model reads).\n\ncpu: CPU.PIC", 1)

# PIC16F1827 (DS41391): 18 pins. RA0-RA7 (RA5 = MCLR, input only), RB0-RB7. RB0 = INT/T1G, RA4 = T0CKI, RB6 = T1CKI;
# AN0-AN4 = RA0-RA4, AN5 RB6, AN6 RB7, AN7 RB5, AN8 RB4, AN9 RB3, AN10 RB2, AN11 RB1. Interrupt on change: port B.
# APFCON0 (DS41391 register 12-1): CCP1SEL 0 = RB3 / 1 = RB0, CCP2SEL 0 = RB6 / 1 = RA7; RXDTSEL 0 = RB1, TXCKSEL 0 = RB2.
# CCP3 = RA3, CCP4 = RA4. Timers 2/4/6, two MSSPs, EUSART, 256 bytes of EEPROM.
F1827 = dict(F1822, sheet="DS41391",
    ports={"A": dict(width=8, inputOnly=0x20, analog="0:0 1:1 2:2 3:3 4:4"),
           "B": dict(analog="6:5 7:6 5:7 4:8 3:9 2:10 1:11", interrupts="0:INT", changeMask=0xFF)},
    timer0="A4", timer1=dict(pin="B6", gatePin="B0"), timer2=dict(lastPrescale=64),
    ccp={1: "B3 CCP1SEL:B0", 2: "B6 CCP2SEL:A7", 3: "A3", 4: "A4"}, uart=1, mssp=1,
    adc=dict(inputs="29:temperature 30:dac 31:reference"), nvm=dict(row=32, erase=32),
    missing="CCPTMRS (CCP1-CCP4 always use Timer 2 for PWM, the power-on choice), the comparators, DAC output, capacitive "
            "sensing, SR latch, data signal modulator, the bridge modes of ECCP1/ECCP2, SPI and I2C slave modes, synchronous EUSART, "
            "the alternate EUSART and SPI pins of APFCON",
    post=lambda t: t.rstrip() + "\n\n" + _second_set())

# PIC16F1829 (DS40001440): 20 pins. RA0-RA5 (RA3 = MCLR, input only), RB4-RB7, RC0-RC7. RA2 = INT/T0CKI/CCP3, RA5 = T1CKI,
# RA4 = T1G (T1GSEL 1: RA3); CCP1 = RC5, CCP2 = RC3 (CCP2SEL 1: RA5), CCP4 = RC6; AN0 RA0, AN1 RA1, AN2 RA2, AN3 RA4,
# AN4-AN7 = RC0-RC3, AN8 RC6, AN9 RC7, AN10 RB4, AN11 RB5. EUSART RX = RB5, TX = RB7 (APFCON0 0). Interrupt on change: ports A, B.
F1829 = dict(F1827, sheet="DS40001440",
    ports={"A": dict(width=6, inputOnly=0x08, analog="0:0 1:1 2:2 4:3", interrupts="2:INT", changeMask=0x3F),
           "B": dict(analog="4:10 5:11", changeMask=0xF0),
           "C": dict(analog="0:4 1:5 2:6 3:7 6:8 7:9")},
    timer0="A2", timer1=dict(pin="A5", gatePin="A4"), ccp={1: "C5", 2: "C3 CCP2SEL:A5", 3: "A2", 4: "C6"},
    missing=F1827["missing"].replace("the alternate EUSART and SPI pins of APFCON", "the alternate pins of APFCON other than CCP2"))

# PIC18F2550 (DS39632): the 28-pin PIC18F4550 (no port D, port E is RE3 only); AN0-AN4 = RA0-RA3, RA5; AN8-AN12 on port B.
PIC18F2550 = dict(PIC18F4550,
    ports={"A": PIC18F4550["ports"]["A"], "B": PIC18F4550["ports"]["B"], "C": dict(inputOnly=0x30), "E": dict(width=4, inputOnly=8)},
    adc=dict(family="pcfg4", ports="A B"))

def _second_set():
    """Timers 4 and 6 (PIR3 TMR4IF/TMR6IF) and MSSP2 (PIR4 SSP2IF) of the PIC16F1827/1829, which the table cannot express."""
    o = []
    for n in (4, 6):
        o += [f"timer{n}: PIC.PIC_Timer2 @ sysbus", "    dataspace: dataspace", f"    number: {n}", "    lastPrescale: 64", ""]
    o += ["spi2: PIC.PIC_SPI @ sysbus", "    dataspace: dataspace", "    timer2: timer2", "    number: 2", "",
          "i2c2: PIC.PIC_I2C @ sysbus", "    dataspace: dataspace", "    number: 2", ""]
    return "\n".join(o)


def _pins(text, wording):
    """The I/O pin count with the package (the header counts the port bits)."""
    text, n = re.subn(r", \d+ pins\. Data sheet", ", " + wording.rstrip(".") + ". Data sheet", text, count=1)
    assert n == 1
    return text


def _with_pins(table, wording):
    post = table.get("post")
    return dict(table, post=lambda t: _pins(post(t) if post else t, wording))

CHIPS = {
    "PIC10F200": BASE, "PIC10F202": BASE, "PIC10F320": F322, "PIC10F322": F322, "PIC12F629": dict(SMALL, adc=None), "PIC12F675": SMALL,
    "PIC16F873A": MID28, "PIC16F874A": MID40, "PIC16F876A": MID28, "PIC16F877A": MID40, "PIC12F1822": F1822, "PIC16F1823": F1823,
    "PIC16F628A": PIC16F628A, "PIC16F1459": PIC16F1459,
    "PIC18F2420": PIC18X28, "PIC18F2520": PIC18X28, "PIC18F4420": PIC18X, "PIC18F4520": PIC18X,
    "PIC18F4550": PIC18F4550, "PIC18F45K22": PIC18F45K22,
    "PIC16F84A": _with_pins(PIC16F84A, '13 I/O pins (18-pin package).'), "PIC12F683": _with_pins(PIC12F683, '6 I/O pins (8-pin package; GP3 is input only).'),
    "PIC16F1827": _with_pins(F1827, '16 I/O pins (18-pin package).'), "PIC16F1829": _with_pins(F1829, '18 I/O pins (20-pin package; port B is RB4-RB7).'),
    "PIC18F2550": _with_pins(PIC18F2550, '24 I/O pins (28-pin package; port E is RE3 only).'),
}
CORE16 = {"INDF", "INDF0", "INDF1", "PCL", "STATUS", "FSR", "FSR0L", "FSR0H", "FSR1L", "FSR1H", "BSR", "WREG", "PCLATH", "STKPTR", "TOSL", "TOSH"}


class Raw(str):
    """Written without quotes."""


def num(text, default=0):
    return int(text, 0) if text else default


def bits(text):
    """(power-on value, masks) of an EDC string such as "--0x0000", most significant bit first."""
    return text.rjust(8, "-")[-8:]


def mask(text, letters):
    return sum(1 << 7 - i for i, c in enumerate(bits(text)) if c in letters)


def fields(sfr):
    """[(name, bit, width)]; runs of one-bit fields CHS0, CHS1, ... become CHS."""
    out = []
    mode = next(iter(sfr.iter(NS + "SFRMode")), None)
    bit = 0
    for item in mode if mode is not None else ():
        if item.tag == NS + "AdjustPoint":
            bit += num(item.get(NS + "offset"))
        elif item.tag == NS + "SFRFieldDef":
            width = num(item.get(NS + "nzwidth"), 1)
            out.append([item.get(NS + "cname") or item.get(NS + "name"), bit, width])
            bit += width
    merged = []
    i = 0
    while i < len(out):
        name, at, width = out[i]
        m = re.match(r"^(.*?)(\d+)$", name)
        j = i + 1
        if m and width == 1:
            while j < len(out) and out[j][2] == 1 and out[j][0] == m[1] + str(int(m[2]) + j - i) and out[j][1] == at + j - i:
                j += 1
        if j - i > 1 and m[2] == "0":
            merged.append([m[1], at, j - i])
        else:
            merged += out[i:j]
        i = j
    return merged


def ranges(pairs):
    """Consecutive (address, target) pairs as "20-7F" or "F0-FF:70"."""
    out = []
    for a, to in sorted(pairs):
        if out and a == out[-1][1] + 1 and (to is None or to - out[-1][2] == a - out[-1][0]):
            out[-1][1] = a
        else:
            out.append([a, a, to])
    return " ".join(f"{a:X}-{b:X}" + ("" if to is None else f":{to:X}") for a, b, to in out)


def generate(part, path, s):
    root = ET.parse(path).getroot()
    is18 = s["core"] == "pic18"
    base = s["core"] == "baseline"

    def sectors(tag):
        return [(num(e.get(NS + "beginaddr")), num(e.get(NS + "endaddr")), e) for e in root.iter(NS + tag)]

    words = max(b for _, b, _ in sectors("CodeSector"))
    data = next(root.iter(NS + "DataSpace"))
    ram, mirrors, regions = set(), {}, {}
    for e in data.iter():
        if e.tag in (NS + "SFRDataSector", NS + "GPRDataSector", NS + "DPRDataSector") and e.get(NS + "regionid"):
            regions[e.get(NS + "regionid")] = num(e.get(NS + "beginaddr"))
    for e in data.iter(NS + "GPRDataSector"):
        a, b, shadow = num(e.get(NS + "beginaddr")), num(e.get(NS + "endaddr")), e.get(NS + "shadowidref")
        for x in range(a, b):
            if shadow:
                mirrors[x] = regions[shadow] + x - a
            else:
                ram.add(x)
    lines, known = [], set()
    for e in root.iter(NS + "SFRDef"):
        name, a = e.get(NS + "cname"), num(e.get(NS + "_addr"), None)
        if base and name in ("OPTION_REG", "TRISIO"):
            a = 0x1F00 if name == "OPTION_REG" else 0x1F06
        if a is None or a in known or (a >= 0x1000 and not base) or (name in CORE16 and not is18) or name.endswith("_SHAD") \
                or (is18 and (0xFD8 <= a <= 0xFEF or a >= 0xFF3)):
            continue
        known.add(a)
        access, por = e.get(NS + "access"), e.get(NS + "por")
        ro, so, co = mask(access, "r"), mask(access, "s"), mask(access, "c")
        extra = f" {so:02X} {co:02X}" if so or co else ""
        impl = mask(access, "nrsc" + ("w" if name.startswith(("TXREG", "EECON2", "PMCON2")) else ""))
        if name.startswith(("PORT", "GPIO")):
            ro = 0                      # reads come from the pins; bits of input-only pins have no driver
        lines.append(f"{name} {a:X} {mask(por, '1'):02X} {impl:02X} {ro:02X}{extra} " + " ".join(f"{n}:{b}" + (f":{w}" if w > 1 else "") for n, b, w in fields(e)))
    if not is18 and not base:
        for e in data.iter(NS + "Mirror"):
            a, n = num(e.get(NS + "_addr")), num(e.get(NS + "nzsize"))
            for x in range(a, a + n):
                to = (regions[e.get(NS + "regionidref")] & ~0x7F) | (x & 0x7F)
                if to in known and x not in known:
                    mirrors[x] = to
        if s["core"] == "enhanced":
            for bank in range(1, 32):
                mirrors[0x80 * bank + 0xB] = 0xB
                for x in range(0x70, 0x80):
                    mirrors[0x80 * bank + x] = x
        ram -= set(mirrors)
    config = sectors("ConfigFuseSector")[0][0]
    ee = sectors("EEDataSector")
    device = sectors("DeviceIDSector")
    calibration = sectors("CalDataZone")
    kb = f"{words // 1024} KB" if is18 else f"{words} words"
    ram_bytes = len(ram)
    pins = sum(p.get("width", 8) for p in s["ports"].values())
    o = [f"// Microchip {part}: {kb} of flash, {ram_bytes} bytes of RAM" + (f", {ee[0][1] - ee[0][0]} bytes of EEPROM" if ee else "") + f", {pins} pins. Data sheet: {s['sheet']}.",
         "// Made by tools/pic/gen_platforms.py from Microchip's device file; change the table there.",
         "//",
         ("// Program memory is at 0, data address a at 0xA00000 + a." if is18 else "// Program word w is at 2 * w, data address a at 0x200000 + a.")
         + " Load the .hex file of the compiler (sysbus LoadHEX): it has the",
         "// configuration bits, which select the oscillator and the watchdog, and the EEPROM. `frequency` of the data space is",
         "// the crystal." + (" Pins: porta 0 is RA0; input n sets its level, output n shows it." if "A" in s["ports"] else " Pins: gpio 0 is GP0; input n sets its level, output n shows it."),
         f"// Not modelled: {s['missing']}.", ""]

    def add(name, kind, where="sysbus", **values):
        o.append(f"{name}: {kind} @ {where}")
        for k, v in values.items():
            if v is None or v == "":
                continue
            o.append(f"    {k}: " + (f'"{v}"' if isinstance(v, str) and not isinstance(v, Raw) and k not in REFERENCES else str(v)))
        o.append("")

    def hexa(x):
        return Raw(f"0x{x:X}")

    if is18:
        add("cpu", "CPU.PIC18", cpuType=part.lower())
        add("flash", "Memory.MappedMemory", "sysbus 0x000000", size=hexa(words))
        add("userid", "PIC.PIC_Memory", "sysbus 0x200000", size=Raw("0x8"))
        add("config", "PIC.PIC_Memory", "sysbus 0x300000", size=Raw("0xE"))
        add("deviceid", "PIC.PIC_Memory", "sysbus 0x3FFFFE", size=Raw("0x2"), factory=f"0:{num(device[0][2].get(NS + 'value')):04X}")
        config_bus, data_bus, data_size = 0x300000, 0xA00000, 0x1002
        eeprom_bus, unit = 0xF00000, 1
    else:
        erased = 0xFFF if base else 0x3FFF
        add("cpu", "CPU.PIC12" if part.startswith("PIC12") else "CPU.PIC16", cpuType=part.lower(), core=s["core"], words=words)
        if base:
            add("flash", "Memory.MappedMemory", "sysbus 0x000000", size=hexa(2 * words))
            add("config", "PIC.PIC_Memory", "sysbus 0x1FFE", size=Raw("0x2"), erased=hexa(erased))
        else:
            first = config & ~0xF
            factory_id = f"6:{num(device[0][2].get(NS + 'value')):04X}" if device else ""
            add("flash", "Memory.MappedMemory", "sysbus 0x000000", size=hexa(2 * words))
            add("config", "PIC.PIC_Memory", f"sysbus {hexa(2 * first)}", size=Raw("0x20"), erased=hexa(erased), factory=factory_id)
        config_bus, data_bus, data_size, unit = 2 * config, 0x200000, 0x2000, 2
        eeprom_bus = 2 * ee[0][0] if ee else 0
    if ee:
        size = ee[0][1] - ee[0][0]
        add("eeprom", "PIC.PIC_Memory", f"sysbus {hexa(eeprom_bus)}", size=hexa(size * unit), erased=Raw("0xFFFF" if unit == 1 else "0xFF"))
    o += [f"dataspace: PIC.PIC_DataSpace @ sysbus {hexa(data_bus)}", "    cpu: cpu", "    flash: flash", *([f"    calibration: {hexa(0xC00 if base else 0x3480)}"] if calibration else []), f"    frequency: {s['frequency']}", f'    oscillator: "{s["oscillator"]}"',
          f'    watchdog: "{s["watchdog"]}"', f"    config: {hexa(config_bus)}", f'    ram: "{ranges((a, None) for a in ram)}"']
    if mirrors:
        o.append(f'    mirrors: "{ranges(mirrors.items())}"')
    o += ["    registers: '''"] + lines + ["'''", ""]
    ds = dict(dataspace="dataspace")
    for letter, p in s["ports"].items():
        add("gpio" if letter == "GPIO" else "port" + letter.lower(), "PIC.PIC_Port", **ds, letter=letter,
            **{k: hexa(v) if k in ("inputOnly", "openDrain", "changeMask") else v for k, v in p.items()})
    if s.get("timer0"):
        add("timer0", "PIC.PIC_Timer0", **ds, pin=s["timer0"])
    for n in (1, 3):
        if f"timer{n}" in s:
            add(f"timer{n}", "PIC.PIC_Timer1", **ds, number=n, **s[f"timer{n}"])
    if "timer2" in s:
        add("timer2", "PIC.PIC_Timer2", **ds, **s["timer2"])
    for kind in ("ccp", "pwm"):
        for n, pin in s.get(kind, {}).items():
            add(f"{kind}{n}", "PIC.PIC_CCP", **ds, timer2="timer2", number=n, **({"timer1": "timer1"} if "timer1" in s else {}), **({"timer3": "timer3"} if "timer3" in s else {}), pin=pin)
    if s.get("uart"):
        add("uart", "PIC.PIC_USART", **ds)
    if s.get("mssp"):
        add("spi", "PIC.PIC_SPI", **ds, timer2="timer2")
        add("i2c", "PIC.PIC_I2C", **ds)
    if s.get("adc"):
        add("adc", "PIC.PIC_ADC", **ds, **s["adc"])
    if "nvm" in s:
        add("nvm", "PIC.PIC_NVM", **ds, words=words, **({"eeprom": hexa(eeprom_bus), "eepromSize": ee[0][1] - ee[0][0]} if ee else {}), **s["nvm"])
    text = "\n".join(o).rstrip() + "\n"
    return s["post"](text) if s.get("post") else text


REFERENCES = ("dataspace", "timer1", "timer2", "timer3", "cpu")


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--packs", required=True, type=Path)
    p.add_argument("parts", nargs="*")
    a = p.parse_args()
    for part in [x.upper() for x in a.parts] or CHIPS:
        found = sorted(a.packs.rglob(f"{part}.PIC"))
        if not found:
            raise SystemExit(f"{part}: no edc file below {a.packs}")
        text = generate(part, found[-1], CHIPS[part])
        (ROOT / "platforms/cpus/microchip" / f"{part.lower()}.repl").write_text(text)
        print(part, len(text.splitlines()), "lines")


if __name__ == "__main__":
    main()
