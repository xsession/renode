#!/usr/bin/env python3
"""Generate the classic and reduced-core tinyAVR platform descriptions (platforms/cpus/microchip/attiny<n>.repl) from
the ATDF files of Microchip's ATtiny device pack (Microchip.ATtiny_DFP, Apache-2.0):

    gen_tiny.py <unpacked ATtiny_DFP> [attiny85 ...]

These parts scatter their registers over the I/O space, differently on almost every part. The peripheral models use
one layout each, so they sit in a shadow block at data 0xF000 and every register of the part forwards to them:
a register with the model's bit layout byte by byte (AVR_ByteForward), the others bit by bit (AVR_BitMapRegister),
matched by the bit field names of the ATDF. Bits without a model are kept as storage (read back what was written).

What the ATDF lacks (pins of some older parts, ADC channel and reference tables, the spelling of a few bit fields)
is in the tables below, from the datasheets. The AVRxt tinies come from gen_tiny_xt.py.

Copyright (c) 2026 embeddyn contributors
This file is licensed under the MIT License.
"""
import glob
import os
import re
import sys
import xml.etree.ElementTree as ET

DATA = 0x800000
SHADOW = 0xF000
STORE = 0xF400          # storage for register bits without a model: STORE + data address
CLOCK = 8000000         # calibrated RC oscillator, prescaler off (CKDIV8 unprogrammed, or CLKPR/CLKPSR = 0)

# no SRAM (11, 12, 15), an older register generation (26) or a boost-converter part (43U)
SKIP = {"attiny11", "attiny12", "attiny15", "attiny26", "attiny43u"}

# parts whose ATDF has no pin signals: the same silicon's sibling, or the functions from the datasheet
SIBLING = {"attiny24": "attiny24a", "attiny44": "attiny44a", "attiny84": "attiny84a",
           "attiny261a": "attiny261", "attiny461a": "attiny461", "attiny861a": "attiny861"}


def span(port, count, first=0):
    return ["%s.%d" % (port, i) for i in range(first, first + count)]


PINS_2313 = dict(INT=["portd.2", "portd.3"], PCINT=[span("portb", 8), span("porta", 3), span("portd", 7)],
                 OC0A="portb.2", OC0B="portd.5", OC1A="portb.3", OC1B="portb.4", ICP1="portd.6", T0="portd.4",
                 T1="portd.5", USCK="portb.7", DI="portb.5", DO="portb.6", width=dict(a=3, b=8, d=7))
PINS = {
    "attiny2313": PINS_2313, "attiny2313a": PINS_2313, "attiny4313": PINS_2313,
    "attiny1634": dict(INT=["portc.2"], PCINT=[span("porta", 8), span("portb", 4), span("portc", 6)],
                       OC0A="portc.0", OC0B="porta.5", OC1A="portb.3", OC1B="porta.6", ICP1="portc.1",
                       USCK="portc.1", DI="portb.1", DO="portb.2", width=dict(a=8, b=4, c=6)),
    "attiny828": dict(INT=["portc.1", "portc.2"],
                      PCINT=[span("porta", 8), span("portb", 8), span("portc", 8), span("portd", 4)],
                      width=dict(a=8, b=8, c=8, d=4)),
    "attiny87": dict(INT=["portb.6", "porta.3"], PCINT=[span("porta", 8), span("portb", 8)], OC0A="porta.2",
                     ICP1="porta.4", width=dict(a=8, b=8)),
}
PINS["attiny167"] = PINS["attiny87"]

