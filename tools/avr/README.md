# Arduino boards in Renode

This fork runs unmodified Arduino sketches for the 8-bit AVR boards, the Arduino Due, the Uno R4, the SAMD21 boards (Nano 33 IoT, MKR WiFi 1010) and the
mbed-core Nano RP2040 Connect, Nano 33 BLE and GIGA R1, and the Zephyr-core UNO Q, together with models of the
sensors, actuators and displays most often wired to them.

| Board | MCU | Platform | Serial |
|---|---|---|---|
| Arduino Uno R3 | ATmega328P | `platforms/boards/arduino/arduino_uno.repl` | USART0 |
| Arduino Nano, Pro Mini | ATmega328P | `arduino_nano.repl` | USART0 |
| Arduino Mega 2560 | ATmega2560 | `arduino_mega_2560.repl` | USART0 (Serial1-3: USART1-3) |
| Arduino Leonardo, Micro | ATmega32U4 | `arduino_leonardo.repl`, `arduino_micro.repl` | USB CDC (Serial1: USART1) |
| SparkFun Pro Micro | ATmega32U4 | `sparkfun_pro_micro.repl` | USB CDC |
| Arduino Nano Every | ATmega4809 | `arduino_nano_every.repl` | USART3 (Serial1: USART1) |
| Arduino Uno WiFi Rev2 | ATmega4809 | `arduino_uno_wifi_rev2.repl` | USART3; NINA-W102 Wi-Fi/BLE and LSM6DS3 on SPI |
| Arduino Due | SAM3X8E | `arduino_due.repl` | UART (programming port); Serial1-3: USART0/1/3 |
| Arduino Uno R4 WiFi | RA4M1 | `arduino_uno_r4_wifi.repl` | SCI9 (to the ESP32-S3 bridge); Serial1: SCI2; ESP32-S3 Wi-Fi/BLE (AT modem on SCI1) |
| Arduino Uno R4 Minima | RA4M1 | `arduino_uno_r4_minima.repl` | USB CDC; Serial1: SCI2 |
| Arduino Nano 33 IoT | ATSAMD21G18A | `arduino_nano_33_iot.repl` | USB CDC; Serial1: SERCOM5; LSM6DS3 IMU, ATECC608A; NINA-W102 Wi-Fi (WiFiNINA, emulated network) |
| Arduino MKR WiFi 1010 | ATSAMD21G18A | `arduino_mkr_wifi_1010.repl` | USB CDC; Serial1: SERCOM5; BQ24195 PMIC and ATECC508A on Wire; NINA-W102 Wi-Fi |
| Arduino Nano RP2040 Connect | RP2040 | `arduino_nano_rp2040_connect.repl` (load the RP2040 boot ROM first) | USB CDC; Serial1: UART0; LSM6DSOX IMU, ATECC608A; NINA-W102 Wi-Fi |
| Arduino GIGA R1 WiFi | STM32H747 (M7) | `arduino_giga_r1.repl` (load the `.hex`; `cpu InitVectorTableOffset 0x08040000`) | USB CDC; Serial1: USART1; QSPI flash, Wi-Fi/BLE (Murata 1DX), camera (DCMI) |
| Arduino UNO Q | STM32U585 | `arduino_uno_q.repl` (core loader ELF + sketch `.bin-zsk.bin` at 0x08100000; drive PG13 high) | Monitor and Bridge through the emulated MPU router (`router`); Serial1: USART1; LED matrix |
| Arduino Nano 33 BLE | nRF52840 | `arduino_nano_33_ble.repl` (sketch at 0x10000: `cpu InitVectorTableOffset 0x10000`) | USB CDC (with VBUS: `clock VbusPresent true`); Serial1: UARTE0 |
| Arduino Nano 33 BLE Sense (rev1, rev2) | nRF52840 | `arduino_nano_33_ble_sense.repl`, `arduino_nano_33_ble_sense_rev2.repl` | as the Nano 33 BLE, plus the sensors on Wire1 (LSM9DS1 or BMI270/BMM150, HTS221 or HS3001, LPS22HB, APDS-9960) |

ARM boards run with Renode's Cortex-M models. `PerformanceInMips` is set so the Arduino cores' calibrated
delay loops come out exact: 56 MIPS for the 84 MHz SAM3X, 24 for the 48 MHz RA4M1, 36 for the 48 MHz SAMD21.

