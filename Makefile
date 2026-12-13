CC = gcc
AS = gcc
LD = ld

# Compiler-Flags
CFLAGS = -std=c11 -ffreestanding -O2 -Wall -Wextra -m64 -march=x86-64 -mno-sse -mno-sse2 \
         -Iinclude -Ikernel -mcmodel=kernel -mno-red-zone




ASFLAGS = -c -m64

# Linker-Flags
LDFLAGS = -T linker.ld -z max-page-size=0x1000 --no-warn-rwx-segments 

C_SRCS = $(wildcard kernel/*.c) $(wildcard kernel/**/*.c)
S_SRCS = $(wildcard kernel/*.S) $(wildcard kernel/**/*.S)

# file & directory structure
OBJS = $(patsubst kernel/%.c, build/%.o, $(C_SRCS)) $(patsubst kernel/%.S, build/%.o, $(S_SRCS))

TARGET = build/kernel.elf

all: prep $(TARGET) iso

prep:
	@mkdir -p build output
	@cd kernel && find . -type d -exec mkdir -p ../build/{} \;

# rule for c files
build/%.o: kernel/%.c
	@mkdir -p $(dir $@)
	$(CC) -c $< -o $@ $(CFLAGS)

# rule for assembly
build/%.o: kernel/%.S
	@mkdir -p $(dir $@)
	$(AS) $(ASFLAGS) $< -o $@

$(TARGET): $(OBJS)
	$(LD) $(OBJS) -o $(TARGET) $(LDFLAGS)

iso: $(TARGET)
	@echo "=== Starte automatische ISO-Erstellung ==="
	./build_iso.sh

clean:
	rm -rf build output iso
	@echo "=== Projekt erfolgreich bereinigt ==="

.PHONY: all prep iso clean

