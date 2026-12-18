#!/usr/bin/env python3
"""Build Arduino sketches with arduino-cli and run them on the Renode AVR boards, checking their behaviour.

  ARDUINO_CONFIG_FILE=... RENODE_BIN=... run_examples.py [spec] [filter ...]

arduino-cli (on PATH) with the arduino:avr and arduino:megaavr cores and the libraries used in the spec;
ARDUINO_HOME is the directory holding its data/ and user/ folders (default: the parent of arduino-cli's data
directory), ARDUINO_EXAMPLES the IDE's built-in examples (github.com/arduino/arduino-examples, examples/).

Spec lines (default examples.txt; '#' starts a comment): "board | sketch | seconds | checks and options".
Boards: uno, nano, promini, mega, nano168, diecimila168, ng8 (ATmega8), lgt (LGT8F328P). Sketches: ex:01.Basics/Blink (the IDE's built-in examples,
$ARDUINO_EXAMPLES), lib:Servo/Sweep (an installed library's example), local:selftest (tools/avr/sketches).
Checks (space separated; '_' stands for a space in TEXT):
  uart:TEXT       Serial (USART0) printed TEXT; uart1:..uart3: Serial1-3 on the Mega
  nouart:TEXT     Serial did not print TEXT
  pin:D=L         Arduino pin D ends at level L (0/1)
  toggles:D>=K    pin D changed at least K times
  duty:D=X~T      pin D was high for a fraction X (within T) of the time since its first edge
  log:TEXT        the Renode log contains TEXT
  prop:CMD=V~T    the monitor command CMD ('_' for spaces, e.g. sysbus.portb.servo_Angle) prints a number
                  within T of V
  propstr:CMD=TEXT  the monitor command CMD prints TEXT ('_' for spaces in both)
Options:
  parts:NAME      add the wiring in parts/NAME.repl (sensors, actuators and displays on the board)
  adc:CH=V        analog input CH (A0 = 0) at V volts
  at:T:CMD        monitor command at time T s ('_' for spaces)
  setup:CMD       monitor command before the run
  wififw          (GIGA R1) load the QSPI flash with the Wi-Fi firmware partition (made once by WiFiFirmwareUpdater)
  define:NAME=VAL build the sketch with -DNAME=VAL
  uartin:T:TEXT   type TEXT (and a newline) into Serial at time T; uartraw:T:TEXT without the newline
  dutyfrom:T      measure duty cycles (and edges) only from time T
  usbhost         a USB host (Concerto_USBTestHost "usbhost") attached to the board's USB device; it enumerates
                  it, sets CDC DTR and logs what the device sends (check with log: or propstr:sysbus.usbhost_Received=...)
  usbwrite:T:TEXT the USB host sends TEXT (and a newline) to the device's CDC data endpoint at time T
  input:T:D=L     drive Arduino pin D to level L from time T (L = z releases it)
  repl:LINE;LINE  extra platform description lines ('_' for spaces, ';' for newlines)
Builds go to $TMPDIR/avr_examples (AVR_REBUILD=1 forces them). Exit status 1 on any failure.
"""
import glob
import os
import re
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, "..", "..", ".."))
def arduino_home():
    if os.environ.get("ARDUINO_HOME"):
        return os.environ["ARDUINO_HOME"]
    data = subprocess.run(["arduino-cli", "config", "get", "directories.data"], capture_output=True, text=True).stdout.strip()
    return os.path.dirname(data)


ARDUINO = arduino_home()
EXAMPLES = os.environ.get("ARDUINO_EXAMPLES", os.path.join(ARDUINO, "arduino-examples", "examples"))
TMP = os.path.join(os.environ.get("TMPDIR", "/tmp"), "avr_examples")

