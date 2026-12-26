<p align="center"><a href="https://busssard.github.io/owl-watch/"><img src="docs/logo.svg" width="160" alt="Owl Watch: the two eyes of an owl, drawn like an infinity sign"></a></p>

# Owl Watch

> **Branch `untested-dev`: version 1.1. It has never run on a real watch, only in the emulator.** For a watch that somebody wears, take the branch `main` (version 1.0, on two real watches).
>
> New here: a log on the watch that says after an unexpected restart what was going on, shown in the desktop app, separate time limits for slow steps, the version in the parents' menu.

A children's watch that knows when to stop. **[See it run in your browser](https://busssard.github.io/owl-watch/)** (German, [English](https://busssard.github.io/owl-watch/en.html)).

It runs on the children's watch **"A23"**, board **Y36 / T47 V6.0**, chip **MediaTek MT6261**.

Owl Watch replaces the menus and games of this cheap kids' smartwatch with a calm companion for the day: a clock, eight questions and then a break, dice, drawing, a school
bag, audiobooks, a night clock. No points, no streaks, no account. The limits are in the code, not in good intentions. The watch speaks German, code and docs are English.

It was made for two children at Christmas 2026 and runs on two real watches. This is version 1.0.

## Is it for your watch?

Only if yours has the same hardware **and** the same software from the maker. Compare yours with [HARDWARE.md](owl_watch/docs/HARDWARE.md), which lists board and chips, how each one
was found, and whether it was seen working. The version of the maker's software is in [stock/README.md](owl_watch/stock/README.md).

You do not have to guess: the build compares your own backup with what our addresses belong to and refuses any other version. Nothing is written by that.
A similar watch needs porting, see [HOW_WE_DID_IT.md](owl_watch/docs/HOW_WE_DID_IT.md#if-your-watch-is-only-similar).

## There is no finished firmware here, on purpose

A finished image contains the software of the maker, which is not ours to publish, and the device number and radio calibration of one watch. So you build it on your own computer:
our parts, plus the backup that you have made of your own watch. [INSTALL.md](INSTALL.md) goes through it step by step.

## What works

As of 26 December 2026. "Real watch" means a watch on a table, not a simulator.

| | |
|---|---|
| **Seen on the real watch** | Screen, touch, button, lamp and bell. Dice that follow the hand. Opens by itself after switching on. Writing and restoring the software. Saving on the storage chip. Audiobooks, copied and listened to |
| **Only tested in the emulator** | Voice memos, calls and SOS (their part is not in this repository, see below), coming back by itself after a fault |
| **Not built** | Camera |

## Not in this repository

* **Calls and SOS.** The code that connects them is here (`owl_watch/stock/telefon.h`), but not our list of the maker's phone functions. Without that list the build leaves the
  telephone out, and the watch shows nothing of it.
* Backups, finished images, audiobooks, contacts, and pictures from the watch.

## Try it without a watch

Open `owl_watch/page/index.html` in a browser (it gets its font from Google when you are online), or run the tests on a PC (gcc and python3):

```
cd owl_watch && python3 sim/run.py
```

## Safety

> * The watch has a bare lithium cell. Stay next to it while it is connected, and unplug it at once if it gets warm.
> * **Back up first, and keep the backup twice.** Without it there is no way back.
> * Our tools never write the bootloaders and never the area with the device number and the radio calibration. Both rules are in the code (`linux/restore`, `stock/patch.py`).
> * You can still end up with a watch that does not start. We have done this on two watches, not on two hundred. No warranty.
> * **Do not rely on this watch for emergencies.**
> * Never publish a backup or a finished image.

## What is where

| Path | What |
|---|---|
| `owl_watch/core/` | The watch itself: C, no operating system, no libc, draws into a picture in memory. The same code runs on the watch, in the tests and in the browser |
| `owl_watch/stock/` | Owl Watch inside the maker's software: the layer below the core, the builder for images, the tests in the emulator |
| `owl_watch/linux/` | Tools for the PC: back up, compare, write, restore, install, copy audiobooks |
| `owl_watch/linux/hw/` | The start of a version **without** the maker's software, see below |
| `owl_watch/app/` | A window for all that (GTK 4, German) |
| `owl_watch/sim/`, `owl_watch/page/` | Tests and simulator |
| `owl_watch/tools/` | Content, fonts, audiobooks, and `re/` for reading the software of your own watch |
| `owl_watch/inhalt.txt` | All questions, words and plans in one text file |
| `docs/` | The web page |

## Next: without the maker's software

Today Owl Watch rides along inside the software that was on the watch. The goal is a version that stands alone. A first one exists in `owl_watch/linux/hw/`: it is loaded into the memory
only, writes nothing, and has already run on the real watch with screen, touch, button, motion sensor and storage chip. What is missing for everyday use is sound, saving, sleeping
to spare the battery, and supervised charging. Calls would need the radio part of the chip, and there is no public documentation for that. Help is welcome, see [CONTRIBUTING.md](CONTRIBUTING.md).

## Documents

[INSTALL.md](INSTALL.md) build and install, [HOW_WE_DID_IT.md](owl_watch/docs/HOW_WE_DID_IT.md) what we tried and what worked, [HARDWARE.md](owl_watch/docs/HARDWARE.md) board and chips,
[ARCHITECTURE.md](owl_watch/docs/ARCHITECTURE.md) core and layers, [DESIGN.md](owl_watch/docs/DESIGN.md) the calm rules, [BOOKS.md](owl_watch/docs/BOOKS.md) audiobooks,
[BUILD.md](owl_watch/docs/BUILD.md) tests and tools, [CREDITS.md](CREDITS.md) sources and licences.

## Licence

GPL 2.0 ([LICENSE](LICENSE)). `owl_watch/tools/re`, `owl_watch/stock/emu` and files that say so are GPL 3.0 or later. The font Lexend is under the SIL Open Font License 1.1 ([text](docs/lexend-OFL.txt)). Details in [CREDITS.md](CREDITS.md).
This project has nothing to do with the maker of the watch.
