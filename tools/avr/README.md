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
| Arduino Uno WiFi Rev2 | ATmega4809 | `arduino_uno_wifi_rev2.repl` | USART3 (Wi-Fi module not modelled) |
| Arduino Due | SAM3X8E | `arduino_due.repl` | UART (programming port); Serial1-3: USART0/1/3 |
| Arduino Uno R4 WiFi | RA4M1 | `arduino_uno_r4_wifi.repl` | SCI9 (to the ESP32-S3 bridge); Serial1: SCI2 |
| Arduino Uno R4 Minima | RA4M1 | `arduino_uno_r4_minima.repl` | USB CDC; Serial1: SCI2 |
| Arduino Nano 33 IoT | ATSAMD21G18A | `arduino_nano_33_iot.repl` | USB CDC; Serial1: SERCOM5; LSM6DS3 IMU (NINA-W102 Wi-Fi not modelled) |
| Arduino MKR WiFi 1010 | ATSAMD21G18A | `arduino_mkr_wifi_1010.repl` | USB CDC; Serial1: SERCOM5; BQ24195 PMIC on Wire |
| Arduino Nano RP2040 Connect | RP2040 | `arduino_nano_rp2040_connect.repl` (load the RP2040 boot ROM first) | USB CDC; Serial1: UART0; LSM6DSOX IMU |
| Arduino GIGA R1 WiFi | STM32H747 (M7) | `arduino_giga_r1.repl` (load the `.hex`; `cpu InitVectorTableOffset 0x08040000`) | USB CDC (not modelled); Serial1: USART1 |
| Arduino UNO Q | STM32U585 | `arduino_uno_q.repl` (core loader ELF + sketch `.bin-zsk.bin` at 0x08100000; drive PG13 high) | Monitor link to the MPU (not modelled); Serial1: USART1 |
| Arduino Nano 33 BLE | nRF52840 | `arduino_nano_33_ble.repl` (sketch at 0x10000: `cpu InitVectorTableOffset 0x10000`) | USB CDC (with VBUS: `clock VbusPresent true`); Serial1: UARTE0 |

ARM boards run with Renode's Cortex-M models. `PerformanceInMips` is set so the Arduino cores' calibrated
delay loops come out exact: 56 MIPS for the 84 MHz SAM3X, 24 for the 48 MHz RA4M1, 36 for the 48 MHz SAMD21.

Not modelled yet:
- **Due:** the PWM controller and TC waveform outputs (`analogWrite` on PWM pins), native USB (`SerialUSB`) and the DAC.
- **Uno R4:** the DAC and the R4 WiFi's LED matrix and ESP32-S3.
- **SAMD21:** TCC PWM outputs (`analogWrite`), the DAC and the NINA-W102 Wi-Fi/BLE module.
- **Nano RP2040 Connect:** the NINA-W102, the PDM microphone and the ATECC608A.
- **GIGA R1:** USB (OTG FS: mbed's STM32 USB stack would need a full DesignWare OTG device model), the Wi-Fi/BLE
  module, QSPI flash, display and camera connectors.
- **UNO Q:** the Linux (QRB2210) side, so `Serial`/Monitor and the Bridge, and the LED matrix.
- **Nano 33 BLE:** the radio (BLE) and the APDS-9960, HTS221 and LPS22HB of the Sense variants.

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
ATmega2560 and ATmega4809 at -Os and -O2.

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
  CPUINT/CLKCTRL/RSTCTRL, and storage for the remaining blocks.
- **Platform generator.** `tools/avr/gen_platform.py` writes the classic platform descriptions from
  datasheet tables; the ATmega4809 description is written by hand.

## Parts (sensors, actuators, displays)

`Peripherals/Parts/` holds MCU-independent models. Pin-level parts take the MCU pin's push-pull view or
its open-drain view: on an AVR port, outputs 0-7 are push-pull and 8-15 the bus view. They drive the pin's
input, and time their signals in exact virtual time. Ready-made wiring snippets are in
`tools/avr/examples/parts/`.

| Kind | Models |
|---|---|
| Sensors | DHT11/DHT22, DS18B20 (1-Wire with ROM search), HC-SR04 / PING))), BME280/BMP280 (real trimming and compensation), MPU-6050, LSM6DSOX/LSM6DS3/LSM6DSL, BH1750, INA219, SHT31, QMC5883L, HMC5883L, VL53L0X, MAX30102, HX711, MFRC522 with a MIFARE Classic card, IR receiver (NEC), KY-040 encoder, analog modules (potentiometer, joystick, LDR, soil, MQ-2, sound, LM35, TMP36), digital modules (PIR, button, tilt, obstacle) |
| Actuators | servo, relay/MOSFET, buzzer (note log), WS2812 strip, 28BYJ-48 + ULN2003, STEP/DIR driver (A4988, DRV8825, TMC2208), H-bridge with DC motor (L298N, L293D, TB6612FNG), PCA9685, DFPlayer Mini, 74HC595 |
| Displays | HD44780 (parallel and PCF8574 backpack), SSD1306, ILI9341/ST7735/ST7789 (MIPI DCS), TM1637, MAX7219 |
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
