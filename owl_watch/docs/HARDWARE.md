# Hardware: the A23 kids watch

> The last column speaks of the version that runs alone, from memory (`linux/hw/`). Inside the maker's software (version 1.0) more works by now: sound, lamp, saving on the storage chip,
> writing the flash. See [what works](../../README.md#what-works).

Everything here has a source. "Stock" means the old software that came in the watch (copied by `backup.py`).
"Proven" means seen working on the real watch. State after two runs on 25 Dec 2026: run 1 at 02:31 (`sudo ./owl test`), run 2 at
03:01 (`sudo ./owl test2`). The private report is `linux/hw_report.txt`. The last column says what was seen and what was not.

## Board and chips

| Part | Value | Where it comes from | Proven on the watch |
|---|---|---|---|
| Board | Y36 / T47 V6.0 | Noted by the author from the watch, 25 Dec 2026 | Not checked by a second person |
| SoC | MediaTek MT6261 | Register `0x80000008` reads `0x6261` | Yes (`backup.py`) |
| Flash | 4 MB serial flash, name not read yet | `backup.py` read it twice, identical | Size yes. Chip name no (`restore id` not run) |
| RAM | 4 MB external memory (PSRAM), mapped at 0 by our loader | `linux/hw/loader.c` `memory_own()`, from the first boot code of this watch | Yes. Started at the first try in run 1, memory test passed in both runs |
| Screen | GC9307 (BOE), 240 x 284 | Start sequence at stock `0x1009206c`, recorded in an emulator | Yes. Colours, four edges, direction. Fast setting 1. A full picture: 217 ms to draw, 57 ms to send |
| Touch | CST816D, I2C address `0x15`, SDA pin 10, SCL pin 11, reset pin 4 | Stock `0x1012e67f`, `0x1012e680`, `0x1012e67c`, used by `0x102431b8` | Yes. All five test crosses hit in run 2. Drawing: 123 points a second, longest pause 11 ms |
| Round button | Power key | Stock `0x100601e0` reads `0xA0730048` bit 0, `0xA0700A80` bit 15 is the second place | Yes. Both places work |
| Battery | Voltage through AUXADC | `a23.c` `battery_mv()` | Reads 3946 to 4007 mV in the report. Not checked with a meter |
| Motion sensor | I2C address `0x12`, chip number `0x90` (stock calls the group `0x90` to `0x9F` a third kind), clock pin 43, data pin 44, axis map {1, 2, -3} | Stock `0x103d7d54`, `0x103d7e08`, pins from [re-findings.md](re-findings.md) | Yes, in run 2 (no answer in run 1). Shaking the dice works. Steps not tested |
| Storage | HXSD04G on the memory card block | Found in stock | Read works. 983040 blocks, one FAT16 partition. No writing |
| Clock chip | MT6261 RTC | `linux/hw/rtc.c` | Read works. The value it showed was not the current time, we do not set it |
| Vibration motor | Switched as stock does (`0xA07001B0`) | Stock `0x10087228` | **Nothing buzzed.** Battery 3920 mV before, 3919 mV during. Probably not fitted in this model (a guess) |
| Torch light | Switched as stock does (pin 8 and `0xA0700C80` bit 0) | Stock `0x10398c0c` | **It is there and works**, seen in version 1.0 on the page Licht (25 December 2026). Switched our own way, from memory, nothing was seen: our way lacks something, see [torch.md](../stock/notes/torch.md) |
| Camera sensor | BF30A2 (serial) | Found in stock | No driver |
| Sound | | | No driver |
| Saving | Flash map exists | `flash_plan.md` | Nothing is saved after switching off |
| Other | SIM slot, micro USB, backlight | Board | Backlight works (screen is lit). The rest not tested |

The strings and addresses above were found in `backup/firmware_original.bin`, which is private (see
[CONTRIBUTING.md](../../CONTRIBUTING.md)). You can reproduce them with your own backup.

## Memory map our code uses

| Address | What | Source |
|---|---|---|
| `0x00000000` to `0x003FFFFF` | 4 MB PSRAM, after `memory()` | `loader.c` |
| `0x00020000` | Our program (`watch.bin`) | `main.ld`, `linux/owl` |
| `0x00300000` | Newer content packet, room `0x40000` | `main.c` `os_content(...)`, `linux/owl` |
| `0x003F0000` | Stack | `start.s` |
| `0x10000000` | Flash, after `memory()` | `loader.c` comment "memory at 0, flash at 0x10000000" |
| `0x70008000` | Stage 1 loader, in the chip, up to `0x70009000` | `loader.ld` |
| `0x70009000` | Fast code (`gfx.o`), up to `0x7000A000` | `main.ld` |
| `0xFFF00000` | Fixed boot ROM of the chip, 64 KB | `mt6261.h` `find_usb()` |
| `0xA0000000` and up | Registers | `a23.c`, `mt6261.h` |

## Pins and registers (as used in `linux/hw/a23.c` and `main.c`)

| Function | Detail |
|---|---|
| Chip number | `0x80000008` |
| Watchdog | `0xA0030000 = 0x2200` switches it off |
| Timer | `0xA0180104`, counts 32768 per second |
| Pin mode, direction, output, input | `0xA0020C00`, `0xA0020000`, `0xA0020300`, `0xA0020400` (16 bytes per 32 pins) |
| Screen interface | Block `0xA0450000`, command at `+0xF80` (16 bit), data at `+0xF90` (8 bit). Pins 45 to 49 in mode 1. Panel reset is pin 45 as plain output |
| Backlight | `0xA0700C00`, channels `0xA0700C10` and `0xA0700C20`. Levels 0 to 3 map to 0, 1, 4, 7 |
| Motor | `0xA07001B0`, 2.8 V. No effect seen on the real watch |
| Torch | Pin 8 and `0xA0700C80` bit 0. That alone had no effect on the real watch, although the lamp works in version 1.0 |
| Battery | AUXADC at `0xA0790000`, 16 samples, `sum * 350 / 1023` mV. Clock bit at `0xA0730010` |
| Charging | Stopped by our loader: clears bits 3 and 4 of `0xA0700A00`, bits 0 and 1 of `0xA0700A04`, and all of `0xA0700A08` except bit 8, which stays. The charger watchdog is left alone. Bit 3 of `0xA0700A80` (switch off when too hot) is set. Written in `_start` of `loader.c`, not measured with a current meter. In the report, `0xA0700A80` reads `c008` |
| Charger present | `0xA0700A00` bit 5 |
| Keys | The round button is the power key: `0xA0730048` bit 0 (0 means pressed) and `0xA0700A80` bit 15 (0 means pressed). Both work (`power_key()` in `a23.c`) |
| Touch registers | `0xA7` chip number (a CST816D answers `0xB6`), `0x02` to `0x06` finger, x, y. `0xFE = 1` keeps it awake |
| Motion sensor | Asked through the I2C block of the chip, the way stock does. Pins 43 and 44 are mode 1. Chip number `0x90` on this watch. Values are in thousandths of g, turned by `motion_map` {1, 2, -3} (saved in `linux/watch_settings.txt`, which `test2` writes) |

Screen geometry: the glass shows 240 x 284. The size of the core's picture is being changed to the full glass, so see `W`, `H`
and `GLASS_ROW()` in `core/owl.h` for the current numbers. Pixels are RGB565, sent high byte first. The panel scan direction
(command `0x36`) starts at `0x48`. Run 2 chose speed setting 1 (18.3 ms for its stripe test, clean stripes at the top). The PC tool
can change direction with `m`, invert colours (`i`), change the wiring mode (`w`) and slow the interface (`s`).

Sending only the changed part of the picture (`os_area()`) makes things faster. See [ARCHITECTURE.md](ARCHITECTURE.md).

## Flash map

The map (boot area, two bootloaders, old software, 48 KB free, file system with IMEI and calibration) is in
[`linux/hw/flash_plan.md`](../linux/hw/flash_plan.md). Rule in code: nothing ever writes at or above `0x3D5000`.

## How to connect

1. Plug the micro USB cable into the PC while the watch is ON.
2. Switch the watch OFF with its button and let go.
3. The chip now shows up for a few seconds as USB `0e8d:0003` (a MediaTek loader). The tool must be waiting already.

Only this way works on the A23. Many cables are charge only: if nothing appears, try another cable. On Linux, stop
ModemManager first (`sudo systemctl stop ModemManager`), it can grab the port. `linux/owl` tells the kernel to give
`0e8d:0003` a generic serial port (`new_id` in `driver()`).

## Quirks of the USB loader (found on the real watch)

The loader in the chip echoes every byte it understands. That is how the tools know a command arrived.

| What | Seen | Where the tool handles it |
|---|---|---|
| Command `0xFD` (read chip number) is echoed but never answered | Yes | `backup.py` `identify()` tries it, then falls back |
| Commands `0xD0` (read 16 bit) and `0xD2` (write 16 bit) work | Yes | `linux/owl` `r16()` and `w16()`; the chip number is read from `0x80000008` |
| Greeting byte `0xA0` echoed as `0xA0` means the loader already waits for commands (no `0x5F` handshake needed) | Yes | `hello()` in `linux/owl`, `sync()` in `backup.py` |
| Reading past 4 MB wraps around to the start | Seen in the backup log | `backup.py` reads exactly 4 MB, twice |
| The watch can disconnect during a long read | `backup.py` is written for it | It continues after a disconnect, switch the watch off and on again |

Our own stage 1 loader (`d7` load and `d5` start commands in `run_code()`), the transfer command `L` and the jump command `J`
worked on the real watch in run 1 and run 2.

## Related projects that show the same chip

Compared with, not copied from, see [CREDITS.md](../../CREDITS.md):

* github.com/Kingprogrammer07/aladeng-v7k-watchos, another MT6261 watch. It uses pins 43 and 44 for a CST716 touch chip,
  and its own guide names them in the opposite order than its code. That is why `motion_open()` tries both orders.
* github.com/BlueTheBoss/re-mt6261, a feature phone with the same chip. Its code restores pins 43 and 44 after I2C scans
  so that the screen reset line stays intact.

Both have no licence file.
