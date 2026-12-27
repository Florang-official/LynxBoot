F = -m32 -march=i686 -Os -ffreestanding -fno-pie -fno-stack-protector -fno-asynchronous-unwind-tables -mno-sse -mno-mmx -fno-builtin -Wall -Wextra -Isrc -Iinclude
# KERNEL=path/to/kernel.elf replaces the bundled example kernel
KERNEL ?= build/test.elf

all: lynxboot.iso
.PHONY: all run clean test lynxboot.iso
build:
	mkdir -p build
STD = build/io.o build/string.o build/memory.o build/format.o
$(STD): build/%.o: src/std/%.c | build
	gcc $(F) -c $< -o $@
build/boot.o: src/boot.S | build
	gcc $(F) -c $< -o $@
build/%.o: src/%.c src/boot.h | build
	gcc $(F) -c $< -o $@
build/shell.o: src/shell.cpp src/boot.h | build
	g++ $(F) -fno-exceptions -fno-rtti -fno-threadsafe-statics -c $< -o $@
build/loader.bin: build/fat.o $(STD) build/menu.o build/boot.o build/core.o build/hw.o build/shell.o linker.ld
	ld -m elf_i386 -T linker.ld -o build/loader.elf build/boot.o build/core.o build/hw.o build/fat.o $(STD) build/menu.o build/shell.o
	objcopy -O binary build/loader.elf $@
build/mbr.bin: src/mbr.S | build
	gcc -m32 -c $< -o build/mbr.o
	ld -m elf_i386 -Ttext 0x600 -e _start --oformat binary -o $@ build/mbr.o
build/test.elf: example/kernel.S example/kernel.ld | build
	gcc $(F) -c $< -o build/kernel.o
	ld -m elf_i386 -n -T example/kernel.ld -o $@ build/kernel.o
build/std.elf: example/std_kernel.c example/kernel.ld $(STD) | build
	gcc $(F) -c $< -o build/std_kernel.o
	ld -m elf_i386 -n -T example/kernel.ld -o $@ build/std_kernel.o $(STD)
build/test16.bin: example/k16.S | build
	gcc -m32 -c $< -o build/k16.o
	ld -m elf_i386 -Ttext 0 -e _start --oformat binary -o $@ build/k16.o
build/test64.elf: example/k64.S | build
	gcc -c $< -o build/k64.o
	ld -m elf_x86_64 -n -T example/kernel.ld -o $@ build/k64.o
lynxboot.iso: build/std.elf build/test.elf build/test16.bin build/test64.elf build/loader.bin build/mbr.bin $(KERNEL) iso/boot/boot.cfg tools/mkiso.py
	rm -f iso/boot/kernel.elf
	$(if $(KERNEL),cp $(KERNEL) iso/boot/kernel.elf)
	cp build/test16.bin build/test64.elf iso/boot/
	cp build/test.elf iso/boot/testgfx.elf
	cp build/std.elf iso/boot/std.elf
	python3 tools/mkiso.py build/loader.bin build/mbr.bin iso $@
run: lynxboot.iso
	qemu-system-x86_64 -cdrom lynxboot.iso -m 256
clean:
	rm -rf build lynxboot.iso iso/boot/*.elf iso/boot/*.bin

test: lynxboot.iso
	sh test/run.sh
