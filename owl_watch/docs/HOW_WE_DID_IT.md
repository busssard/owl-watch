# How we did it, what worked and what did not

From "what chip is this" to two finished watches it took from the evening of 24 December to the afternoon of 26 December 2026. One person with the watches, the cable and all decisions,
and Claude (an AI by Anthropic) for code, tests and documents. This is the way we went, with the dead ends, so that nobody has to walk into them again.

## The way in seven steps

| | Step | What it gave us |
|---|---|---|
| 1 | **Find a way in that changes nothing.** The chip has a loader in its fixed memory that answers over USB for a moment at each start | Reading and running code from memory, without touching the software |
| 2 | **Back up, twice, and compare** | From then on there was always a way back. Everything else came later |
| 3 | **Write the watch without the watch.** The core is plain C that draws into a picture in memory | The same code in a PC test, in the browser and on the wrist. Most mistakes were found before anything was plugged in |
| 4 | **Run it from memory only** | Screen, touch, button and motion sensor worked on the real watch in the second hour, and switching off undid everything |
| 5 | **Decide where it lives.** Alone, or inside the maker's software | Inside: charging, clock, sound, files and the radio keep working. The price is that we ride along on software that is not ours |
| 6 | **Give the maker's software an emulator.** It really starts there, with its own tasks | Every image was used by an emulated finger before it went on a watch |
| 7 | **Write only what differs, read everything back** | About 70 to 90 pieces of 4 KB for one version, less than a minute |

## What worked

* **Asking the hardware instead of the internet.** Two watches that look the same can have different parts. Every chip in [HARDWARE.md](HARDWARE.md) says how we know it and whether it was seen working.
* **Three grades for every fact**: seen running, read from two sides, or only likely. Nothing of the third kind got into an image.
* **A program that has to fit into rooms.** There was no free space for us. We got it by leaving out languages nobody in the family speaks and the old games ([room.md](../stock/notes/room.md)).
* **The original stays behind us.** It starts first, always. If ours is damaged, a check sum sees it and the old software simply stays. Holding the button at the start does the same.
* **Tests that behave like a child.** Random tapping for hours found more than we did.
* **Fixed rules in the tools.** The writer cannot touch the bootloaders or the area with the device number. The program that copies books can only add files, and the rule sits in the watch, not on the PC.
* **Two children and their mother using it for a day.** Half of the features of version 1.0 come from that one day.

## What did not work, and what it was

| What we saw | What it was | What we do now |
|---|---|---|
| The watch was not found | The cable only charged. Later ModemManager held the port | First line of [INSTALL.md](../../INSTALL.md) |
| **The watch restarted for no reason** | Our own guard against hanging. It compared two clocks that do not run in step, without a sign, so "one tick early" looked like "hanging for ages" | A signed comparison, and `emu/guard.py`, which provokes exactly this case |
| After a crash our program stayed away | On purpose, out of fear of an endless loop. For a child it was simply gone | It comes back, and counts the faults on the storage chip. After five in a row the old software stays |
| That counter was always 0 | Our own start cleared the memory it had just been written to | Moved. A test that starts eight broken watches in a row watches over it |
| PIN, notes and settings were gone after switching off | They were only in memory | Two files written in turns, each with a check sum. If the power goes while one is written, the other is whole |
| The clock appeared each time the screen went dark in a game | Our first idea of calm | Within five minutes the same page comes back |
| Audiobooks would have taken 80 minutes | Two mistakes of ours, see below | 3 minutes for a book, and probably less now |
| The linker crashed now and then | It shared the program out over two rooms by itself, and one was full to the last byte | We say what goes where |
| A sound repeated for ever | Two numbers in our notes were the wrong way round | Played in the emulator before it is believed |
| "It works in the emulator" | The emulator has no microphone, no radio and no battery | The README says for each thing where it was seen |

### Copying books, measured

The first real copy was far slower than reading. Instead of guessing we let the watch measure both halves of the work:

| | Over the cable | Into the storage chip | Speed |
|---|---|---|---|
| First version, 64 KB at a time | most of the time, with lost packets | not measured | 28 KB a second |
| Data taken directly from the USB block | 175 ms | 1717 ms | 34 KB a second |
| 512 KB at a time | 1401 ms | 2106 ms | **about 150 KB a second** |

Our first explanation was that the chip needs its time for every single write, however small. It was wrong. Take the two last lines apart, and every write has a fixed part of 1.66 seconds and
only 0.06 seconds for each 64 KB. And in our own code there was a wait of up to 1.65 seconds for a signal that only comes after the next command. The chip was never slow, we were. With that wait gone the
cable should be the limit, about 280 KB a second. That last number is worked out and not measured on the watch yet.

## How the tests are built

1. **PC**: `sim/run.py` runs the core, also with the sanitizers for memory and numbers.
2. **Emulator with the maker's software**: `stock/emu/`. `play.py` normal use, `home.py` starting, `hang.py` faults on purpose, `speicher.py` saving and series of faults, `books.py` audiobooks with the
   real tasks of the original, `faces.py` a sick storage chip. They need your own backup.
3. **Pretend watches for the tools**: `linux/hw/test_flash`, `test_buecher.py`, `test_installer.py`. Cable pulled, power gone after every single block, lost bytes, wrong software.
4. **The real watch**, by hand, one before the other.

A green test only counts if it can turn red. More than once ours was green because it never got to the place it should test.

## If your watch is only similar

Many cheap watches share the chip and differ in everything else. The core, the content, the tests and the page do not care. What belongs to our watch is in few places:

* `stock/sym_ui.h`, `stock/sym_system.h`: which functions of the maker's software we use. The files in `stock/notes/` say what each one does and how we found that out
* `stock/stock.h`, `stock/port.ld`: where our program lies
* `stock/image.json`: the list of all changes. Each step names what must be there before, otherwise the build stops
* `linux/hw/`: pins and start sequences of the version that runs from memory

The order that worked for us: back up, run something from memory, get the maker's software to start in the emulator, then find one function after the other, and write only after the emulator has used the
image for a while. If the check of your backup says "another version", please do not switch it off.

## What we would do differently

* Measure first. The slow books and the restarts were both found within minutes once we looked at numbers instead of ideas.
* Save from the first day. Losing a drawing hurts a child more than any crash.
* Test on one watch, live with it for an hour, then do the second one.
