#!/bin/sh
# Builds ../bin/sdload.bin, the reader of the storage chip for linux/bilder. OUT=folder puts it somewhere else.
# It is only delivered when no code for writing to the chip, to the flash or to the clock is in it.
set -e
cd "$(dirname "$0")"; OUT=${OUT:-../bin}; T=$(mktemp -d); trap 'rm -rf "$T"' EXIT; mkdir -p "$OUT"
F="-std=c99 -march=armv5te -mthumb -mthumb-interwork -Os -Wall -Wextra -ffreestanding -fno-strict-aliasing -ffunction-sections -fdata-sections"
cat > "$T/ld" <<'L'
ENTRY(_start)
SECTIONS { . = 0x70008000; __start = .; .text : { KEEP(*(.text._start)) *(.text*) *(.rodata*) *(.data*) . = ALIGN(4); } __data_end = .;
  .bss (NOLOAD) : { *(.bss*) *(COMMON) . = ALIGN(4); } __bss_end = .;
  ASSERT(. <= 0x70009600, "too big for the memory inside the chip, the stack needs its place up to 0x7000A000") /DISCARD/ : { *(.ARM*) *(.comment) *(.note*) } }
L
arm-none-eabi-gcc $F -fwhole-program -c sdload.c -o "$T/sdload.o"; arm-none-eabi-gcc $F -c a23.c -o "$T/a23.o"
arm-none-eabi-gcc $F -nostdlib -nostartfiles -Wl,-T,"$T/ld" -Wl,--gc-sections "$T/sdload.o" "$T/a23.o" -lgcc -o "$T/e"
arm-none-eabi-objcopy -O binary -R .bss "$T/e" "$T/b"; arm-none-eabi-size "$T/e"; arm-none-eabi-nm "$T/e"
arm-none-eabi-objdump -d "$T/e" > "$T/d"
if arm-none-eabi-nm "$T/e" | grep -i -E ' (put|sd_write|rtc_|fl_|flash|unlock|commit)'; then echo "STOP: code for writing is inside"; exit 1; fi
# 0x2898 and 0x2B98 CMD24, 0x3099 and 0x3399 CMD25, 0xA0140000 flash, 0xA0710000 clock. Every number that is too large for one instruction lies in the
# file at a place that can be divided by 4. That no other command is sent is seen in the simulated watch, which writes down every command
python3 - "$T/b" <<'P'
import struct, sys
d = open(sys.argv[1], 'rb').read()
words = {struct.unpack_from('<I', d, i)[0] for i in range(0, len(d) - 3, 4)}
bad = [hex(w) for w in words if w in (0x2898, 0x2B98, 0x3099, 0x3399, 0x2899, 0x2B99, 0x586A, 0x9136) or w >> 16 in (0xA014, 0xA071) or w >> 24 == 0x10 and w >> 8 != 0x1000FF]
print('numbers for writing in the file:', bad or 'none'); sys.exit(bool(bad))
P
cp "$T/b" "$OUT/sdload.bin"; [ -z "$KEEP" ] || cp "$T/e" "$T/d" "$KEEP"; ls -l "$OUT/sdload.bin"
