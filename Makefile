CC = gcc
CFLAGS = -m32 -std=gnu99 -ffreestanding -O2 -Wall -Wextra -fno-pic -fno-pie -fno-stack-protector -mno-red-zone
AS = as
ASFLAGS = --32
LDFLAGS = -m elf_i386 -T linker.ld -nostdlib

all: myos.bin arenaos.iso

boot.o: boot.s
	$(AS) $(ASFLAGS) boot.s -o boot.o

kernel.o: kernel.c
	$(CC) $(CFLAGS) -c kernel.c -o kernel.o

myos.bin: boot.o kernel.o
	ld $(LDFLAGS) boot.o kernel.o -o myos.bin

arenaos.iso: myos.bin
	mkdir -p isodir/boot/grub
	cp myos.bin isodir/boot/myos.bin
	echo 'menuentry "ArenaOS" {' > isodir/boot/grub/grub.cfg
	echo '	multiboot /boot/myos.bin' >> isodir/boot/grub/grub.cfg
	echo '}' >> isodir/boot/grub/grub.cfg
	grub-mkrescue -o arenaos.iso isodir

clean:
	rm -f *.o myos.bin arenaos.iso
	rm -rf isodir