BOARDS = {
    "uno": dict(fqbn="arduino:avr:uno", repl="platforms/boards/arduino/arduino_uno.repl", variant="standard", uarts=["usart0"]),
    "nano": dict(fqbn="arduino:avr:nano:cpu=atmega328", repl="platforms/boards/arduino/arduino_nano.repl", variant="eightanaloginputs", uarts=["usart0"]),
    # ATmega168 (16 KB flash, 1 KB RAM, 512 B EEPROM): Nano 3.0 / Diecimila with the 168
    "nano168": dict(fqbn="arduino:avr:nano:cpu=atmega168", repl="platforms/boards/arduino/arduino_nano_168.repl", variant="eightanaloginputs", uarts=["usart0"]),
    "diecimila168": dict(fqbn="arduino:avr:diecimila:cpu=atmega168", repl="platforms/boards/arduino/arduino_nano_168.repl", variant="standard", uarts=["usart0"]),
    # ATmega8 (8 KB flash, 1 KB RAM; USART "usart"): Arduino NG or older, core board "atmegang"
    "ng8": dict(fqbn="arduino:avr:atmegang:cpu=atmega8", repl="platforms/boards/arduino/arduino_ng_atmega8.repl", variant="standard", uarts=["usart"]),
    # LGT8F328P board running Uno builds (the lgt8fx core is not installed: no LGT-only API such as the 12-bit ADC or DAC)
    "lgt": dict(fqbn="arduino:avr:uno", repl="platforms/boards/logicgreen/lgt8f328p_uno.repl", variant="standard", uarts=["usart0"]),
    "promini": dict(fqbn="arduino:avr:pro:cpu=16MHzatmega328", repl="platforms/boards/arduino/arduino_nano.repl", variant="eightanaloginputs", uarts=["usart0"]),
    "mega": dict(fqbn="arduino:avr:mega:cpu=atmega2560", repl="platforms/boards/arduino/arduino_mega_2560.repl", variant="mega", uarts=["usart0", "usart1", "usart2", "usart3"]),
    # native USB: Serial is the USB CDC port (see the usbhost option), Serial1 is USART1
    "leonardo": dict(fqbn="arduino:avr:leonardo", repl="platforms/boards/arduino/arduino_leonardo.repl", variant="leonardo", uarts=["usart1"]),
    "micro": dict(fqbn="arduino:avr:micro", repl="platforms/boards/arduino/arduino_micro.repl", variant="micro", uarts=["usart1"]),
    # megaAVR 0-series: Serial is USART3 (through the board's USB bridge), Serial1 USART1
    "every": dict(fqbn="arduino:megaavr:nona4809", repl="platforms/boards/arduino/arduino_nano_every.repl", variant="nona4809",
                  core="megaavr", uarts=["usart3", "usart1"], adc="adc0"),
    "unowifi2": dict(fqbn="arduino:megaavr:uno2018", repl="platforms/boards/arduino/arduino_uno_wifi_rev2.repl", variant="uno2018",
                     core="megaavr", uarts=["usart3", "usart1"], adc="adc0"),
    # ARM: loaded as ELF; SAM PIO ports (pioA..) take pin inputs as GPIO numbers and record their output pins
    "due": dict(fqbn="arduino:sam:arduino_due_x_dbg", repl="platforms/boards/arduino/arduino_due.repl", variant="arduino_due_x",
                core="sam", family="sam", uarts=["uart", "usart0", "usart1", "usart3"], adc="adc", usbdev="uotghs"),
    # Renesas RA4M1: GPIO ports port0..port9; Serial is SCI9 (R4 WiFi, to the ESP32-S3 bridge), Serial1 SCI2
    "r4wifi": dict(fqbn="arduino:renesas_uno:unor4wifi", repl="platforms/boards/arduino/arduino_uno_r4_wifi.repl", variant="UNOWIFIR4",
                   core="renesas_uno", family="ra", uarts=["sci9", "sci2"], adc="adc14"),
    # Microchip SAMD21: gpio_a/gpio_b; Serial is USB, so tests print on Serial1 (SERCOM5) where they can
    "iot33": dict(fqbn="arduino:samd:nano_33_iot", repl="platforms/boards/arduino/arduino_nano_33_iot.repl", variant="nano_33_iot",
                  core="samd", family="samd", uarts=["sercom5"], adc="adc", defines="-DSELFTEST_SERIAL1"),
    "mkr1010": dict(fqbn="arduino:samd:mkrwifi1010", repl="platforms/boards/arduino/arduino_mkr_wifi_1010.repl", variant="mkrwifi1010",
                    core="samd", family="samd", uarts=["sercom5"], adc="adc", defines="-DSELFTEST_SERIAL1"),
    "r4minima": dict(fqbn="arduino:renesas_uno:minima", repl="platforms/boards/arduino/arduino_uno_r4_minima.repl", variant="MINIMA",
                     core="renesas_uno", family="ra", uarts=["sci2"], adc="adc14", usbdev="usbfs",
                     defines="-DSELFTEST_SERIAL1"),
    # RP2040 (Arduino mbed core): io_bank0 pins, the behavioural boot ROM is loaded before the sketch; Serial is USB
    "rp2040connect": dict(fqbn="arduino:mbed_nano:nanorp2040connect", repl="platforms/boards/arduino/arduino_nano_rp2040_connect.repl",
                          variant="NANO_RP2040_CONNECT", core="mbed_nano", family="rp2040", uarts=["uart0"], adc="adc",
                          usbdev="usbctrl", defines="-DSELFTEST_SERIAL1", preload="tools/rp2040/bootrom/rp2040_bootrom.elf"),
    # nRF52840 (Arduino mbed core): gpio0/gpio1; the sketch is linked after the bootloader at 0x10000; Serial is USB
    "nano33ble": dict(fqbn="arduino:mbed_nano:nano33ble", repl="platforms/boards/arduino/arduino_nano_33_ble.repl",
                      variant="ARDUINO_NANO33BLE", core="mbed_nano", family="nrf", uarts=["uart0"], adc="saadc",
                      usbdev="usbd", defines="-DSELFTEST_SERIAL1", init=["cpu InitVectorTableOffset 0x10000"],
                      usbinit=["clock VbusPresent true"]),
    "nano33blesense": dict(fqbn="arduino:mbed_nano:nano33ble", repl="platforms/boards/arduino/arduino_nano_33_ble_sense.repl",
                           variant="ARDUINO_NANO33BLE", core="mbed_nano", family="nrf", uarts=["uart0"], adc="saadc",
                           usbdev="usbd", defines="-DSELFTEST_SERIAL1", init=["cpu InitVectorTableOffset 0x10000"],
                           usbinit=["clock VbusPresent true"]),
    "nano33blesense2": dict(fqbn="arduino:mbed_nano:nano33ble", repl="platforms/boards/arduino/arduino_nano_33_ble_sense_rev2.repl",
                            variant="ARDUINO_NANO33BLE", core="mbed_nano", family="nrf", uarts=["uart0"], adc="saadc",
                            usbdev="usbd", defines="-DSELFTEST_SERIAL1", init=["cpu InitVectorTableOffset 0x10000"],
                            usbinit=["clock VbusPresent true"]),
    # STM32H747 (Arduino mbed core on the M7): gpioPortA..K; the sketch is linked after the bootloader at 0x08040000
    "giga": dict(fqbn="arduino:mbed_giga:giga", repl="platforms/boards/arduino/arduino_giga_r1.repl", variant="GIGA",
                 core="mbed_giga", family="stm32", uarts=["usart1"], adc="adcM1S2", defines="-DSELFTEST_SERIAL1", usbdev="usb2",
                 init=["cpu InitVectorTableOffset 0x08040000"],
                 # the ELF's empty segments have load addresses inside .data's flash image, and LoadELF would zero it
                 image="hex"),
    # STM32U585 (Arduino Zephyr core): the core's loader runs the sketch from the user_sketch partition
    "unoq": dict(fqbn="arduino:zephyr:unoq", options="link_mode=static", repl="platforms/boards/arduino/arduino_uno_q.repl",
                 variant="arduino_uno_q_stm32u585xx", core="zephyr", family="stm32", uarts=["usart1"], adc="adc1",
                 defines="-DSELFTEST_SERIAL1",   # Serial is the Router "Monitor" link to the MPU (LPUART1); Serial1 is D0/D1
                 preload="{core}/firmwares/zephyr-arduino_uno_q_stm32u585xx.elf", image="zsk", load_address=0x08100000,
                 init=["gpioPortG OnGPIO 13 true"]),     # the MPU's "booted" line: the loader then starts the sketch
}

