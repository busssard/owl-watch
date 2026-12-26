# USB: the watch as a disk

Read on 25 December 2026 from the owner's backup, plus the kernel log of the PC. Grades as in the other notes: A = run in an emulator and seen
working, B = read from caller and body, C = likely. "Log" means seen by the PC on the real watch. Never seen so far: the disk with its files,
because the cable was pulled after 3 and after 2 seconds, before Linux had asked for the size.

The books do not need this way: `linux/buecher` adds them over the loader, see [`../../docs/BOOKS.md`](../../docs/BOOKS.md) for the comparison.

## In short

| State of the watch when the cable comes | What happens | Grade |
|---|---|---|
| Switched off | Loader `0e8d:0003` for about 3 seconds. Then the software starts for USB only and is a disk by itself, `0e8d:0002`, without a menu | Log twice, code B |
| Switched on, home screen or our program | Sound and light, charging. **No menu and no disk.** The PC sees nothing, unless a serial port of the chip is set to USB | B, MMI part A |

So "plug it in and the computer notices" works today only when the watch is off. When it is on, our program has to ask for the disk, see below.

## What was found

* **Start for USB.** The reason of the start (`0x1004ddd4`) is 6 or 7 when a USB cable has started the watch. The USB task asks for it once at its
  start (block 10, `0xf01b1240`, result at `0xf014c136`). If it is so, plugging in goes straight to `0x1001a29c`: files closed, name "MASS STORAGE",
  disk (B). The screen part then takes the branch for start kind 4 (`0x1022b9c0`), which shows one picture (`0x102e2808`). No call from there to the
  home screen was found, so our program does not run in this case (B).
* **Cable while running.** The USB task tells the screen part (`0x1007e0e0`, message `0x3a64`, handler `0x102ea5a8`, byte 4: 1 in, 2 out, 4 disk is back).
  Run in the emulator: answer `0x37de`, sound, light, state 1, nothing else (A). The event that should open the menu is `0x3aec`, and its only
  handler `0x102dfb94` is empty. The event for "enter the disk" is `0x3aea`: it has 7 handlers, but nobody sends it. The texts "Mass storage" and "COM port"
  are still there, nothing uses them. The vendor has taken the menu out (B).
* **Own access.** Before the disk is given to the PC the USB task closes all files on the card and on the drive `c:` (`0x10072fc0`, called from `0x100158dc`
  and `0x1001a29c`, B). An open handle is dead then. The drive is not the watch's until the cable is out.
* **A running program** is not ended by the USB task. Handlers of `0x3aea` stop the vendor's player, recorder, wallpaper and games
  (`0x102ddff0`, `0x102dfc40`, `0x102de95c`, `0x102dcfc0`), but only if the event is sent.
* **Leaving.** The original has no way out of the disk with the cable in. Cable out: state 6, the disk is still away. Then message 4: state 4, event
  `0x3aeb`, now files work again (A).

## What the PC sees

| Text | Value | Where |
|---|---|---|
| USB numbers | `0e8d:0002` disk. **`0e8d:0003` is the loader, and also the serial port of the software** | Log, `0x100e9434` |
| Maker, product, interface | "MediaTek Inc", "Product", "Mass Storage" | Log, `0x100e947c` and following |
| Names of the disk (SCSI) | "MEDIATEK", "FLASH DISK", removable | `0x101d2674`, B |
| Size | 983040 blocks, one FAT16 partition of 981520 blocks. Perhaps a second tiny disk for `c:` | `docs/HARDWARE.md`, second disk C |
| Volume name | The software sends none. It is what stands in the file system on the chip, not read yet | open |
| Serial number | Made from record `0xA1` of the settings (`0x10022320`, B). **Its form is that of the IMEI with swapped digits (C)** | Log |

The serial number is private. It lands in the system log of every computer, that cannot be avoided. We do not use, show or store it, and nothing may
be named after `/dev/disk/by-id`. Never write the name of the child into the volume name: Linux logs the mount folder.

## What our program must do

1. **Look once a second**, and before each access: `0x10367364()` gives 1 while the disk belongs to the PC (states 5, 6, 7, A). Also ask `sy_drive_ready('e', 0)`.
2. **Disk gone:** stop sound and recording, forget all handles, open nothing on `e:`, save nothing (keep the settings in memory). Show the quiet page
   **"Mit dem Computer verbunden"**, light on the timer of the original. Clock, SOS and calls must go on, they need no files.
3. **Disk back** (gives 0 again): read `OWL/HOEREN/LISTE.BIN`, calendar, content and `uhr.txt` again, save the settings, go to the home page. A book in the
   list may lack a file if the cable was pulled too early: say so kindly, do not stop.
4. **Asking for the disk when the watch is on.** Only from the MMI task, with our own files closed, while the state at `*(0xF008E50C) + 5` is 1:
   `0x102e6dcc(0x3aea)`, then `0x1032f780(0x3aea)` (tells the vendor's services), then `0x102e6e5c(0x3aea)`. Run without the middle call: message `0x37dc` with
   kind 2 goes out, and after a good answer the state is 7 and `0x10367364()` gives 1 (A). The way behind it, `0x1026f6fc` to message `0x5508` to
   `0x1001210c(2)`, was read (B). Not tried on the watch.
5. Because there is no way back while the cable is in, ask the wearer with a button "Mit dem Computer verbinden" on the first builds. Without a PC,
   on a wall charger, the page would stay until the cable is out. The battery message has 1 for a charger and 14 for USB (texts `0x2d72` and `0x2d74`), if this proves
   true on the watch the button can go (C).

## The folder OWL

Everything of ours lies in `e:\OWL`, nothing else on the disk is ever touched. The names of the folders and of all files that our program
opens have no umlauts and at most 8 and 3 letters. Files that people put into KALENDER and INHALT keep their long names.

| Path | Written by | What |
|---|---|---|
| `uhr.txt` | our program, owl-link only if number or name is missing | which watch this is |
| `HOEREN/LISTE.BIN`, `HOEREN/NAME/001.MP3` | owl-link, made by `tools/hoerbuch.py` | books and music, a list for each watch |
| `KALENDER/`, `INHALT/` | owl-link | copied as they are |
| `owl-link.json`, `owl-link.alt`, `owl-link.tmp` | owl-link | what it has copied, the same list as a spare, and the file it is just writing. Our program ignores all three |

### uhr.txt

Text, UTF-8, at most 512 bytes, lines end with `\r\n` or `\n`. First line `OWL-UHR`, then `key=value` in any order. Unknown lines are kept.

```
OWL-UHR
version=1
name=Mia
nummer=0123456789abcdef
```

* `version`: of this format.
* `name`: `os_name()`, at most 12 characters, may be empty.
* `nummer`: 16 digits of 0 to 9 and a to f, random, made once and never changed. It says which watch this is, also after a new name. Never made from the IMEI
  or the SIM. Mix the counter at `0xA0180104` at several touches, the clock and the battery voltage. Do not copy the file to another watch.

Our program, at the start and when the disk is back: no file or no valid number: write it with a new number. `os_name()` differs and is not empty: write the name, keep the
rest. `os_name()` is empty and the file has a name (it was asked on the PC): take it over. Write `uhr.neu`, close, delete the old one, rename.

owl-link keeps the choice of books and music for each number in `~/OwlWatch/Uhren/NAME.txt`. If the name is missing it asks for one.

## Open, needs the watch

* Leave it plugged in for a minute: does the disk appear when the watch was off, one or two disks, which size and volume name?
* Is it true that nothing appears when the watch is on? Then point 4.
* How fast is it, and does the original accept the files after the cable is out without a new start?
