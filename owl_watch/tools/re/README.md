# stockre: read the stock firmware of an MT6261 watch

Unpacks, disassembles and cross references the firmware you copied from **your own** watch, and runs single functions of it on
the PC to see which registers they write. It never touches a watch. The results for the A23 are in
[`docs/re-findings.md`](../../docs/re-findings.md).

## Keep the firmware private

The backup holds the IMEI and code of the vendor. Do not commit it, or anything unpacked from it. The tool only reads the file
and refuses to write unpacked code anywhere inside the project. Write down addresses and what they mean, do not copy code.

## Setup

```
cd tools/re
python3 -m venv ~/.venvs/stockre && . ~/.venvs/stockre/bin/activate
pip install -r requirements.txt
FW=/path/to/your/firmware_original.bin
python3 -m stockre $FW --cache ~/.cache/stockre info
```

Without `--cache` nothing is kept and every call unpacks again, which takes a few seconds. The cache is tied to the
content of the firmware and to the version of the unpacker.

## Commands

Write them as `python3 -m stockre FIRMWARE [--cache DIR] COMMAND`.

| Command | What it does |
|---|---|
| `info` | Parts of the file, address of the unpacked code |
| `dis ADDR:LEN ...` | Disassemble, both numbers hexadecimal. `--block N` looks into a block that is unpacked into RAM |
| `calls ADDR ...` | Who calls this function |
| `lits VALUE ...` | Who loads this number, for example a register or a constant |
| `find VALUE ...` | Where this number lies in the raw flash, for example a pointer in a table (add 1 for a Thumb function) |
| `blocks` | List the blocks that are unpacked into RAM |
| `run ADDR [ARG ...]` | Run a function, show its register writes and its result |
| `panel ADDR ...` | Run a screen function, show screen commands with their data |
| `unpack DIR` | Write all unpacked code into a private folder, for other tools |

`run` can be told about the world: `--read REG=VALUE` sets what a register gives, `--stub ADDR=VALUE` skips a function, and
`--ram ADDR=HEX` puts bytes into RAM first. "stopped" means the run did **not** finish, usually because a function pointer in RAM is
still empty or it waits for a register. Then the writes above it are only the first part.

## Worked example: how the GC9307 start sequence was recorded

The aim was the list of commands that switches the screen on, which no data sheet gave us.

1. **Find the code that talks to the screen.** The screen block is at `0xA0450000`, commands go to `+0xF80` (known from
   mt6261doom).

   ```
   python3 -m stockre $FW lits 0xA0450F80
   ```

   Most places are in one large function. Look at them with `dis` until one sends fixed numbers one after the other:
   `0x1009206c`.

2. **Make sure it is the start routine.** Nothing calls it directly (`calls 0x1009206c` says "nobody"), so it must be used
   through a pointer. `find 0x1009206d` (one more, because it is Thumb code) finds one place, `0x100e93c4`, in the table that describes the screen.

3. **Run it instead of reading it.** The routine is long, and reading each number by hand invites mistakes.

   ```
   python3 -m stockre $FW panel 0x1009206c
   ```

   Every line that begins with `c` is one command followed by its data, `('ms', 120)` is a wait. The last lines are:

   ```
     c 11
     ('ms', 120)
     c 29
     c 2c
   ```

   `11` wakes the panel, `29` switches the picture on, `2c` starts a picture. That is the usual order for this family of
   chips, a good sign that the recording is complete. No "stopped" line follows, so the routine ran to its end.

4. **Use it.** The lines before `11` are the table `START` in `linux/hw/main.c`. Orientation (`36`), colours (`20`) and window
   (`2a`, `2b`) are sent separately there, because our picture has another size.

5. **Do not forget the interface.** `panel 0x100950f4` shows the speed and pin strength stock sets before it.

A second, short one: is the button pressed when the bit is 0 or 1?

```
python3 -m stockre $FW run 0x100601e0 --read 0xA0730048=0      returns 0x1, pressed
python3 -m stockre $FW run 0x100601e0 --read 0xA0730048=1      returns 0x0
```

And one that needs RAM, the supply of the storage chip (the driver entry, and the place of supply `0x12` in its table):

```
python3 -m stockre $FW run 0x1006995c 1 --ram 0xF00C7440=0dfa0010 --ram 0xF00E0424=09
```

## How the code is stored

| Kind | Where | Note |
|---|---|---|
| Plain | `0x1000a000` to `0x101dd000` | Runs from the flash |
| ALICE | Appears at `0x1022a000` | The address is not in the file. The tool finds it: calls from plain code must land on the start of functions |
| Blocks | Text `DCMGBODY`, 21 pieces | LZMA. The driver start is in block 10. Branches hold places inside the block, not distances |

Another firmware needs other values in `Layout` (`stockre/firmware.py`), and other addresses in `A23_STUBS` (`stockre/emulate.py`).

## Limits

* A guess is a guess: data that looks like a branch is listed as a call, and "in the function at" is the nearest push before it.
* `calls` and `lits` cover plain and ALICE code. Callers inside blocks are not listed, look there with `dis --block`.
* The emulator logs registers, it does not imitate hardware. What it shows is what stock tries to do, not that it works.

## Checked

The package replaces the scripts used in the first analysis. On the A23 backup both gave the same result on 25 December 2026: unpacked and corrected ALICE code byte for
byte, all call and number references, 800 random pieces of disassembly, four screen recordings, seven register recordings and
the 21 blocks. One old recording (`0x100950f4`) had stopped early with an error. The new one has the same start and runs to the end.

## Licence

**This folder is GPL-3.0-or-later**, see [`COPYING`](COPYING). The rest of the project has its own terms.

The knowledge of the ALICE format comes from [mtk_fw_tools](https://github.com/donnm/mtk_fw_tools), Copyright 2018 Donn Morrison,
GPL 3 or later. We compared our unpacker with its `unalice.py`. No lines were copied and the way of reading bits is different.
But the steps are the same in the same order: the header fields, the 3 bit groups, the raw group 7, the jump to the next whole
byte, and the correction of branches with its exception at the end of a block. It was written with knowledge taken from that program, so we
treat it as derived from it. This is a careful choice, not legal advice.

The part about the blocks, the cross references and the emulator is our own work under the same licence. Register names used in the
findings come from the DZ09 project (GPL 2). No code from there is in this folder, and this folder is not linked into the
program for the watch.
