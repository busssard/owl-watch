# Audiobooks and music inside the original software

Built and run on 25 December 2026 on the PC. **Nothing here has run on a real watch yet.** Grades as in [`../README.md`](../README.md): A = run in the emulator and seen
working, B = read from two sides, C = likely.

## How it works

```
core/hoeren.h     what is played, from where, how loud, how long          the pages for the child, the settings for the parents
     |  os_hear_want, os_hear_file, os_hear_from, os_hear_volume  ->     <-  os_hear_at, os_hear_end, os_hear_hold, os_books
stock/books.h     reads the list, starts and stops, asks for the place, writes the places down
     |  functions of the original, sym_system.h
original          file system of the storage chip, MP3 decoder, speaker
```

| Thing | Where | Notes |
|---|---|---|
| List with titles, chapters, pictures | the newest `LISTE*.BIN` in `e:\OWL\HOEREN` | Made by `tools/hoerbuch.py`. Read in pieces of 4 KB, at most 25 ms in one tick, into the memory pool of the original (33 KB for six books). Several lists may lie there, the date of the file decides |
| Sound | `e:\OWL\HOEREN\NAME\001.MP3` and so on | |
| Places | `ORTE.A`, `ORTE.B` in the same folder, one block each | Written in turns every 10 seconds of listening and whenever it gets quiet. Each has a count and a check sum. If the watch loses its power while one is written, the other one counts. These are the only files that our program writes |

What stops a book, and what happens then (all A):

| What | Then |
|---|---|
| Our bell or timer rings | Goes on when the bell is switched off, five seconds earlier |
| The original covers us (call, its alarm, its pages) | The place is written down. Goes on when we are in front again |
| Somebody else takes the speaker | Goes on after 3 seconds |
| The glass gets dark | Plays on. We look every 2 seconds instead of every 5 |
| A PC takes the storage chip | The shelf is empty until it is given back, nothing is opened, nothing starts by itself |
| A file is missing or damaged | The player says so. The place stays as it was |

How the files get onto the storage chip: [`../../docs/BOOKS.md`](../../docs/BOOKS.md).

## What was found out about the original

* **`SY_ONCE` is 2, and 1 repeats for ever.** Both numbers stood in `sym_system.h` the wrong way round until 25 December 2026. With 1 the same file began again after its end
  and no end was ever reported, with 2 the callback brings -9005 and the next file starts (A, the same file with both numbers). **The bell of the timer used 1 too.** On the
  watch that was hardly heard, because the bell has 1.5 seconds and is started again every 2 seconds.
* **A search writes 52 bytes**, not 32, into the entry that it is given: five numbers of its own behind the 32 of the folder (`0x1008CBFA`, `0x1008CC22` to `0x1008CC32`, A).
  Too little room overwrites whatever lies behind it, without any error.
* **The place** (`sy_sound_place`) counts from the beginning of the file, also after a start in the middle, and runs with the clock. It is about 0.1 seconds ahead of the
  speaker, because it counts what lies ready (A).
* **Between two files** are about 0.4 seconds of silence (A, by the clock of the emulator).
* The original puts a filter for its small speaker over everything (A: the same notes at the same time, but another shape of the wave).

## How the sound chip is played on the PC: `emu/speaker.py`

The decoded samples go through a ring in the memory of the signal processor. The emulator takes them out as fast as the clock allows and tells the original after each portion.
So the real tasks run: file system, decoder, mixer. Nothing is heard, the samples are a list of numbers. The places of the ring stand at the top of the file.

## Tests

`emu/books.py` makes its own storage chip with the two small books of the page (folk songs and murmuring made by a program), and uses it with the finger. No real book is needed
and none is ever part of this project.

```
cd stock/emu
python3 books.py IMAGE --brom brom.bin --nm ../../build/stock/owl.nm --out FOLDER                      all, about 10 minutes on one core
python3 books.py IMAGE --brom brom.bin --nm ../../build/stock/owl.nm --out FOLDER --only plays,bell    only some
```

`plays` list, touch, the right sound at the right time, place, loudness. `places` pause, two books, switching off and on, a damaged copy. `files` the change to the next file. `dark`,
`covered`, `bell`, `computer`, `gone`, `damaged` see the table above. `wild` 260 touches, buttons and interruptions without sense. After each writing the file system is checked.

**How long our part holds up the original** (longest single call, clock of the emulator, 25 December 2026, with the clock faces of mvp5 in the same program): at most 5 ms while a book
plays, 14 ms while the list is read, about 120 ms for a jump and about 300 ms for the start of a book. In those two the original opens the file and looks for the place. In 260 steps
of random use the longest was 359 ms. The real watch may be slower or quicker.

## Only the real watch can show

* How loud the steps 5 to 13 of 16 are. `HVMAX[]` in `core/hoeren.h` holds the three limits for the parents.
* How long the jump to a place takes. The original reads the file from its beginning, at most 2.8 MB with the files of `tools/hoerbuch.py`.
* Whether it plays without gaps while pictures are drawn, and how long the battery lasts while listening in the dark.
