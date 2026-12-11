# MPC5200B in Renode

`platforms/cpus/nxp/mpc5200b.repl` describes the NXP (Freescale) MPC5200B: an e300/G2_LE PowerPC core
with the MPC5200 peripheral set, big-endian. `platforms/boards/phycore-mpc5200b-tiny.repl` adds the
phyCORE-MPC5200B-tiny module (PCM-030): 64 MB SDRAM, 16 MB NOR flash, and an RTC and EEPROM on I2C2.
[PERIPHERALS.md](PERIPHERALS.md) lists what each model covers.

The core starts at the G2 reset vector 0xFFF00100 with MSR[IP] set, so exceptions vector to 0xFFF00xxx
until the software clears IP. The time base and decrementer run at `cpu TimeBaseFrequency` (33.333 MHz,
bus / 4) in virtual time. Set the property to 0 to get the old Renode behaviour: a 128 MHz decrementer
and a time base that only advances when it is read.

## Bare-metal register test

`tests/main.c` with `tests/start.S` and `tests/link.ld` runs from flash at 0xFFF00000. It checks:

- the PSC3 UART;
- the time base against a 1 ms GPT one-shot (33333 ticks);
- 20 ms of decrementer and GPT2 interrupts (20 each), the GPT2 ones through the PIC;
- the BestComm interrupt registers;
- an I2C NAK;
- the PSC3 receive interrupt.

```
make -C tools/mpc5200/tests CROSS=<bootlin powerpc-e300c3>/bin/powerpc-linux-
renode -e "set elf @tools/mpc5200/tests/mpc5200b_test.elf; set out @/abs/psc3.txt; include @tools/mpc5200/tests/periph.resc"
```

The log ends with `DONE all passed`.

## U-Boot and Linux

Tested with these sources and toolchain:

- **Toolchain:** Bootlin `powerpc-e300c3--glibc--stable-2024.05-1` (GCC 13.3).
- **U-Boot 2017.05**, `pcm030_defconfig`. This is the last release that still has the MPC5xxx CPUs.
  Build it with `KCFLAGS="-fcommon -Wno-error -std=gnu89 -DCONFIG_SYS_BOOTM_LEN=0x2000000"`. The default
  8 MiB limit is too small for a kernel with a built-in initramfs ("Image too large").
- **Linux 6.6.66**, `mpc5200_defconfig` and `pcm030.dtb`. The kernel was packed with
  `mkimage -A ppc -O linux -T kernel -C gzip -a 0 -e 0`.

`tests/pcm030-linux.resc` boots the board:

1. U-Boot runs from flash.
2. The script stops autoboot.
3. It runs `bootm` on a uImage at 0x01000000 and the DTB at 0x00F00000, both preloaded in SDRAM.
4. Linux boots to the init in its initramfs.

Before `bootm` the script sets `bootm_mapsize` and `bootm_size` to 0x2000000. Without them U-Boot only
maps the first 8 MiB for the device tree and fails with "Failed to allocate 0x100 bytes below 0x800000".

```
renode --console --disable-gui -e "set uboot @u-boot.bin; set uimage @uImage; set dtb @pcm030.dtb; set out @/abs/console.txt; include @tools/mpc5200/tests/pcm030-linux.resc"
```

U-Boot reports the CPU at 400 MHz with a 133 MHz bus and 64 MiB DRAM. It reads its environment from the
I2C EEPROM, which is blank, so it uses the default environment. The flash shows 0 bytes because the CFI
command set is not modelled.

`tests/pcm030-linux.robot` is the same flow for `renode-test`; it needs Robot Framework.

### Linux without U-Boot

U-Boot's delay loops make the first second of the run slow. `tests/pcm030-linux-direct.resc` starts the
kernel directly instead:

- the raw kernel (`objcopy -O binary vmlinux`) is loaded at 0;
- the DTB is loaded at 0x00F00000;
- the registers are set for the ePAPR entry, and MBAR is moved to 0xF0000000.

The DTB must carry what U-Boot would fill in: `timebase-frequency` 33333333, the core, bus, IPB and PCI
clocks, and `chosen/bootargs`. Keep `timebase-frequency` equal to the model's `TimeBaseFrequency`,
as on the real board, or kernel time drifts from emulated time.

```
renode --console --disable-gui -e "set kernel @vmlinux.bin; set dtb @pcm030-renode.dtb; set out @/abs/console.txt; include @tools/mpc5200/tests/pcm030-linux-direct.resc"
```

### What the Linux run shows

With the init in `tests/` as the initramfs, the direct boot reaches the shell 0.43 s into emulated time.
A 20 s run takes about 20 s on the host. Then:

- `/proc/cpuinfo` shows a G2_LE at 400 MHz with a 33.333 MHz time base and 64 MB.
- `sleep 2` takes 2000 ms of emulated time, and `uptime` agrees with the emulated seconds. The same holds
  when U-Boot boots the kernel.
- Characters typed on PSC3 reach the shell through its receive interrupt.
- Both I2C buses probe, and the AT24 EEPROM at 0x52 is found.
- Only the USB host fails to start (`ppc-of-ohci ... startup error -1`): OHCI is register storage.

### What Linux needed in the core model

Upstream Renode ran PowerPC code only with the MMU off. Linux on this core needed three fixes in
`tlib/arch/ppc/op_helper.c` and one in `Cores/PowerPC/PowerPc.cs`:

- **SDR1.** `helper_store_sdr1` aborted. It now sets the page table base.
- **BAT registers.** Writes to the BAT registers were dropped, because the helper bodies were commented
  out. They are now stored.
- **Instruction TLB misses.** A code-fetch MMU fault found while no block was running hit an assert. It
  now leaves the loop without the block hook, as the Arm port does, so the 603 software-TLB miss handlers
  run.
- **Decrementer.** On classic PowerPC the exception comes when the count passes from 0 to -1, so Linux
  writes n - 1 for n ticks and writes 0 to raise irq_work. Renode treated 0 as "off", so Linux idled until
  some other interrupt (a 2 s sleep took 3 s, init started 19 s late). With `TimeBaseFrequency` set, a write
  of n now interrupts n + 1 ticks later. The legacy mode (0) is unchanged.
