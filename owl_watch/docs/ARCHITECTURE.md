# Architecture

## Two halves

```
 core/  (no OS, no libc, no floating point)         linux/hw/  (or stock/, the part you port)
 +----------------------------------+               +------------------------------------+
 | owl.c   screens, rules, limits   |  os_ calls    | main.c   loop, screen, USB service |
 | gfx.c   drawing into fb[W*H]    | <-----------> | a23.c    touch, motion, battery,   |
 | font.c  Lexend glyph tables      |   owl.h       |          motor, backlight, I2C     |
 | inhalt.c  built in content       |               | loader.c stage 1, memory start     |
 +----------------------------------+               +------------------------------------+
```

The same files in `core/` build three ways: for the PC test (`sim/test.c` includes `owl.c`), for the browser (clang to
WebAssembly, `-DOWL_FREESTANDING`) and for the watch (arm-none-eabi-gcc, same define). See [BUILD.md](BUILD.md).

The core never touches hardware. It owns the RGB565 frame buffer `fb[]` (its size `W` x `H` is in `core/owl.h`), the rules and the saved settings.
The hardware layer owns time, touch, the button, the screen, the sensors and the flash. Nothing else crosses the line.

`owl.c` includes the other files of `core/`, each one is a part with its own switch. The list, and the rules for a new page, are in [VERSION2.md](VERSION2.md).

## The whole `os_` interface

All of it is declared in `core/owl.h`. Call order at start: `os_content()` (optional), `os_init()`, then the `os_camera`,
`os_voice`, `os_phone` declarations, then loop.

| Call | Direction | Meaning |
|---|---|---|
| `os_content(data, room)` | HW to core | Newer content packet, must stay in memory. 1 if whole, else the built in content stays. Call before `os_init()` |
| `os_init(seed)` | HW to core | Start with default settings. `seed` feeds the random numbers |
| `os_tick(local_seconds_since_2000, ms)` | HW to core | Call as often as you can (the loop in `main.c` calls it every pass). Time is local time, seconds since 1 Jan 2000 |
| `os_touch(x, y, down)` | HW to core | Finger position in picture coordinates. Call again with `down = 1` while the finger moves, then once with 0 |
| `os_home(down)` | HW to core | The round button. A hold of 2 s opens the parent area, see [DESIGN.md](DESIGN.md) |
| `os_dirty()` | core to HW | 1 when `fb` changed. Then ask `os_area()` and send that part |
| `os_area(&x, &y, &w, &h)` | core to HW | After `os_dirty()`: the rectangle that changed since the last time. Send only this. `main.c` does this unless the whole picture is wanted |
| `os_fb()` | core to HW | Pointer to the RGB565 frame buffer |
| `os_save()`, `os_save_size()` | core to HW | The block of settings and today's log, to keep in flash |
| `os_loaded()` | HW to core | Call after you wrote the saved block back into `os_save()`. 1 if it was valid, else defaults are used |
| `os_alarm()` | core to HW | 0 quiet, 1 ring softly, 2 ring loudly (motor and speaker) |
| `os_level()` | core to HW | Light in ten thousandths of full light, 17 to 10000. `os_light()` is the same in steps 1 to 3, 0 for the clock at night |
| `os_dark(dark)` | HW to core | The glass went off or on. The core goes back to the clock and keeps what is not finished |
| `os_long_light()`, `os_torch()`, `os_shines()` | core to HW | Keep the light on longer here. The lamp is wanted. One of the switches of page Licht is on |
| `os_fokus()` | core to HW | 1 while the focus runs: no way to other menus is offered then. Switching off stays possible |
| `os_lights_off()` | core to HW | 1: switch the light of the glass off now, the breathing goes on without it |
| `os_again()` | HW to core | Somebody else has painted over the picture: draw it once more |
| `os_shift(&row)`, `os_line(row)`, `os_spare()`, `os_touch_at()` | both | Pages that slide with the finger. Who does not ask gets pages that turn at once |
| `os_picture_...()` | both | Watch faces from the pictures on the storage, see `core/bilder.h` |
| `os_note()` | core to HW | A soft plain tone in Hz, for hardware that does not fetch `os_sound()` |
| `os_sound_rate()`, `os_sound()`, `os_sound_gap()`, `os_tone()`, `os_record()`, `os_tape()` | both | Every sound of the core as samples, or as one plain tone, and the voice for the keyboard |
| `os_books()`, `os_hear_...()` | both | Audiobooks and music. The core says what is played and from where, the hardware layer plays it. Places are a small saved block of their own |
| `os_camera_side()` | core to HW | Which of the two cameras |
| `os_new_time()` | core to HW | Not 0 when a parent has just set the clock. Store it and use it as the new base |
| `os_name()` | core to HW | The name that the parents gave the watch, UTF-8, can be empty |
| `os_camera(present)`, `os_voice(present)` | HW to core | 1 if the hardware layer can deliver pictures, or record and play. If 0, those screens are not shown |
| `os_voice_state()` | core to HW | 0 quiet, `0x100 + place` record there, `0x200 + place` play it |
| `os_steps(total)` | HW to core | Running total of the motion sensor. The core takes the difference |
| `os_wants_shake()`, `os_motion(x, y, z)`, `os_shake()` | both | The dice screen asks to watch the sensor. While it does, call `os_motion()` about every 40 ms with thousandths of g (x right, y down on the glass, z). The core decides what is a shake. `os_shake()` is for hardware that can only say "shaken" |
| `os_battery(percent, plugged)` | HW to core | Percent below 0 means unknown |
| `os_phone(present)` | HW to core | 1 only if calls really work. With 0 nothing of the telephone is shown |
| `os_call_want()` | core to HW | 0 no call (hang up), 1 dial `os_call_number()`, 2 answer the incoming call |
| `os_call_number()` | core to HW | Number to dial, always with + and country code, from the saved contacts |
| `os_call_event(what)` | HW to core | 1 connected, 2 ended by the other side, 3 not reached |
| `os_call_incoming(number)` | HW to core | 1 if the child is shown the call, 0 if unknown or not now: reject it |