# RA4M1 GPIO pins per port (the platform's numberOfConnections)
RA_PORT_PINS = [15, 16, 11, 8, 16, 6, 7, 1, 2, 2]

# RA4M1 analog channel of each port pin (ANxxx)
RA_ANALOG = {(0, 0): 0, (0, 1): 1, (0, 2): 2, (0, 3): 3, (0, 4): 4, (0, 10): 5, (0, 11): 6, (0, 12): 7, (0, 13): 8,
             (0, 14): 9, (0, 15): 10, (5, 0): 16, (5, 1): 17, (5, 2): 18, (1, 3): 19, (1, 2): 20, (1, 1): 21, (1, 0): 22}


def core_dir(core="avr"):
    dirs = sorted(glob.glob(os.path.join(ARDUINO, "data", "packages", "arduino", "hardware", core, "*")))
    return dirs[-1]


def sam_pins(variant):
    """Due-style g_APinDescription: Arduino pin -> (port letter, bit, ADC channel or None)."""
    text = open(os.path.join(core_dir("sam"), "variants", variant, "variant.cpp")).read()
    body = text[text.index("g_APinDescription[]"):]
    out = []
    for m in re.finditer(r"\{\s*PIO([A-F])\s*,\s*PIO_P([A-F])(\d+)[^,]*,\s*\w+\s*,[^,]*,[^,]*,[^,]*,\s*(\w+)\s*,\s*(\w+)", body):
        adc = re.match(r"ADC(\d+)$", m.group(5))
        out.append((m.group(1).lower(), int(m.group(3)), int(adc.group(1)) if adc else None))
    return out


