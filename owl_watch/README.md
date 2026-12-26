# Owl Watch (code)

A calm German learning watch for children that stops by itself, for one watch only, the "A23" (board Y36 / T47 V6.0, chip MT6261).
Start with the [top level README](../README.md) for the honest status and the safety notes. Version 1.0 runs on two real watches (26 Dec 2026).
What was seen there and what is only simulated is kept apart in that table.

## Try it

Open `page/index.html` in a browser. It runs the real watch code (compiled to WebAssembly).

## Folders

| Folder or file | What is inside |
|---|---|
| `core/` | The watch itself: `owl.c` (screens, rules, dice, clock face painter) and a file for every larger part, see [VERSION2.md](docs/VERSION2.md), `gfx.c` (drawing), `font.c` and `inhalt.c` (generated) |
| `linux/owl` | PC tool: connect, load, run, `test`, `test2` |
| `linux/bilder`, `linux/buecher` | Read the storage chip of the watch, and add audiobooks to it. Both have run on the real watch |
| `linux/restore` | Compare the watch with the backup, write an image or the old software. Has run on two real watches |
| `linux/installer` | Software and audiobooks onto a watch, step by step, with `restore` and `buecher` |
| `app/owl-app` | The window for all this, see [app/README.md](app/README.md). Only run with pretend watches |
| `stock/` | Owl Watch inside the original software. This is version 1.0, see its [README](stock/README.md) and [INSTALL.md](../INSTALL.md) |
| `tools/re/` | Reads the old software of your own watch (GPL 3 or later) |
| `linux/hw/` | The version without the original software, runs from memory only: `a23.c` (says where every number comes from), `main.c`, `loader.c`, `sd.c`, `rtc.c`, flash helpers |
| `linux/bin/` | Finished files for the watch |
| `sim/` | Tests. `python3 sim/run.py` runs all of them and writes a picture of every screen into `build/` |
| `page/` | The browser simulator |
| `tools/` | Content checker and packer, font maker, page data |
| `inhalt.txt` | Questions, words, countries, plan of the day, holidays (German) |
| `kontakte.beispiel.txt` | Example contacts. Your real ones go into `kontakte.txt`, which stays private |

## Change the questions

1. Edit `inhalt.txt`. The number in front of a line is the school year (1 to 6).
2. `python3 tools/inhalt.py` checks every line and packs it.
3. Build and write the image again, see [INSTALL.md](../INSTALL.md). Only trying: `sudo ./linux/owl start` loads program and content into the memory, nothing is written.

## Documentation

* [HARDWARE.md](docs/HARDWARE.md), board, chips, pins, connecting, loader quirks
* [ARCHITECTURE.md](docs/ARCHITECTURE.md), core, hardware layer, `os_` interface
* [DESIGN.md](docs/DESIGN.md), the calm rules, the app features and their numbers
* [ALLTAG.md](docs/ALLTAG.md), the plan of the day and what parents set for every day
* [VERSION2.md](docs/VERSION2.md), the parts, how a new page is added
* [SIZES.md](docs/SIZES.md), bytes of every part
* [BUILD.md](docs/BUILD.md), build, test, load
* [BOOKS.md](docs/BOOKS.md), audiobooks: making the files, putting them on the watch, why that cannot damage it
* [re-findings.md](docs/re-findings.md), what was read out of the old software
* [CONTRIBUTING.md](../CONTRIBUTING.md), [CREDITS.md](../CREDITS.md)
