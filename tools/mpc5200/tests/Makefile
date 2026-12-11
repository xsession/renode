# Bare-metal MPC5200B test. CROSS defaults to the Bootlin powerpc-e300c3 toolchain prefix.
CROSS ?= powerpc-linux-
CFLAGS = -Os -mcpu=e300c3 -msoft-float -ffreestanding -fno-builtin -nostdlib -Wall -mno-sdata -G0 -fno-stack-protector -fno-pic -static

all: mpc5200b_test.elf mpc5200b_test.bin

mpc5200b_test.elf: start.S main.c link.ld
	$(CROSS)gcc $(CFLAGS) -T link.ld -o $@ start.S main.c -lgcc

mpc5200b_test.bin: mpc5200b_test.elf
	$(CROSS)objcopy -O binary $< $@

clean:
	rm -f mpc5200b_test.elf mpc5200b_test.bin
