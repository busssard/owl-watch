# System functions of the original software

Addresses for the program are in `../sym_system.h`, this file holds the evidence. Read on 25 December 2026 from the owner's backup of the
A23, without the watch itself. Grades: **A** run in an emulator and seen working, **B** read from caller and body, **C** likely.
"A up to the message" means that our call was run and the message to another task was checked, but the other task was not run.
Addresses here are without the Thumb bit. Names in brackets are the public MAUI names, used only for orientation.

How the emulator was prepared: the start routines of the software itself (`0x100cd6a4`, `0x100cd740`, `0x100cd7a0`, `0x100cd7bc`) filled the
RAM and the fast RAM, then the driver block 10 was put to its place. So start values, tables and the helpers in fast RAM are the real ones.

## Which task may call

Everything that the vendor's screens use was read in code of the MMI task (module `0x71`, main loop `0x1022b860`). Its stack has only
**6144 bytes** (task table `0x100df804`), the media task has 3072 (`0x100dfbc4`). One path of 260 characters already needs 520 bytes:
use fixed memory for paths and buffers. File functions, `sy_alloc` and `sy_part` lock for themselves and are also used by other tasks.

## 1 Files: grade A

The file system was run with two test disks that replace the drivers of the flash (driver table `0xf00ced20`) and of the storage chip
(`0xf008a420`). Start of the file system: `0x100b35c8`. Create a folder, create, write 10000 bytes, seek, size, close, open again,
read back and compare, read at the end of the file, rename, search, delete: all correct, and `fsck.fat` found the test disk clean afterwards.

| Function | Address | Seen |
|---|---|---|
| open (FS_Open) | `0x1008c9cc` | flags `0x100` read, `0x10000` create, `0x20000` create new. Handle above 0, missing file -9 |
| read, write | `0x1008210c`, `0x10081c40` | 4 arguments, the last one receives the number of bytes. Reading at the end gives 0 and 0 bytes |
| close, seek, size, place | `0x1008d2bc`, `0x10083af0`, `0x10089768`, `0x1006b25e` | seek returns the new place |
| folder, delete, rename, attributes | `0x100bc254`, `0x1007f7a8`, `0x100bdf38`, `0x100bb4dc` | a folder that is there gives -36 |
| search | `0x100bae50`, `0x100b74ee`, `0x100ba77c` | `.` and `..` come too, the end is -6 |
| space | `0x1006bbb0` | path, structure, 3 |

Second side: `zmaee_file.c` of the vendor (`0x10329a44`, `0x103882cc`, `0x10388460`, `0x10390a34`) calls the same addresses with the same flags.

**Drives.** Asked with the vendor's own function `0x1006b6ac` after the start:

| Letter | What | Size |
|---|---|---|
| `e:` | Storage chip HXSD04G, handled as a memory card. The vendor's constant `e:\JH_Y36T47\Rec\...` at `0x101d0f14` agrees | about 479 MB, if the partition table that lies in the backup is that of the chip (C) |
| `c:` | First partition in the flash | 40 sectors, 15 KB for files, the vendor writes there too |
| `d:` = `z:` | Second partition in the flash, system | 224 sectors. **IMEI and calibration, never write** |