# ADC: channel table and reference table of AVR_ADC (datasheet, "Input Channel Selections" / "Voltage Reference Selections")
ADC_X5 = ("0-3 12:bandgap 13:gnd 15:temp", "vcc aref 1.1 - - - 2.56 2.56")
ADC_X4 = ("0-7 32:gnd 33:bandgap 34:temp", "vcc aref 1.1")
ADC_X61 = ("0-10 30:bandgap 31:gnd 63:temp", "vcc aref 1.1 - - - 2.56 -")
ADC_X41 = ("0-11 12:temp 13:bandgap 14:gnd 15:supply", "vcc 1.1 2.2 4.096 aref")
ADC = {"13": ("0-3", "vcc 1.1"), "25": ADC_X5, "45": ADC_X5, "85": ADC_X5, "24": ADC_X4, "44": ADC_X4, "84": ADC_X4,
       "261": ADC_X61, "461": ADC_X61, "861": ADC_X61, "441": ADC_X41, "841": ADC_X41,
       "1634": ("0-11 12:gnd 13:bandgap 14:temp", "vcc aref 1.1"),
       "48": ("0-7 8:temp 14:bandgap 15:gnd", "1.1 vcc"), "88": ("0-7 8:temp 14:bandgap 15:gnd", "1.1 vcc"),
       "828": ("0-27", "vcc 1.1"), "87": ("0-10 11:temp 12:bandgap 13:supply/4 14:gnd", "vcc 1.1 vcc 2.56"),
       "167": ("0-10 11:temp 12:bandgap 13:supply/4 14:gnd", "vcc 1.1 vcc 2.56"),
       "5": ("0-3", "vcc"), "10": ("0-3", "vcc"), "102": ("0-7", "vcc 1.1 2.2 4.3"), "104": ("0-7", "vcc 1.1 2.2 4.3"),
       "20": ("0-7 8:gnd 9:bandgap 10:temp", "vcc 1.1"), "40": ("0-11 12:gnd 13:bandgap 14:temp", "vcc 1.1")}

# register bits whose ATDF field names do not say what they are: part -> register -> {bit: model field}
#  - ATtiny2313A/4313: PCIE1/PCIE2 are missing in the ATDF's GIMSK; GIFR/GIMSK order is 0, 2, 1
#  - ATtinyx61: PCIE1 enables PCINT0-7 and 12-15, PCIE0 PCINT8-11 (here: PCIE1 both ports, PCIE0 nothing extra)
#  - Timer0 of x61/x8 and Timer1 of the ATtiny40: a CTC bit only, no waveform modes
#  - ATtiny20/40: TIMSK/TIFR name the overflow bits of both timers "TOIE"/"TOV"
PC2313 = {"GIMSK": {7: "INT1", 6: "INT0", 5: "PCIE0", 4: "PCIE2", 3: "PCIE1"},
          "GIFR": {7: "INTF1", 6: "INTF0", 5: "PCIF0", 4: "PCIF2", 3: "PCIF1"}}
X61 = {"GIMSK": {7: "INT1", 6: "INT0", 5: "PCIE0 PCIE1"}, "GIFR": {7: "INTF1", 6: "INTF0", 5: "PCIF0"},
       "TCCR0A": {0: "WGM01"}, "ADCSRB": {4: "REFS2", 3: "MUX5", 2: "ADTS2", 1: "ADTS1", 0: "ADTS0"}}
X8 = {"TCCR0A": {3: "WGM01", 2: "CS02", 1: "CS01", 0: "CS00"}}
T20 = {"TIMSK": {7: "ICIE1", 5: "OCIE1B", 4: "OCIE1A", 3: "TOIE1", 2: "OCIE0B", 1: "OCIE0A", 0: "TOIE0"},
       "TIFR": {7: "ICF1", 5: "OCF1B", 4: "OCF1A", 3: "TOV1", 2: "OCF0B", 1: "OCF0A", 0: "TOV0"}}
T40 = dict(T20, TCCR1A={3: "WGM11", 2: "CS12", 1: "CS11", 0: "CS10"})
BITS = {"attiny2313a": PC2313, "attiny4313": PC2313, "attiny48": X8, "attiny88": X8, "attiny20": T20, "attiny40": T40,
        "attiny828": {"ADMUXB": {5: "REFS0", 0: "MUX5"}}, "attiny10": {"ADMUX": {1: "MUX1", 0: "MUX0"}},
        "attiny5": {"ADMUX": {1: "MUX1", 0: "MUX0"}}}
for _n in ("261", "461", "861"):
    BITS["attiny" + _n] = BITS["attiny" + _n + "a"] = X61


def family(name):
    return re.match(r"attiny(\d+)", name).group(1)


def pin(pad):
    return "port%s.%s" % (pad[1].lower(), pad[2:])


def popbits(mask):
    return [i for i in range(8) if mask & (1 << i)]


