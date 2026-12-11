# MPC5200B peripherals in Renode

The registers sit at MBAR = 0xF0000000, where U-Boot moves them and where Linux device trees expect them.
At reset MBAR is 0x80000000. A 256-byte window stays there to absorb the boot loader's relocation write.

| Module | Address (MBAR +) | Model | Covers |
|---|---|---|---|
| e300/G2_LE core | — | `CPU.PowerPc`, cpuType `MPC5200B` | soft TLB (603-style), BATs, reset vector 0xFFF00100, time base and decrementer at `TimeBaseFrequency` (33.333 MHz = XLB / 4; decrementer exception on 0 to -1) in virtual time |
| Interrupt controller | 0x500 | `IRQControllers.MPC5200_PIC` | critical/main/peripheral sources, masks, IRQ0-3 sense and edge clear, encoded status as Linux reads it, CEb routing; inputs are level1 * 32 + level2 |
| GPT0-7 | 0x600 + n * 0x10 | `Timers.MPC5200_GPT` | internal timer (one-shot/continuous, prescaler, interrupt), GPIO in/out on the timer pin, GPT0 watchdog (machine reset on expiry) |
| PSC1-6 | 0x2000, 0x2200, 0x2400, 0x2600, 0x2800, 0x2C00 | `UART.MPC5200_PSC` | UART mode: MR1/MR2, status, commands, 8-bit buffer, ISR/IMR interrupts, divider and baud rate, FIFO counters |
| I2C1/2 | 0x3D00, 0x3D40 | `I2C.NXP_IMX_I2C` (`registerInTopByte`) | master transfers, NAK, interrupt; the same I2C block as i.MX |
| BestComm | 0x1200 | `DMA.MPC5200_BestComm` | all registers stored, IntPend (write 1 to clear) / IntMask and the summary interrupt (peripheral 0); tasks are not executed |
| SRAM | 0x8000 | `Memory.MappedMemory` 16 KB | |
| Memory map control, SDRAM controller, CDM, LocalPlus, slice timers, RTC, MSCAN, GPIO (std + wakeup), PCI, SPI, USB OHCI, XLB, FEC, ATA, LPB FIFO | | `Memory.ArrayMemory` | registers read back what was written; the CDM is preset (JTAG ID, PORCFG 0x08 = 400 MHz core with 133.33 MHz XLB from the 33.333 MHz reference, PLL lock) |

## phyCORE-MPC5200B-tiny board (`platforms/boards/phycore-mpc5200b-tiny.repl`)

| Part | Where | Model |
|---|---|---|
| 64 MB DDR SDRAM | 0x00000000 | `Memory.MappedMemory` |
| 16 MB NOR flash | 0xFF000000 | `Memory.MappedMemory` (no CFI command set: U-Boot reports 0 bytes of flash) |
| PCF8563 RTC | I2C2 0x51 | `Miscellaneous.PCF8563` |
| CAT24WC32 EEPROM (U-Boot environment) | I2C2 0x52 | `Miscellaneous.AT24Cxx` (32 kbit) |
| Console | PSC3 | |

## Not modelled yet

- The BestComm task engine. Without it, Ethernet (FEC), ATA and PSC DMA carry no data: Linux probes them, but they
  move nothing.
- The CFI command set of the NOR flash.
- MSCAN, SPI, USB OHCI, the internal RTC, the slice timers and PCI work only as register storage. Linux's OHCI driver
  therefore fails to start the USB host; the other drivers of `mpc5200_defconfig` probe without errors.
