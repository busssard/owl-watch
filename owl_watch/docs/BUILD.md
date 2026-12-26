# Build, test, load

Finished files are in the repository (`linux/bin/`, `page/owl-core.js`), so you only need to build if you change code.
Paths are relative to `owl_watch/`.

## Tools

| For | You need |
|---|---|
| Content check and pack, PC test | python3, gcc |
| Browser page | clang with wasm32 target, wasm-ld |
| Watch program and loaders | gcc-arm-none-eabi (Debian and Ubuntu: `apt install gcc-arm-none-eabi`) |
| `./build.sh` | all of the above, and `ffmpeg` when `build/` is still empty (it makes two small sample books) |
| Font tables (rarely) | python3 with `fontTools` and `Pillow`, the Lexend font file. `tools/make_font.py` writes a temporary file to `/tmp/font/` |
| Emulator tests (optional) | python3 with `unicorn` (`pip install unicorn`) |
| Loading the watch | Linux, python3, root (`sudo`), a data cable |

## 1. Test on the PC

```
cd owl_watch
python3 sim/run.py             # all tests, four at a time with the lowest priority, about a minute and a half
python3 sim/run.py san         # the same with the sanitizers for wrong memory and numbers, some minutes
python3 sim/run.py 6 klang     # only some: parts 1 to 10 of sim/test.c, klang, spiele
python3 sim/test_teile.py      # builds and walks through the watch without each part of core/teile.h
python3 tools/groessen.py      # bytes of every part inside the original software, needs gcc-arm-none-eabi
```

They print the failed checks, end with `all tests passed` and write a picture of every screen into `build/*.ppm` (view them with any image viewer that reads PPM), and what each part
has said into `build/log_*.txt`. No test makes a sound or opens a browser. `JOBS=8` runs more at once, `LONG=1` takes the long random walks. One part by hand: `TEIL=6 build/test_o2`.

`./build.sh` runs the same tests one after the other and also packs the content (`python3 tools/inhalt.py`), builds `build/owl.wasm` with clang and
rebuilds `page/owl-core.js` for the browser page. It stops at the first error.

## 2. Change the content

1. Edit `inhalt.txt`. Copy `kontakte.beispiel.txt` to `kontakte.txt` and put in real names and numbers with country code
   (`kontakte.txt` is in `.gitignore`).
2. `python3 tools/inhalt.py` checks every line, names the one that is wrong and changes nothing then. If all is right it writes
   `linux/bin/inhalt.bin` (with your contacts) and `core/inhalt.c` (example contacts only).

## 3. Build for the watch

```
cd linux/hw
./build.sh          # loader1.bin, loader2.bin, watch.bin into ../bin
./flash_build.sh    # flash_ro.bin, flash_rw.bin, only needed for ../restore
```

With gcc 10.3.1 this gives the files of `linux/bin/` bit for bit (checked on 26 Dec 2026). The two loaders, the flash helpers, `sdload.bin` and `sdwrite.bin` are the ones that ran on the
real watch. `watch.bin` was built new from the source of version 1.0 and has so far only run in the simulated chip (`fake_watch.py`), an older one ran on the real watch.
`./sdload_build.sh` and `./sdwrite_build.sh` build the two programs for the storage chip.

Inside the original software: `./stock/build.sh` (see [stock/README.md](../stock/README.md)). Parts can be left out or put in from outside, for both:

```
OWL_TEILE="-DMIT_VIER=0 -DMIT_MUEHLE=1" ./stock/build.sh
```

## 4. Load the watch (RAM only)

```
sudo systemctl stop ModemManager
cd linux
sudo ./owl check     # reads the chip number, changes nothing
sudo ./owl start     # loads and runs, nothing is written to flash
sudo ./owl test      # same, then asks you to check screen, touch, button, motion, motor, writes hw_report.txt
sudo ./owl test2     # second test: screen speed, drawing, dice, touch crosses, motor, light, storage, clock. Appends to hw_report.txt
```

Both tests ran on the real watch on 25 Dec 2026 (`test` at 02:31, `test2` at 03:01). `test2` writes what it found out (the way to send pictures and the turn of the motion sensor) to `linux/watch_settings.txt`.

Plug in the watch while it is ON, then switch it OFF with its button and let go (details in [HARDWARE.md](HARDWARE.md)).
Without arguments, `./owl` prints its help (checked). Options: `--plan b` (other clock start sequence), `--port /dev/ttyUSB0`,
`--wait 120`.

After `start`, keys in the terminal control the watch: `1` to `9` tap, `h` button, `p` hold button, `t` report, `i m w s` fix the
picture, `q` quit. If the picture is wrong, send the last line that starts with `screen:`.

## 5. Back up and restore the old software

```
sudo python3 backup.py          # in the folder above owl_watch
sudo ./linux/restore id         # only asks the flash chip for its name
sudo ./linux/restore            # compares watch and backup, changes nothing
```

`sudo ./linux/installer` does the whole installation: it checks the files on the PC, compares the watch with all known images, writes the software, waits until
somebody has looked at the watch, and then adds the audiobooks. `./linux/installer pruefen` only looks at the files, without a watch.

`backup.py` never writes. It writes into `backup/`, which is private (see [CONTRIBUTING.md](../../CONTRIBUTING.md)).
All three have run on two real watches (25 and 26 December 2026).

## 6. Emulator tests (optional)

* `linux/hw/fake_watch.py FOLDER` (for the pictures, needs `Pillow` too) plays the factory loader on a pseudo terminal and runs the real ARM files in `unicorn`. It prints the
  name of the terminal, then run `./owl start --port <that name>`. It shows that our files and the tool fit together. It does
  not show that the real watch behaves the same. Environment switches are at the top of the file (`FAKE_CHIP`, `FAKE_MOTION`,
  `FAKE_FINGER`, `FAKE_DROP`).
* `python3 linux/hw/test_flash/run.py` tests `restore` and the settings store against an emulated flash with made up content.
* `linux/hw/test_buecher.py FOLDER` tests the copying of audiobooks against an emulated storage chip. `test_weiter.py FOLDER` (with `BROM=brom.bin` in front) stops it half way and
  goes on. `test_installer.py` and `app/test/run.py` need the images of our two watches
  and do not run without them.
* `stock/emu/` uses a whole image, see [INSTALL.md](../../INSTALL.md) for `play.py`. The other scripts there test one thing each and say at the top what they need.
