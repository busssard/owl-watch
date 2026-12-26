# Contributing

Thank you for looking. This project is for one watch, see [HARDWARE.md](owl_watch/docs/HARDWARE.md). Version 1.0 runs on two real ones
(26 December 2026). The most useful help now is anything that turns a gap in the [status table](README.md#what-works) into a
measurement, or that brings the version without the maker's software further ([README](README.md#next-without-the-makers-software)).

## Good first jobs

| Job | What you need | Where |
|---|---|---|
| Run the guided tests on your own A23 and compare | An A23, a data cable, Linux | [BUILD.md](owl_watch/docs/BUILD.md). `sudo ./owl test` and `sudo ./owl test2` write `hw_report.txt` |
| Make the lamp shine without the maker's software (it works in version 1.0), and find out if a vibration motor exists | The watch, for the motor a screwdriver and a multimeter | `torch()` and `motor()` in `owl_watch/linux/hw/a23.c`, [torch.md](owl_watch/stock/notes/torch.md) |
| Check the I2C pins of the motion sensor (43 clock, 44 data) | A scope or logic analyser | `MOTION[]` in `owl_watch/linux/hw/a23.c` |
| Read the flash chip name | An A23 | `sudo ./owl_watch/linux/restore id` |
| For the version that stands alone: sound, saving, sleeping, supervised charging | The watch, a current meter for the charging | `owl_watch/linux/hw/`, `owl_watch/linux/hw/flash_plan.md` |
| Tell us what works inside the original software and what does not | The same watch, your own backup | [INSTALL.md](INSTALL.md) |
| Questions, words, other languages | Nothing but a text editor | `owl_watch/inhalt.txt` |

## Rules for changes

1. Every claim in docs and comments names the file or the measurement behind it.
2. Say "simulated" when it was only simulated. Say "works on the watch" only when it did. The list of what worked is in the
   [status table](README.md).
3. Keep the core free of operating system and libc calls. All hardware goes through `os_` calls in `core/owl.h`.
4. Keep the calm rules ([DESIGN.md](owl_watch/docs/DESIGN.md)). A change that adds points, streaks, ads, radio code or
   a way to skip a limit will not be merged.
5. Run the PC test before you send a change: `cd owl_watch && mkdir -p build && gcc -std=c99 -O2 -Icore sim/test.c core/gfx.c core/font.c core/inhalt.c -lm -o build/test && ./build/test`
6. When you take a fact from another project, say which one in the comment and add it to [CREDITS.md](CREDITS.md). Do not copy
   code from a project that has no licence file.
7. Never write to flash code paths that are not simulated first. Nothing may write at or above `0x3D5000` (the file system with
   the IMEI and radio calibration).
8. Charging stays off while our program runs, and the overheat switch off stays on (`_start` in `owl_watch/linux/hw/loader.c`).

## Privacy rules

**Never publish a flash dump.** The 4 MB read of a watch (`backup/firmware_original.bin`) holds the IMEI, the radio
calibration and the vendor code. The folder `backup/` is in `.gitignore`, keep it there.

Do not publish, in issues, pull requests, logs or screenshots:

* flash dumps, partial dumps, `backup/log.txt` (it can contain pieces of them), `*.part` files,
* `hw_report.txt`. It is in `.gitignore`. It can hold the battery state, what you typed, and a line with the first bytes of the storage chip,
* `owl_watch/kontakte.txt` and `owl_watch/linux/bin/inhalt.bin` (they contain real contacts),
* photos of the watch with the IMEI label or SIM number visible,
* real phone numbers or names of children and relatives. Use the invented ones from `kontakte.beispiel.txt`.

If you need to show a few bytes of the old software, show the address and fewer than 16 bytes, and check them for numbers first.
`tools/inhalt.py` writes only example contacts into `core/inhalt.c` and the page, keep it that way.

## Safety for testers

The watch has a bare lithium cell. The program that runs from memory (`owl start`) stops the charging and keeps the overheat switch off on, but this was
not measured with a current meter. Stay next to the watch, unplug it afterwards, and unplug it at once if it gets warm. That program
writes no flash. `restore --write` does, read [INSTALL.md](INSTALL.md) first.

## Sending a report

Write: board name, the output of `sudo ./owl check`, what you saw, the last `screen:` line, and what you changed.
Do not attach dumps or the whole `hw_report.txt`. Quote only the lines you need, and leave out the line that starts with block 0 of the storage chip.
