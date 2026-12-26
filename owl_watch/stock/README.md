# Owl Watch inside the original software

Owl Watch replaces the menus and games of the original software (MediaTek MAUI 11C, version `...31GAMES_V07_20250814`), while
its phone part, charging, clock, saving, sound and camera keep working. This is the only way to calls and SOS on this watch,
because the phone network code of the chip maker is not public.

Rules for this folder

* Nothing from the original software is ever stored here, only addresses and facts about it. `patch.py` builds the changed
  image from the owner's own backup.
* Addresses are run addresses: `0x10000000` + place in flash for normal code, `0x1022A000` and up for the packed (ALICE) code.
* Every address needs evidence and a grade: A = run in an emulator and seen working, B = read in the disassembly from two sides
  (caller and body), C = likely.
* The bootloaders (below `0xA000`) and the file system with IMEI and calibration (from `0x3D5000`) are never changed.

| File | What |
|---|---|
| `notes/phone.md`, `sym_phone.h` | calls, incoming calls, SIM and network state. **Private, not in the public repository.** Without them build with `OWL_TEILE=-DMIT_TELEFON=0` |
| `telefon.h`, `emu/telefon.py` | connects calls and SOS of the core to the original: only saved contacts, strangers are refused before it rings, never an emergency number. The network was played by hand, no SIM yet |
| `notes/ui.md`, `sym_ui.h` | screen buffer, touch, button, timer, start of an app, home screen |
| `notes/system.md`, `sym_system.h` | files, clock, sound, recording, camera, motor, light, battery, steps |
| `notes/boot.md`, `patch.py` | space in flash and memory, how the packed code is changed, start checks |
| `stock.h`, `port.c` | the hardware layer of Owl Watch on top of these functions |
| `speicher.h` | settings, drawings and games on the storage chip, and the counter of faults in a row |
| `protokoll.h`, `emu/protokoll.py` | why did it start again by itself? A trail of the last steps and a log of the starts on the storage chip, no report about the child. The app shows it (`../app/logbook.py`) |
| `books.h`, `notes/books.md` | audiobooks: the list and the places on the storage chip, playing with the player of the original |