Also in `owl.h`: `W`, `H` (240), `GLASS_H` (284), `GLASS_ROW(y)`, and the drawing calls of `gfx.c`.

The version without the original software uses only a subset: `linux/hw/main.c` calls `os_camera(0)`, `os_voice(0)` and `os_phone(0)`, so those screens stay hidden. Calls and SOS need the 2G modem of the original software, see [owl_watch/stock/README.md](../stock/README.md). Saving (`os_save()`) and sound (`os_alarm()`) have no driver there yet. Inside the original software `stock/port.c` connects them.

## Content packets

The questions, words, countries, plan of the day, holidays, break ideas and up to 8 contacts and 5 friends live in `inhalt.txt` and
`kontakte.txt`. `tools/inhalt.py` checks every line (it names the line on an error, text must fit the screen with the real
font widths) and packs it. The result goes into the program (`core/inhalt.c`, only with example contacts) and into
`linux/bin/inhalt.bin` (with the private contacts, never published, it is in `.gitignore`).

Packet layout, all numbers 32 bit little endian (`packen()` in `tools/inhalt.py`, checked by `os_content()` in `core/owl.c`):

| Word | Meaning |
|---|---|
| 0 | `OWLC` (`0x434C574F`) |
| 1 | Total size in bytes, multiple of 4, not more than the room given |
| 2 | Adler-32 of everything from byte 12 on |
| 3 | Place of the date text (the "stand") |
| 4 to 25 | Eleven pairs (count, place): questions, words, countries, plan of the day, holidays, breaks, contacts, entries, school holidays, routines, friends |
| then | The rows. Words per row: 6, 6, 7, 4, 3, 1, 3, 4, 3, 4, 2. Text fields are places of zero ended strings at the end |

The first part begins right behind the pairs, so word 5 tells how many parts there are. Older packets have seven parts and are still accepted
(`N_PARTS` in `core/termine.h`): they have no school holidays, no routines and no entries, and "wochenende" in their plan counts for every free day.
Friends are a part of their own, so a program from before there were friends never takes them for parents.

The contacts of a packet are only the first filling. The watch keeps them in `Save` (`core/kontakte.h`). A packet with other contacts changes nothing until a
parent has said yes behind the PIN, and a packet without numbers offers nothing. `sv.kon_sum` remembers which packet has been answered.

Limits checked: at most 8 contacts, at most 5000 rows per part, every part inside the packet, the first six parts not empty,
last byte zero. A bad packet is ignored and the built in content stays. On the watch the packet is sent to `0x300000`.

