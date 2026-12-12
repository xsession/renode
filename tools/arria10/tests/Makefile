# Bare-metal Arria 10 HPS test: make -C tools/arria10/tests [CROSS=arm-none-eabi-]
CROSS ?= arm-none-eabi-
CFLAGS = -mcpu=cortex-a9 -marm -mfloat-abi=soft -Os -g -ffreestanding -fno-builtin -nostdlib -Wall
a10_test.elf: start.S main.c link.ld
	$(CROSS)gcc $(CFLAGS) -T link.ld -o $@ start.S main.c -lgcc
clean:
	rm -f a10_test.elf
