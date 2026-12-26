# Space, patching and a safe start

Read from the owner's backup on 25 December 2026, nothing here was written to the watch yet. Grades as in [`../README.md`](../README.md):
A = run in an emulator and seen working, B = read in the disassembly from two sides, C = likely. "Place" means place in the flash.

For grade A the fixed memory of the chip, both bootloaders and the original software were run one after the other on the PC, with made up
registers and a made up flash chip. The original gets as far as its idle task with 41 tasks started, 22 rounds of the MMI task and a
mounted file system. There are no interrupts and no screen in this emulator. The fixed memory comes from another device with the same
chip ([re-mt6261](https://github.com/BlueTheBoss/re-mt6261), only read), so it could be another revision than ours.

## 1. Does a changed main program start?

Yes. Nothing checks it.

| Step | What it reads of the flash | Grade |
|---|---|---|
| Fixed memory (`0xFFF00000`) | `0x0` to `0x14`, `0x200` to `0x2B4`, first bootloader up to `0x235C`. It checks the SHA1 of the first bootloader only | A |
| First bootloader | Only the header of the second one, `0x2400` to `0x2438`, no hash | A |
| Second bootloader | Header of the main program: `0xA000` to `0xA034`, `0xA038` to `0xA040`, `0xA100` to `0xA108`. Then the first 4 bytes of each piece of the file system. Then it jumps to `0x1000A5B0` | A |
| Same with the whole main program replaced by noise, header kept | Jumps to `0x1000A5B0` all the same | A |
| Same with the fuses 0 to 15 of `0xA01C0020`, one at a time | Same result. Only bit 5 stops it, and then the original too (no start from this kind of flash). Neither bootloader reads these fuses | A |
| Main program until the idle task | Start values, packed parts and the ALICE dictionary are read completely, nothing else. No sum over the program | A |

What the second bootloader compares (`0x1000287C`, `0x10002824`): the word at `0xA100` must be 1, and bits 0, 1, 2 and 11 of the word at
`0xA104` must fit its own (`Incompatible features`). Type, length and "no signature" at `0xA018` to `0xA030` are looked at in `0x10002FFC`.
`patch.py` refuses to touch anything below `0xA5B0`.

ALICE: `0x1004CE2C` tests the text `ALICE_1` or `ALICE_2`, small widths, and that the first unpacked word is `CAKE`. No sum (A).

Later checks: the hash and CRC routines were followed to their callers. None gets the borders of the program, and the numbers `0x101DD9E0`,
`0x103C8F2C` and the lengths in the headers are used nowhere (B). `0x1022A2D4` adds program addresses but its result is thrown away (B).
Do not change the text `11CW1352MP Y36A23TPCAMGAME` (place `0x1D37AA`) or the date before it: the first one is also stored in the file
system, and the original may take a difference for an update (C).

Seen on real devices with this chip: re-mt6261 starts its own unsigned program from the same slot, and aladeng-v7k-watchos reports
a changed original image that starts and shows the changed behaviour. Both are claims of these projects.

## 2. Can a failed one be undone?

The USB loader is asked before any program of the flash runs:

1. The fixed memory looks for the first bootloader. Found or not, it goes on (A, tried with an empty flash).
2. It listens 150 ms on the serial line.
3. If the cable is seen (`0xA0700A00` bit 5), it switches USB on and waits. **3 seconds** with our first bootloader, because its settings
   at `0x83C` say 3000 ms. 40 seconds with an empty flash (A). This needs fuse bit 2 of `0xA01C0020`. Our watch does appear as
   `0e8d:0003`, and no other way into this mode is used, so the bit is set (B).
4. Only then the first bootloader runs.

So the main program cannot take the loader away. What it can do is keep the watch from switching off. Ways out, best first:

| Way | Why | Grade |
|---|---|---|
| Crash, or endless loop with interrupts locked (any other loop: section 7): just plug the cable in and let `restore` wait | The watchdog restarts the chip. It is on after power on (our tools must switch it off), the original sets it to about 4 seconds (`0xA0030004 = 0x1FE8`). Every restart passes the 3 seconds above | A for the settings, C for the real behaviour |
| Hold the button about 20 seconds with the cable in | Hardware function `0xA0700F00` bits 0 and 6, "long press switches off". The **second bootloader** switches it on (`0x10003EEC`), before the main program, if bits 28 and 29 of `0xA01C0108` are 1 or 2 | A that it does so, unknown whether our chip has these bits |
| Let the battery run empty, then plug in | No program runs | C |

Check before the first write, no risk: read the 32 bits at `0xA01C0108` over USB (like `owl check` reads the chip number). Bits 28 and 29
together 1 or 2: the second way works. Holding the button while the original runs proves nothing, the original switches off by itself.

A restore never needs the bootloaders. Do not use `--with-boot` as long as they are untouched: a power loss there would leave only
step 3 above. The original itself erases and writes in the file system at every start, so differences there are normal.

## 3. Space in the flash

| Where | Room | Use |
|---|---|---|
| Languages, `0x18ADAC` to `0x1B37F8` | **162.6 KB in one piece** | Code and data. Inside the cached range, our code runs right there. Needs the step `languages`. Not further: a font of the original begins at `0x1B37FB` |
| Behind the program, `0x3C9000` to `0x3D5000` | 48 KB | Data only. Readable at `0x903C9000`, not at `0x103C9000` |
| Storage chip HXSD04G | Large | A file loaded into RAM (section 4). File functions: `notes/system.md` |
| Sounds and pictures of the games, three places | **107 KB** | Code and data, needs the step `games`. See [`room.md`](room.md). The other pictures between `0x138C18` and `0x183510` are needed |

**Languages.** The table is at `0x10116590`: 22 languages with 48 bytes each (order of the names at `0x1011935E`: 0 English, 8 German), then
two common entries. An entry holds text and number list, both packed with LZMA. `0x100C1984(n)` unpacks entry `n`, and at the first call the
two common ones. It is called at the start with 0 (`0x1036E538`) and when a language is chosen (`0x100C5A78`). No other place in
the flash holds an address of these texts (B). A missing text (address 0) is skipped, but a wrong one would be unpacked blindly.
Therefore `patch.py` gives all other languages the entry of English, moves the texts that stay together, and ends the menu after German.
Tested: German and English load byte for byte the same as before, the other 20 show English (A).

The menu takes the place in the list as the number of the language (`0x103F4CF0`), so French to Italian (1 to 7) stay visible and show English.

**Why `0x103C9000` shows something else.** ALICE is not a memory protection trick but a block in the chip at `0xA0520000`. It watches the range
`0x1022A000` to `0x10450040` (`+0`, `+4`) and answers reads there with unpacked code. For the raw flash the original sets a second view with
`+0x80 = 0x90000001`, `+0x84 = 0x10000000`: `0x90000000` + place. Its file system reads this way (`0x10081714` returns `0x90000000`) (A).
Before `0x1004CE2C` has run, the raw flash is still at `0x10000000`.

Cached ranges (`0xA0540000`, start with flags, `0xA0540040`, end) (A): `0x10000000` to `0x101D2000`, `0x1022A000` to `0x10451000`,
`0xF0000000` to `0xF0400000`. `0x90000000` and `0x00000000` are not cached. Code at `0x90000000` would be very slow (C).

## 4. RAM

4 MB, seen twice: `0xF0000000` cached and `0x00000000` not cached. Borders from `0x1000BA40` and `0x1005A660` (B), use seen in the emulator (A).

| From | To | What |
|---|---|---|
| `0x000000` | `0x0206B8` | Vectors and code in RAM |
| `0x0216B8` | `0x087FC0` | Data without cache, 410 KB |
| `0x088FC0` | `0x1A1B3C` | Data, stacks of the tasks, 1.1 MB |
| `0x1A2B40` | `0x3B08EC` | **Pool for applications, 2,153,900 bytes** |
| `0x3B08EC` | `0x3BE7D0` | Code in RAM |
| `0x3C1CC0` | `0x3EAFEC` | Code that is unpacked when needed (21 blocks) |
| `0x3EB000` | `0x400000` | Copy of the start data, exception and test data |

Inside the chip `0x70008000` to `0x7000A000` is all in use. Between some ranges lie 4 KB that nobody uses, for example `0xF01A1B3C`
to `0xF01A2B3C`: zero until the idle task, good for a few variables (C, not checked with a running user interface).

The pool is where applications get their memory for a while. 600 KB in one piece are normal: `0x1031C4D4` asks for 614,400 bytes (640 x 480 x 2, probably the camera).
Two ways to get our 450 KB:

| Way | How | Tested |
|---|---|---|
| Ask for it | `0x100B6A0C(size, 0, stop_function)` returns the address or 0, `0x100B7520(address)` gives it back. The stop function is called when another application needs the room (B) | After the start it gave 614,400 and three times 460,800 bytes (A) |
| Keep it for us | Step `memory` with `0x70000`: `0xF01A2B40` to `0xF0212B40` is ours at a fixed address, 448 KB. The pool begins behind it | Starts the same, our part stays zero, the pool still gives 614,400 and twice 460,800 bytes (A) |

The second way is simpler for a program with fixed addresses. The price is a smaller pool (1.7 MB).

* The MMI task has a stack of only **6,144 bytes** (`0xF00B5270`), and the original uses part of it (A). Big arrays must not lie on it.
* The pool has the same protection flags as the range where the original runs its unpacked blocks, so code can run there (B). After
  copying code write `0x13` to `0xA0530004`, the original does this after unpacking (`0x1000F818`) (B).
* From RAM no `BL` reaches the flash, use addresses in registers (`-mlong-calls`). From the language area every function is in reach.

## 5. The packed code

A changed function in ALICE is possible, also when it needs more room.

* 64 bytes of code are a chain of bits: 3 bits for the group, then 4, 6, 8, 9, 10, 11 or 12 bits into the dictionary, or 16 raw bits.
* Each number of the map at place `0x3B3D84` stands for 128 bytes: bits 0 to 25 the place, bits 26 to 31 the length of the first 64 bytes
  minus 13. True for all 17,601 entries.
* `patch.py` packs all 2.2 MB again byte for byte the same as the original.
* So a changed part either stays, or goes to a free place and one number of the map changes. The chip gets only the map, the dictionary and
  the range, not where the packed code begins. So the real chip should read a moved part (C). Experiment 2 below tests it.
* `BL` inside of 64 bytes is stored as a place, across the border as a distance.

What to use: `call` when the original function is still needed, `words` for a pointer in a table, `jump` to replace a function for good. `jump`
needs 12 or 14 bytes and refuses if another function begins inside of them.

## 6. First experiments on the watch

First, on the watch: `sudo ./linux/restore id`, then `sudo ./linux/restore`. Expected: 0 different pieces in bootloaders and program. Battery well
charged. Read `0xA01C0108`, see section 2.

**Experiment 1, one piece (`0x1D3000`), plain data.** The version screen shows `OWL_WATCH__DUAL_LANG...` instead of `JH_Y36_A23_DUAL_LANG...`.

```
cat > /tmp/first.json <<'E'
[{"do": "text", "at": "0x101D375B", "old": "JH_Y36_A23", "new": "OWL_WATCH_"}]
E
cd owl_watch
python3 stock/patch.py build ../backup/firmware_original.bin /tmp/first.json -o ~/owl_images/first.bin
sudo ./linux/restore --write --backup ~/owl_images/first.bin
```

`restore` must ask for `WRITE 1` and name `0x1d3000`. Anything else: do not type it. Then unplug, start, open the telephone and dial `*#8375#`.
Undo, again `WRITE 1`:

```
sudo ./linux/restore --write
```

Evidence: `0x100B9B0C` returns this text, used only by the version screen `0x103FF54C` and a log function. The dial codes are the table at
`0x101DAD80` (text, number, function), `*#8375#` leads there (B). The screen function was run with the changed image and got the new
text (A). If this telephone has no `*` and `#`: `{"do": "bytes", "at": "0x1011955C", "old": "00000000", "new": "20003100"}` makes
"Deutsch 1" out of "Deutsch" in the list of languages, also one piece (`0x119000`) (B).

**Experiment 2, two pieces, packed code that moves.** The version screen shows `HEXING61D_11C_HW`. Only this screen uses the changed part, so
everything else must work as before. Undo as above.

```
[{"do": "call", "at": "0x103FF57C", "old": "0x100B9B0C", "to": "0x100635EC"}]
```

**Then** `languages`, `memory` and a small blob. In the emulator an image with all of them starts like the original (A).

## 7. A safe start for our own part

The original should always come up without us. Proposal, not built:

* Hook a screen of the user interface, never the start code. Then telephone, charging and clock run before our first line.
* **A counter in our RAM does not survive a restart (A).** The start of the original uses `0xF01A2B40` and up for unpacking, then fills all of the
  part taken by the step `memory` with zeros. Random numbers put there before the start were gone. (Before this was tested, this section said
  the opposite.) Not touched from the fixed memory to the running user interface, in the emulator: 4 KB at `0xF01A1B3C`. Whether the
  chip keeps them over a restart is not known.
* What does survive: the reason of the restart. At each start `0x1000C930` reads bits 14 and 15 of `0xA003000C` and writes 1 or 0 to the byte
  `0xF00C7600`. 1 after the watchdog or a restart by software (B for the code, A with the register set by hand).
* **The watchdog does not end a task that hangs (A).** The original answers it at the end of every interrupt (`0x7000826E` to `0x10090828`, writes
  `0x1971` to `0xA0030008`). With an endless loop put into our first line the emulated MMI task stood still and nothing restarted in 14 seconds. The
  watchdog only ends what stops the interrupts: a loop with interrupts locked, and a fault, because the handler of the original ends in a loop
  with interrupts locked (`0x1003A6D6`).
* So the port has a guard of its own, `owl_alive()`: a timer of the kernel (`0x10047DD0` creates, `0x1008D4E0` sets, called above all tasks) restarts
  the chip with `0xA003001C = 0x1209` if one of our functions runs longer than 4 seconds. Tested with `emu/hang.py`.

## 8. Measured on the real watch, 25 December 2026

* `restore id`: flash chip 0xEF7016 (Winbond W25Q32, 4 MB), known to the old software. `0xA01C0108 = 0x36000000`, so the long press is off.
* `restore`: bootloaders and program identical to the backup, 14 pieces of the file system differ, as expected.
* `rescue_test`: a program that really hangs is ended by the watchdog after 4.1 seconds. The USB loader is there 0.6 seconds later without
  any hand and stays for 2.7 seconds, with the cable in. This program was alone on the chip and answered no watchdog. It does **not** show what
  happens when a function of ours hangs inside of the original: there the interrupts go on answering the watchdog, see section 7. Our own
  program must never switch the watchdog off.