## The load sequence (`linux/owl start`)

1. The PC waits for USB `0e8d:0003`, sends the greeting `0xA0`. See [HARDWARE.md](HARDWARE.md) for the quirks.
2. It reads the chip number at `0x80000008`. Anything but `0x6261` stops here.
3. It writes three registers over the boot ROM: watchdog off, stay in this mode.
4. It loads `loader1.bin` (or `loader2.bin` with `--plan b`) to `0x70008000` with the ROM command `0xD7`, checks the
   checksum, starts it with `0xD5`.
5. Stage 1 (`loader.c`) switches off the watchdog, stops the charging, turns the overheat switch off on (the charger watchdog is left alone),
   sets the clocks and starts the 4 MB memory with the start sequence of this watch's own boot code, tests it,
   and sends `OWL1` and 1 or 0 for the memory test. It never writes flash.
6. The PC sends `watch.bin` to `0x20000` and `inhalt.bin` to `0x300000` with the command `L`
   (address, length, data, 16 bit sum, answer `K` or `N`), 1 KB at a time. Then `J` and the address `0x20000`.
7. Stage 2 (`start.s`, `main.c`) copies the drawing code into fast memory, starts the screen, touch, motion sensor and battery,
   calls `os_content()` and `os_init()`, sends `OWL2` and the results of each part, and waits for the PC to send the local time.
8. From then on `main_loop()` calls `os_tick()` and the other `os_` functions. It also answers small PC commands (tap, button,
   test picture, register read, report).

All eight steps ran on the real watch in run 1 (`sudo ./owl test`, 02:31) and run 2 (`sudo ./owl test2`, 03:01).
The simulated chip (`linux/hw/fake_watch.py`, needs `unicorn`) was used before that to test the PC side.

## How the core is kept apart from the hardware

The software is only for the A23. The split is there so that the app can be tested on a PC and in a browser, and so that the
rules cannot depend on a driver. The hardware layer for this watch has to do these things for the core:

1. Send the picture: the whole `os_fb()`, or the part that `os_area()` names.
2. Pass touch (x, y, down) in picture coordinates, and the button through `os_home()`.
3. Give a clock in local seconds since 2000, and a millisecond counter.
4. Keep the `os_save()` block and give it back through `os_loaded()` (done in `stock/speicher.h`, not yet in `linux/hw/`).
5. Optional: battery, steps, motion, motor, speaker, camera, voice, phone.

Minimal loop (this is what `main_loop()` does, in short):

```c
os_content(packet, room);                 /* optional */
os_init(seed);
os_camera(0); os_voice(0); os_phone(0);
for (;;) {
    os_tick(local_seconds_since_2000, millis());
    if (os_dirty()) { os_area(&x, &y, &w, &h); send_part(os_fb(), x, y, w, h); }
    set_backlight(os_light());
    set_motor(os_alarm());
    /* on touch events: os_touch(x, y, down); on the button: os_home(down); */
}
```

The core decides who may be called, for how long, and whether a number may ring through. The hardware layer only carries it out.
An SOS press calls the stored numbers marked "immer" in turn, three rounds. Dialling the emergency number 112 automatically is not
built in, on purpose. On this watch calls need the modem of the original software, see [owl_watch/stock/README.md](../stock/README.md).

## Other files you will meet

| File | What |
|---|---|
| `linux/hw/a23.c`, `a23.h` | Drivers: software I2C, touch, motion, battery, motor, torch, backlight. `a23.c` begins with where every number comes from |
| `linux/hw/sd.c`, `rtc.c` | Storage chip (read only so far) and clock chip |
| `linux/hw/lcdgfx.c` | Pixel sender in the fast memory inside the chip. Its header says it is not used for normal pictures |
| `linux/hw/mt6261.h` | Register helpers and the ROM USB call table finder |
| `linux/hw/flash.c`, `flash.h`, `flashload.c` | Flash read, erase, write helpers, used by `linux/restore` on two real watches, and a settings store that is only simulated. Reading is the default, writing needs `--write` and a typed confirmation |
| `linux/restore` | PC tool that compares the watch with the backup and can write pieces back |
| `linux/hw/test_flash/` | Emulator tests for `restore` and the settings store (need `unicorn`) |
| `linux/hw/flash_plan.md` | Flash map and the plan for a permanent start |
