#!/bin/sh
# Builds Owl Watch for the inside of the original software. Needs gcc-arm-none-eabi and python3.
#   ./stock/build.sh                    only our own parts, to ../build/stock
#   OWL_IMAGE=image_liste.json ./stock/build.sh BACKUP IMAGE   the same, but Owl Watch opens only from the list of games, not by itself
#   ./stock/build.sh BACKUP IMAGE       also the changed image (see patch.py), IMAGE must lie outside of the project or in its folder backup/
# Parts can be left out, see core/teile.h: OWL_TEILE="-DMIT_HOEREN=0" ./stock/build.sh
# Since the step "games" everything fits. What is named in OFF is left out, OWL_TEILE="-DMIT_SCHIEBEN=1" puts it in.
# Pages do not slide in here yet (MIT_SCHIEBEN=0): port.c does not ask os_shift(), and the scrolling of the screen chip (33h, 37h) waits for the test E6 on the watch
set -e
HERE=$(cd "$(dirname "$0")" && pwd); O=$HERE/../build/stock; mkdir -p "$O"
case "$1" in ""|/*) B=$1;; *) B=$PWD/$1;; esac; case "$2" in ""|/*) I=$2;; *) I=$PWD/$2;; esac
CORE=${OWL_CORE:-$HERE/../core}; CONTENT=${OWL_CONTENT:-$HERE/../linux/bin/inhalt.bin}
cd "$HERE"
CC=arm-none-eabi-gcc; F="-std=c99 -march=armv5te -mtune=arm7tdmi-s -mthumb -mthumb-interwork -Os -fno-if-conversion -Wall -Wextra -Wno-misleading-indentation -Wno-sign-compare -ffreestanding -fno-strict-aliasing -ffunction-sections -fdata-sections -fstack-usage -DOWL_FREESTANDING -I$CORE -DOWL_NO_TONE $OWL_TEILE"
OFF="SCHIEBEN"; for t in $OFF; do case "$OWL_TEILE" in *MIT_$t=*) ;; *) F="$F -DMIT_$t=0";; esac; done
case "$OWL_TEILE" in *MIT_TELEFON=0*) ;; *) [ -f sym_phone.h ] || { echo "stock/sym_phone.h is missing (private, not in git): without it calls and SOS would silently not work. On purpose: OWL_TEILE=-DMIT_TELEFON=0" >&2; exit 1; };; esac
for f in owl font inhalt; do $CC $F -c "$CORE/$f.c" -o "$O/$f.o"; done
$CC $F -O2 -c "$CORE/gfx.c" -o "$O/gfx.o"               # small, and nearly all the time is spent here
sed "s|../core/owl.h|owl.h|" port.c > "$O/port_.c"; $CC $F -I. -c "$O/port_.c" -o "$O/port.o"
cp port.ld "$O/port_.ld"
$CC $F -nostdlib -nostartfiles -Wl,-T,"$O/port_.ld" -Wl,--orphan-handling=error -Wl,-Map,"$O/owl.map" "$O/port.o" "$O/owl.o" "$O/gfx.o" "$O/font.o" "$O/inhalt.o" -lgcc -o "$O/owl.elf"
arm-none-eabi-nm "$O/owl.elf" > "$O/owl.nm"
for s in gate code more data; do arm-none-eabi-objcopy -O binary -j .$s "$O/owl.elf" "$O/owl_$s.bin"; done
cp "$CONTENT" "$O/inhalt.bin"
python3 - "$O" <<'P'
import struct, subprocess, sys
o = sys.argv[1]; code, more, data, gate, content = (bytearray(open(f'{o}/{n}.bin', 'rb').read()) for n in ('owl_code', 'owl_more', 'owl_data', 'owl_gate', 'inhalt'))
def s(b):
    v = 0
    for x in struct.unpack(f'<{len(b) // 4}I', b): v = ((v << 5 | v >> 27) + x) & 0xFFFFFFFF
    return v
code += b'\xFF' * (-len(code) % 4); more = more or bytearray(4); more += b'\xFF' * (-len(more) % 4); data += b'\xFF' * (-len(data) % 4)
assert code[:4] == b'OWL1' and len(content) <= 0x4000
for i in range(0, len(gate) - 3, 2):                                # the start functions may call the original and each other, never the program: it could be damaged
    x, y = struct.unpack_from('<2H', gate, i)
    if x >> 11 == 30 and y >> 11 in (29, 31):
        d = (x & 0x7FF) << 12 | (y & 0x7FF) << 1; d -= (d & 0x400000) << 1
        assert 0 <= i + 4 + d < len(gate), f'call out of the start functions at {i:#x}'
struct.pack_into('<I', code, 4, len(code)); struct.pack_into('<2I', code, 12, len(data), s(data)); struct.pack_into('<2I', code, 24, len(more), s(more)); struct.pack_into('<I', code, 8, s(code[12:]))
open(f'{o}/owl_code.bin', 'wb').write(code); open(f'{o}/owl_more.bin', 'wb').write(more); open(f'{o}/owl_data.bin', 'wb').write(data)
bss = {l.split()[2]: int(l.split()[0], 16) for l in open(f'{o}/owl.nm') if len(l.split()) == 3}
print(f'start functions {len(gate)} of {0x600} bytes, program {len(code)} of {0x2C7F8} and {len(more)} of {0x11C9C} ({(0x2C7F8 + 0x11C9C - len(code) - len(more)) / 1024:.1f} KB left), fonts {len(data)} of 32768, content {len(content)} of 16384, memory {bss["__bss_end"] - 0xF01A2B40} of {0x7F000}')
P
[ -z "$I" ] || python3 patch.py build "$B" "${OWL_IMAGE:-image.json}" -o "$I"
[ -z "$I" ] || python3 check_safe.py "$I"                                # stops with an error if an unwanted function of the original is still active
