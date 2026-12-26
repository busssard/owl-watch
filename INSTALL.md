# Build and install

For a watch with the same hardware and the same software as ours. Everything runs on your own Linux computer. Our tools download nothing and send nothing anywhere.
Read the safety part of the [README](README.md#safety) first.

## You need

* a computer with Linux and a micro USB cable **that carries data**. Many of those that come with cheap devices only charge. This cost us our first hour
* `sudo apt install gcc-arm-none-eabi binutils-arm-none-eabi python3 gcc`
* for the test in the emulator, optional but recommended: `pip install unicorn`, and the file `brom.bin` from the project [re-mt6261](https://github.com/BlueTheBoss/re-mt6261). Copy it
  into the folder `owl_watch/stock/emu`
* only for your own audiobooks: `sudo apt install ffmpeg`

## The grip for connecting

The chip only talks to the computer for a moment while it starts. So for every step:

1. Start the command. It says "Waiting".
2. Plug in the watch while it is **on**.
3. Switch it **off** with its button and let go. It is found within a second.

If it is not found: `sudo systemctl stop ModemManager`, that service grabs such devices. Then another cable.

## 1. Back up your watch

```
sudo python3 backup.py
```

It only reads, twice, and compares. You get `backup/firmware_original.bin`. **Copy the folder `backup` to a second place now.** It belongs to this one watch, never publish it.
For a second watch: `sudo python3 backup.py --name uhr2`.

## 2. Questions, words, holidays

Edit `owl_watch/inhalt.txt` if you like, then pack it. This step is needed in any case, the next one wants the packed file. The tool measures every text and names the line that does not fit.

```
cd owl_watch
python3 tools/inhalt.py
```

## 3. Build the image

```
mkdir -p ../backup/images
OWL_TEILE=-DMIT_TELEFON=0 ./stock/build.sh ../backup/firmware_original.bin ../backup/images/v1_1_home.bin
```

If it says **"the backup is another version or damaged"**, your watch has other software than ours. Stop here: nothing is broken, but it needs porting.
It prints every change. At the end `check_safe.py` lists the functions of the maker that are switched off. All six lines must say `good`.
`-DMIT_TELEFON=0` leaves out calls and SOS, their part is [not in this repository](README.md#not-in-this-repository).

`OWL_IMAGE=image_liste.json` in front makes a careful variant: Owl Watch does not open by itself, only from the old list of games.

## 4. Use it in the emulator first

```
cd stock/emu
python3 play.py ../../../backup/images/v1_1_home.bin --brom brom.bin --nm ../../build/stock/owl.nm --out /tmp/owl
cd ../..
```

This starts the image like a watch and taps around at random for three minutes of its time. On a PC that takes less than a minute. It must end with `GOOD`. Pictures are in `/tmp/owl`.

## 5. Write it

```
./linux/installer pruefen          # only looks at your files
sudo ./linux/installer software    # compares, shows what it would write, asks, writes, reads everything back
```

Do not unplug before it says `Done`. If it breaks off, start the same command again, it goes on. Then unplug. The old home screen is seen for some seconds, then Owl Watch opens.
Between 20:00 and 8:00 there is only the dark night clock, that is right.

Parents: hold the button for 2 seconds, PIN `1234`. Change it.

## Back to the old software

```
sudo ./linux/restore --write
```

It writes the pieces that differ from your backup. Hold the button while the watch starts, and the old software stays for once, without writing anything.

## Audiobooks

```
python3 tools/hoerbuch.py FOLDER_WITH_BOOKS
sudo ./linux/installer buecher
```

About 150 KB a second, see [BOOKS.md](owl_watch/docs/BOOKS.md).

## The window

`owl_watch/app/owl-app` does steps 5 and the audiobooks in a window, and fetches drawings and voice memos (GTK 4 and libadwaita, German).