`analogWrite` and the DACs follow the timers to the pins: SAMD21 TCC/TC (`SAMD21_TCC`, `SAMD21_TC`) and DAC, SAM3X
TC/PWM (`SAM3X_TC`, `SAM3X_PWM`) and DACC, RA4M1 GPT outputs and DAC12, STM32 timer outputs including the
complementary CHxN, all through the GPIO models' peripheral pin-mux inputs. The R4 WiFi and UNO Q LED matrices are
`CharlieplexMatrix` parts that read the pin drive (`matrix Frame`). The Due's native USB (`SerialUSB`) is the
`SAM3X_UOTGHS` device controller; the GIGA's USB is the DesignWare OTG model. The NINA-W102 (`NinaW102`) speaks the
WiFiNINA SPI protocol with an emulated network: access points (`Networks`), DNS (`Hosts`), TCP echo or an HTTP
answer (`HttpBody`), time, and its GPIOs (`PinValue`). The ATECC508A/608A (`ATECC608`) does random, read/write,
lock, key generation, ECDSA P-256 sign/verify, SHA-256 and HMAC. The Nano 33 BLE Sense sensors work with Arduino's
own libraries (Arduino_LSM9DS1, Arduino_HTS221, Arduino_LPS22HB, Arduino_APDS9960 on rev1; Arduino_BMI270_BMM150 and
Arduino_HS300x on rev2): `HTS221`, `BMI270` (Bosch configuration upload, ranges) and `BMM150` (trims chosen so the
Bosch compensation returns the set field in µT) follow their properties.

Wireless modules and Bluetooth: the Uno WiFi Rev2's NINA-W102 sits on the ATmega4809 SPI (with the LSM6DS3, which
`LSM6DS` now also serves over SPI). The Uno R4 WiFi's ESP32-S3 is `EspAtModem`, the AT command set of Arduino's
bridge firmware on SCI1 that WiFiS3 uses, with the same emulated network. ArduinoBLE works on all of them through
`BleController`, an HCI controller behind the module (NINA: HCI over SPI; ESP32-S3: HCI over AT): it captures what the
sketch advertises (`AdvertisedName`, `AdvertisedServices`), reports the peripherals in `Peers` when the sketch scans,
serves `PeerGatt` when the sketch connects to one, and plays a central that connects to the sketch (`CentralConnect`,
`CentralRead`, `CentralWrite`, `CentralSubscribe`; results in `LastRead`, `Notifications`). On the Nano 33 BLE,
ArduinoBLE runs its own link layer (Cordio) on the nRF52840 RADIO, so `BleRadioPeer` offers the same devices at
radio-packet level: advertising and scan responses, CONNECT_IND, link-layer acknowledgements and control PDUs,
L2CAP/ATT (`AirLog` shows the packets). PDM microphones: the nRF52840 PDM and the RP2040 Connect's PIO-read
`PdmMicrophone` hear a tone (`ToneFrequency`, `ToneAmplitude`) unless the PDM is given an input file.

