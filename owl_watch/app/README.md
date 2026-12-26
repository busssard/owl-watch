# The app for the watch

A window for everything that needed a command with `sudo` before. Its texts are German, like the watch.

```
owl_watch/app/owl-app            start it. The menu can put it among the other programs
```

| Page | What it does |
|---|---|
| Uhr | Connects the watch step by step, says which software is in it, which of the two watches it is, the battery, what is on its storage chip |
| Hörbücher | The books that are prepared on this computer: choose, copy, stop, go on later. "Hinzufügen" makes a book out of a folder with sound files (`tools/hoerbuch.py`) |
| Von der Uhr | Notes and the painted clock face as PNG, voice memos (listen, save as AMR and WAV), old photos. It only reads |
| Software | The newest version onto the watch, back to an older one with a warning, a new version from a file |
| Protokoll | "Von der Uhr": how often a watch had to start again by itself and what the program was busy with (`logbook.py`, stock/protokoll.h). It is read together with the storage and kept in `backup/uhrprotokoll`, also when the watch has forgotten it. "Von der App": what was done. Each session is a file in `backup/installer`, without names, numbers and the number of the chip |

## How it is built

| File | What |
|---|---|
| `owl-app`, `window.py`, `pictures.py` | The window (GTK 4, libadwaita 1.1, as in Ubuntu 22.04). Runs as the person at the computer, never as administrator |
| `helper` | The only part with the rights of an administrator, started with `pkexec`. Five fixed commands, names instead of paths, no shell. It starts `linux/restore` and `linux/buecher` and uses the rules of `linux/installer`. There is no second way to write |
| `client.py` | The line between the two, and the log |
| `data.py`, `fields.json`, `fields.py` | Meaning of the saved block of the watch. `fields.py` asks the C compiler for the places in `Save` (core/owl.c): **run it when `Save` changes**, the test says so if it was forgotten |
| `logbook.py`, `pages.json` | The log of the faults of a watch: read, keep, say in German. `fields.py` makes the names of the pages |
| `update.py` | A new version as a file with our parts only, and the image that is made from it here |
| `test/` | `BROM=brom.bin app/test/headless.sh python3 app/test/run.py FOLDER PROJECT`: the whole app against pretend watches, on a screen that nobody sees. 42 checks and a picture of every page |

## A new version

An image contains the software of the maker of the watch. It is never published, sent or fetched. So a version travels as our own parts:

```
./stock/build.sh BACKUP IMAGE                build as always
python3 app/update.py pack v1_2 v1_2.owl     our parts, about 190 KB
```

On the other computer: page Software, "Öffnen". The app checks the sums, builds the image from the parts and the backup of the own watch (`stock/patch.py`), refuses it if
`stock/check_safe.py` finds anything or if a protected area would change, and puts it to the others. The content packet is not in the file, because it can hold names and numbers:
the one of that computer is used.

## Promises

* The app has no way into the internet and sends nothing anywhere.
* Nothing is written to the watch before somebody has confirmed it. While the software is being written the window cannot be closed, and the helper finishes even if the window is killed.
* It never touches the bootloaders or the area with IMEI and radio calibration, and on the storage chip it only adds.
* Nothing on the computer changes for good without a question. While it works, ModemManager rests, because it would grab the watch.

## State

26 December 2026: everything ran against pretend watches with the real programs for the watch in an emulator. **Not yet with a real watch, and `pkexec` was not tried either.**
