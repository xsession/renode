# MSPM0G3507 / MSPM0C1103 platforms: peripheral reference

Platforms: `platforms/cpus/ti/mspm0g3507.repl`, `platforms/cpus/ti/mspm0c1103.repl` (and
`mspm0c1104.repl`, the same part with 16 KB flash). Boards: `platforms/boards/ti/lp_mspm0g3507.repl`,
`platforms/boards/ti/lp_mspm0c1104.repl`. Models: `src/Infrastructure/src/Emulator/Peripherals/
Peripherals/MSPM0/`. References: SLASEX6 and SLASF90 (datasheets), SLAU846 (G-series TRM), SLAU893
(C-series TRM), the MSPM0 SDK device headers and DriverLib.

Common behaviour (`MSPM0_Peripheral`):

* GPRCM: PWREN (0x800, key 0x26), RSTCTL (0x804, key 0xB1, reset and RESETSTKY), CLKCFG, STAT.
* Event ports FSUB_0/1 (0x400/0x404) and FPUB_0/1 (0x444/0x448), channels 1-15.
* Event groups at 0x1020 (CPU_INT), 0x1050, 0x1080 and 0x10B0, each with IIDX, IMASK, RIS, MIS,
  ISET and ICLR. Reading IIDX returns the lowest pending bit + 1 and clears it. CPU_INT is the IRQ
  output (level). The other groups are DMA triggers, pulsed on EVENTn and re-asserted when a DMA
  channel is enabled because DMA triggers are levels in hardware, or generic events published on FPUB.
* Byte and half-word accesses: an aligned access is a zero-extended 32-bit access.
* Clocks come from SYSCTL: PD0 peripherals run on ULPCLK, PD1 peripherals on MCLK.

## Memory

| Region | G3507 | C1103 / C1104 | Model |
|---|---|---|---|
| Flash (ECC corrected) | 0x00000000, 128 KB | 0x00000000, 8 / 16 KB | `MappedMemory`, erased 0xFF |
| Flash, ECC uncorrected | 0x00400000 | 0x00400000 | `MSPM0_FlashWindow` (stored bits) |
| Flash ECC code | 0x41800000 | - | `MSPM0_FlashWindow` kind "ecc" |
| SRAM | 0x20200000 (0x20100000 parity view), 32 KB | 0x20000000, 1 KB (page-sized 4 KB) | `MappedMemory` |
| NONMAIN | 0x41C00000, 512 B (page-sized) | same | `MappedMemory`, erased |
| FACTORY | 0x41C40000 | same | `MSPM0_FactoryRegion`: DEVICEID, USERID, SRAMFLASH, TEMP_SENSE0 |

## System