def samd_pins(variant):
    """SAMD variant.cpp g_APinDescription: Arduino pin -> (port letter, pin, ADC channel or None)."""
    text = open(os.path.join(core_dir("samd"), "variants", variant, "variant.cpp")).read()
    body = text[text.index("g_APinDescription[]"):]
    out = []
    for m in re.finditer(r"\{\s*(PORT[AB]|NOT_A_PORT)\s*,\s*(\d+)\s*,[^}]*\}", body):
        adc = re.search(r"ADC_Channel(\d+)", m.group(0))
        port = m.group(1)[-1].lower() if m.group(1) != "NOT_A_PORT" else None
        out.append((port, int(m.group(2)), int(adc.group(1)) if adc else None))
    return out


def ra_pins(variant):
    """Renesas variant.cpp g_pin_cfg: Arduino pin -> (port number, pin)."""
    text = open(os.path.join(core_dir("renesas_uno"), "variants", variant, "variant.cpp")).read()
    return [(int(m.group(1)), int(m.group(2))) for m in re.finditer(r"\{\s*BSP_IO_PORT_(\d+)_PIN_(\d+)\s*,", text)]


def mbed_pins(variant, core="mbed_nano"):
    """mbed variant.cpp g_APinDescription: Arduino pin -> (port, pin): ("bank0", GPIO) on the RP2040, (0 or 1, pin) on
    the nRF52840 (P0_13)."""
    text = open(os.path.join(core_dir(core), "variants", variant, "variant.cpp")).read()
    body = text[text.index("g_APinDescription[]"):]
    out = []
    for m in re.finditer(r"\{\s*(?:p(\d+)|P([0-9A-K])_(\d+)(C?))\s*,", body):
        if m.group(1):
            out.append(("bank0", int(m.group(1))))
        elif m.group(4):
            out.append((None, None))    # STM32H7 analog-only pads (PA_0C ...)
        else:
            out.append((m.group(2), int(m.group(3))))
    return out


# nRF52840 analog input of each P0 pin (AINn)
NRF_AIN = {2: 0, 3: 1, 4: 2, 5: 3, 28: 4, 29: 5, 30: 6, 31: 7}


def zephyr_dts(variant):
    """The Zephyr core's device tree of a variant's loader (firmwares/zephyr-<variant>.dts)."""
    return open(os.path.join(core_dir("zephyr"), "firmwares", "zephyr-%s.dts" % variant)).read()


def zephyr_pins(variant):
    """Arduino pin -> (port letter, pin) from the zephyr,user digital-pin-gpios list."""
    m = re.search(r"digital-pin-gpios\s*=(.*?);", zephyr_dts(variant), re.S)
    return [(g.upper(), int(n, 16)) for g, n in re.findall(r"&gpio([a-z])\s+(0x[0-9a-f]+)", m.group(1))]


def pin_map(variant, core="avr"):
    """Arduino pin -> (port letter, bit) from the core's pins_arduino.h (or variant.cpp on SAM and Renesas)."""
    if core == "zephyr":
        return dict(enumerate(zephyr_pins(variant)))
    if core in ("mbed_nano", "mbed_giga"):
        return {i: p for i, p in enumerate(mbed_pins(variant, core)) if p[0] is not None}
    if core == "renesas_uno":
        return {i: (str(p), b) for i, (p, b) in enumerate(ra_pins(variant)) if p < len(RA_PORT_PINS) and b < RA_PORT_PINS[p]}
    if core == "samd":
        return {i: (p, b) for i, (p, b, _) in enumerate(samd_pins(variant)) if p}
    if core == "sam":
        return {i: (p, b) for i, (p, b, _) in enumerate(sam_pins(variant))}
    path = os.path.join(core_dir(core), "variants", variant, "pins_arduino.h")
    text = open(path).read()
    inc = re.search(r'#include\s+"([^"]*pins_arduino\.h)"', text)
    if "digital_pin_to_port" not in text and inc:
        text = open(os.path.normpath(os.path.join(os.path.dirname(path), inc.group(1)))).read()

    def table(name):
        m = re.search(name + r"\[\]\s*=\s*\{(.*?)\};", text, re.S)
        body = re.sub(r"/\*.*?\*/", "", re.sub(r"//[^\n]*", "", m.group(1)), flags=re.S)
        return [x.strip() for x in body.split(",") if x.strip()]
    out = {}
    if "digital_pin_to_port_PGM" in text:
        ports = table("digital_pin_to_port_PGM")
        bits = table("digital_pin_to_bit_mask_PGM")
        for i, (p, b) in enumerate(zip(ports, bits)):
            pm = re.match(r"P([A-L])", p)
            bm = re.match(r"_BV\(\s*(\d+)\s*\)", b)
            if pm and bm:
                out[i] = (pm.group(1).lower(), int(bm.group(1)))
        return out
    # megaAVR: port letters (PA..PF) and bit positions (PINn_bp)
    ports = table("digital_pin_to_port")
    bits = table("digital_pin_to_bit_position")
    for i, (p, b) in enumerate(zip(ports, bits)):
        pm = re.match(r"P([A-F])$", p)
        bm = re.match(r"PIN(\d)_bp", b)
        if pm and bm:
            out[i] = (pm.group(1).lower(), int(bm.group(1)))
    return out


