# Classic ESP32 and LilyGO T-Beam on Renode

Platform: `platforms/cpus/espressif/esp32.repl` (ESP32-D0WD/D0WDQ6, two Xtensa LX6 cores).
Board: `platforms/boards/lilygo/ttgo_t_beam_v1_1.repl` (T-Beam V1.1: SX1278 LoRa, AXP192, NEO-6M GPS, SSD1306 OLED,
user button IO38, LED GPIO4). Script: `scripts/single-node/ttgo_t_beam.resc` (set `$image`).

## Booting

The chip boots like the real one: the behavioural mask ROM (`bootrom/esp32_bootrom.elf`) prints the ROM banner,
loads the second-stage bootloader from flash offset 0x1000 and enters it; the bootloader verifies the app image
(SHA-256 accelerator) and maps it through the flash MMU; the app starts the APP CPU through DPORT and the ROM hands
it its entry. Unmodified Arduino-ESP32 and ESP-IDF images run (tested with Arduino core 4.0.0 / ESP-IDF 6.1 and
Meshtastic 2.7.26 built on Arduino-ESP32 2.0 / ESP-IDF 4.4).

```
mach create
machine LoadPlatformDescription @platforms/boards/lilygo/ttgo_t_beam_v1_1.repl
sysbus LoadELF @tools/esp32/bootrom/esp32_bootrom.elf
spi1.flash LoadImage @sketch.ino.merged.bin 0      # 4 MB image: bootloader 0x1000, partitions 0x8000, app 0x10000
showAnalyzer uart0
start
```

The ROM implements the ROM functions ESP-IDF links against (console and `ets_printf`, delays, reset control,
interrupt matrix, flash MMU/cache, SPI flash, GPIO matrix, analog I2C registers, CRC, MD5, the libc subset and
libgcc). Its code occupies two gaps in the ROM's Bluetooth area; the Bluetooth functions themselves are a shim that
passes packets to a controller model outside this tree (see PERIPHERALS.md). Rebuild it with `bootrom/build.sh` (needs the `xtensa-esp32-elf` GCC, `XTENSA_ESP32_BIN`).

## Examples

`examples/build_examples.sh` builds sketches with `arduino-cli` (`ESP32_WORK`, `ARDUINO_ENV`, `LILYGO`), and
`examples/run_examples.py` runs and checks them (`ESP32_WORK`, `RENODE_BIN`, see the script's docstring).
`examples/examples.txt` lists the checked sketches:

| Sketch | Checks |
|---|---|
| `sketches/tbeam_selftest` | I2C scan (AXP192 + OLED), AXP192 ID, rails and battery voltage, OLED, LoRa begin/send, GPS NMEA, button, LED |
| LilyGO `ArduinoLoRa/LoRaSender` | board setup, LoRa packets sent on the radio model |
| LilyGO `GPS/TinyGPS_Example` | TinyGPSPlus location from the NEO-6M model |
| LilyGO `PMU` | XPowersLib AXP192 status |
| LilyGO `Sensor/I2CScanner` | devices at 0x34 and 0x3C |

LilyGO's board code predates ESP-IDF 6; the build script maps the renamed RTC calibration type. The PMU example
also needs `T_BEAM` defined.

## Meshtastic

The official Meshtastic `tbeam` release image runs (tested with 2.7.26). It detects the AXP192, the SSD1306 and the
u-blox 6 GPS (UBX MON-VER), gets a GPS fix, initialises the SX127x through RadioLib, builds its screen frames and
sends NodeInfo and Position packets (AES-CTR through the AES accelerator).

Bluetooth must be off: the emulated chip has no Bluetooth controller. `meshtastic/make_image.py <release dir>
<out.bin> --region EU_433 --mklittlefs <path>` builds the 4 MB image from the files of `firmware-esp32-<v>.zip`
and puts a LittleFS with a `/prefs/config.proto` (Bluetooth off, region, LoRa preset, GPS, serial console) at the
spiffs partition (0x300000). `meshtastic/two_nodes.resc` (set `$image`) runs two boards with different MACs and GPS
positions on one radio medium: each node decodes the other's packets, adds it to its node database and relays.

## Timing

CCOUNT and CCOMPARE follow the CPU clock DPORT selects (40/80/160/240 MHz); the timer groups, LACT (esp_timer),
RTC timer and watchdogs run on virtual time. Run Renode with an open stdin when it is started from scripts
(`run_examples.py` does this): its console reader spins on end-of-file.
