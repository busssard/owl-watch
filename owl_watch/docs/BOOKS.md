# Audiobooks: from the files on the PC to the ear

Copied onto a real watch on 26 December 2026, every file was read back and compared ([how fast](HOW_WE_DID_IT.md#copying-books-measured)). The books of the family are private copies: they are never part of this project
(`hoerbuch/` and `backup/` are in `.gitignore`), and all tests make their own sounds.

## For the owner: three steps

```
python3 tools/hoerbuch.py FOLDER_WITH_BOOKS      makes small files and the list, in the folder hoerbuch beside the project. About 2 minutes for six books
sudo ./linux/buecher pruefen                      looks only: is there room, is everything in order in the watch. Writes nothing
sudo ./linux/buecher schreiben                    adds the books. Shows what it is going to do and asks first
```

The watch is connected as for `linux/bilder`: plug it in while it is ON, then switch it OFF with its button. Afterwards unplug it, it starts as always. The books are under
Werkzeug, Hören. For a new book start the same commands again: what is in the watch already is compared and not sent once more.

Six books (4.6 hours) need 133 MB. On the chip of the first watch 200 MB were free.

## Which way the books get onto the watch

| | a) The watch as a disk | **b) `linux/buecher`, over the loader** |
|---|---|---|
| How | Our program asks the original for its disk mode while the watch is on ([`../stock/notes/usb.md`](../stock/notes/usb.md)). Then the PC copies files | A small program in the memory of the watch adds files to its FAT16 |
| Known on the real watch | Never seen. Switched off with a cable the watch restarts again and again, and no disk came. The way through our program is only read, not tried | The same loader, connection and reading of the chip work on the real watch (`linux/bilder`, 388 KB a second). Writing to the chip too, since 26 December 2026 |
| Who writes | Any PC, any program, anywhere on the chip | Only this program, only new files below `OWL` |
| If it breaks off | Whatever the PC has not finished may be damaged, also old files | Nothing is seen before the last block, the old files are untouched |
| For everyday use | Easy, also with Windows and Mac | Needs Linux, `sudo` and a watch that is switched off |

**Chosen: b.** It is the only one of the two that can be tested completely without the watch, and it cannot harm what is there. When a) is seen to work once, it is the nicer way
for every day, and `tools/owl-link` is ready for it. Both use the same folders, so nothing has to be done again.

## Why it cannot damage the watch

The rules are kept **in the program in the watch** (`linux/hw/sdwrite.h`), not only on the PC. A PC with a mistake gets an error number:

1. Nothing is written before the watch itself has read the file system and found it in order: one partition, both tables the same, closed properly.
2. Data goes only into clusters that are free in both tables.
3. In the tables only numbers that were 0 may change, and only to "end" or to another free cluster.
4. In folders only free places may change, only in the root folder (only for the folder `OWL`), in `OWL` and in `OWL/HOEREN`, and only when the data is already in its place.
5. A table or a folder is changed only if it is still exactly as it was read. Every block is read back and compared.

On top of that, on the PC (`tools/fat16.py`, `linux/buecher`): all folders are read and every chain of clusters is followed. One crossed, broken or endless chain, or a wrong size,
and nothing is written. Before the first write the tables, the root folder and all other folders are saved in `backup/speicher_vorher`, with a note of the work. The order is data, second table,
first table, entry. At the end everything is read again, the new files are compared with the PC, and every old file must have the same place, size and time as before.

The flash chip with the software, the IMEI and the calibration is another chip. The build script stops if a number for it is found in the program.

**What it does not do:** delete, replace, or repair. Another version of a book that is there already is refused, with its name. An old list stays (33 KB), the new one gets a
number, and the watch takes the newest.

## Files

| File | What |
|---|---|
| `tools/hoerbuch.py` | sound files and PDF to small MP3 files, titles, chapters, pictures |
| `tools/fat16.py` | reads the file system strictly and makes the plan of what would change |
| `linux/buecher` | the command for the owner |
| `linux/hw/sdwrite.h`, `sdwrite_build.sh` | the writing part in the watch. Together with `sdload.c` it becomes `linux/bin/sdwrite.bin`. `sdload.bin` for `linux/bilder` is built without it and stays byte for byte what it was |
| `core/hoeren.h`, `stock/books.h` | the player, see [`../stock/notes/books.md`](../stock/notes/books.md) |

## Tests

```
BROM=brom.bin python3 linux/hw/test_buecher.py FOLDER      about 5 minutes on a PC that is not busy, FOLDER outside of the project
python3 sim/test_hoerbuch.py                               the tool that makes the files
python3 stock/emu/books.py ...                             listening, see stock/notes/books.md
```

`test_buecher.py` runs the real program for the watch in an emulator, with the USB functions from the fixed memory of the chip on a model of its USB block, and a chip in a file that
holds 78 files of somebody else, long names, deleted entries and gaps. After every step the file system is looked at by us and by `fsck.fat`.

| Test | What it shows (25 December 2026) |
|---|---|
| `simple` | A book, the same again (0 blocks written), a second book, another version of a book (refused). All old files byte for byte the same |
| `unclean` | Seven kinds of a file system that is not in order: nothing is written |
| `refuse` | 72 wrong places, 11 wrong tables, 9 wrong folders and 400 orders without sense: every order that would touch something old is refused by the watch |
| `line` | Lost bytes, a block that is stored wrong, a chip without quick writing, another fixed memory: the result is right all the same |
| `broken_off`, `stopped` | Power off after block 1, in the data, before, in and after the tables, and before and after the entry: old files whole, nothing half visible, the same command finishes the work |

Once, by hand: the plan with the six real books on a copy of the chip of a real watch. 7427 old files in their place, `fsck.fat` found nothing wrong, 67 MB left, and the original played them in the emulator.

## Only the real watch can show

* **Writing itself.** Neither of the two commands (CMD24, CMD25) has ever been sent to this chip. The program tries the quick one, compares, and takes the slow one if it does not work.
* **How fast it is.** Reading had 388 KB a second. With the same speed for writing 133 MB take about 6 minutes, with half of it 12. The command shows the real time that is left.
* Whether the PC can send without pauses. In the model nothing gets lost, because a packet waits in the chip until it is fetched.

**First try, in this order:** `linux/bilder liste` (known to work), `linux/buecher pruefen`, then `schreiben` with a folder that holds only one short book.
