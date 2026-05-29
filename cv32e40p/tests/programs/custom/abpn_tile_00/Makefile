RISCV_PREFIX ?= /opt/riscv/bin/riscv32-unknown-elf-
CC      := $(RISCV_PREFIX)gcc
OBJCOPY := $(RISCV_PREFIX)objcopy
OBJDUMP := $(RISCV_PREFIX)objdump

PROG := abpn_tile_00
CFLAGS ?= -march=rv32imc -mabi=ilp32 -O2 -g -ffreestanding -fno-builtin
LDFLAGS ?= -nostartfiles -Wl,--gc-sections

.PHONY: all clean

all: $(PROG).hex

$(PROG).elf: $(PROG).c
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $<

$(PROG).bin: $(PROG).elf
	$(OBJCOPY) -O binary $< $@

$(PROG).hex: $(PROG).bin
	hexdump -v -e '1/4 "%08x\n"' $< > $@
	$(OBJDUMP) -d $(PROG).elf > $(PROG).dis

clean:
	rm -f $(PROG).elf $(PROG).bin $(PROG).hex $(PROG).dis
