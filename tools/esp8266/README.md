# ESP8266 in Renode

`platforms/cpus/espressif/esp8266.repl` describes the ESP8266EX: the Tensilica L106 core (a new `esp8266`
configuration of the Xtensa core, built from Espressif's `xtensa-overlays`), 64 KiB ROM, 96 KiB DRAM, 64 KiB
IRAM, RTC memory and a 4 MiB SPI flash. The flash is mapped linearly at 0x40200000, which covers the cache
window of the first megabyte. The models are in `src/Infrastructure/src/Emulator/Peripherals/Peripherals/ESP8266/`;
[PERIPHERALS.md](PERIPHERALS.md) lists what each covers.

```
mach create "esp8266"
machine LoadPlatformDescription @platforms/cpus/espressif/esp8266.repl
sysbus LoadELF @tools/esp8266/bootrom/esp8266_bootrom.elf
flash LoadBinary @flash.bin 0x0
uart0 CreateFileBackend @uart0.txt true
emulation RunFor "3"
```

## Boot ROM

The ESP8266's mask ROM is Espressif's code, so `bootrom/` has a behavioural replacement (`build.sh` builds it
with the xtensa-lx106-elf GCC; the ELF is checked in). At reset it does what the mask ROM does for a flash boot:

1. prints the `ets Jan  8 2013,rst cause:N, boot mode:(3,6)` banner with the reset cause from the RTC;
2. reads the image header at flash offset 0;
3. copies its segments into IRAM, DRAM or RTC memory and checks the image checksum;
4. jumps to the entry point.

So the SDK's 2nd-stage bootloader runs, reads the partition table and starts the application, as on the chip.

The ROM also provides every ROM function the RTOS and NONOS SDKs link against (`esp8266.rom.ld`,
`esp8266.bootloader.rom.ld`), each at its real address:
- flash access (`SPIRead`, `SPIWrite`, `SPIEraseSector`, `SPI_read_data`, `SPI_page_program`, ...) through
  the SPI0 flash controller model;
- `ets_io_vprintf`, `uart_div_modify` and `uart_rx_one_char`;
- the analog I2C register helpers;
- the string and memory functions, and the libgcc soft-float and 64-bit helpers.

## Clock and timers

DPORT_CTL switches the CPU between 80 and 160 MHz. CCOUNT, CCOMPARE and the instruction rate follow the switch;
the SDK's default is 160 MHz. The platform sets two properties on the Xtensa CPU so that CCOMPARE matches CCOUNT:
- `CompareTimeScale` corrects the translation library, which schedules CCOMPARE in units 1000 times those it
  counts CCOUNT in;
- `CycleCounterDivider` halves CCOUNT at 80 MHz.

With them, FreeRTOS ticks and `vTaskDelay` take their real time.

## ESP8266_RTOS_SDK v3.4 examples

`examples/build_examples.sh` builds SDK examples out of tree with the SDK's own make and writes a 4 MiB
`flash.bin` per example. The image holds the bootloader, partition table and application at the offsets
`make print_flash_cmd` lists. The SDK needs Python with its `requirements.txt`; give that Python as `PYTHON`.

```
IDF_PATH=.../ESP8266_RTOS_SDK XTENSA_LX106_BIN=.../xtensa-lx106-elf/bin ESP8266_WORK=<dir> PYTHON=<venv>/bin/python \
    tools/esp8266/examples/build_examples.sh
ESP8266_WORK=<dir> RENODE_BIN=... XTENSA_LX106_BIN=... ESP8266_JOBS=6 tools/esp8266/examples/run_examples.py
```

`examples/examples.txt` checks 14 examples, about 4 minutes with 6 jobs. The checks cover UART output, pin
activity, inputs and attached devices.

| Example | What is checked |
|---|---|
| hello_world | boot and chip information, and the countdown in real time |
| gpio | outputs, and edge interrupts on GPIO4/5 through jumper wires from GPIO15/16 |
| hw_timer | FRC1 at 100 µs, 1 ms and 10 ms with auto-reload, toggling GPIO12/15 |
| uart_echo, uart_events, uart_select | UART input, echo, events, the RX timeout and select() |
| ledc, pwm | the SDK's software PWM, timed by the WiFi MAC's TSF timer through the NMI, on four pins |
| adc | TOUT at 0.5 V reads 511 |
| i2c | an MPU6050 (Renode's model) on the bit-banged I2C bus: WHO_AM_I, temperature, 1 g on Z |
| i2s | the sample-format loop runs |
| spi_oled | the HSPI and GPIO set-up and command stream to the display |
| spiffs | format, write, rename and read back a file in the flash partition |
| console | `help` and `free` typed on UART0 |

The example list leaves out:
- WiFi, protocols, provisioning and OTA, since there is no radio;
- the SPI slave examples, which need a second board as master;
- `ir_tx`, whose carrier comes from the I2S clock;
- `ir_rx`, which waits for an IR remote.

## Bare-metal test

`tests/periph.c` is a register-level test with its own start-up (`crt0.S`, `esp8266.ld`), loaded directly as an
ELF without the ROM. It checks:
- a GPIO edge interrupt through a wire;
- FRC1 interrupts;
- CCOUNT against FRC2;
- a CCOMPARE0 interrupt;
- SPI flash erase, program and read, by command and through the cache window;
- RTC scratch memory and the eFuse MAC.

Its 12 results land in `r[]`, and UART0 prints `ESP8266 OK` when all pass.

```
xtensa-lx106-elf-gcc -O1 -mlongcalls -mtext-section-literals -nostdlib -ffreestanding -T tools/esp8266/tests/esp8266.ld \
    tools/esp8266/tests/crt0.S tools/esp8266/tests/periph.c -lgcc -o periph.elf
renode --console -e '$elf=@periph.elf; include @tools/esp8266/tests/periph.resc'
```
