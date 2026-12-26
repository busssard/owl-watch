# Flash of the A23: map, restore, and the plan for a permanent start

Everything here is read from `backup/firmware_original.bin` (25 December 2026). Addresses are places in the 4 MB flash.

## Map

| From | To | What | Evidence |
|---|---|---|---|
| 0x000000 | 0x000800 | `SF_BOOT` and `BRLYT`: tells the chip where the first bootloader is (0x800) | Texts at 0x0 and 0x200 |
| 0x000800 | 0x00235C | First bootloader, runs in internal memory at 0x70006000, starts the PSRAM (`EMI_INF`) | Header at 0x800 |
| 0x002400 | 0x009BC4 | Second bootloader, runs in the flash | Header at 0x2400 |
| 0x00A000 | 0x1DD9E0 | Old software, first part | Header at 0xA000 |
| 0x1DDDE0 | 0x3C8F2C | Old software, packed part and pictures | Header at 0x1DDDE0 |
| 0x3C9000 | 0x3D5000 | **Free, 48 KB, all 0xFF.** Behind the end of the last part, before the file system | Lengths in the headers |
| 0x3D5000 | 0x400000 | File system (172 KB) with `NVD_IMEI`, `CALIBRAT`, `NVD_CORE`, `NVD_DATA` | Header at 0xA168 says start 0x3D5000, length 0x2B000 |

The file system moves its pieces around, so IMEI and calibration can be anywhere in its 172 KB.
**Rule: an installation never writes at or above 0x3D5000.** `fl_sector()` enforces it with its limits.

## Settings

`store_save()` and `store_load()` in `flash.c` use the free 48 KB as two places of 24 KB. The newer whole one counts, the head is
written last. Typical flash chips last 100,000 erases per piece (data sheet value of this class, not measured). With one save every
5 minutes around the clock, a place is erased 144 times a day, so about 690 days. So save only when something changed (built in),
and at most every 15 minutes or when switching off: about 5 years at the worst.

## Is a restore always possible?

Yes, very likely, but not proven on this watch.

* The mode we use (USB 0e8d:0003) is in the fixed memory of the chip, not in the flash. It showed up before the old software started.
* The second bootloader has the text "BROM requested doing DL": the fixed memory decides first, the flash comes later.
* `flash_ro` and `flash_rw` need neither PSRAM nor flash code. They work with an empty flash in the emulator.
* Open: whether this chip needs a readable flash to offer USB at power on, and whether the watch stays on long enough without the
  old software holding the power. Way to find out without risk: copy the fixed memory (0xFFF00000, 64 KB) and read its start code.
  Do this before the first write.
* A restore never needs to touch the bootloaders, unless they were damaged. The tool leaves them alone without `--with-boot`.

## Permanent start (plan, not built)

What the headers say:

* Both bootloaders carry a "signature" that is only a SHA1 of themselves (checked: it matches). No secret key is needed.
* The old software has no signature at all (type 0, length 0). The second bootloader jumps to 0x1000A5B0, whose first line
  jumps to the address stored at 0x00A5D0 (now 0x1000A670).

Smallest change: one 4 KB piece (0x00A000) with a new address at 0x00A5D0 that leads to a small starter in the free area. It
looks at the button and starts either Owl Watch or the old software at 0x1000A670. Putting back this one piece undoes it.

Problem: Owl Watch has 155,548 bytes (67,066 packed with LZMA). The free area has 48 KB, and the settings need half of it.

| Way | Gain | Price |
|---|---|---|
| A. Owl Watch on the storage chip HXSD04G, starter in the flash | Old software and its telephone stay | Needs a storage driver that works on this watch |
| B. Owl Watch replaces the old software from 0x00A000 | Plenty of room, simple | No telephone, back only by restore |

Recommended: A. Not known yet: whether the PSRAM is ready when 0x1000A5B0 is reached (likely, the first bootloader carries its
settings), whether the old software checks its own first piece, and how the watch keeps its power on and charges with our program.

## Order on the real watch

1. `sudo ./restore id` reads the name of the flash chip.
2. `sudo ./restore` compares. Expected: 0 differences outside the file system.
3. Copy the fixed memory and check the open question above.
4. First write ever: `store_save()` in the free area, compare again.
5. Only then change 0x00A000.