def adc_channel(board, analog_pin):
    """ADC channel of analog pin An (megaAVR boards map A0.. to AIN channels)."""
    b = BOARDS[board]
    if b.get("core") == "zephyr":
        # zephyr,user io-channels: <&adc1 n> per analog pin
        m = re.search(r"zephyr,user.*?io-channels\s*=(.*?);", zephyr_dts(b["variant"]), re.S)
        return [int(c, 16) for c in re.findall(r"&adc\d\s+(0x[0-9a-f]+)", m.group(1))][analog_pin]
    if b.get("core") == "mbed_giga":
        # g_AAnalogPinDescription comments name the ADC input: "// A0 ADC1_INP4"
        text = open(os.path.join(core_dir("mbed_giga"), "variants", b["variant"], "variant.cpp")).read()
        return [int(m.group(1)) for m in re.finditer(r"//\s*A\d+\s+ADC1_INP(\d+)", text)][analog_pin]
    if b.get("core") == "mbed_nano":
        port, pin = mbed_pins(b["variant"])[14 + analog_pin]
        return pin - 26 if port == "bank0" else NRF_AIN[pin]    # RP2040: A0 = GPIO26 = ADC0
    if b.get("core") == "samd":
        text = open(os.path.join(core_dir("samd"), "variants", b["variant"], "variant.h")).read()
        a0 = re.search(r"#define\s+PIN_A0\s+\((\d+)u?l?\)", text)
        pin = int(a0.group(1)) + analog_pin
        return samd_pins(b["variant"])[pin][2]
    if b.get("core") == "renesas_uno":
        p, pin = ra_pins(b["variant"])[14 + analog_pin]
        return RA_ANALOG[(p, pin)]
    if b.get("core") == "sam":
        pins = sam_pins(b["variant"])
        return [c for (_, _, c) in pins[54:] if c is not None][analog_pin]
    if b.get("core", "avr") != "megaavr":
        return analog_pin
    text = open(os.path.join(core_dir("megaavr"), "variants", b["variant"], "pins_arduino.h")).read()
    m = re.search(r"analog_pin_to_channel\[\]\s*=\s*\{(.*?)\};", text, re.S)
    if not m:
        return analog_pin     # e.g. uno2018: An is AINn
    body = re.sub(r"//[^\n]*", "", m.group(1))
    chans = [int(x.strip()) for x in body.split(",") if x.strip()]
    return chans[analog_pin]


def port_name(family, p):
    """The platform's GPIO port peripheral for port p."""
    return {"sam": "pio%s" % p.upper(), "samd": "gpio_%s" % p, "rp2040": "io_bank0", "nrf": "gpio%s" % p,
            "stm32": "gpioPort%s" % p}.get(family, "port%s" % p)


def sketch_path(spec, core=None):
    kind, _, name = spec.partition(":")
    if kind == "ex":
        return os.path.join(EXAMPLES, name)
    if kind == "lib":
        lib, _, ex = name.partition("/")
        bases = [os.path.join(ARDUINO, "user", "libraries"), os.path.join(core_dir(), "libraries"),
                 os.path.join(core_dir("megaavr"), "libraries")]
        if core and core not in ("avr", "megaavr"):
            bases.append(os.path.join(core_dir(core), "libraries"))     # the board core's own libraries
        for base in bases:
            for d in glob.glob(os.path.join(base, "*")):
                if os.path.basename(d).replace(" ", "_").lower() == lib.replace(" ", "_").lower():
                    p = os.path.join(d, "examples", ex)
                    if os.path.isdir(p):
                        return p
                    # a library that keeps its one example in example/ (TFMPlus): arduino-cli wants the folder named
                    # like the sketch, so build a copy in TMP (the library's files stay out of this tree)
                    alt = os.path.join(d, "example")
                    if os.path.isfile(os.path.join(alt, ex + ".ino")):
                        copy = os.path.join(TMP, "libexample", os.path.basename(d), ex)
                        shutil.rmtree(copy, ignore_errors=True)
                        shutil.copytree(alt, copy)
                        return copy
        raise SystemExit("no library example " + name)
    if kind == "local":
        return os.path.join(HERE, "..", "sketches", name)
    raise SystemExit("bad sketch " + spec)


