# More room for our program

Read and run on 25 December 2026 on the PC. Nothing here was written to a watch yet. Grades as in [`../README.md`](../README.md):
A = run in the emulator and seen working, B = read from two sides, C = likely. "Place" means place in the flash, KB are 1024 bytes.

## Recommendation

**The step `games` gives 107 KB and costs nothing you can see.** It frees the sounds and pictures of the original's games. All 31 entries of the list of
games open Owl Watch, so nobody can reach these games any more. Our program goes on running straight from the flash: no new
mechanism, no more memory, no longer start.

| | Before | With `games` |
|---|---|---|
| Room for the program | 158.0 KB | **249.1 KB** in two rooms, and 18.8 KB more as a reserve |
| Source of mvp5, 155.5 KB | 2.5 KB free | **93.7 KB free** |
| The same with 70 to 80 KB more | does not fit | fits, 14 to 24 KB stay free, plus the reserve |

If that is ever not enough: pack the program (section 4). It would then hold about 1.6 times as much and needs memory instead of flash.

**One mistake found on the way, please take this correction even without the rest:** the room of the languages ends at `0x1B37F8`, not at `0x1B37FC`. A font of the
original begins at `0x1B37FB`, right behind the last text. Whoever fills the room to its old end breaks the small font of the old menus (A, seen: the names under the
pictures of the main menu turn into broken signs). The images up to mvp5 are fine, their program ends before.

## All ways compared

| Way | Gives | Risk | Grade | What the owner loses |
|---|---|---|---|---|
| **1a Sounds of the games**, 10 pieces of MP3 and notes, `0xFACDC` to `0x10C97C` | **71.2 KB** in one piece | low | A | Nothing. The games are out of reach |
| **1b Large pictures of the games**, `0x17F034` to `0x183510` | **17.2 KB**, joins the room of the languages | low | A | Nothing |
| **1c Small packed pictures of the games**, `0x15CC38` to `0x16177C` | **18.8 KB** in one piece | low | A | Nothing |
| 2 Code of the games | 12.7 KB in 26 pieces, the largest 1.5 KB | middle | B | Nothing, but it is of no use: pieces this small hold no program |
| 3 Other parts of the original | see section 3 | differs | B | Mostly something visible |
| **4 Our program packed, unpacked into memory** | about 96 KB in the old room, 150 KB in the two rooms | middle | unpacker A, time C | Nothing visible, up to a second once after switching on, about 130 KB of the memory of the original |
| 5 Parts as files on the storage chip | as much as wanted | high | C | These parts are gone while the PC has the chip, or when a file is missing |

1a, 1b and 1c together are the step `games`.

## 1. Sounds and pictures of the games

**How the original stores them (B, and A for every number that was asked for).** Each picture and sound has a number. Two functions turn it into a
place: `0x100B69A8` for pictures, `0x100BEDA0` for sounds. Both use three tables: ranges of numbers, a list, and the places.

| | Ranges | Places | Numbers of the games |
|---|---|---|---|
| Pictures | `0x1010FA9E`, 55 ranges | `0x1010DCE0`, 1143 words | `0x8AA7` to `0x8AC0`, `0x8EC3` to `0x8EDA`: words 1093 to 1142 |
| Sounds | `0x100FAC58`, 6 ranges | `0x1010C97C`, 14 words | `0x8AA7` to `0x8AB0`: words 4 to 13 |

* A place is either an address, or `0xB0000000` + 64 x group + 2 x number in the group + 1. The 89 groups are listed at `0x1010DB78`. Each is one LZMA part of about 3 KB
  unpacked, with 2 bytes unpacked length and 2 bytes packed length in front.
* The 14 words of the sounds are 4 empty ones and 10 of the games, nothing else. The ring tones and alarms lie in a second table (`0x1010DB04`) and stay.
* All 1143 pictures were decoded and looked at. The 50 of the games are ninja, football, bubbles, cars, planes. The groups 79 to 88 hold only them.
* One of the 50 is used elsewhere: `0x8EC3`, 10 x 10 points, is the background that `0x1033D8B4` takes when it is given none. The step keeps it.

