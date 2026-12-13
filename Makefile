# BOMBOCLAAT-OS - simple x86_64 operating system
# Copyright (C) 2026 Jakub Fietko <fietkojakub@proton.me>
# SPDX-License-Identifier: GPL-3.0-or-later

# change -O2 to -Og or -O0 when debugging
CFLAGS =-m64 \
        -O2 \
        -pipe \
        -ffreestanding \
        -fno-stack-protector \
        -fno-stack-check \
        -fno-pie \
        -fno-PIC \
        -mno-80387 \
        -mno-mmx \
        -mno-sse \
        -mno-sse2 \
        -mno-red-zone \
        -mcmodel=kernel \
        -Iinclude \
        -march=x86-64 \
        -g \
        -Wall \
		-Wextra \
		-Werror=return-type \
		-Werror=implicit-function-declaration
LDFLAGS = -m elf_x86_64 -nostdlib -static -z max-page-size=0x1000 --gc-sections -T link.ld

C_SOURCES = $(shell find . -path "./iso" -prune -o -path "./include" -prune -o -path "./bomboclaat-os" -prune -o -name "*.c" -print)
CPP_SOURCES = $(shell find . -path "./iso" -prune -o -path "./include" -prune -o -path "./bomboclaat-os" -prune -o -name "*.cpp" -print)
ASM_SOURCES = $(shell find . -path "./iso" -prune -o -path "./include" -prune -o -path "./bomboclaat-os" -prune -o -name "*.asm" -print)

C_OBJECTS = $(patsubst ./%, build/%.o, $(C_SOURCES))
CPP_OBJECTS = $(patsubst ./%, build/%.o, $(CPP_SOURCES))
ASM_OBJECTS = $(patsubst ./%, build/%.o, $(ASM_SOURCES))
ALL_OBJECTS = $(C_OBJECTS) $(CPP_OBJECTS) $(ASM_OBJECTS)

BUILD_NO := $(shell [ -f build_no.txt ] && cat build_no.txt || echo 0)
NEW_BUILD_NO := $(shell echo $$(($(BUILD_NO) + 1)))

INITRAMFS = init.cpio

all: iso_gen
	@echo "Done"

prepare:
	@echo $(NEW_BUILD_NO) > build_no.txt
	@mkdir -p build iso

$(ALL_OBJECTS): | prepare

limine_download:
	@if [ ! -d "limine-binary" ]; then \
	    echo "Downloading Limine binaries..."; \
	    curl -L -o limine.tar.gz https://github.com/Limine-Bootloader/Limine/releases/latest/download/limine-binary.tar.gz; \
	    mkdir -p limine-tmp; \
	    tar -xf limine.tar.gz -C limine-tmp; \
	    mv limine-tmp/* limine-binary; \
	    rm -rf limine-tmp limine.tar.gz; \
	    echo "Building limine utility..."; \
	    $(MAKE) -C limine-binary; \
	fi

#delete -D LOG_FULL if you don't wanna see logs on every kernel function call
build/%.c.o: %.c
	@mkdir -p "$(dir $@)"   
	@echo "  CC   $<"
	@gcc $(CFLAGS) -D BUILD_NUMBER=$(NEW_BUILD_NO) -D __ARCH_X86_64 -D LOG_FULL -c $< -o $@ 

build/%.cpp.o: %.cpp
	@mkdir -p "$(dir $@)"   
	@echo "  CC   $<"
	@g++ $(CFLAGS) -c $< -o $@ 

build/%.asm.o: %.asm
	@mkdir -p "$(dir $@)"   
	@echo "  AS   $<"
	@nasm -f elf64 $< -o $@

build_os:
	@$(MAKE) -C bomboclaat-os --no-print-directory

$(INITRAMFS): build_os
	@mv bomboclaat-os/init.cpio $(INITRAMFS)

link: $(ALL_OBJECTS)
	$(eval ALL_OBJ := $(shell find build -name "*.o"))
	$(eval BOOT_OBJ := $(shell find build -name "boot.asm.o"))
	$(eval OTHER_OBJ := $(filter-out $(BOOT_OBJ), $(ALL_OBJ)))
	@echo "  LD   build/mierdux"
	@ld $(LDFLAGS) -o build/mierdux $(BOOT_OBJ) $(OTHER_OBJ)

iso_gen: link $(INITRAMFS) limine_download
	@echo "Generating ISO image..."
	@mkdir -p iso/boot/limine
	@mkdir -p iso/EFI/BOOT
	
	@cp build/mierdux iso/boot/
	@cp limine.conf iso/boot/limine/
	@cp init.cpio iso/boot/
	
	@cp limine-binary/limine-bios.sys limine-binary/limine-bios-cd.bin \
	    limine-binary/limine-uefi-cd.bin iso/boot/limine/
	@cp limine-binary/BOOTX64.EFI iso/EFI/BOOT/
	@cp limine-binary/BOOTIA32.EFI iso/EFI/BOOT/
	
	@xorriso -as mkisofs -R -r -J -b boot/limine/limine-bios-cd.bin \
	    -no-emul-boot -boot-load-size 4 -boot-info-table -hfsplus \
	    -apm-block-size 2048 --efi-boot boot/limine/limine-uefi-cd.bin \
	    -efi-boot-part --efi-boot-image --protective-msdos-label \
	    iso -o bomboclaat-os.iso > /dev/null 2>&1
	    
	@./limine-binary/limine bios-install bomboclaat-os.iso > /dev/null 2>&1

run:
	@echo "Running in QEMU"
	@qemu-system-x86_64 \
	    -drive if=pflash,format=raw,readonly=on,file=/usr/share/OVMF/x64/OVMF_CODE.4m.fd \
	    -drive if=pflash,format=raw,file=./OVMF_VARS.fd \
	    -cdrom bomboclaat-os.iso \
	    -boot d \
	    -audiodev pipewire,id=speaker \
	    -machine pcspk-audiodev=speaker \
	    -m 2048M \
		-machine q35,acpi=on \
    	-device virtio-balloon \
	> /dev/null 2>&1

run-gdb:
	@echo "Running in QEMU (gdb debug mode)"
	@qemu-system-x86_64 \
	    -drive if=pflash,format=raw,readonly=on,file=/usr/share/OVMF/x64/OVMF_CODE.4m.fd \
	    -drive if=pflash,format=raw,file=./OVMF_VARS.fd \
	    -cdrom bomboclaat-os.iso \
	    -boot d \
	    -audiodev pipewire,id=speaker \
	    -machine pcspk-audiodev=speaker \
	    -m 2048M \
		-machine q35,acpi=on \
    	-device virtio-balloon \
		-no-reboot \
		-no-shutdown \
		-S \
		-s

disk-img:
	@qemu-img create -f raw disk.img 256M
	@mkfs.fat -F 32 disk.img
	@mcopy -i disk.img init.cpio ::init.cpio

clean:
	@rm -rf build/ iso/ bomboclaat-os.iso
	@rm -f $(INITRAMFS)
	@$(MAKE) -C bomboclaat-os clean --no-print-directory

clean-all: clean
	@rm -rf limine-binary

.PHONY: all prepare build_os clean clean-all run run-gdb disk-img limine_download link iso_gen