def build(board, spec, defines=()):
    src = sketch_path(spec, BOARDS[board].get("core", "avr"))
    out = os.path.join(TMP, board, spec.replace(":", "_").replace("/", "_"))
    # a build with other defines goes to its own folder
    if defines:
        out += "_" + "_".join(re.sub(r"\W", "", d) for d in defines)
    pattern = "*.elf" if BOARDS[board].get("family") in ("sam", "ra", "samd", "rp2040", "nrf", "stm32") else "*.hex"
    if BOARDS[board].get("image") == "hex":
        pattern = "*.ino.hex"
    if BOARDS[board].get("image") == "zsk":
        pattern = "*.ino.bin-zsk.bin"
    hexes = [h for h in glob.glob(os.path.join(out, pattern)) if "with_bootloader" not in h]
    newest = max(os.path.getmtime(f) for f in glob.glob(os.path.join(src, "*")) if os.path.isfile(f))
    if hexes and not os.environ.get("AVR_REBUILD") and os.path.getmtime(hexes[0]) > newest:
        return hexes[0], None
    os.makedirs(out, exist_ok=True)
    cmd = ["arduino-cli", "compile", "--fqbn", BOARDS[board]["fqbn"], "--output-dir", out, src]
    if BOARDS[board].get("options"):
        cmd[2:2] = ["--board-options", BOARDS[board]["options"]]
    flags = " ".join(([BOARDS[board]["defines"]] if BOARDS[board].get("defines") else []) + ["-D" + d for d in defines])
    if flags:
        cmd[2:2] = ["--build-property", "compiler.cpp.extra_flags=" + flags]
    r = subprocess.run(cmd, capture_output=True, text=True)
    hexes = [h for h in glob.glob(os.path.join(out, pattern)) if "with_bootloader" not in h]
    if r.returncode != 0 or not hexes:
        return None, (r.stdout + r.stderr)[-1500:]
    return hexes[0], None


def unescape(s):
    return s.replace("_", " ")


def wifi_firmware_image(board):
    """GIGA R1: a QSPI flash image holding the Wi-Fi firmware partition, made once by running Arduino's own
    WiFiFirmwareUpdater in the emulator (as on a new board) and saving the flash."""
    image = os.path.join(TMP, board, "qspiwififirmware.bin")
    if os.path.exists(image):
        return image, None
    hexfile, err = build(board, "lib:STM32H747_System/WiFiFirmwareUpdater")
    if not hexfile:
        return None, err
    work = os.path.join(TMP, board, "run")
    os.makedirs(work, exist_ok=True)
    extra = os.path.join(work, "wififw.repl")
    open(extra, "w").write("usbhost: Concerto.Concerto_USBTestHost @ sysbus\n")
    b = BOARDS[board]
    lines = ['mach create "%s"' % board, "machine LoadPlatformDescription @%s" % b["repl"],
             "machine LoadPlatformDescription @%s" % extra, "sysbus LoadHEX @%s" % hexfile] + b.get("init", []) + \
            ["usbhost Attach sysbus.%s" % b.get("usbdev", "usb"), 'emulation RunFor "15.0"',
             "sysbus.qspi.qspiflash SaveImage @%s" % image, "quit"]
    script = os.path.join(work, "wififw.resc")
    open(script, "w").write("\n".join(lines) + "\n")
    subprocess.run([os.environ["RENODE_BIN"], "--disable-xwt", "--console", "-e", "include @" + script],
                   capture_output=True, text=True, cwd=ROOT, timeout=900, stdin=subprocess.DEVNULL)
    return (image, None) if os.path.exists(image) else (None, "WiFiFirmwareUpdater did not produce a flash image")


