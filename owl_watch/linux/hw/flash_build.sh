#!/bin/sh
# Builds the two flash helpers. OUT=folder puts them somewhere else than ../bin.
set -e
cd "$(dirname "$0")"; OUT=${OUT:-../bin}; mkdir -p "$OUT"
F="-std=c99 -march=armv5te -mthumb -mthumb-interwork -Os -Wall -Wextra -ffreestanding -fno-strict-aliasing -nostdlib -nostartfiles -Wl,-T,loader.ld"
for v in ro rw; do
	D=; [ $v = rw ] && D=-DFLASH_WRITE
	arm-none-eabi-gcc $F $D -ffunction-sections -fdata-sections -Wl,--gc-sections flashload.c flash.c -lgcc -o "$OUT/flash_$v.elf"
	arm-none-eabi-objcopy -O binary "$OUT/flash_$v.elf" "$OUT/flash_$v.bin"; arm-none-eabi-size "$OUT/flash_$v.elf"; rm "$OUT/flash_$v.elf"
done
