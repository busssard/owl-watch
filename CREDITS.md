# Credits and licence

Audit of 25 Dec 2026. Each project was checked in local clones. "Licence found" is what the files say, not what I think they
should say. "Taken" separates facts (a register address, a value, a sequence) from code (text copied).

## Licence of this project

| Part | Licence | Why |
|---|---|---|
| The project as a whole (`LICENSE`) | GPL 2.0 | `owl_watch/linux/hw` carries facts from mt6261doom and DZ09, which are GPL 2 |
| `owl_watch/tools/re` | GPL 3.0 or later (`COPYING` in that folder) | Its README gives its own reason: the unpacker was written with knowledge of the ALICE format taken from mtk_fw_tools (GPL 3 or later), so it is treated as derived from it |
| `owl_watch/stock/emu`, most of `owl_watch/app`, `patch.py`, `check_safe.py` and `test_patch.py` in `owl_watch/stock` | GPL 3.0 or later | Each of these files says so in its head |
| Lexend font data in `owl_watch/core/font.c` | SIL Open Font License 1.1 | Stated in `core/font.c` and `tools/make_font.py`. The glyph tables stay under the OFL |

## Source projects

| Project | Licence found | Taken | Where in our files |
|---|---|---|---|
| mt6261doom (mb555444) | No licence file. Its README says doomgeneric is GPL 2 and "this port follows it" | Facts: clock start values for plan B, screen block registers and pins, the call table of the boot ROM USB code, the place that counts waiting bytes (`0x700048F0`) and the service call, the timer | `linux/hw/loader.c` (plan B), `main.c`, `mt6261.h` |
| DZ09 | GPL 2 (`LICENSE`, full text) | Facts only: register map of the PMU, AUXADC, motor, backlight, charger bits, memory card block, clock chip, pin registers | `a23.c`, `sd.c`, `rtc.c`, `loader.c` (charger bits), `flash.c` (cross check) |
| Fernly (Sean Cross) | BSD 2 clause (`LICENSE`) | Ideas and one clock gate name | Comments in `a23.c` |
| mediatek_flash (Ilya Kurdyukov) | Public domain (Unlicense text in `LICENSE`) | Facts: how the flash controller is driven, and the USB call structure. Used to cross check `flash.c` | `linux/hw/flash.c`, `mt6261.h` |
| ALTROM (linux-dev-arch) | **No licence file, no licence text in README or source headers** | Facts only, see next section | Comments in `a23.c` and `sd.c` |
| mtk_fw_tools (Donn Morrison) | GPL 3 or later (`COPYING`) | Knowledge of the ALICE packing format. No lines copied | `owl_watch/tools/re` only |
| mtkclient | Licence not checked | No file of ours names it | none |
| aladeng-v7k-watchos (Kingprogrammer07) | No licence file | Comparison only: pins of another MT6261 watch, power key bit. Used as a hint, then checked on this watch | [HARDWARE.md](owl_watch/docs/HARDWARE.md), `a23.c`, `rtc.c` |
| re-mt6261 (BlueTheBoss) | No licence file | Comparison only | [HARDWARE.md](owl_watch/docs/HARDWARE.md), `sd.c`, `rtc.c` |
| Old software of this watch ("stock") | Proprietary, not published | Facts found by reading and emulating it: screen start sequence, touch pins and address, motion sensor settings, power key, flash map, chip names, and the start code of its first boot loader (clocks, memory start). The dump itself is never published | `a23.c`, `loader.c`, `sd.c`, `flash_plan.md`, [re-findings.md](owl_watch/docs/re-findings.md) |
| Lexend font | SIL Open Font License 1.1 | Glyph shapes, turned into tables | `core/font.c` |
| unicorn | Not shipped. Only needed to run the emulator tests | Tool | `fake_watch.py`, `test_flash/` |

Everything else (the app, the drawing code, the tools, the docs) was written for this project.

## ALTROM, and what `loader.c` really contains

I read `owl_watch/linux/hw/loader.c` at the end of this update. This is what is there:

* The name ALTROM does not appear in it.
* `memory_own()` starts the 4 MB external memory. Its comment says it is from the first boot code of this watch, and names the
  places in the backup: `0x1534`, `0x14f4`, `0x145e`, `0x1446` and the table `0x8dc` to `0x90c`. The self test (`selftest()`)
  follows that boot code too. A run on the real watch (25 Dec 2026, 02:31) showed that it works.
* `clocks()` plan A is from the same boot code (backup offset `0xd4a`). It worked on the real watch.
* `clocks()` plan B is from mt6261doom (`payload/src/lcdif_mt6261.c`). It was not tried on the real watch.
* `_start` stops the charging (bits in `0xA0700A00`, `0xA0700A04`, `0xA0700A08`, from DZ09 `pmu.c`), leaves the charger
  watchdog alone, and sets bit 3 of `0xA0700A80` (switch off when too hot).

I did not compare the new `loader.c` against an ALTROM clone again. The earlier audit found that the old `memory()` and the old plan A
followed ALTROM step by step. Those parts were replaced by the code above, so that finding no longer applies to `loader.c`.

What still names ALTROM:

* The header comment of `a23.c` names ALTROM for battery, motor and light. The registers are also in DZ09, and the motor and torch
  lines in `a23.c` now cite stock addresses. I did not edit the code comment. It should say DZ09 and stock.
* `a23.c` `light()`: the formula `level << 4 | 9` was the same as ALTROM's in the earlier audit. The register facts are in DZ09.
  The level table `{0, 1, 4, 7}` is ours.
* `flash.c` says it did not follow ALTROM, on purpose.
* `sd.c` says that the storage chip is driven without DMA, and that one status bit does not mean busy, is known from ALTROM and
  re-mt6261, who tried it on real cards. It says no code was taken.

Register addresses and values a chip needs are facts about the chip, and are not protected by themselves. A line by line copy of a long
sequence is closer to copying. Where I could not tell, I say so above.

## Licence notes

* Do not copy code from a project that has no licence file. Facts (address, value, order) with a named source are fine.
* The GPL 3 folder `owl_watch/tools/re` is not linked into the watch program.