def run(board, spec, seconds, items, pins):
    hexfile, err = build(board, spec, [x[7:] for x in items if x.startswith("define:")])
    if not hexfile:
        return ["build failed: " + err]
    b = BOARDS[board]
    work = os.path.join(TMP, board, "run")
    os.makedirs(work, exist_ok=True)
    tag = spec.replace(":", "_").replace("/", "_")
    uart_files = [os.path.join(work, "%s.%s.txt" % (tag, u)) for u in b["uarts"]]
    pinfile = os.path.join(work, tag + ".pins.txt")
    logfile = os.path.join(work, tag + ".log")
    for f in uart_files + [pinfile]:
        if os.path.exists(f):
            os.remove(f)
    repl = ["pins: Miscellaneous.PinRecorder @ sysbus"]
    byport = {}
    seen = set()
    for d, (p, bit) in sorted(pins.items()):
        if (p, bit) in seen:
            continue    # several Arduino pin numbers for one port pin (32U4 analog aliases): record the first
        seen.add((p, bit))
        byport.setdefault(p, []).append((bit, d))
    family = b.get("family", "avr")
    sam = family in ("sam", "ra", "samd", "rp2040", "nrf", "stm32")
    for p, lst in sorted(byport.items()):
        repl.append(port_name(family, p) + ":")
        for bit, d in sorted(lst):
            # AVR ports: the bus view (follows outputs, high when released); SAM PIO: the output level
            repl.append("    %d -> pins@%d" % (bit if sam else 8 + bit, d))
    for x in items:
        if x.startswith("parts:"):
            repl.append(open(os.path.join(HERE, "parts", x[6:] + ".repl")).read())
    extra_repl = [unescape(x[5:]).split(";") for x in items if x.startswith("repl:")]
    for chunk in extra_repl:
        repl.extend(chunk)
    extra = os.path.join(work, tag + ".repl")
    open(extra, "w").write("\n".join(repl) + "\n")
    lines = ['mach create "%s"' % board,
             "machine LoadPlatformDescription @%s" % b["repl"],
             "machine LoadPlatformDescription @%s" % extra]
    if b.get("preload"):
        lines.append("sysbus LoadELF @%s" % b["preload"].format(core=core_dir(b.get("core", "avr"))))
    if hexfile.endswith(".bin"):
        lines.append("sysbus LoadBinary @%s 0x%x" % (hexfile, b["load_address"]))
    else:
        lines.append(("sysbus LoadELF @%s" if hexfile.endswith(".elf") else "sysbus LoadHEX @%s") % hexfile)
    lines += b.get("init", [])
    if "wififw" in items:
        image, err = wifi_firmware_image(board)
        if not image:
            return ["wifi firmware image: " + (err or "")]
        lines.append("sysbus.qspi.qspiflash LoadImage @%s" % image)
    for u, f in zip(b["uarts"], uart_files):
        lines.append("%s CreateFileBackend @%s true" % (u, f))
    if "usbhost" in items:
        repl.append("usbhost: Concerto.Concerto_USBTestHost @ sysbus")
        open(extra, "w").write("\n".join(repl) + "\n")
        lines += BOARDS[board].get("usbinit", [])     # e.g. VBUS present for the nRF52840's POWER
        lines.append("usbhost Attach sysbus.%s" % BOARDS[board].get("usbdev", "usb"))
    timed = []
    for x in items:
        if x.startswith("adc:"):
            ch, v = x[4:].split("=")
            if b.get("family") in ("sam", "stm32"):
                lines.append("%s SetVoltage %d %d" % (b.get("adc", "adc"), int(float(v) * 1e6), adc_channel(board, int(ch))))
            elif b.get("family") == "nrf":
                lines.append("%s SetInputVoltage %d %s" % (b.get("adc", "adc"), adc_channel(board, int(ch)), v))
            elif b.get("family") in ("ra", "samd", "rp2040"):
                lines.append("%s SetVoltage %d %s" % (b.get("adc", "adc"), adc_channel(board, int(ch)), v))
            else:
                lines.append("%s SetVoltage %d %s" % (b.get("adc", "adc"), adc_channel(board, int(ch)), v))
        elif x.startswith("setup:"):
            lines.append(unescape(x[6:]))
        elif x.startswith("at:"):
            _, t, cmd = x.split(":", 2)
            timed.append((float(t), [unescape(cmd)]))
        elif x.startswith("uartin:") or x.startswith("uartraw:"):
            _, t, text = x.split(":", 2)
            text = unescape(text) + ("\n" if x.startswith("uartin:") else "")
            cmds = ["%s WriteChar %d" % (b["uarts"][0], ord(c)) for c in text]
            timed.append((float(t), cmds))
        elif x.startswith("usbwrite:"):
            _, t, text = x.split(":", 2)
            timed.append((float(t), ['usbhost Write "%s\\n"' % unescape(text)]))
        elif x.startswith("dutyfrom:"):
            timed.append((float(x[9:]), ["pins Clear"]))
        elif x.startswith("input:"):
            _, t, assign = x.split(":", 2)
            d, level = assign.split("=")
            p, bit = pins[int(d)]
            if b.get("family") in ("sam", "ra", "samd", "rp2040", "nrf", "stm32"):
                port = port_name(b.get("family"), p)
                cmd = "%s OnGPIO %d %s" % (port, bit, "false" if level in ("0", "z") else "true")
            else:
                cmd = "port%s ReleaseInput %d" % (p, bit) if level == "z" else "port%s SetInput %d %s" % (p, bit, "true" if level == "1" else "false")
            timed.append((float(t), [cmd]))
    timed.sort(key=lambda e: e[0])
    now = 0.0
    for t, cmds in timed:
        if t > now:
            lines.append('emulation RunFor "%.6f"' % (t - now))
            now = t
        lines.extend(cmds)
    if seconds > now:
        lines.append('emulation RunFor "%.6f"' % (seconds - now))
    lines.append("pins DumpDuty @%s" % pinfile)
    props = [x for x in items if x.startswith("prop:") or x.startswith("propstr:")]
    for i, x in enumerate(props):
        cmd = x.split(":", 1)[1].split("=", 1)[0]
        lines.append('echo "PROPERTY-%d"' % i)
        lines.append(unescape(cmd))
    lines.append("quit")
    script = os.path.join(work, tag + ".resc")
    open(script, "w").write("\n".join(lines) + "\n")
    try:
        r = subprocess.run([os.environ["RENODE_BIN"], "--disable-xwt", "--console", "-e", "include @" + script],
                           capture_output=True, text=True, cwd=ROOT, timeout=600, stdin=subprocess.DEVNULL)
        log = r.stdout + r.stderr
    except subprocess.TimeoutExpired as e:
        log = (e.stdout or b"").decode(errors="ignore") if isinstance(e.stdout, bytes) else (e.stdout or "")
        log += "\nRUNNER-TIMEOUT"
    open(logfile, "w").write(log)
    uart = [open(f, errors="ignore").read() if os.path.exists(f) else "" for f in uart_files]
    pinstate = {}
    if os.path.exists(pinfile):
        for l in open(pinfile):
            f = l.split()
            pinstate[int(f[0])] = (int(f[1]), int(f[2]), float(f[3]))
    failures = []
    if "There was an error executing command" in log or "RUNNER-TIMEOUT" in log or "No such command or device" in log:
        m = re.search(r"(There was an error executing command.*?\n.*?\n)", log)
        failures.append("monitor error: " + (m.group(1) if m else log[-500:]).strip())
    for c in items:
        m = re.match(r"(no)?uart(\d?):(.*)", c)
        if m:
            i = int(m.group(2) or 0)
            text = unescape(m.group(3))
            have = i < len(uart) and text in uart[i]
            if have == bool(m.group(1)):
                failures.append("%s: got %r" % (c, uart[i][-200:] if i < len(uart) else ""))
        elif c.startswith("pin:"):
            d, level = c[4:].split("=")
            got = pinstate.get(int(d), (0, -1, 0))[1]
            if got != int(level):
                failures.append("%s: level %d" % (c, got))
        elif c.startswith("toggles:"):
            d, k = c[8:].split(">=")
            got = pinstate.get(int(d), (0, 0, 0))[0]
            if got < int(k):
                failures.append("%s: %d edges" % (c, got))
        elif c.startswith("duty:"):
            d, rest = c[5:].split("=")
            x, _, tol = rest.partition("~")
            got = pinstate.get(int(d), (0, 0, 0))[2]
            if abs(got - float(x)) > float(tol or 0.01):
                failures.append("%s: duty %.4f" % (c, got))
        elif c.startswith("log:") and unescape(c[4:]) not in log:
            failures.append(c)
        elif c.startswith("prop:") or c.startswith("propstr:"):
            i = props.index(c)
            m = re.search(r"PROPERTY-%d\s*\n(.*?)(?=PROPERTY-\d|\x1b\[92mR|\Z)" % i, log, re.S)
            got = m.group(1).strip() if m else None
            if got is not None and not c.startswith("propstr:"):
                got = got.splitlines()[0] if got else got
            want = c.split(":", 1)[1].split("=", 1)[1]
            if c.startswith("propstr:"):
                if got is None or unescape(want) not in got:
                    failures.append("%s: got %r" % (c, got))
            else:
                v, _, tol = want.partition("~")
                try:
                    value = int(got, 16) if got.lower().startswith("0x") else float(got)
                    if abs(value - float(v)) > float(tol or 0):
                        failures.append("%s: got %s" % (c, got))
                except (AttributeError, TypeError, ValueError):
                    failures.append("%s: got %r" % (c, got))
    return failures


def main():
    args = sys.argv[1:]
    spec = os.path.join(HERE, "examples.txt")
    if args and os.path.isfile(args[0]):
        spec = args.pop(0)
    pinmaps = {}
    total = passed = 0
    for line in open(spec):
        line = line.split("#")[0].strip()
        if not line:
            continue
        board, sketch, seconds, *rest = [x.strip() for x in line.split("|")]
        items = (rest[0] if rest else "").split()
        name = "%s/%s" % (board, sketch)
        if args and not any(a in name for a in args):
            continue
        if board not in pinmaps:
            pinmaps[board] = pin_map(BOARDS[board]["variant"], BOARDS[board].get("core", "avr"))
        total += 1
        failures = run(board, sketch, float(seconds), items, pinmaps[board])
        if failures:
            print("%-48s FAIL %s" % (name, "; ".join(failures)))
        else:
            passed += 1
            print("%-48s PASS" % name)
        sys.stdout.flush()
    print("%d/%d passed" % (passed, total))
    return 0 if passed == total else 1


if __name__ == "__main__":
    sys.exit(main())
