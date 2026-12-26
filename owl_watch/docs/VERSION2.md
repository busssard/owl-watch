# The parts, and how a new page is added

> Written on 25 December 2026, when the parts that had been made side by side were put together ("version 2"). They became version 1.0 on the next day.
> The list of the parts and the rules for a new page are still right. For what runs on the real watch see the [README](../../README.md#what-works), it is newer than this page.

## What is in it

| Part | File | Switch in `core/teile.h` |
|---|---|---|
| Calendar with entries, kinds of days, holidays, routines, "Mein Tag", school mode, name of the watch | `core/termine.h` | `MIT_EINTRAEGE`, `MIT_ROUTINEN`, `MIT_SCHULE`, `MIT_NAME` |
| "Mein Tag" that follows the time, plan of the parents, sips of water, school bag by weekdays: [ALLTAG.md](ALLTAG.md) | `core/tag.h`, `core/wasser.h`, `core/tasche.h`, `core/dinge.h` | `MIT_PLANER`, `MIT_WASSER`, `MIT_TASCHE` |
| Contacts and friends, calls, SOS | `core/kontakte.h` | `MIT_TELEFON` |
| Battery sign with bolt, battery saver | `core/akku.h` | `MIT_SPAREN` |
| Focus: 10 minutes to 3 hours of night clock, ends early only behind the PIN | `core/fokus.h` | `MIT_FOKUS` |
| Night pages, two sliders for the light, page Licht with two switches | `core/nacht.h` | |
| Watch faces from the pictures on the storage of the watch | `core/bilder.h` | `MIT_BILDER` |
| Pages of tools, turning and sliding pages, hidden tools | `core/seiten.h` | `MIT_SCHIEBEN` (only the sliding) |
| Mastermind (in the code: Farbcode) | `core/farbcode.h` | `MIT_FARBCODE` |
| Mühle, Vier in einer Reihe, Codewörter | `core/spiele.h`, `muehle.h`, `vier.h`, `codewort.h` | `MIT_MUEHLE`, `MIT_VIER`, `MIT_CODEWORT` |
| Audiobooks and music | `core/hoeren.h` | `MIT_HOEREN` |
| Spirit level, metronome, keyboard, breathing | `core/geraete.h`, `core/klang.h` | `MIT_WAAGE`, `MIT_METRONOM`, `MIT_KLAVIER`, `MIT_ATMEN` |
| Usage report: today and seven days | `core/zeiten.h` | `MIT_ZEITEN` |
| Second camera, timer with seconds | `core/owl.c` | `MIT_KAMERA2` |

`core/teile.h` has 33 switches, also for the older parts. A part that is left out is not shown anywhere. The saved block stays the same, so settings survive.
[SIZES.md](SIZES.md) says how many bytes each one needs.

## Not connected to the watch yet

The cameras only work in the simulator (`os_camera(0)`). Audiobooks, voice memos and the telephone are connected in `stock/` (`books.h`, `memo.h`, `telefon.h`) and were run in the
emulator. Since then audiobooks were copied to a real watch, memos and telephone were not tried there. The telephone needs a SIM, contacts with numbers, and the private list `stock/sym_phone.h`: without that file `port.c` builds without a telephone.
With a SIM the button works differently: 2 seconds parents, 5 seconds SOS. The page with "Altes Menü" and "Ausschalten" then only comes after 4 seconds on a page behind the PIN.

## Tested

| What | Result on 25 Dec 2026 |
|---|---|
| `sim/run.py`, also with the sanitizers | all twelve parts pass |
| `sim/test_teile.py`: without each of the 32 parts, without all, with the essential ones only | 35 of 35 |
| `stock/emu/`: an image with version 2, used in the emulator of the original software | `play` 20, `lamp`, `night` 32, `home` 28, `hang` 21 and `faces` 56 checks, all good |
| Focus: `TEIL=12` in `sim/test.c` (`LONG=1` for six days of random tapping), and `stock/emu/fokus.py` with an image | all good. Nothing of it has run on the real watch |
| Stack inside the original software | 1092 bytes at most, 4748 of 6140 bytes were never used |

The emulator tests need the backup of the watch, and `faces.py` a copy of its storage chip. Both are private.

## How a new page is added

1. **Number.** The enum in `core/owl.c` has 0 to 35. The other files have their own ranges, listed there: 40, 50, 55, 60, 70, 80, 100, 110, 120. No number twice, `tabellen_test()` compares them.
2. **A tool** is one line in `KACHEL[]`, with a number that is never used again. Numbers above 12 are hidden until the parents switch them on (`TOOLS_AT_FIRST` in `seiten.h`). Only the focus (24) is
   there from the beginning, see `fokus_loaded()` for watches with older settings.
3. **A page for the parents** is one line in `FELD[]`. `for_parents()` must know it, then sleep mode does not close it.
4. **May it run now?** Only `rests()` knows sleep mode, school mode, focus and battery saver. Ask `sound_ok()`, `play_ok()` or `hear_why()`, not the four modes. Alarm, timer, calls to the
   parents and SOS never ask.
5. **Night.** Nothing has to be done: `night_rest()` turns every page black and dark. `asleep()` is true at night and in the focus, `sleep_time()` only at night. But at night a page may not draw a part of itself alone, `by_itself()` takes care of that.
6. **The glass goes dark.** `to_clock()` leads back to the clock. What is not finished must be there afterwards: in `sv`, in an own variable, or in the list of `keeps()`.
7. **A row of pages** needs one line in `seite()` and one in `seite_neben()`.
8. **Battery sign.** Only `draw_battery()` draws it. Pages that do not fill the glass (`whole` 0) show it in the upper row by themselves while the watch charges.
9. **Its own switch** in `core/teile.h`, and `sim/test_teile.py` must pass without it.
10. **The largest font** only has the signs that the pages use (`BIG` in `tools/make_font.py`). The test stops at any other (`glyph_lost`).

## Decisions of the merge

* The night of mvp5 is used for everything. The muted night colours of the battery part are gone, with their setting. Telephone, call and SOS have the same thin lines with the new contacts.
* The arrows for the watch faces go round, a push up or down ends at the last one. While there are pictures there are up to 76 faces, so no dots at the edge.
* One function for large digits, `text_big()`, for the battery saver, the night and the pictures.
* Settings that the owner has not decided yet have a first value and can be changed by the parents: battery saver from 20 percent, school mode off (8:00 to 13:00), calls of parents
  during school without sound, a game of Mastermind counts as a round and has 20 tries, its police siren is on, 30 minutes a day for Mühle and Vier together.

* The focus (added after the merge) needs four bytes of the saved block. They were free before, so its size and its mark are the same, and settings from before it stay valid.
* In the parents' menu all 12 fields and the 8 behind "Mehr" are used. "Fokus beenden" shares the wide field of "Uhr stellen" while the focus runs.

## Faults that were found and corrected on the way

* The parents' page "Zifferblatt" showed the lines of "Extras". It was lost when the games came in, and no test looked. Now `einzeln_test()` compares all pages of the settings.
* With one picture in memory (inside the original software) `gl_reset()` pointed outside of its memory.
* The spirit level could keep a zero point that its own check refuses, then all settings of the sound tools were lost at the next start.
* The commit that put version 2 together had put older files over newer ones in `stock/`. They are back as in `main`.

## Fonts

`core/font.c` is packed: 4 bits a point, column by column, runs of empty and full points shortened. 31.8 KB less in the program, every point as before. With the smaller choice of signs
for the largest font (31 KB) that is what made room for the rest. `tools/make_font.py` explains the form.
