# Findings from the stock firmware: sensor bus, button, supplies, speaker

Read from the owner's private backup of the A23 (MT6261, MAUI 11C) on 25 December 2026, without the watch itself.
"Stock" is that firmware. Addresses are flash addresses (`0x10000000` is the start of the flash). Addresses from
`0x1022a000` up are inside the unpacked ALICE code. Addresses `0xf01a....` are inside a block that stock unpacks into RAM
at boot. [`tools/re/`](../tools/re/README.md) finds all of them again from your own backup.

How sure:

* **Certain**: the code was read and also run in the emulator, or two independent places in stock agree.
* **High**: the code is clear, but read in one place only.
* **Medium**: follows from the code, but a step is missing.
* Nothing here has been measured on the watch yet.

## a) Motion sensor bus

| Fact | Evidence in stock | How sure |
|---|---|---|
| The sensor hangs on the I2C block of the chip, `0xA0120000`, 8 bit address `0x24` (7 bit `0x12`), 400 kHz | `0x103cf910` passes `0x24` and 400 (`0xf008acb0` = `0x190`) to `0x103d7c4c`. Constant `0x1012e68d` is `0xff`, so the software bus is skipped | High |
| **Clock is pin 43, data is pin 44, both in mode 1** | Boot table at `0x1012e638`, its modes at `0x1012e660`. Mode word 5 is `0x11111111`. Written by `0x10010a14`, called from `0x1000e5dc`. Mode 1 of pins 43 and 44 is SCL and SDA of this block | Certain |
| Which of the two is the clock | The camera's software fallback gets pin 43 (`0x1012e68a`) first and pin 44 (`0x1012e68b`) second (`0x102c17c4`, `0x102c7cf4`). `0x102cc448` toggles the first and reads bits from the second. `0x103118e0` writes bits to the second | Certain |
| No other pins can carry the bus | Pins 8 and 9 could (mode 2), but the boot table has them in mode 0 and stock uses them as plain outputs (see d) | Certain |
| Settings at boot: pin 43 output, high, no pull. Pin 44 input, pull up on | Emulated `0x1000e5dc`: direction `0xA0020010 = 0xC3AEC0`, output `0xA0020310 = 0x2800`, pull enable `0xA0020110 = 0x20113F`, pull up `0xA0020510 = 0x20113F` | Certain |
| Clock of the block: write `0x40` to `0xA0010324` to switch on, to `0xA0010314` to switch off | On in `0x100ba408` before each transfer, off in `0x100b9c98` after it | Certain |
| No interrupt pin is used, the sensor is asked regularly | Its settings at `0xf008acb4` have the interrupt field (offset `0x12`) at 0, `0x1022a61c` then skips the interrupt | High |
| Camera and sensor share these two pins | `0x102c7cf4`, emulated through `0x102b932c`: pins 43 and 44 go to mode 1 | Certain |

For a software bus as in `a23.c`: data 44, clock 43, which is the first entry of `MOTION[]`. The swapped entry is not needed.
A software bus needs no block clock, only mode 0 on both pins. Turn the pull up of pin 44 on (`0xA0020114 = 0x1000`,
`0xA0020514 = 0x1000`), stock relies on it.

## b) The round button

| Fact | Evidence in stock | How sure |
|---|---|---|
| **Power key: `0xA0730048` bit 0. 0 is pressed, 1 is released** | `0x100601e0`, emulated with both values. The second bootloader has the same register block at `0x10003774` | Certain |
| Stock mixes it into its key list as key code `0x17` | `0x10235840`, emulated: bit 0 clear marks positions 8, 17, 26, 35, 44, 53, 62, 71. The key table at `0xf008abf8` has `0x17` at exactly these places | Certain |
| Its interrupt is number `0x21`, the first one of the analog part | `0xf01ae76c` connects `0x100e93ac` (`0x21`) to `0x1022af9c`, which wakes the key task | High |
| The key matrix is real but has only one more key code, `0x68`, at two places: pin 19 with pin 15, and pin 19 with pin 14 | Key table `0xf008abf8`, all other places are `0xfe` (none). Scanner `0x10083484`, emulated with both contacts | Certain |
| Stock does not use the memory words of the key block for this. It pulls pins 21, 20, 19, 18 low one after the other and reads pins 16, 15, 14, 13 | `0x1005c3b4` fills the pin list, `0x10083484` scans, `0x10011b88` is the interrupt. `0xA00D0024` is written with 0 at `0x10063c84` | Certain |
| The round button is the power key | It switches the watch on and off, which only the power key input of the chip can do. Which physical part has code `0x68`, if any, is not known | Medium |

Before the first read switch on the clock of the analog part: `0xA0730010 |= 0x10` (stock `0xf01ae90a`, before its own setup).

Hint checked: `0xA0700A80` bit 15 as the power key. Stock never tests this bit. It only sets bit 3 there (`0x1000feb0`). The DZ09
project and the V7K project read bit 15 (0 is pressed), so it is a useful second reading, but the proof here is for
`0xA0730048`. The re-mt6261 project found the same `0xA0730048` bit 0 in the firmware of another MT6261 device.

## c) Supplies

`0xf01ae8da` prepares the supply driver, `0x1000fa0c` is its one entry. All callers in the flash code, the ALICE code and the
blocks unpacked at boot were listed and read. The table at `0x100e7f3c` says which number belongs to which register.

