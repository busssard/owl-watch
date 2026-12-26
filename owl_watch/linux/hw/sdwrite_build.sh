#!/bin/sh
# Builds ../bin/sdwrite.bin, the writer for linux/buecher (sdload.c with sdwrite.h). OUT=folder puts it somewhere else.
# It is only delivered when nothing that writes to the flash chip or to the clock is in it, and when each command that writes to the storage chip is there once.
set -e
cd "$(dirname "$0")"; OUT=${OUT:-../bin}; T=$(mktemp -d); trap 'rm -rf "$T"' EXIT; mkdir -p "$OUT"
F="-std=c99 -march=armv5te -mthumb -mthumb-interwork -Os -Wall -Wextra -ffreestanding -fno-strict-aliasing -ffunction-sections -fdata-sections -DWRITER"
cat > "$T/ld" <<'L'
ENTRY(_start)
SECTIONS {
  .text 0x70008000 : AT(0x20000) { __start = .; KEEP(*(.text._start)) *(.text*) *(.rodata*) *(.data*) . = ALIGN(4); __data_end = .; }
  .slow (0x20000 + SIZEOF(.text)) : AT(0x20000 + SIZEOF(.text)) { *(.slow*) . = ALIGN(4); }
  .bss (__data_end) (NOLOAD) : { *(.bss*) *(COMMON) . = ALIGN(4); __bss_end = .; }
  ASSERT(__bss_end <= 0x70009C00, "too big for the memory inside the chip, the stack needs its place up to 0x7000A000") /DISCARD/ : { *(.ARM*) *(.comment) *(.note*) } }
L
arm-none-eabi-gcc $F -fwhole-program -c sdload.c -o "$T/sdload.o"; arm-none-eabi-gcc $F -c a23.c -o "$T/a23.o"
arm-none-eabi-gcc $F -nostdlib -nostartfiles -Wl,-T,"$T/ld" -Wl,--gc-sections "$T/sdload.o" "$T/a23.o" -lgcc -o "$T/e"
arm-none-eabi-objcopy -O binary -R .bss "$T/e" "$T/b"; arm-none-eabi-size -A "$T/e" | grep -E "text|slow|bss"
if arm-none-eabi-nm "$T/e" | grep -i -E ' (sd_write|rtc_|fl_|flash|unlock|commit)'; then echo "STOP: this does not belong here"; exit 1; fi
python3 - "$T/b" <<'P'
import struct, sys
d = open(sys.argv[1], 'rb').read(); words = [struct.unpack_from('<I', d, i)[0] for i in range(0, len(d) - 3, 4)]
bad = [hex(w) for w in words if w in (0x2B98, 0x3399, 0x2899, 0x2B99, 0x586A, 0x9136) or w >> 16 in (0xA014, 0xA071) or w >> 24 == 0x10 and w >> 8 != 0x1000FF]
one, many = words.count(0x2898), words.count(0x3099)
print(f'flash, clock or other ways to write: {bad or "none"}. CMD24 {one} time(s), CMD25 {many} time(s)'); sys.exit(bool(bad) or one != 1 or many != 1)
P
cp "$T/b" "$OUT/sdwrite.bin"; [ -z "$KEEP" ] || cp "$T/e" "$KEEP/sdwrite.elf"; ls -l "$OUT/sdwrite.bin"
