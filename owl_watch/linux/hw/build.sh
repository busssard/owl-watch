#!/bin/sh
# Needs gcc-arm-none-eabi (Debian and Ubuntu: apt install gcc-arm-none-eabi). The finished files are already in ../bin.
set -e
cd "$(dirname "$0")"; mkdir -p obj ../bin
CC=arm-none-eabi-gcc; F="-std=c99 -march=armv5te -mthumb -mthumb-interwork -Os -Wall -ffreestanding -fno-strict-aliasing -DOWL_FREESTANDING -I../../core $OWL_TEILE"
for p in 1 2; do $CC $F -DPLAN=$p -nostdlib -nostartfiles -Wl,-T,loader.ld loader.c -lgcc -o obj/loader$p.elf; arm-none-eabi-objcopy -O binary obj/loader$p.elf ../bin/loader$p.bin; done
$CC -c start.s -o obj/start.o; $CC $F -c main.c -o obj/main.o; for f in a23 lcdgfx sd rtc audio; do $CC $F -c $f.c -o obj/$f.o; done
for f in gfx owl font inhalt; do $CC $F -c ../../core/$f.c -o obj/$f.o; done
$CC $F -nostdlib -nostartfiles -Wl,-T,main.ld -Wl,-Map,obj/main.map obj/start.o obj/main.o obj/a23.o obj/lcdgfx.o obj/sd.o obj/rtc.o obj/audio.o obj/owl.o obj/gfx.o obj/font.o obj/inhalt.o -lgcc -o obj/watch.elf
arm-none-eabi-objcopy -O binary -R .bss obj/watch.elf ../bin/watch.bin
arm-none-eabi-size obj/watch.elf; ls -l ../bin