| Part | What stock does | Evidence | How sure |
|---|---|---|---|
| Touch | No supply is switched. Only pins: 10 and 11 high, reset pin 4 low, a busy wait of nominally 2 ms, high | `0x102431b8`, emulated | Certain that nothing is switched |
| Motion sensor | No supply is switched | `0x103cf910`, `0x103d7c4c` | High |
| Screen | No supply is switched. Backlight is `0xA0700C10` and `0xA0700C20` bit 0 | `0x1009206c` and `0x10087228`, emulated | Certain |
| Storage chip | VMC, `0xA07001C0`: bit 0 on. At start off, wait, on again. The voltage bits 4 to 6 are never written, so the chip's own default stays | `0x1006995c`, emulated. Used by `0x1022b008` (card start) and `0xf01ae692` (boot). Bus is pins 31 to 36 in mode 1 | Certain for the register, high that HXSD04G hangs on it |
| Camera | VCAMA, `0xA0700130 = 0x11` (2.8 V, on), then 0 when done | `0x102c1788` with number 8 and 2,800,000 microvolt, `0x102c175c`, emulated | Certain |
| Camera pins | Before that, pins 27 to 30 and 43, 44 to mode 1. Then reset pin 9 and power down pin 26 as plain outputs | `0x102b932c`, `0x1031c4fc`, `0x102b9280`, emulated | Certain |
| Motor | VIBR, `0xA07001B0` bit 0 | `0x10087228` device 6, emulated | Certain |
| Also switched | VUSB `0xA0700160` for USB, VSIM1 and VSIM2 for the SIM cards | `0x10093448`, `0x10055f40` | High |

Touch, sensor and screen must therefore live on supplies that are on as soon as the chip runs (probably VIO28,
`0xA0700150`, medium). Stock never writes it. Our program needs no extra step for these three.

General setup at boot is `0x1000fddc` (called from `0xf01ae906`): `0xA07000C0` bit 0 off, `0xA07001B0` and `0xA07001C0` bit 11 on,
then charger and speaker defaults. The hint "`0x1000F800`" is right for the re-mt6261 device but not for this firmware, where
`0x1000f800` lies in the middle of a memory routine.

## d) Speaker and unexplained pins

| Fact | Evidence in stock | How sure |
|---|---|---|
| The speaker uses the amplifier inside the chip, `0xA0700D00` bit 0 is on | `0x10076d1c`, emulated. On: `D0C = 0x4800`, `D18 = 0x988`, `D1C = 0x180`, wait, `0x100`, then `D00 = 1`. Off: `D00 = 0`, `D1C = 0` | Certain |
| **No pin switches an outside amplifier** | Every caller of the pin routines (`0x1007dfd8`, `0x1007e080`, `0x1007e044`, `0x1007ab48`) was listed: touch, camera, torch, keys, screen select, software bus, power off. None is sound code | High |
| Sound path: DSP, converter in the chip (`0xA0720080` to `0xA07200C0`), then that amplifier | Same routine | High |
| Constant `0x1012e67d`, **pin 8: torch light**, high is on. The key light `0xA0700C80` bit 0 goes on with it | `0x10398c0c`, emulated, only called by `0x10376714`. The screens that call it carry the names `idle_torch_pen_down_action` and so on (`0x1042ee54`) | Certain that stock drives it, whether an LED is fitted is unknown |
| Constant `0x1012e67e`, **pin 9: power down of camera 1**, high means asleep (corrected on 25 Dec 2026, see `stock/notes/system.md` section 8) | `0x102b9280`, `0x1031c4fc` | High |
| Constant `0x1012e689`, **pin 26: camera power down** | Same two places. Pin 26 in mode 1 is the power down line of the camera block | High |

Which of pins 9 and 26 is reset and which is power down follows from the pin table of the chip (26 is CMPDN), stock treats both alike.

## Pin constants, complete

`0x1012e67c` and following, bit 7 is only a marker: 4 touch reset, 8 torch, 9 power down of camera 1, 10 touch data, 11 touch clock,
13 14 15 16 key columns 3 to 0, 18 19 20 21 key rows 3 to 0, 26 power down of camera 0, 43 I2C clock, 44 I2C data. The rest is `0xff`, not used.

## By the way: strength of the screen pins

After setting the screen interface (`0xA045001C = 0x7700`) stock sets bits 22 and 23 of `0xA0020810` to 2 (`0x10096144`, called from
`0x100950f4`, emulated, certain). `main.c` does the same. The V7K guide lists the same value.

## Open

* Default voltage of VMC. Read `0xA07001C0` on the watch before switching the storage on.
* What the key code `0x68` belongs to.
* The bus of the storage chip was only looked at for its supply and pins.

## Sources

| Source | Used for |
|---|---|
| Stock firmware, own backup | Everything in the evidence columns |
| DZ09 project (AJScorp, GPL 2) | Names of the registers and pin modes |
| aladeng-v7k-watchos (no licence, facts only) | Hint for pins 43 and 44 and for `0xA0700A80` bit 15. Its code (43 clock) is right for this watch, its guide (43 data) is not |
| re-mt6261 (no licence, facts only) | Second sighting of `0xA0730048` bit 0, hint for the supply setup |
| mtk_fw_tools (donnm, GPL 3) | Knowledge of the ALICE format, without it the packed code is unreadable |