So program, content and the 10 KB of settings belong to `e:`, for example `e:\owl\`. `c:` has just enough room for one copy, how much of it
is used on this watch was not looked up.

**USB.** When the PC opens the watch as a disk, the software closes all files on the exported drives (`0x10072fc0`). A handle that was
open is dead afterwards. Keep files open only while reading or writing, and ask `sy_drive_ready('e', 0)` before.

**Loading a program.** The vendor does the same thing: `0x10373294` gets memory from the pool, reads code from
`x:\zmaee\...` into it and jumps to its first word in ARM state (`blx r7` at `0x103734f4`). It does nothing for the cache in between. So code
in the pool can run at its normal address `0xF0......`. Grade B.

## 2 Memory: grade A

One pool for all applications: `0xF01A2B40`, `0x20DDAC` bytes (2,154,924), set up by `0x1000c110`. Run in the emulator: 2,153,732 bytes
free at first, a block of 300 KB, one of 115,200, one from the end and one without cache, then all freed, and the pool was whole again.

* `sy_alloc` = `0x10074c2c` (applib_mem_ap_alloc). An unregistered number works, then nobody asks us to give the memory back. Give it once at
  the start with `at_end = 1`, so that the pool stays in one piece.
* `picture = 1` returns the address without cache (`0x00......` instead of `0xF0......`), for buffers that hardware reads.
* Who else uses it: camera (preview 136,320 bytes, photo up to 562,816 + 57,600 + 3,168 bytes, `0x1023ef28`), games and downloaded games
  (`0x10303b10`, `0x1030a488`), video, fonts of the screen (6 times 51,200), screens of the vendor. 300 KB for us leaves 1.8 MB.
* Not known: how much is taken while the home screen is up. Ask `sy_largest()` on the watch and show it once.

## 3 Clock

* Read: `0x10377a98`, year, month, day, hour, minute, second, weekday (0 = Sunday). Run with register values, **A**.
* Set: `0x10370624`, one argument, same structure. It sends message `0x36f0` to the phone task (`0x10`) with the right values, and prepares the
  answer `0x386f` that updates alarms and displays. **A up to the message**. The other end was followed to `0x102a4b52` and `0x100605f4`,
  which wrote all seven registers from `0xA0710014` on correctly in the emulator. 45 places read the clock this way, 5 set it.

## 4 Motor, light, battery

* `0x1008ac00(6, 1)` writes `0xA07001B0 = 0x801`, `(6, 0)` writes `0x800`: the motor. **A**.
* `0x1008ac00(0, n)`: `0xA074001C = 0x289`, `0xA0740020` = `0x82`, `0x104`, `0x186`, `0x208`, `0x28A` for n = 1 to 5, that is 20 percent
  for each step, then bit 0 of the two light channels `0xA0700C10` and `0xA0700C20` (`0x10055e18`). n = 0 only switches the channels off.
  Both halves were run, but not in one go, because the sleep service was missing. **A in two halves**.
* The vendor's light timer (`0x1037a548`, `0x1037286c`) switches to level 5, the level of the setting, by itself. Whoever wants another level must set it
  after that, or keep the service away.
* Percent: byte `0xF010D3A8`. The calculation `0x1038e9d8` was run: 3.45 V and below 10, 3.6 V 15, 3.8 V 35, 3.94 V 70, 4.0 V 81, 4.1 V and above 100.
  Middle of three measurements, asked by the minute handler `0x102f0f4c` (message `0x39e5`), not while the camera is open. **A** for the calculation.
* Cable, charging, full, rough level: flags at `0xF008E4EE`, level at `0xF008E4F0`, filled by the handler `0x1040ffa8` of message `0x39f4`. Run with
  the messages 0 (level), 1 and 14 (cable in), 2 and 15 (cable out), 7 (full). **A**.

## 5 Motion sensor and steps

**The dice game.** Its start function is `0x1042dee4`, it writes the text `ZMAEE_game_entry_ShakeFun()` (`0x1042df1c`) and starts the downloaded
game number `0x157C3`. The game itself is not in the flash and so not in our backup. It lies on the storage chip, by the vendor's path rule
`e:\zmaee\000157c3\000157c3.app` (path rule `0x10427d20` B, drive C). How often it asks and which limit it uses for a shake is therefore not known. What it gets is known:

`0x10308790` (ZMAEE_IGSensor_Retrive) -> `0x10356744` -> `0x10394d04` -> `0x1039cf70` -> chip, register 1, 6 bytes.

* It is a plain question with an immediate answer. No interrupt, no queue: whoever wants to see shaking asks as often as needed. Use `sy_motion`
  every 40 ms while the dice are on the screen.
* Unit: counts. 1 g = 64 for a QMA6981, **2048** for a QMA7981 or QMA6100. The number for the first two is at `0xF00F5EA0`, for the third at `0xF00F5EBC`.
* Direction: that of the chip, nothing is turned or mirrored (`0x103d806c(0)` sets signs 1, 1, 1 and order 0, 1, 2). At rest the vector is as long
  as 1 g. How the chip sits on the board follows only from a try: put the watch flat and look which value is large.
* `sy_motion` gives zeros while the switch at `0xF012302C` is 0. The step counter of the vendor sets it at every start (`0x102ec558`).

**Which driver is active.** Exactly one is in this software: `0x1022a9e0` returns the table `0xF008ACCC` with the qmaX981 functions, nothing else. The names
with mCube belong to a library for steps and gestures, not to the chip. The driver knows three chips by register 0
(`0x103d7f9c`): `0xA9`, `0xB0` to `0xB6` QMA6981, `0xE0` to `0xE7` QMA7981, `0xFA` or `0x90` to `0x9F` QMA6100. Which one is fitted is seen only on the watch
(byte `0xF00F5E9C`).

**Bus, address, supply, in one line:** I2C block of the chip `0xA0120000`, pin 43 clock and pin 44 data in mode 1 with pull up on pin 44, 400 kHz
(`0xA0120020 = 0x000D`), address `0x24` (7 bit `0x12`), and **supply VMC is already on (`0xA07001C0 = 0x801`) before the first question**.

This last point is new and may be the reason why our own bare metal program got no answer. The start function `0xF01AD8F6` was run: first the card
block (`0xF01AE620`) which switches VMC on, then touch, then `0x1022a61c`, the first I2C start. Stock never talks to the sensor before VMC is on. Our
`linux/hw/sd.c` switches VMC on only for the storage and off again in `sd_close`. That VMC feeds the sensor is only a guess (C), but trying
it costs one line: `0xA07001C0 |= 1`, wait 20 ms, then look for the sensor.

Other things that are different in stock, in the order of how likely they matter:

1. The two cameras sit on the same two lines. At the start pin 26 is in mode 1 and high, pin 9 low (`0x1000e5dc`, run), after the first use of a camera both
   are plain outputs and low. The vendor's sensor works in both states, so this is less likely the reason.
2. A read is one transfer with a repeated start: `0xA0120010 = 0x12`, `0xA0120014 = 1`, `0xA012006C` = number of bytes, not two transfers.
3. First words to the chip: register `0x36` = `0xB6`, 2 ms, `0x36` = 0, then register 0 up to four times with 5 ms in between.

The whole talk at the start was recorded with a simulated chip. QMA7981 after the lines above: `36 B6`, 50 ms, `36 00`, `0F 02`, `10 E1`, `11 80`, `5F 80`,
`5F 00`, 20 ms, read `16 18 19 1A`, `12 94`, `13 80`, `13 00`, `14 24`, `15 20`, `1F 69`, `20 05`.

**Steps.** `0x103cf7fc` reads the counter of the chip: registers 7 and 8, and a third one, `0x0E` for a QMA7981 and `0x0D` for a QMA6100. Run with a simulated
chip, **A**. The vendor asks it every 1086 ticks, 5.0 s (`0x1039c290`), and at midnight starts at zero. `0x1036ca34(0)` returns
the steps of today (B). For `os_steps` call it every few seconds.

A ready made shake service exists too: `0x1037818c(1, settings, callback, user)`, used by one vendor game (`0x10442d1c`). Its limits come from
the library and were not read (C). Asking for ourselves is simpler.

## 6 Sound

* The owner confirms that the speaker works and the original plays music.
* File: `0x1036ef02`. Run up to message `0x4576` to the media task (`0xA0`): path, how often, speaker 6 arrive. **2 is once, 1 repeats for ever** ([`books.md`](books.md), A). The kind follows from the ending of the name (C).
* Memory: `0x103a9abc`. Run up to message `0x4572`. The vendor's games play WAV data this way. So a tone needs no file: write a short
  WAV or 8 kHz PCM into RAM and play it. The data must stay where it is until the callback has come.
* What the original does with a WAV in memory, seen in the emulator with `sound.h`: it reads 16 KB at once if the speaker is awake, otherwise 11 to 20 ticks later, 16 KB more 24 to 32 ticks after the call,
  then 2 KB at a time, all into its own buffers at `0xF0021C98` and `0xF0026098`. So with 8000 samples a second it is two seconds ahead, and a changed sample is heard only in a new piece. **A** for the reading, the time until
  something is heard is unknown, there is no sound chip in the emulator.
* Callback `(result, user)`: run through the real handlers `0x102ff828` and `0x1038573c`: 0 good, -9005 end of the sound, -9003 disk full, -9006 stopped, other errors -9001.
  Starting while another recording or a call runs returns -9002.
* Volume: with the start, or `0x1037593c(6, 0xC0 | n)` while it plays, n from 0 to 16 (`0x102ff36c`). B.

**Kinds of files.** The ending decides, table at `0x100b6ea8`: `.MP3` 5, `.MP2` `0x20`, `.AMR` 3, `.AAC` 6, `.WAV` 13, `.PCM` 7, `.DVI` 11, `.MID` 17, `.IMY` 18.
Everything else, also `.M4A`, `.OGG` and `.AWB`, gives -1. The media task (`0x10312c4e`, then `0x10285156`) opens a player for these numbers, and refuses 4, AMR wide band.

| Kind | What | Grade |
|---|---|---|
| MP3 | All nine rates, 8000 to 48000 Hz (`0x103e4f30`, `0x103e5a64`). The decoder was run: same sound as ffmpeg, difference 66 to 76 dB below the signal | **A** |
| AMR | Narrow band, 8 rates of 4.75 to 12.2 kbit/s (`0x1012dfec`). The table of wide band is nowhere | B |
| WAV | PCM 8 and 16 bit, A law, u law, ADPCM of IMA and Microsoft with 4 bits (`0x102c28d0`) | B |
| AAC | Raw `.aac` files, 8000 to 48000 Hz (`0x101cc2ec`) | B |

**Jumps.** Play from a place: message `0x4576` -> `0x1023e6b0` -> `0x10343da0` -> `0x100633c0`. For MP3 the driver counts frames from the beginning of the file (`0x103e9ea4`,
`0x103fb584`), 2 KB at a time. Run with a file of 10 minutes: right frame, and everything before it was read once. How long this takes on the watch is not known.

## 7 Recording

`0x10375962(path, kind, quality, callback, user)`, kind 3 AMR, 13 WAV. Run up to message `0x504c`, path and kind arrive. The vendor's recorder (`0x103d79b0`)
calls the function below it with quality 3, the AMR and WAV recorder of the downloaded games (`0x10308e1c`) with 0. `0x10375894` stops and calls the callback at
once with -9006. The file is an ordinary one, play it with `sy_play_file`.
`e:\JH_Y36T47\Rec\` holds pictures for the vendor's recorder, not the recordings.

## 8 Cameras and pictures

**There are two, and the number is one variable.** 16 bit at `0xF010C168`, the values used are 0 and 1. No call takes the number as an argument. The argument of
`sy_cam_on` that is 0 in the factory test is the number of a screen group whose memory pays (0 = the one on top), **not** the camera.
The camera driver reads the variable itself when it is switched on (`0x102b8c94`, `0x102b8914`) and once more when it is switched off (`0x102b8c68`). So write it
**only while the cameras are off**, after `sy_cam_off` and before `sy_cam_on`.
Way: `sy_cam_on` -> message `0x5069` -> `0x1023f4ec` -> `0x1037937c` -> `0x102ac690` -> `0x102b8c94` (B).

Both cameras are the same kind, BF30A2, number `0x3B02`, 240 x 320, on I2C address `0xDC` (pins 43 and 44). Only one is awake at a time.
The driver was run with a simulated camera for the numbers 0 to 3, **A**:

| Number | Asleep, pin high | Awake, pin low | Camera register 0 |
|---|---|---|---|
| 0 | pin 9 | pin 26 | `0x4C` |
| 1 | pin 26 | pin 9 | `0x44` |
| 2, 3 | like 0, like 1 | like 0, like 1 | `0x44` for both. The vendor never uses these numbers |

So pin 9 is not a reset. **Pins 26 and 9 are the two power down lines, one for each camera**, high means asleep. (`docs/re-findings.md` still calls pin 9 reset.)

* On: `0xA0700130 = 0x11` (2.8 V), 10 ticks (46 ms), pin of the other camera high, own pin low, 2 ticks, read the number at registers `0xFC` and `0xFD`,
  then the settings. All settings are the same for both cameras, except register 0.
* Off (`0x102b8e5c`): 2 ticks, `0xA0700130 = 0x10`, both pins high for a moment, at the end both low.

**What the switch button does.** It is the field in the upper right corner of the camera page. Lifting the finger (`0x103b5fd0`) calls `0x103b5270`, which was run:

1. `0x10357004` closes the whole camera application. Its end function `0x103aaca0` stops the preview, switches the camera off and gives the memory back.
2. Change the number at `0xF010C168` from 0 to 1 or from 1 to 0.
3. `0x1035eae0` starts the camera application again: on, sizes, preview.

There is no quicker way in this software. The video recorder has the same button (`0x103cf424`). For us: `sy_cam_preview_stop`, `sy_cam_off`, write the number,
`sy_cam_on`, `sy_cam_preview`. The fixed waits add up to about 70 ms, the closing and opening of the vendor's page is not needed.

**Mirrored or turned.** The two register values differ in exactly one bit (bit 3), so one picture is mirrored against the other. Nothing else depends on the number:
no turning, no other size. The bit works inside the camera, so preview and photo show the same picture. What bit 3 does (left and right, or top and bottom)
is not written in this software. Left and right is likely (C), because that is what a camera towards the face needs.

**Which one looks at the wearer: not decided by the code, but easy to see.** The entry "camera" of the vendor's menu (`0x1041c3e8`, run) always writes **number 1** before it
opens the page, whatever was used last. So on the original software: open the camera from the menu, the first picture is number 1, after one press of the switch button it
is number 0. Public MAUI code calls 0 the main camera and 1 the second one, normally the one towards the user, and number 0 has the extra mirror bit, which
speaks for the opposite. Please look, do not guess.

**Order of calls**, run up to the messages: on `0x5069`, preview `0x506d`, photo `0x5071`, picture in memory `0x5072`, finish `0x507f`, stop `0x5070`, off. Each call
waits for the media task. The preview call itself was only read: `0x10326b68`.

* The simplest example in the image is the vendor's factory test `0x103c1548` to `0x103c1694`: defaults `0x103d599e`, view 240 x 284, base layer, both layer words
  `0x80000000`. It shows camera 0 for 3 seconds, then camera 1 (`0x103d6a08`). It ends with stop and off (`0x103cdc24`). The large camera application is
  `0x103cd4f0` (preview) and `0x103c085c` (photo).
* Photo sizes of the vendor (table `0x100f56ea`): 240 x 284, 160 x 120, 240 x 320.
* A key with the number `0x18` opens the camera page from everywhere (`0x10237ddc`, B). Whether this watch has such a key is not known.
* JPEG into our own buffer: `0x1006b308` with a target address decodes without any layer. Two callers with the same order of arguments: the vendor's
  `0x10383f54`, which does exactly this for files and for memory, and `0x103c3480`. JPEG uses the hardware of the chip, so it could not be run. B.

## 9 Text for a PC

* `0x1008f8ce(kind, format, ...)` (kal_prompt_trace) is everywhere, but drops the text unless the trace switches at `0xF019B472` and following are on, and the
  output needs the tool of the chip maker. The USB menu has the texts "Mass storage" and "COM port", which of them carries the trace was not looked at (C).
* Better for us: append lines to `e:\owl\log.txt`, close the file each time, and read it over USB as a disk. All functions for that are grade A.

## Open

* Free memory in the pool on the real watch, free space on `c:`.
* Whether VMC feeds the motion sensor, which of the three chips is fitted, and how it is turned on the board.
* Preview, photo sizes, JPEG decoding, sound, recording on the real watch: everything behind the messages is unproven.
* Interval and limit of the dice game: they are in its file on the storage chip. A copy of the storage chip would answer it.
* Speaker numbers 4 and 6: the vendor's music player starts with 4 and takes 6 in one case (`0x10390034`), the small games take 6. The difference on this
  board is unknown.
* Which camera number looks at the wearer, and what the mirror bit does: open the camera from the original menu, that is number 1.