class Device:
    def __init__(self, path):
        root = ET.parse(path).getroot()
        dev = root.find("devices/device")
        self.title = dev.get("name")
        self.name = self.title.lower()
        self.arch = dev.get("architecture")
        self.rc = self.arch == "AVR8L"
        self.mem = {}
        for space in dev.findall("address-spaces/address-space"):
            for seg in space.findall("memory-segment"):
                self.mem.setdefault(seg.get("name"), (int(seg.get("start"), 16), int(seg.get("size"), 16)))
                self.mem.setdefault(seg.get("type"), (int(seg.get("start"), 16), int(seg.get("size"), 16)))
        # registers by data address: name, size, fields {name: mask}; the same register may be listed by several modules
        self.regs = {}
        self.modules = set()
        for module in root.findall("modules/module"):
            if module.get("name") in ("FUSE", "LOCKBIT"):
                continue
            self.modules.add(module.get("name"))
            for r in module.iter("register"):
                a = int(r.get("offset"), 16)
                fields = {b.get("name"): int(b.get("mask"), 16) for b in r.findall("bitfield")}
                old = self.regs.get(a)
                if old and old[0] != r.get("name") and int(r.get("size")) < old[1]:
                    continue
                if old:
                    fields = dict(old[2], **fields)
                self.regs[a] = (r.get("name"), int(r.get("size")), fields)
        self.names = {v[0]: k for k, v in self.regs.items()}
        self.vectors = {}
        for i in dev.findall("interrupts/interrupt"):
            self.vectors.setdefault(i.get("name"), int(i.get("index")))
        self.signals = {}
        for module in dev.findall("peripherals/module"):
            for inst in module.findall("instance"):
                group = {}
                for s in inst.findall("signals/signal"):
                    group.setdefault((s.get("group") or "").strip() + (s.get("index") or ""), s.get("pad"))
                if group:
                    self.signals[inst.get("name")] = group

    def vector(self, *patterns):
        for p in patterns:
            for name, index in self.vectors.items():
                if re.fullmatch(p, name):
                    return index
        return None


