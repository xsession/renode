# nRF51 peripheral models

These models live in `src/Infrastructure/src/Emulator/Peripherals/Peripherals/NRF51/`; section numbers refer to
the nRF51 Series Reference Manual v3.0. Every block has the usual nRF layout:

- tasks at 0x000 (write 1 to trigger);
- events at 0x100 (cleared by writing 0);
- SHORTS at 0x200;
- INTEN, INTENSET and INTENCLR at 0x300–0x308.

Every event also goes to the PPI, which writes 1 to the task address (TEP) of each enabled channel whose event
address (EEP) matches.

| Block | Address | Covered | Not modelled |
|---|---|---|---|
| POWER/CLOCK | 0x40000000 | HFCLK/LFCLK start and stop, CAL, the calibration timer, RESETREAS, GPREGRET (kept over resets), RAMON/RAMONB, POFCON, DCDCEN, SYSTEMOFF (wake-up on GPIO DETECT with a reset, RAM kept); chip reset on SYSRESETREQ (from the NVIC) or the watchdog | power-fail comparator events, oscillator start-up times |
| RADIO | 0x40001000 | registers and the state-machine events (READY, ADDRESS, PAYLOAD, END, DISABLED) with the shortcuts, so transmit code completes | an air interface: nothing is sent, and nothing is received |
| UART0 | 0x40002000 | RX/TX tasks, RXDRDY one byte at a time from a 6-byte FIFO, TXDRDY one character time later, ERRORSRC overrun, RXTO | flow control (HWFC is stored only), parity errors |
| SPI0/TWI0, SPI1/TWI1 | 0x40003000, 0x40004000 | one address chooses the block by ENABLE (`serial0`/`serial1`; the models sit at alias addresses). SPI master: double-buffered TXD, timed bytes, READY per byte entering RXD, one device and a chip-select GPIO (`CsPin`). TWI master: STARTRX/STARTTX/STOP/SUSPEND/RESUME, BB shortcuts, timed bytes, ANACK on a missing device, devices on `twi0`/`twi1` | SPIS (the SPI slave), TWI clock stretching |
| GPIOTE | 0x40006000 | 4 channels, event mode (IN[n] on edges), task mode (OUT[n] set/clear/toggle the pin it takes over), PORT on DETECT | |
| ADC | 0x40007000 | 8/9/10-bit conversions (20–68 µs), AIN0–7 with 1/1, 2/3 and 1/3 prescaling or VDD, VBG/VDD/external references (`adc SetVoltage <ain> <V>`, `Vdd`, `ExtRef0/1`) | |
| TIMER0–2 | 0x40008000… | timer and counter modes, PRESCALER, BITMODE (TIMER1/2 limited to 16 bits), CC[0–3], CAPTURE, compare events with the CLEAR/STOP shortcuts | |
| RTC0/RTC1 | 0x4000B000, 0x40011000 | 24-bit counter at 32768/(PRESCALER+1), TICK/OVRFLW/COMPARE events only while enabled in INTEN or EVTEN (EVTEN routes them to the PPI), rescheduling when INTEN changes (FreeRTOS tickless idle) | |
| TEMP, RNG, ECB | 0x4000C000–0x4000E000 | temperature in 0.25 °C steps (`temp Temperature`), random bytes with the VALRDY_STOP shortcut, AES-128 ECB on the key/clear/cipher block in RAM | |
| WDT | 0x40010000 | CRV, RREN, RR[0–7] reload, CONFIG (locked while running), TIMEOUT followed by a chip reset with RESETREAS.DOG | |
| QDEC | 0x40012000 | samples A/B at 128 µs × 2^SAMPLEPER, accumulates steps and double transitions, REPORTRDY after REPORTPER samples, shortcuts. The LED lights LEDPRE µs before each sample and is released when the block is disabled; the first sample after reset is a reference | debounce filter |
| LPCOMP | 0x40013000 | compares an analogue input (the ADC model's voltages) against 1/8–7/8 VDD or AREF; READY/UP/DOWN/CROSS events and shortcuts | ANADETECT wake from System OFF |
| NVMC | 0x4001E000 | READY, CONFIG (WEN/EEN), ERASEPAGE/ERASEALL/ERASEUICR; flash and UICR start erased (0xFF) | write timing, the write-only-to-0 rule (CPU writes land as written) |
| PPI | 0x4001F000 | 16 channels, 4 groups, the 12 preprogrammed channels (20–31) | |
| GPIO | 0x50000000 | OUT/IN/DIR and the SET/CLR registers, PIN_CNF (direction, input buffer, pull, sense), DETECT, pins as GPIO lines (`gpio0 OnGPIO`), `RecordPin`/`PinEdges`/`PinLevel`, `Wire from to` | drive strength |
| CCM/AAR, SWI | 0x4000F000, 0x40014000 | tagged (reads 0) | CCM/AAR encryption, address resolution |

## Examples left with start-up checks only

- `radio/receiver`, `radio_test`: no packets arrive, because the radio has no air interface.
- `spis`: there is no SPI slave model and no master to talk to it.
- `csense`, `csense_drv`: capacitive sensing times an RC charge on a pin, which the GPIO model does not simulate.
- `template_project`: it has nothing to observe.