**What the step does.** The words of the games get the entry of an empty picture and an empty sound, which the original uses itself for 756 numbers. The
ten groups point to a whole group. So even a game that starts all the same finds nothing to read and does not break (A: all nine old games were started
that way). The step checks the tables first and refuses if anything else leads into these places. It changes 6 pieces of 4 KB. Put it before `languages`: then the
texts that stay move into the room of the large pictures, and 179.8 KB lie in one piece.

**Proof that nobody reads there any more: `emu/room.py` (A).** It builds the image, fills all that is free with `DE` (325,388 bytes, the 48 KB behind the program too) and uses the
original in scenes, each on a new machine, with an invented storage chip. Noted is every reading or running of code there, and every address in it that is given to a part of the chip,
because the picture engine reads by itself.

| Image | Scenes | Accesses to the freed room |
|---|---|---|
| Freed and filled, without Owl Watch | 43: home screen, all pages of the main menu, each of its 29 entries, a call in, a call out, file manager, the nine old games started directly and played | **none** |
| Source of mvp5 with `games` in two rooms, the rest filled | 12: home, menu, both calls, files, camera, torch, list of games, alarm, settings, music, list of calls | **none** |
| The backup as it is, for comparison | 13, among them the nine old games | home, menu, call, files: none. **Seven games read there**: four the sounds (102 to 10,647 readings), all seven the packed pictures (2,847 to 22,984), three the large ones (up to 3.9 million) |

So the test does see an access where there is one, and in the freed image the same games ask for the same sounds by number and get the empty one. In all scenes the pictures
that stay were read (60,000 times and more), and the screens look as before.

Limits of this proof: no real sound, camera or picture engine in the emulator, only what they are told to read. The first try on the watch should open the main menu, all its pages, and
take one call. Two old games (1 and 2) did not reach their pictures in this test with the backup either.

**The program in two rooms.** The linker fills the first room function by function and puts the rest into the second (`-ffunction-sections`,
`--enable-non-contiguous-regions`). A call reaches 4 MB, so both rooms work as one. Both lie in the cached range (`boot.md`, section 3). The start function checks a sum over each.

| Seen in the emulator, source of mvp5 | Result |
|---|---|
| `play.py`, 2 minutes of random use, once as built and once with 65 KB of the program forced into the second room (`OWL_ROOM1=0x18000`) | good |
| `home.py`, all parts. New: one wrong bit in the first room, the second room or the fonts, then nothing of ours opens and the original stays | good |
| `hang.py`, `lamp.py`, two parts of `faces.py` | good |

With too many emulators at the same time some of these stop with "the MMI task did not finish". The emulator is timed by the clock of the PC. Alone they pass.

## 2. Code of the games

258 functions, 21.7 KB unpacked, spread over 2 MB of packed code. 132 whole blocks of 128 bytes belong only to them, that is 12.7 KB in 26 pieces. Only packed code of the
original can use such pieces. Not worth it.