The GIGA R1 adds its QSPI flash (`Macronix_MX25L` on the QUADSPI, SFDP for mbed's QSPIFBlockDevice; `qspiflash
SaveImage`/`LoadImage`), the Murata 1DX: Bluetooth through `BleUartTransport` (HCI over UART7 to `BleController`, mbed's
Cypress driver and its patch download) and Wi-Fi through `Cyw4343w` on an SDIO host (`STM32H7_SDMMC`): the WHD driver's
SDIO, backplane and firmware download, SDPCM/CDC/BDC ioctls, escan and join events, and Ethernet frames to
`EmulatedInternet` (DHCP, ARP, DNS, TCP/HTTP), so mbed's own LwIP runs DHCP, DNS and TCP. The Wi-Fi firmware partition
comes from Arduino's WiFiFirmwareUpdater run once in the emulator (the runner's `wififw` item). The camera connector is
`STM32H7_DCMI` (snapshot/continuous capture through DMA) with an `OV767x` sensor on I2C4.
The Display Shield (`parts:giga_display`) is an `ST7701` panel on the DSI host (`STM32H7_DSIHost`: DCS and generic
packets from the HAL, regulator/PLL/FIFO status) shown through the LTDC from the SDRAM frame buffers that DMA2D fills
(Arduino_H7_Video with ArduinoGraphics, and Arduino_GigaDisplay_GFX); `Pixel`, `LitPixels` and `Frames` read what the
panel shows. The `GT911` touch controller on I2C4 takes `Touch`, `TouchPoints` ("x,y;x,y") and `Release` and pulses
INT (PI1) for Arduino_GigaDisplayTouch's interrupt mode. The LTDC model now leaves a disabled layer out of the blend
(a disabled RGB565 layer used to cover the other one with black).

BLE security: the emulated central pairs with the sketch (`CentralPair`: LE Secure Connections, Just Works, with the
controller's P-256 / DHKey / LE Encrypt / LTK handling, `BleCrypto` f4/f5/f6/g2), then encrypts the link: an LTK request
to the host on the HCI boards, LL_ENC_REQ and AES-CCM on air on the Nano 33 BLE (Cordio and the nRF CCM). On the
UNO R4 WiFi every LE Encrypt is an AT round trip (about 40 ms), so ArduinoBLE is still in g2 when an immediate DHKey
check arrives, handles it re-entrantly (main stack: 1 KiB) and computes Eb from a corrupted nonce;
`DhKeyCheckDelayMicroseconds` (400000 in its spec) makes the central wait, as a slower phone would. Several connections run at once (each with its own handle and
GATT state; `Connections` lists them), e.g. the sketch as a central to two peripherals (`ble_multi`).
`BleRadioPeer` hands packets in on a clock-driven timer, so a reply lands T_IFS after the sketch's packet, and drops
one whose receive window has closed.

Not modelled yet:
- **GIGA R1:** LVGL and emWin on the Display Shield are untested (their libraries are not installed); the DSI
  host has no adapted command mode or video-mode timing (the LTDC repaints on its own).
- **UNO Q:** the Linux (QRB2210) side itself; the router answers the Monitor and Bridge RPCs from the monitor.
- **BLE:** legacy (non-Secure-Connections) pairing and passkey entry. The Nano 33 BLE as a central to two
  peripherals: Cordio's prebuilt scheduler stops loading operations once it initiates the second link (the first link's
  connection events end too), so `ble_multi` runs on the HCI boards only.

The SAM3X support adds a PMC model (`SAM3X_PMC`) and a register-storage block (`RegisterStorage`, with fixed
status bits). The R4 support adds the RA 14-bit ADC (`RenesasRA_ADC14`) and the USBFS device controller (`RenesasRA_USBFS`, the
Minima's `Serial`; SET_ADDRESS is answered by the hardware as on the chip). Pull-ups were added to `SAM4S_PIO` (PUER/PUDR/PUSR) and to
`RenesasRA_GPIO` (PFS.PCR).

The SAMD21 support adds the ADC (`SAMD21_ADC`), the external interrupt controller (`SAMD21_EIC`), the USB device
controller (`SAMD21_USB`, used for `Serial`) and the BQ24195 PMIC. `SAMD21_GPIO` gained pull resistors and
an input-change event, and `SAMD21_I2C` reports STATUS.BUSSTATE. Data IN endpoints that the host has
opened complete at once and queue their packets for the host, because the Arduino core's USB interrupt clears
the transfer-complete flag that `send()` waits for.

The mbed-core boards add the RP2040 USB device controller (`RP2040_USB`, behind `usbctrl` in `rp2040.repl`), an
nRF52840 USBD that shows firmware the raw requests as the silicon does (`NRF52840_USBD`, now `usbd` in
`nrf52840.repl`; ENABLE switches the POWER model's USB regulator, so USBPWRRDY follows it as on the chip), the
nRF52840 RTC overflow event (EVENTS_OVRFLW, TRIGOVRFLW: mbed's tickers extend the 24-bit counter with it) and an
ST LSM6DS-family IMU (`Parts.LSM6DS`: LSM6DSOX, LSM6DSO, LSM6DSL, LSM6DS3). The Nano 33 BLE's SAADC runs from
3.3 V. On the mbed core, `attachInterrupt` re-creates the pin and drops a pull-up set earlier, as on the board.

The STM32 boards needed:
- **GPIO pull resistors** in `STM32_GPIOPort`: an input that nothing drives reads its PUPDR pull, and `Release`
  stops an external drive.
- **LPTIM kernel clocks** in `STM32H7_RCC`: LSE or LSI for LPTIM1/2/3-5, so mbed's low-power ticker on LPTIM4
  runs at 32 kHz. In `STM32L0_LpTimer`, CMPOK/ARROK are set two kernel clocks after the write, as on the chip;
  mbed rewrites CMP from the CMPOK interrupt, so an immediate flag re-entered the handler forever.
- **The GIGA's 16 MHz HSE** in its board file, so PLL1 gives the 480 MHz mbed sets up.
- **An `STM32U5_ADC`** for the U585's ADC1: 14/12/10/8-bit RES, the LDORDY flag Zephyr waits for, PCSEL.
- **Upstream `STM32_RNG` and `PicoSoC_SimpleUART`** restored: the H7/F4/F7 and PicoSoC platforms did not load
  without them.

Load the GIGA's `.hex`: Renode's `LoadELF` zero-fills the ELF's empty segments at their load addresses, which lie
inside the flash copy of `.data`. On the UNO Q, `Serial` is the Arduino Router link to the MPU (LPUART1); tests
print on `Serial1` (USART1, D0/D1), also the Zephyr console.

## CPU

`CPU.AVR` (`src/Infrastructure/src/Emulator/Cores/AVR/AVR.cs`) runs the interpreter in
`Cores/tlib/arch/avr/avr_core.c`. It covers the whole AVRe/AVRe+ instruction set, including 22-bit PC
parts, ELPM/EIJMP/EICALL and SPM. It also covers AVRxt (megaAVR 0-series), which has its own cycle counts,
keeps the registers out of data space, maps flash at data 0x4000, and does not clear SREG.I on interrupt entry.

- **Cycle counts.** Every instruction declares its AVR cycle count. Before each I/O access the CPU reports
  the cycles it has executed so far, so a peripheral reading its timer sees the exact cycle.
  With `PerformanceInMips` equal to the clock in MHz, `delayMicroseconds(1000)` takes 15,980 cycles, as on hardware.
- **Interrupts.** GPIO input n of the CPU is interrupt vector n. The lowest pending vector is taken when
  SREG.I is set. Nothing is taken until one instruction after SEI/RETI.
  - Classic parts: peripherals implementing `IAVRInterruptAcknowledge` clear their flag when the CPU
    enters the vector, as the hardware does.
  - AVRxt parts: no second level-0 interrupt is taken until RETI.
- **Sleep.** SLEEP stops the CPU when SMCR.SE (or SLPCTRL.SEN) is set; any pending interrupt wakes it.

`tools/avr/run_isa.sh` checks the interpreter natively (`tools/avr/native/avr_run.c`). It runs
`tests/isa_c.c`, compiled C covering 8/16/32/64-bit and float arithmetic, memory, recursion and
indirect calls, against the same program built for the host. It does this for the ATmega328P,
ATmega2560, ATmega4809, ATtiny85 and ATtiny1614 at -Os and -O2, and in three parts for the ATtiny40 (reduced core).

## Peripherals

- **Classic megaAVR** (`Peripherals/AVR/`):
  - **Port** (PINx toggle, pull-ups, MCUCR.PUD).
  - **External and pin-change interrupts.**
  - **8/16-bit timers:** all waveform modes, buffered OCR, OCnx outputs on pins, input capture, external clock.
  - **ATmega32U4 Timer4.**
  - **USART** with real frame timing.
  - **SPI:** slaves addressed by their chip-select pin, 8 × port index + pin.
  - **TWI master:** devices at their 7-bit address; NACK for empty addresses.
  - **ADC:** voltages per channel, internal channels, MUX5.
  - **EEPROM.**
  - **System control:** watchdog with interrupt and reset, MCUSR flags, IVSEL, CLKPR.
  - **ATmega32U4 USB device controller:** endpoints, control transfers, SOF, PLL.
  - **Register aliases:** the classic parts' scattered registers (TIMSKn, TIFRn, ...) reach their owner
    through `AVR_RegisterAlias`.
- **megaAVR 0-series** (`AVRxt.cs`): PORT/VPORT with PINnCTRL interrupts, TCA (single and split), TCB
  (periodic, 8-bit PWM), USART, SPI, TWI host, ADC0 with VREF, NVMCTRL with EEPROM, signature row,
  CPUINT/CLKCTRL/RSTCTRL, and storage for the remaining blocks. TCA0's outputs follow PORTMUX, and split mode
  gives real PWM edges; the TCB outputs stay on their default pins.
- **Platform generator.** `tools/avr/gen_platform.py` writes the classic platform descriptions from
  datasheet tables; the ATmega4809 description is written by hand, and `tools/avr/gen_xt_variants.py` derives the
  other 0-series parts from it.

## Bare-metal parts, tests and debugging

Besides the Arduino boards, `platforms/cpus/microchip/` has platforms for these parts:

| Family | Parts |
|---|---|
| classic megaAVR | ATmega328P, ATmega2560, ATmega32U4, ATmega164P, ATmega324P, ATmega644P, ATmega1284P (Timer3, USART1) |
| old register map | ATmega16, ATmega32 |
| megaAVR 0-series | ATmega4809, 4808, 3209, 3208, 1609, 1608, 809, 808 (the x08 parts without PORTB/PORTE, USART3, TCB3) |
| classic tinyAVR | ATtiny13(A), 24(A)/44(A)/84(A), 25/45/85, 261(A)/461(A)/861(A), 48/88, 87/167, 441/841, 828, 1634, 2313(A)/4313 |
| reduced core (AVRrc) | ATtiny4/5/9/10, 20, 40, 102/104 |
| tinyAVR 0/1-series | ATtiny2xx, 4xx, 8xx, 16xx, 32xx |
| tinyAVR 2-series | ATtiny424/426/427, 824/826/827, 1624/1626/1627, 3224/3226/3227 |

The CPU also knows ATmega48/88/8, ATmega164/324/644 (non-P), ATmega16A/32A (flash, SRAM, vectors), without
platforms.

**ATmega16/32.** These parts share I/O addresses between blocks (UBRRH/UCSRC by URSEL, SFIOR, MCUCSR/MCUCR bits of
several blocks, TIMSK/TIFR for all timers). The platform puts the newer-layout models (as on the ATmega644P) at
data 0xF000 + their ATmega644P address and forwards the old addresses: `AVR_ByteForward` for plain registers,
`AVR_BitMapRegister` for registers whose bits belong to several blocks (write-one-to-clear flags stay so),
`AVR_UrselRegister` for UBRRH/UCSRC. Not modelled: the double read of UCSRC, Timer2 on a 32 kHz crystal.
The SE/SM bits sit at different places on the two parts; the CPU reads them through `SleepControlAddress` and
`SleepEnableMask`.

**tinyAVR.** The 73 platforms are generated from the ATDF files of Microchip's ATtiny device pack:
`tools/avr/gen_tiny.py <ATtiny_DFP>` writes the classic and reduced-core parts, `tools/avr/gen_tiny_xt.py
<ATtiny_DFP>` the 0/1/2-series. The classic parts use the same hidden block at data 0xF000 as the ATmega16/32.
`AVR_USI` models the USI in three-wire and two-wire mode, `AVR_ADC` takes each part's input and reference table, and
`AVRxt_ADC2` is the 2-series' 12-bit ADC. The reduced core has r16-r31 only, its own LDS/STS encoding and cycle counts,
and flash at data 0x4000. No platform: ATtiny11, 12, 15, 26 and 43U. Storage only: the analog comparators, DAC, TCD, RTC/PIT,
event system and CCL of the 0/1/2-series. Clock: the internal oscillator without its prescaler (8 MHz, or 20 MHz on
the 0/1/2-series); writes to CLKPR or CLKCTRL do not change the speed.

**Watchdog on the 0-series.** `AVRxt_WDT` resets the machine after the CTRLA period (RSTCTRL.RSTFR shows WDRF);
WDR restarts it. Window mode and CCP timing are not modelled. avr-libc 2.0's `wdt_enable()` writes period 0
(off) for WDTO_15MS on these parts; write `WDT.CTRLA` with `_PROTECTED_WRITE`.

**Tests.** `tools/avr/baremetal/` has small avr-gcc programs that run on every part above: blink, uart_echo,
timer_irq (sleep and wake-up by Timer1/TCB0), adc, eeprom, extint (INT0 / PORT pin interrupt and pull-up),
twi_spi (classic and old parts), watchdog (reset and reset cause), tiny_timer1 and tiny_usi (the tinyAVR parts that
have these blocks), tca_split and tca_route (TCA PWM at the pins). `avr_test.h` hides the register families; parts
without a USART print through a software UART that `PinUART` reads at PB0/PB1. Directive comments in each program say how long to run, what to send and what to expect:

```bash
AVR_GCC=<bin>/avr-gcc RENODE_BIN=... python3 tools/avr/baremetal/run_tests.py [--parts atmega16,attiny85] [test ...]
```

The ATtiny parts also need `XC8_AVR_BIN` (MPLAB XC8's `avr/bin`) and `ATTINY_DFP` (the unpacked ATtiny device pack).

**Debugging.** Renode's GDB server speaks avr-gdb's register layout (r0-r31, SREG, SP, PC as a byte address) and
address spaces (flash at 0, data space at 0x800000). Load the platform and the ELF, then
`cpu ExecutionMode SingleStep` (to wait at the reset vector) and `machine StartGdbServer 3333 true`. Breakpoints,
stepping, memory and register access and data watchpoints (stopping right after the access) work with GDB 15;
GDB 7.8 (the Arduino toolchain's) fails on `continue` because it mishandles the reverse execution Renode offers.

**Oracle.** `tools/avr/compare_sim.py` runs a program on GDB's own AVR simulator (`target sim`, an avr-gdb
configured with `--enable-sim`) and on Renode, single-steps both and compares PC, r0-r31, SREG and SP after every
instruction. The simulator is only run, never copied (GPL). `tests/isa_c.c` matches for 20,000 steps on the
ATmega328P (-Os, -O2) and the ATmega2560 (about a minute each; GDB's scripted stepping slows down on much longer
runs, so compare windows with `--start <function>`).

**Against a real chip.** `tools/avr/hardware/compare.c` is one program for the board and for Renode. It measures
instruction cycles and flags, every waveform mode of the three timers, the prescaler, interrupt latency, wake-up from idle,
which register bits exist, and SPI, ADC, EEPROM and watchdog times. `compare.py` builds it, runs it in Renode and compares
the lines with `board-atmega328p.txt`, the output of an ATmega328P on an Arduino Nano (or with your own board, `--serial`):

```bash
AVR_GCC=<bin>/avr-gcc RENODE_BIN=... python3 tools/avr/hardware/compare.py --build /tmp/compare.elf
```

All lines agree except those that cannot be exact, which are only shown: the chip's RC oscillator (EEPROM, watchdog), its
bandgap voltage, the phase of a prescaler that was not reset, and interrupt latency. At 16 MHz a cycle is 62.5 ns and
Renode's time has whole nanoseconds, so a timer interrupt can come a cycle or two earlier than on the chip.

## Parts (sensors, actuators, displays)

`Peripherals/Parts/` holds MCU-independent models. Pin-level parts take the MCU pin's push-pull view or
its open-drain view: on an AVR port, outputs 0-7 are push-pull and 8-15 the bus view. They drive the pin's
input, and time their signals in exact virtual time. Ready-made wiring snippets are in
`tools/avr/examples/parts/`.

| Kind | Models |
|---|---|
| Sensors | DHT11/DHT22, DS18B20 (1-Wire with ROM search), HC-SR04 / PING))), BME280/BMP280 (real trimming and compensation), MPU-6050, LSM6DSOX/LSM6DS3/LSM6DSL, BH1750, INA219, SHT31, QMC5883L, HMC5883L, VL53L0X, MAX30102, HX711, MFRC522 with a MIFARE Classic card, IR receiver (NEC), KY-040 encoder, analog modules (potentiometer, joystick, LDR, soil, MQ-2, sound, LM35, TMP36), digital modules (PIR, button, tilt, obstacle) |
| Actuators | servo, relay/MOSFET, buzzer (note log), WS2812 strip, 28BYJ-48 + ULN2003, STEP/DIR driver (A4988, DRV8825, TMC2208), H-bridge with DC motor (L298N, L293D, TB6612FNG), PCA9685, DFPlayer Mini, 74HC595 |
| Displays | HD44780 (parallel and PCF8574 backpack), SSD1306, ILI9341/ST7735/ST7789 (MIPI DCS), TM1637, MAX7219, ST7701 (MIPI DSI) with GT911 touch |
| Helpers | `PinUART` (a UART on GPIO lines, e.g. for SoftwareSerial devices), `PartTime`, `PinWaveform` |

## Running sketches

```bash
# arduino-cli on PATH with arduino:avr, arduino:megaavr and the libraries (ARDUINO_CONFIG_FILE if not the default),
# ARDUINO_EXAMPLES pointing at arduino-examples/examples
RENODE_BIN=... python3 tools/avr/examples/run_examples.py [filter ...]
```

`run_examples.py` builds each sketch with arduino-cli and runs it on its board. It then checks Serial
output, pin levels, toggles and PWM duty (PinRecorder), monitor properties of the parts, and the log.
The spec is `examples.txt`, where each line is `board | sketch | seconds | checks`. It covers:

- the IDE's built-in examples;
- the core libraries;
- the usual library for every part above;
- USB CDC on the 32U4, SAMD21, Uno R4 Minima, Nano RP2040 Connect and Nano 33 BLE boards, through `Concerto_USBTestHost`;
- the megaAVR boards.

Sketches are built from the installed cores and libraries, which are LGPL, so no binaries are committed.