| Peripheral | Address | Model | Notes |
|---|---|---|---|
| CPUSS INT_GROUP0/1 | 0x40400000 | `MSPM0_CPUSS` | input 8 g + n is source n of group g; IIDX read clears a bit that comes back while the source stays high. C110x has only GROUP0 |
| SYSCTL | 0x400AF000 | `MSPM0_SYSCTL` | family "g"/"c". SYSOSC, LFOSC/LFXT, HFXT, SYSPLL equations, MCLK/ULPCLK dividers, CLKSTATUS GOOD flags and interrupts, FCC, RESETCMD (machine reset), RSTCAUSE (clears on read), SYSSTATUS FLASHSEC/FLASHDED (SYSSTATUSCLR), NMI group (NMIRIS, FLASHDED NMI to the NVIC through `nmi`). CPU speed follows MCLK. Low-power policies are stored only: WFI waits for an interrupt |
| FLASHCTL | 0x400CD000 | `MSPM0_FLASHCTL` | program 1/2/4/8 words (bits only cleared, CMDBYTEN, DATAVEREN), sector/bank erase, read verify, blank verify, clear status. Dynamic write protection A/B/NM, re-armed after each program/erase. F021 SEC-DED ECC over data and word address (as TI's Fapi_calculateEcc); a manual ECC that mismatches gives a corrected CPU view, the raw view at 0x400000, and SYSSTATUS FLASHSEC or FLASHDED + NMI on a CPU read. DONE interrupt on INT_GROUP0 bit 3 |
| IOMUX | 0x40428000 | `MSPM0_IOMUX` | PINCM (PF, PC, INENA, PIPU/PIPD, INV, HIZ1 open drain). Pin level = output driver, peripheral signal, external input or pull. Peripheral inputs follow the pin when INENA is set. GPIO 0-31 = PA, 32-63 = PB. Pin recorder: `RecordPin n`, `PinEdges`, `PinFrequency`, `PinDuty`, `PinLevel`. LEDs and buttons attach as `iomux@n` |
| GPIOA/B | 0x400A0000/0x400A2000 | `MSPM0_GPIO` | DOUT and SET/CLR/TGL, DOE, byte views, DIN, rising/falling interrupts (POLARITY), GEN_EVENT0/1, subscriber ports (SUBnCFG output actions). Input filters not modelled |
| DMA | 0x4042A000 | `MSPM0_DMA` | G: 7 channels, C: 1. Software, FSUB and peripheral triggers, chaining (DMATINT). Single, block, repeated single and repeated block modes. Widths 8-64 bit, strides, fill, gather and table modes. Early IRQ (PREIRQ), ADDRERR. Transfers are instant; priority and burst settings are stored |
| WUC, DEBUGSS | 0x40424000, 0x400C7000 | `MSPM0_Simple` | storage; FSUB events become SUB0/SUB1 pulses |

## Communication

| Peripheral | G3507 | C1103 | Model | Notes |
|---|---|---|---|---|
| UART | UART0-3 | UART0 | `MSPM0_UART` | 4-entry FIFOs, IFLS levels, baud rate from clock, oversampling, IBRD/FBRD; loopback, RX timeout, EOT, error flags. DMA RX/TX on EVENT1/EVENT2 with DMA_DONE |
| SPI | SPI0-1 | SPI0 | `MSPM0_SPI` | controller with attached `ISPIPeripheral` devices, frame sizes, loopback, packing, DMA |
| I2C | I2C0-1 | I2C0 | `MSPM0_I2C` | controller bursts and target (own addresses, SOAR/SOAR2). Instances on the same `Bus` name talk to each other, also across machines. DMA. Not modelled: 10-bit addressing on the bus, multi-controller arbitration, SMBus PEC |
| CAN-FD | MCAN0 | - | `CAN.MCAN` + `MSPM0_MCANWrapper` | Bosch M_CAN core (message RAM at 0x40508000). The wrapper's INTL0/1 pulse once per rising line and re-pulse on MCANSS_EOI while the line stays high. Internal loopback raises TC and the reception flags together |

## Timers

`MSPM0_Timer` (TIMA/TIMG):

* Event-driven counter (CTR read on demand): down, up/down and up modes, repeat, CVAE load.
* Compare and capture with shadow load/compare, CCACT/OCTL output actions and polarity.
* Dead band: RISEDELAY delays CCPn, FALLDELAY delays CCPn_CMPL.
* Repeat counter (TIMA), fault inputs, QEI (TIMG8), cross trigger (CTTRIG) and event ports.
* Not modelled: input glitch filters, debug halt behaviour, Hall mode XOR.

| G3507 | C1103 |
|---|---|
| TIMG0, TIMG8 (QEI), TIMG6/7 (shadow), TIMG12 (32-bit), TIMA0 (4 CCP), TIMA1 | TIMG14 (4 CCP), TIMG8 (QEI), TIMA0 |

## Math, security, watchdog, RTC

| Peripheral | Model | Notes |
|---|---|---|
| CRC | `MSPM0_CRC` | CRC16-CCITT / CRC32 (C110x: CRC16 only, `crc32: false`), bit reverse, endianness, byte swap, CRCIN_IDX alias |
| MATHACL (G) | `MSPM0_MATHACL` | SINCOS, ATAN2, DIV, SQRT, MPY32/64, SQUARE32/64, MAC/SAC with QVAL scaling, saturation and status flags; exact results at once (not NUMITER iterations) |
| AES (G) | `MSPM0_AES` | encrypt, decrypt, key expansion with 128/192/256-bit keys; AESAXDIN/AESAXIN for software CBC/OFB/CFB chaining. Not modelled: the AESCMEN block-count cipher modes driven by DMA |
| TRNG (G) | `MSPM0_TRNG` | power-up self tests (pass), captures at the decimation rate with CAPTURED_RDY, seeded random data; health tests never fail |
| WWDT0/1 | `MSPM0_WWDT` | keys, restart 0xA7, period table, closed window, interval mode, reset with RSTCAUSE |
| RTC (G) | `MSPM0_RTC` | calendar (binary/BCD, leap years), alarms A1/A2, time event, prescaler interrupts. Calibration, temperature compensation and time stamps are stored only |

## Analog

| Peripheral | Model | Notes |
|---|---|---|
| ADC12 | `MSPM0_ADC`, `MSPM0_ADCResults` (SVT alias) | `adc0 SetChannelVoltage <ch> <V>`. Internal channels: temperature (factory TEMP_SENSE0, -1.8 mV/°C), VDD/3 and analog nodes. Conversion sequences, repeat, triggers, averaging, window comparator, FIFO, DMA. C series: REFCFG reference buffer (`referenceBuffer: true`). MANUAL sampling is treated as AUTO |
| COMP0-2 (G) | `MSPM0_COMP` | input voltages via `SetInputVoltage`, VDDA/VREF reference directly or through the 8-bit DAC, hysteresis, edge interrupts, output COMPn_OUT to pins, events and TIMA fault/capture inputs |
| DAC12 (G) | `MSPM0_DAC12` | 12/8-bit codes, VDDA or VREF reference, FIFO with sample timer and DMA; output as analog node DAC0 |
| OPA0/1 (G) | `MSPM0_OPA` | buffer and PGA gains 1-32 (clamped to the rails), inputs from pins, DAC0, GPAMP or the other OPA; outputs as analog nodes OPA0/OPA1 |
| VREF | `MSPM0_VREF` | 2.5 V / 1.4 V internal reference node |

## Not present yet

GPAMP and the G-series low-power modes (STOP/STANDBY clock gating), the BSL, and the NONMAIN boot
configuration effects (SWD lock, BSL invoke pin) are not modelled. Code that depends on them runs, but
those features have no effect.