Our own program in the packing of the original (ALICE) would shrink to about 77 % (measured on the original's code). Section 4 does better and needs nothing from the chip.

## 3. Other parts of the original

| Part | Size | Verdict |
|---|---|---|
| Fonts | 15 KB | There are only three, all Latin, 500 signs. The maker has already removed the others. Needed by every old menu |
| Ring tones and alarms | 4.4 KB | Notes, not recordings. Needed for calls and the alarm |
| Pictures of the main menu | 64 KB | Needed as long as "Altes Menü" is there |
| Pictures for charging and the start | 23 KB | Seen when charging without Owl Watch |
| Pictures of the vendor's day plan (habits) | 20 KB | Still reachable in the main menu |
| Pictures of windows and lists | 60 KB, `0x11A000` to `0x1290A8` | Needed by calls, alarms and every notice |
| Radio tables | 19 KB, `0xE1C40` to `0xE6E50` | Phone network. Never touch |
| Program of the touch chip | 15 KB, `0x1BB0A0` | The original compares it with the chip at each start. Never touch |
| FM radio, input for other languages, "zmaee" | nearly nothing | Only packed code in small pieces, no large tables found |

So the next real step here would be a decision of the owner: without the old menu about 100 KB more. Not needed now.

## 4. The program packed

Measured with the working state of `version2` on the morning of 25 December (164,124 bytes of code, 29,900 bytes of fonts):

| Packing | Code | Fonts | Unpacker |
|---|---|---|---|
| LZ4, near the best possible | 84 %, 80 % with calls stored as places | 80 % | about 150 bytes |
| LZSS with bits | 82 %, 78 % | 79 % | about 300 bytes |
| zlib | 74 % | 70 % | about 2 KB |
| **LZMA, calls stored as places** | **62.3 %** | 67 % | **1,028 bytes, written and tested** |

* LZ4 and LZSS gain too little: thumb code repeats seldom, only packers that count bits help.
* Memory: the unpacked program one to one, and 16 KB for a moment. 220 KB of program and the 391 KB used today are 611 KB. The step `memory` would take 636 KB
  (`0x9F000`). Sizes that keep the changed code of the original in its place, as 508 KB does: 528, 532, 572, 592, 596, **636**, 656, 660, 700 KB (A, computed with the packer).
* The original would still have about 1407 KB in one piece (1535 KB measured on the watch with 508 KB taken from it). Its camera wants 742 KB at most.
* Cheaper: the array `spare` in `port.c`, 133 KB, only keeps the picture while our own page is open. If the core paints again instead, a packed program fits into the 508 KB of today.
* Time: 44.3 million instructions for 164 KB (A, counted, result byte for byte the same). At 260 MHz with everything in the cache that is about 0.35 s, with misses maybe 0.7 s
  (C, clock and misses not measured). Once after switching on, while the home screen waits its 5 seconds anyway.
* Faster afterwards? Likely for code that is not in the cache, because memory has a wider way than the flash chip (C). Nobody has measured that our program waits for the flash.
* Code in this memory runs on the watch: the vendor's own games are read from the storage chip into this pool and called there (`0x103734F4`, `notes/system.md`), without any step
  for the cache in between (B). After unpacking write `0x13` to `0xA0530004` all the same, the original does it after its own unpacking (`0x1000F818`).
* Risk: one more thing that must work before the clock appears, and a fault in the memory of the original could hit our code. The start function would have to check the
  sum of the unpacked program at each opening (about 3 ms).

Not built into the program. The unpacker was only a trial and is not kept, it is about 90 lines after the public description of LZMA.

## 5. Parts on the storage chip

Loading works (`notes/system.md`, section 1, A for the file functions). Not needed, and it brings new ways to fail: the chip is away while the PC uses it as a disk, files can be deleted by hand,
and program and parts can be of different age. Good for sounds and books, not for code.

## How to repeat

```
STOCK_FW=../../backup/firmware_original.bin python3 stock/test_patch.py
./stock/build.sh BACKUP IMAGE
cd stock/emu
python3 room.py BACKUP ../image.json --brom brom.bin --out FOLDER --only home,menu,incoming         the freed room
python3 room.py BACKUP --untouched --only game3,game8 --brom brom.bin --out FOLDER                  the test sees readings where there are some
```

All 43 scenes need about 9 minutes of one processor core. Two at a time (`--jobs 2`, the normal case) keep the PC cool.

## Open

* On the watch: nothing of this has run there. First image with `games`: open the old main menu once, look at every page, let the watch ring once.
* The reserve of 18.8 KB (`0x15CC38`) is not used by `port.ld` yet. It would be a third room of the same kind.
