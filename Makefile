.DEFAULT_GOAL := run

K := kernel
U := user

-include $(K)/*.d
-include $(U)/*.d

KOBJS := \
	$(K)/entry.o \
	$(K)/timer.o \
	$(K)/start.o \
	$(K)/main.o  \
	$(K)/spinlock.o \
	$(K)/sleeplock.o \
	$(K)/myprintf.o \
	$(K)/uart.o \
	$(K)/string.o \
	$(K)/kmem.o \
	$(K)/vmem.o \
	$(K)/trap.o \
	$(K)/kernelvec.o \
	$(K)/proc.o \
	$(K)/scheduler.o \
	$(K)/trampoline.o \
	$(K)/swtch.o \
	$(K)/cpu.o \
	$(K)/context.o \
	$(K)/plic.o \
	$(K)/virtio.o \
	$(K)/sysproc.o \
	$(K)/sysfile.o \
	$(K)/syscall.o \
	$(K)/bcache.o \
	$(K)/flash.o \
	$(K)/exe.o \
	$(K)/uservmem.o \
	$(K)/fs.o \
	$(K)/log.o \
	$(K)/file.o \


UPROGS := \
	$U/_main\
	$U/_shell\
	$U/_sleep\
	$U/_ls\
	$U/_cat\
	$U/_mkdir\
	$U/_rm\
	$U/_touch\
	$U/_vi\




QEMU := qemu-system-riscv64

CPUS ?= 4

QEMUOPTS = -machine virt -bios none -kernel $K/kernel \
	-m 128M -smp $(CPUS) -nographic \
	-drive file=fs.img,if=none,format=raw,cache=writethrough,id=x0 \
	-device virtio-blk-device,drive=x0,bus=virtio-mmio-bus.0 \
	-netdev user,id=net0 \
	-device virtio-net-device,netdev=net0,bus=virtio-mmio-bus.1 \
	-drive if=pflash,file=flash.img,format=raw,unit=1

QEMUOPTS_LOG = -d int,guest_errors -D qemu.log
QEMUOPTS_GDB = -s -S

TOOLPREFIX := riscv64-unknown-elf-
CC := $(TOOLPREFIX)gcc
LD := $(TOOLPREFIX)ld
OBJDUMP := $(TOOLPREFIX)objdump
OBJCOPY := $(TOOLPREFIX)objcopy

CFLAGS_BASE := -Wall -Werror -O -MD -msmall-data-limit=0 -mno-relax
CFLAGS_BASE += -march=rv64gc -mabi=lp64
CFLAGS_BASE += -mcmodel=medany
CFLAGS_BASE += -ffreestanding -fno-common -nostdlib -nostartfiles
CFLAGS_BASE += -fno-omit-frame-pointer -I.
CFLAGS_BASE += -DNCPU=$(CPUS)

CFLAGS := $(CFLAGS_BASE)

LDFLAGS := -z max-page-size=4096

ifdef DEBUG
  CFLAGS += -ggdb
endif


MKFLASH = tools/mkflash
MKFS = tools/mkfs
FLASH_ARGS := $(foreach prog,$(UPROGS),$(patsubst $U/_%,%,$(prog)) $(prog))

$(MKFLASH): tools/mkflash.c
	gcc -o $(MKFLASH) tools/mkflash.c

$(MKFS): tools/mkfs.c
	gcc -o $(MKFS) tools/mkfs.c

$(K)/kernel: $(KOBJS) $(K)/kernel.ld
	$(LD) $(LDFLAGS) -T $(K)/kernel.ld -o $@ $(KOBJS)
	$(OBJDUMP) -S $@ > $(K)/kernel.asm

$(K)/%.o: $(K)/%.c
	$(CC) $(CFLAGS) -c -o $@ $<

$(K)/%.o: $(K)/%.S
	$(CC) $(CFLAGS) -c -o $@ $<


ULIB := $U/usys.o

$U/%.o: $U/%.c
	$(CC) $(CFLAGS) -c -o $@ $<

$U/%.o: $U/%.S
	$(CC) $(CFLAGS) -c -o $@ $<

$U/_%: $U/%.o $(ULIB)
	$(LD) $(LDFLAGS) -N -e main -Ttext 0 -o $@ $^
	$(OBJDUMP) -S $@ > $@.asm

# ========== 目标 ==========

.PHONY: all qemu run kernel flash fs clean debug hjm

all: qemu

# 全量编译 + 启动 QEMU
qemu: kernel flash fs
	$(QEMU) $(QEMUOPTS)

# 直接启动 QEMU（不重新编译）
run:
	$(QEMU) $(QEMUOPTS)

debug:
	$(QEMU) $(QEMUOPTS) $(QEMUOPTS_GDB)

# 编译内核（不重编 fs.img / flash.img）
kernel: $(K)/kernel

# 编译 flash.img
flash: $(MKFLASH) $(UPROGS)
	$(MKFLASH) flash.img $(FLASH_ARGS)

# 编译 fs.img
fs: $(MKFS) txt/*
	$(MKFS) fs.img txt

# 编译全部产物并清理中间文件
hjm: kernel flash fs
	rm -f $(K)/*.o $(K)/*.d $(K)/kernel.asm
	rm -f $(U)/*.o $(U)/*.d $(U)/_*.asm
	rm -f $(MKFLASH) $(MKFS)

clean:
	rm -f $(K)/*.o $(K)/*.d $(K)/kernel $(K)/kernel.asm *.log
	rm -f $(U)/*.o $(U)/*.d $(U)/_* $(U)/*.asm
	rm -f fs.img flash.img $(MKFLASH) $(MKFS)
