#!/bin/sh
# Tests the watch and rebuilds the simulator page. Needs gcc, clang, wasm-ld, python3.
set -e
cd "$(dirname "$0")"; mkdir -p build
python3 tools/inhalt.py
python3 tools/inhalt.py --test build/test_inhalt.bin build/test_alt.bin
[ -f build/test_liste.bin ] && [ -f page/owl-books.js ] || python3 sim/test_hoerbuch.py       # two small books for the page, needs ffmpeg
gcc -std=c99 -O2 -Wall -Wextra -Wno-misleading-indentation -Wno-sign-compare -Icore sim/test.c core/gfx.c core/font.c core/inhalt.c -lm -o build/test && ./build/test
gcc -std=gnu99 -O2 -Wall -Wextra -Wno-misleading-indentation -Wno-sign-compare -Icore sim/klang.c core/gfx.c core/font.c core/inhalt.c -lm -o build/klang && QUICK=1 ./build/klang
gcc -std=c99 -O2 -Wall -Wextra -Wno-misleading-indentation -Wno-sign-compare -Icore sim/test_spiele.c core/gfx.c core/font.c core/inhalt.c -lm -o build/test_spiele && ./build/test_spiele 1000
E=""; for f in content pack_room phone call_want call_event call_incoming_code init tick touch home dirty fb save save_size loaded alarm note light level new_time camera camera_side voice voice_state steps battery shake motion wants_shake area name books hear_want hear_file hear_from hear_volume hear_at hear_end hear_hold hear_save_now hear_save hear_save_size hear_loaded shift line touch_at dark lights_off off_now wake chime sound sound_rate record tape voice_over back_time demo demo_pen turn torch; do E="$E -Wl,--export=os_$f"; done
clang --target=wasm32 -O2 -nostdlib -ffreestanding -DOWL_FREESTANDING -Icore -Wl,--no-entry $E core/*.c -o build/owl.wasm
python3 tools/make_page_data.py
echo "open page/index.html"
