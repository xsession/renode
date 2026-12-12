# Arria 10 SoC in Renode

`platforms/cpus/intel/arria10-hps.repl` describes the hard processor system (HPS) of the Intel (Altera)
Arria 10 SoC: a dual Cortex-A9 MPCore with its peripherals. `platforms/boards/intel-arria10-socdk.repl`
adds the Arria 10 SoC development kit: 1 GB of HPS DDR4, the 24C32 EEPROM on I2C1, the KSZ9031 PHY on EMAC0
and the A10SR system resource chip (a MAX V CPLD) on SPI1. Addresses and interrupts follow Linux's
`socfpga_arria10.dtsi`; interrupt numbers in the platform are GIC SPI numbers.

The clock manager starts as U-Boot leaves it on the dev kit (25 MHz osc1): MPU 1200 MHz, Cortex-A9
private timers 300 MHz, l4_sp and l4_sys_free 100 MHz. Linux reads its clock rates from these registers.

## What is modelled

| Block | Model | Notes |
|---|---|---|
| 2 x Cortex-A9 | `CPU.ARMv7A` | CPU1 is held until the reset manager releases it (Linux SMP bring-up) |
| GIC, SCU, private and global timers, PL310 | Renode's ARM models | |
| OCRAM 256 KB | `MappedMemory` | |
| Reset manager | `SocFPGA_A10_ResetManager` | releases CPU1 when MPUMODRST bit 1 clears; software reset |
| UART0/1 | `NS16550` (32-bit registers) | console on UART1 |
| SP and OSC1 timers | `DesignWare_APB_Timer` | free-running and user-defined modes, interrupts |
| GPIO0-2 | `DesignWare_APB_GPIO` (24 pins) | |
| I2C0-4 | `DesignWare_APB_I2C` | absent addresses abort with NOACK like the hardware |
| SPI0/1 | `DesignWare_SPI` | four chip selects; Renode numbers targets from 1 |
| USB0/1 | `DesignWare_USB_OTG` | |
| DMA | `PL330_DMA` | |
| EMAC0 | `SynopsysEthernetMAC` | PHY at MDIO address 4 |
| A10SR (board) | `Altera_A10SR` | LEDs, push buttons, DIP switches, power-good; IRQ on GPIO1 pin 5 |
| Clock and system managers, watchdogs, SD/MMC, QSPI, EMAC1/2, FPGA manager, SDRAM and ECC controllers, NoC firewalls | `ArrayMemory` | register storage only |

The SD/MMC host is not modelled, so the Linux scripts disable its device-tree node and boot from an initramfs.

## Bare-metal register test

`tests/main.c` (with `start.S` and `link.ld`) runs from OCRAM on CPU0 and checks the global timer, 20 ms of
OSC1 timer and private-timer interrupts through the GIC, the A10SR over SPI1, an EEPROM write and read on
I2C1 and a NOACK abort, GPIO, and, when one is loaded, an FPGA design behind the lightweight bridge.

```
make -C tools/arria10/tests CROSS=arm-none-eabi-
renode -e "set elf @tools/arria10/tests/a10_test.elf; set out @/abs/uart1.txt; include @tools/arria10/tests/a10-baremetal.resc"
```

The log ends with `DONE all passed`.

## Linux

`tests/a10-linux.resc` starts a zImage the way U-Boot does (r2 = device tree, PC at the image) with
`socfpga_arria10_socdk_sdmmc.dtb` and the console on UART1:

```
renode -e "set zimage @zImage; set dtb @socfpga_arria10_socdk_sdmmc.dtb; set out @/abs/uart1.txt; include @tools/arria10/tests/a10-linux.resc"
```

`$bootargs` and `$disabled` (device-tree nodes to disable) can be set before the include. Linux 6.6 built
with `socfpga_defconfig` brings up both cores, the timers, UART, I2C devices, the A10SR and its GPIOs, and
EMAC0 with its PHY, then runs `/init` from an initramfs. The script answers at the shell with `echo`,
`sleep`, `interrupts` and `uptime`. That works with all 1 GB, high memory and high-memory page tables
included, on both cores (checked with serial and parallel execution).

## FPGA fabric

The FPGA side is emulated by the FPGA emulator (`tools/fpga_emulator`): a Verilog design is synthesised to
Arria 10 atoms (ALMs, M20K, MLAB, DSP), checked against its RTL, and Verilated into a library that
`FpgaBus.cs` puts on the system bus. `tests/a10-fabric.resc` places one behind the lightweight HPS-to-FPGA
bridge (0xFF200000) with its interrupts on GIC SPI 19 onwards and drives it from the monitor;
`tests/a10-baremetal-fabric.resc` runs the bare-metal test against it.

```
python3 tools/fpga_emulator/FPGA-Emulation-Pilot/tools/bus_case.py -o /abs/a10bus
renode -e "set fabric @/abs/a10bus/fpga_bus.so; include @/abs/a10bus/FpgaBus.cs; include @tools/arria10/tests/a10-fabric.resc"
```

The fabric clock runs in virtual time (100 MHz in the scripts); each bus access advances it by the cycles
the transfer takes.

## Fixes in the shared models

- tlib, ARMv7: the Inner Shareable TLB operations (TLBIALLIS, TLBIMVAIS, ...) reach the other cores, and
  ICIALLU/ICIALLUIS drop translated code. A Cortex-A9 MPCore broadcasts these in hardware, so Linux sends no
  IPI; without this the second core kept stale kernel mappings and stale code.
- DesignWare I2C: RX_FULL fired with an empty FIFO; a disabled controller kept its interrupt asserted
  (an interrupt storm in Linux); absent targets were never NACKed.
- DesignWare SPI: deselecting kept the old target number, so the next transfer went nowhere.
- DesignWare GPIO: a data-register write on a port with fewer than 32 pins threw.
- Synopsys Ethernet MAC: an MDIO read of an absent PHY returns 0xFFFF.