class Pins:
    """Pin functions of a part: from its ATDF, its sibling's or the PINS table."""

    def __init__(self, d, devices):
        table = PINS.get(d.name)
        s = d.signals or (devices[SIBLING[d.name]].signals if d.name in SIBLING else {})
        self.fn = {}
        if table:
            self.int_pins, self.pcint, self.width = table["INT"], table["PCINT"], table["width"]
            self.fn = {k: v for k, v in table.items() if isinstance(v, str)}
            return
        if not s:
            raise SystemExit("%s: no pin data" % d.name)
        self.width = {}
        for inst, group in s.items():
            if inst.startswith("PORT"):
                self.width[inst[-1].lower()] = 1 + max(int(k[1:]) for k in group)
        ext = s["EXINT"]
        self.int_pins = [pin(ext[k]) for k in ("INT0", "INT1") if k in ext] or [pin(ext["INT"])]
        pcint = {int(k[5:]): pin(v) for k, v in ext.items() if k.startswith("PCINT")}
        self.pcint = [[pcint.get(8 * g + b, "-") for b in range(8)] for g in range(max(pcint) // 8 + 1)]
        for inst, group in s.items():
            if re.fullmatch(r"TC\d", inst):
                n = inst[2]
                for key, names in (("OC%sA" % n, ("OC%sA" % n, "OCA")), ("OC%sB" % n, ("OC%sB" % n, "OCB")),
                                   ("OC%sD" % n, ("OC%sD" % n,)), ("T" + n, ("T" + n, "T")), ("ICP" + n, ("ICP" + n, "ICP"))):
                    for k in names:
                        if k in group:
                            self.fn[key] = pin(group[k])
                            break
            elif inst == "USI":
                for key in ("USCK", "DI", "DO"):
                    self.fn[key] = pin(group[key])


class Platform:
    def __init__(self, d, pins):
        self.d = d
        self.pins = pins
        self.out = []
        self.whole = {}     # register name -> shadow address
        self.fields = {}    # field name -> (shadow address, bit, write one to clear)
        self.next = SHADOW
        self.constants = {}     # register name -> [(address, bit)]: always written as 1

    def block(self, *lines):
        self.out.append("\n".join(x for x in lines if x))

    def alloc(self, size):
        a = self.next
        self.next += (size + 15) & ~15
        return a

    def alias(self, name, owner, register, address):
        self.block("%s: AVR.AVR_RegisterAlias @ sysbus 0x%06X" % (name, DATA + address), "    owner: %s" % owner,
                   '    register: "%s"' % register)

    def field(self, name, address, bits, w1c=False):
        """name -> consecutive bits; "X" with several bits also answers to X0, X1, ..."""
        bits = list(bits)
        self.fields[name] = [(address, b, w1c) for b in bits]
        for i, b in enumerate(bits):
            self.fields.setdefault("%s%d" % (name, i), [(address, b, w1c)])

    # ---- peripherals ----

    def system(self):
        d = self.d
        base = self.alloc(16)
        wdt = d.vector("WDT.*")
        ccp = "WDCE" not in next(f for n, s, f in d.regs.values() if n in ("WDTCR", "WDTCSR"))
        ports = " ".join("port" + p for p in sorted(self.pins.width))
        self.block("syscon: AVR.AVR_SystemControl @ sysbus", "    cpu: cpu", "    frequency: %d" % CLOCK, '    ports: "%s"' % ports,
                   "    watchdogVector: %d" % wdt, "    bootStart: 0", "    watchdogCcp: true" if ccp else "",
                   "    IRQ -> cpu@%d" % wdt)
        for i, reg in enumerate(("SMCR", "MCUSR", "MCUCR", "WDTCSR", "CLKPR")):
            self.alias("shadow_" + reg.lower(), "syscon", reg, base + i)
        self.sleep = base
        self.field("SE", base, [0])
        self.field("SM", base, [1, 2, 3])
        self.whole["MCUSR"] = self.whole["RSTFLR"] = base + 1
        self.field("PUD", base + 2, [4])
        self.whole["WDTCSR"] = self.whole["WDTCR"] = base + 3
        if "CLKPCE" in d.regs.get(d.names.get("CLKPR"), (0, 0, {}))[2]:
            self.whole["CLKPR"] = base + 4

    def extint(self):
        d, pins = self.d, self.pins
        base = self.alloc(16)
        ints = [d.vector("(EXT_)?INT%d" % i) for i in range(len(pins.int_pins))]
        groups = range(len(pins.pcint))
        if "PCINT" in d.vectors:
            pc = [d.vectors["PCINT"]] * len(groups)
        elif "PCINT_B" in d.vectors:
            pc = [d.vectors["PCINT_B"], d.vectors["PCINT_A"], d.vectors["PCINT_D"]]
        else:
            pc = [d.vectors["PCINT%d" % g] for g in groups]
        if d.name == "attiny2313":
            pins.pcint, pc = pins.pcint[:1], pc[:1]
        lines = ["extint: AVR.AVR_ExternalInterrupts @ sysbus", '    intPins: "%s"' % " ".join(pins.int_pins),
                 '    pcintPins: "%s"' % "; ".join(" ".join(g) for g in pins.pcint),
                 '    intVectors: "%s"' % " ".join(map(str, ints)), '    pcintVectors: "%s"' % " ".join(map(str, pc))]
        lines += ["    %d -> cpu@%d" % (i, v) for i, v in enumerate(ints)]
        lines += ["    %d -> cpu@%d" % (8 + g, v) for g, v in enumerate(pc) if pc.index(v) == g]
        self.block(*lines)
        for i, reg in enumerate(("EICRA", "EIMSK", "EIFR", "PCICR", "PCIFR", "PCMSK0", "PCMSK1", "PCMSK2", "PCMSK3")):
            if reg[:5] != "PCMSK" or int(reg[5]) < len(pc):
                self.alias("shadow_" + reg.lower(), "extint", reg, base + i)
                if reg[:5] == "PCMSK":
                    self.whole[reg] = base + i
        self.whole["PCMSK"] = base + 5
        self.field("ISC0", base, [0, 1])
        self.field("ISC1", base, [2, 3])
        self.field("INT", base + 1, [0, 1])
        self.field("INTF", base + 2, [0, 1], True)
        self.field("PCIE", base + 3, range(len(pc)))
        self.field("PCIF", base + 4, range(len(pc)), True)

    def timer(self, n):
        d, fn = self.d, self.pins.fn
        base = self.alloc(32)
        wide = any(d.regs[a][1] == 2 for name, a in d.names.items() if name == "TCNT%d" % n)
        vec = {k: d.vector("TIM(ER)?%d_%s" % (n, k)) for k in ("OVF", "COMPA", "COMPB", "CAPT")}
        lines = ["timer%d: AVR.AVR_Timer @ sysbus <0x%06X, +0x%X>" % (n, DATA + base, 14 if wide else 5), "    frequency: %d" % CLOCK,
                 "    bits: %d" % (16 if wide else 8)]
        for key, param in (("OVF", "overflowVector"), ("COMPA", "compareAVector"), ("COMPB", "compareBVector")):
            if vec[key] is not None:
                lines.append("    %s: %d" % (param, vec[key]))
        if wide and vec["CAPT"] is not None:
            lines.append("    captureVector: %d" % vec["CAPT"])
        for key, param in (("OC%dA", "outputA"), ("OC%dB", "outputB"), ("T%d", "clockPin"), ("ICP%d", "capturePin")):
            if key % n in fn and (wide or param != "capturePin"):
                lines.append('    %s: "%s"' % (param, fn[key % n]))
        for i, key in ((0, "OVF"), (1, "COMPA"), (2, "COMPB"), (4, "CAPT")):
            if vec[key] is not None and (wide or key != "CAPT"):
                lines.append("    %d -> cpu@%d" % (i, vec[key]))
        self.block(*lines)
        self.alias("shadow_tifr%d" % n, "timer%d" % n, "TIFR", base + 0x10)
        self.alias("shadow_timsk%d" % n, "timer%d" % n, "TIMSK", base + 0x11)
        for i, letter in enumerate("ABC" if wide else "AB"):
            self.whole["TCCR%d%s" % (n, letter)] = base + i
        if wide:
            for reg, o in (("TCNT%d", 4), ("ICR%d", 6), ("OCR%dA", 8), ("OCR%dB", 0xA)):
                self.whole[reg % n] = base + o
        else:
            self.whole.update({"TCNT%d" % n: base + 2, "TCNT%dL" % n: base + 2, "OCR%dA" % n: base + 3, "OCR%dB" % n: base + 4})
        self.field("CS%d" % n, base + 1, [0, 1, 2])
        self.field("WGM%d" % n, base, [0, 1])
        for f, b in (("TOV%d", 0), ("OCF%dA", 1), ("OCF%dB", 2), ("ICF%d", 5)):
            self.fields[f % n] = [(base + 0x10, b, True)]
        for f, b in (("TOIE%d", 0), ("OCIE%dA", 1), ("OCIE%dB", 2), ("ICIE%d", 5), ("TICIE%d", 5)):
            self.fields[f % n] = [(base + 0x11, b, False)]
        if not wide:    # capture exists only on the 16-bit model
            for f in ("ICF%d", "ICIE%d", "TICIE%d"):
                del self.fields[f % n]

    def high_speed_timer(self, tiny25):
        """Timer1 of the ATtiny25/45/85 and ATtiny261/461/861: AVR_Timer4 (the same block as on the ATmega32U4)."""
        d, fn = self.d, self.pins.fn
        base = self.alloc(32)
        vec = [d.vector("TIMER1_" + k) for k in ("OVF", "COMPA", "COMPB", "COMPD")]
        lines = ["timer1: AVR.AVR_Timer4 @ sysbus <0x%06X, +0x7>" % (DATA + base), "    frequency: %d" % CLOCK]
        for param, v in zip(("overflowVector", "compareAVector", "compareBVector", "compareDVector"), vec):
            lines.append("    %s: %d" % (param, -1 if v is None else v))
        for key, param in (("OC1A", "outputA"), ("OC1B", "outputB"), ("OC1D", "outputD")):
            if key in fn:
                lines.append('    %s: "%s"' % (param, fn[key]))
        lines += ["    tiny25: true" if tiny25 else "", "    pllClock: true"]
        lines += ["    %d -> cpu@%d" % (i, v) for i, v in enumerate(vec) if v is not None]
        self.block(*lines)
        for i, reg in enumerate(("OCR4A", "OCR4B", "OCR4C", "OCR4D", "DT4", "PLLCSR")):
            self.alias("shadow_" + reg.lower(), "timer1", reg, base + 7 + i)
        self.alias("shadow_tifr1", "timer1", "TIFR4", base + 0x10)
        self.alias("shadow_timsk1", "timer1", "TIMSK4", base + 0x11)
        self.whole.update({"TCNT1": base, "OCR1A": base + 7, "OCR1B": base + 8, "OCR1C": base + 9, "PLLCSR": base + 12})
        for f, b in (("TOV1", 2), ("OCF1A", 6), ("OCF1B", 5), ("OCF1D", 7)):
            self.fields[f] = [(base + 0x10, b, True)]
        for f, b in (("TOIE1", 2), ("OCIE1A", 6), ("OCIE1B", 5), ("OCIE1D", 7)):
            self.fields[f] = [(base + 0x11, b, False)]
        if tiny25:
            self.field("CTC1", base + 6, [7])
            self.field("PWM1A", base + 2, [1])
            self.field("PWM1B", base + 2, [0])
            self.field("COM1A", base + 2, [6, 7])
            self.field("COM1B", base + 2, [4, 5])
            self.field("CS1", base + 3, [0, 1, 2, 3])
        else:
            self.whole.update({"TC1H": base + 1, "OCR1D": base + 10, "DT1": base + 11})
            self.whole.update({"TCCR1" + c: base + 2 + i for i, c in enumerate("ABCDE")})

    def usart(self, n):
        d = self.d
        base = self.alloc(16)
        suffix = "" if n is None else str(n)
        prefix = "USART" + suffix
        v = [d.vector(prefix + "_RX", prefix + "_RXC"), d.vector(prefix + "_UDRE", prefix + "_DRE"),
             d.vector(prefix + "_TX", prefix + "_TXC")]
        self.block("usart%d: AVR.AVR_USART @ sysbus <0x%06X, +0x7>" % (n or 0, DATA + base), "    frequency: %d" % CLOCK,
                   "    rxVector: %d" % v[0], "    udreVector: %d" % v[1], "    txVector: %d" % v[2],
                   *["    %d -> cpu@%d" % (i, x) for i, x in enumerate(v)])
        for i, reg in enumerate(("UCSR%sA", "UCSR%sB", "UCSR%sC")):
            self.whole[reg % suffix] = base + i
        self.whole.update({"UBRR" + suffix: base + 4, "UBRR%sL" % suffix: base + 4, "UBRR%sH" % suffix: base + 5,
                           "UDR" + suffix: base + 6})

    def adc(self):
        d = self.d
        base = self.alloc(16)
        v = d.vector("ADC.*")
        inputs, references = ADC[family(d.name)]
        self.block("adc: AVR.AVR_ADC @ sysbus <0x%06X, +0xA>" % (DATA + base), "    frequency: %d" % CLOCK, "    vector: %d" % v,
                   '    inputs: "%s"' % inputs, '    references: "%s"' % references, "    IRQ -> cpu@%d" % v)
        eight = d.arch == "AVR8L" and "ADCH" not in d.names and d.regs[d.names.get("ADC", d.names.get("ADCL"))][1] == 1
        self.whole.update({"ADC": base, "ADCL": base + 1 if eight else base, "ADCH": base + 1, "ADCSRA": base + 2})
        if eight:   # 8-bit converter: the result register is the high byte of a left-adjusted conversion
            self.constants["ADCSRA"] = [(base + 4, 5)]
        self.field("ADTS", base + 3, [0, 1, 2])
        self.field("ADLAR", base + 4, [5])
        self.field("MUX", base + 8, range(6))
        self.field("REFS", base + 9, [0, 1, 2])

    def generate(self):
        d, pins = self.d, self.pins
        flash = d.mem["flash"][1]
        start, size = d.mem["ram"]
        eeprom = d.mem.get("EEPROM", (0, 0))[1]
        self.block("// %s: %s flash, %d B SRAM%s, %s core." % (
                       d.title, "%d KB" % (flash // 1024) if flash >= 1024 else "512 B", size,
                       ", %d B EEPROM" % eeprom if eeprom else "", "reduced AVRrc" if d.rc else "classic AVR"),
                   "// Bus: program memory at 0x000000; data-space address a at 0x800000 + a%s" % (
                       " (flash also at data 0x4000, served by the CPU)." if d.rc else "."),
                   "// The peripheral models sit in a hidden shadow block at data 0x%04X; the part's registers forward to them." % SHADOW,
                   "// GPIO input n of the CPU is interrupt vector n. Clock: 8 MHz (internal oscillator, prescaler off),",
                   "// PerformanceInMips 8.",
                   "// Generated by tools/avr/gen_tiny.py from the ATDF file of Microchip's ATtiny device pack.")
        cpu = len(self.out)
        self.block("flash: Memory.MappedMemory @ sysbus 0x000000", "    size: 0x%X" % max(flash, 0x400))
        # mapped memory has 256-byte pages; what is left before and after it is array memory
        end = start + size
        low, high = (start + 255) & ~255, end & ~255
        if high <= low:
            self.block("sram: Memory.ArrayMemory @ sysbus 0x%06X" % (DATA + start), "    size: 0x%X" % size)
        else:
            if low > start:
                self.block("sram_low: Memory.ArrayMemory @ sysbus 0x%06X" % (DATA + start), "    size: 0x%X" % (low - start))
            self.block("sram: Memory.MappedMemory @ sysbus 0x%06X" % (DATA + low), "    size: 0x%X" % (high - low))
            if end > high:
                self.block("sram_high: Memory.ArrayMemory @ sysbus 0x%06X" % (DATA + high), "    size: 0x%X" % (end - high))
        done = set()
        for p in sorted(pins.width):
            a = d.names["PIN" + p.upper()]
            assert d.names["DDR" + p.upper()] == a + 1 and d.names["PORT" + p.upper()] == a + 2, d.name
            done |= {a, a + 1, a + 2}
            pue = "PUE" + p.upper() in d.names
            self.block("port%s: AVR.AVR_Port @ sysbus <0x%06X, +0x3>" % (p, DATA + a),
                       "    width: %d" % pins.width[p] if pins.width[p] < 8 else "", "    pullUpRegister: true" if pue else "")
            if pue:
                a = d.names["PUE" + p.upper()]
                done.add(a)
                self.alias("pue" + p, "port" + p, "PUE", a)
        self.system()
        self.extint()
        timers = sorted({int(m.group(1)) for m in (re.fullmatch(r"TCNT(\d)L?", n) for n in d.names) if m})
        for n in timers:
            if n == 1 and "TCCR1" in d.names:
                self.high_speed_timer(True)
            elif n == 1 and "TCCR1D" in d.names and "TC1H" in d.names:
                self.high_speed_timer(False)
            else:
                self.timer(n)
        for n in (None, 0, 1):
            if "UDR" + ("" if n is None else str(n)) in d.names:
                self.usart(n)
        if "SPDR" in d.names:
            base = self.alloc(16)
            v = d.vector("SPI(_STC)?")
            self.block("spi: AVR.AVR_SPI @ sysbus <0x%06X, +0x3>" % (DATA + base), "    frequency: %d" % CLOCK, "    vector: %d" % v,
                       "    IRQ -> cpu@%d" % v)
            self.whole.update(SPCR=base, SPSR=base + 1, SPDR=base + 2)
        if "TWBR" in d.names:
            base = self.alloc(16)
            self.block("twi: AVR.AVR_TWI @ sysbus <0x%06X, +0x6>" % (DATA + base), "    frequency: %d" % CLOCK,
                       "    IRQ -> cpu@%d" % d.vector("TWI"))
            self.whole.update(TWBR=base, TWSR=base + 1, TWAR=base + 2, TWDR=base + 3, TWCR=base + 4, TWAMR=base + 5)
        if "USIDR" in d.names:
            base = self.alloc(16)
            lines = ["usi: AVR.AVR_USI @ sysbus <0x%06X, +0x4>" % (DATA + base)]
            for key, param in (("USCK", "clockPin"), ("DI", "inputPin"), ("DO", "outputPin")):
                if key in pins.fn:
                    lines.append('    %s: "%s"' % (param, pins.fn[key]))
            self.block(*lines, "    0 -> cpu@%d" % d.vector("USI_ST.*"), "    1 -> cpu@%d" % d.vector("USI_OV.*"))
            self.whole.update(USICR=base, USISR=base + 1, USIDR=base + 2, USIBR=base + 3)
        if "ADCSRA" in d.names:
            self.adc()
        if eeprom:
            base = self.alloc(16)
            self.block("eeprom: AVR.AVR_EEPROM @ sysbus <0x%06X, +0x4>" % (DATA + base), "    size: %d" % eeprom, "    frequency: %d" % CLOCK,
                       "    IRQ -> cpu@%d" % d.vector("EE.*"))
            self.whole.update(EECR=base, EEDR=base + 1, EEAR=base + 2, EEARL=base + 2, EEARH=base + 3)
        self.block("// ---- the part's registers ----")
        self.registers(done)
        self.out.insert(cpu, "\n".join(["cpu: CPU.AVR @ sysbus", '    cpuType: "%s"' % d.name,
                                        "    PerformanceInMips: %d" % (CLOCK // 1000000),
                                        "    SleepControlAddress: 0x%06X" % (DATA + self.sleep)]))
        return "\n\n".join(self.out) + "\n"

    def targets(self, register, fields):
        """bit -> list of (address, bit, w1c) for the bits that have a model"""
        result = {}
        special = BITS.get(self.d.name, {}).get(register)
        if special is not None:
            for bit, names in special.items():
                found = [t for n in names.split() for t in self.fields.get(n, [])]
                if found:   # e.g. the ATtiny40's Timer1 capture has no model
                    result[bit] = found
            return result
        for name, mask in fields.items():
            bits = popbits(mask)
            # "WGM1" in TCCR1B and the like are handled by whole registers; a field maps bit by bit, lowest first
            for bit, target in zip(bits, self.fields.get(name, [])):
                result[bit] = [target]
        return result

    def registers(self, done):
        d = self.d
        special = BITS.get(d.name, {})
        for a in sorted(d.regs):
            name, size, fields = d.regs[a]
            if a in done or name in ("SREG", "SP", "SPL", "SPH"):
                continue
            label = name.lower()
            constants = self.constants.get(name, [])
            if name in self.whole and name not in special and not (name == "ADMUX" or constants) and self.compatible(name, fields):
                for i in range(size):
                    if d.regs.get(a + i, (name,))[0] != name:
                        continue
                    self.block("%s%s: AVR.AVR_ByteForward @ sysbus 0x%06X" % (label, "lh"[i] if size == 2 else "", DATA + a + i),
                               "    target: 0x%06X" % (DATA + self.whole[name] + i))
                continue
            if constants:
                bits = {b: [(self.whole[name], b, name == "ADCSRA" and b == 4)] for b in range(8)}
            else:
                bits = self.targets(name, fields)
            if not bits or size == 2:
                for i in range(size):
                    suffix = "lh"[i] if size == 2 else ""
                    self.alias(label + suffix, "syscon", "X_" + name + suffix.upper(), a + i)
                continue
            rest = [b for b in range(8) if b not in bits]
            if rest:
                self.alias("store_" + label, "syscon", "X_" + name, STORE + a)
            items = []
            for b in sorted(bits, reverse=True):
                for address, target, w1c in bits[b]:
                    items.append("%d:0x%06X%s.%d" % (b, DATA + address, "!" if w1c else "", target))
            items += ["%d:0x%06X.%d" % (b, DATA + STORE + a, b) for b in rest]
            items += ["+0x%06X.%d" % (DATA + address, b) for address, b in constants]
            self.block("%s: AVR.AVR_BitMapRegister @ sysbus 0x%06X" % (label, DATA + a), '    map: "%s"' % " ".join(items))

    def compatible(self, name, fields):
        # TCCR0B of the ATtinyx61 has TSM/PSR0 where the model has WGM02 and FOC0x
        return not (re.fullmatch(r"TCCR\dB", name) and any(f.startswith(("TSM", "PSR")) for f in fields)
                    and "PWM1X" not in fields and "WGM02" not in fields)


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    root = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..")
    devices = {}
    for path in sorted(glob.glob(os.path.join(sys.argv[1], "atdf", "ATtiny*.atdf"))):
        d = Device(path)
        if d.arch != "AVR8X" and d.name not in SKIP:
            devices[d.name] = d
    for name in sys.argv[2:] or sorted(devices):
        d = devices[name]
        out = os.path.join(root, "platforms", "cpus", "microchip", name + ".repl")
        text = Platform(d, Pins(d, devices)).generate()
        with open(out, "w") as f:
            f.write(text)
        print("wrote", os.path.relpath(out, root))


if __name__ == "__main__":
    main()
