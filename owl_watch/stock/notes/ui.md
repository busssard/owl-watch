# User interface of the original software

Read on 25 December 2026 from the owner's backup, without the watch. Addresses and types for our code are in `../sym_ui.h`.
Grades: A = run in an emulator and seen working, B = read from caller and body, C = likely. Names in brackets are the public MAUI
names of the same kind of function. They are only a help for reading.

Everything here runs in one task, the MMI task (module `0x71`, main loop `0x1022b860`). Screen, key, touch and timer functions of
ours are called from it, and only from it may we call back.

## How it was proven

A small program of our own, compiled with `sym_ui.h`, was run inside the original code with the emulator of `tools/re`. Replaced were
only kernel calls (memory, locks, event flags), timer hardware and trace output. These runs worked:

1. Open our screen, a second application covers it, goes away again, our screen closes.
2. The picture: the original start of the display (`0x1008ab7c`) sent the GC9307 start commands, the window 240 x 284 and
   136320 bytes of zeros. `ui_blt` then programmed the screen engine with the address of the base layer.
3. Touch events through the original queue into our functions, for every y from 0 to 283.
4. The button from the keyboard event down to our functions: down, long, up.
5. The home screen, created by the original code, with one changed table word: our functions paint instead. With the button pressed
   at that moment the original home screen opens.
6. The list of games with one changed table word: a tap on the first game starts our program.

Not in these runs: real interrupts, the light, sleep, a real call or alarm on top.

## 1. Screens [A]

Way of an original game (`0x1042f3d8` and its screen `0x10431af8`), and of our test:

| Step | Address | MAUI name |
|---|---|---|
| make a group below number 5, the root | `0x10083e48` | mmi_frm_group_create |
| open it, 1 = it closes itself with its last screen | `0x1007b5ac` | mmi_frm_group_enter |
| first start of the screen, calls our entry | `0x1006bcba` | mmi_frm_scrn_first_enter |
| first line of entry: number, leave, entry, kind 2 | `0x1007b504` | mmi_frm_scrn_enter |
| close group, close screen | `0x100893b4`, `0x1007a298` | mmi_frm_group_close, mmi_frm_scrn_close |

* Another application on top calls our leave function. When it closes, our entry function is called again by itself. An alarm, a call or a
  full popup is such an application, so nothing more is needed. In leave: stop our timers. In entry: paint everything again.
* Behind a half transparent popup entry is called only to paint (`0x1006bada` gives 1). Start no timers, keys or touch then [B].
* Every new screen forgets the touch and key functions of the one before. Set them after `ui_screen_enter`, each time.
* Events seen by our group function: 5 open, 6 on top, 8 active, 9 not active any more, 7 covered, 10 closing, 11 "go home"
  is closing it, 14 and 15 gone.

## 2. Picture [A]

* Base layer: structure at `0xF00D049C`, 240 x 284, 16 bit, RGB565 with the low byte first. Pixels at `0x00042560`, room `0x21C00`, no
  second buffer. Made by `0x1004757c`. The address comes from the table `0x100f43d8`. Always read it from the structure.
* `0x00042560` is the uncached view of the memory. Addresses with `0xF` in front are cached (test for it: `0x10089464`) [B].
* Send to the glass: `0x1008bffc` (gui_BLT_double_buffer) to `0x100906bc` to `0x100c1224`, then `0x1003a0cc`. Seen in the emulator: engine
  layer 0 (`0xA04500B0` and up) gets `0x42560`, 240 x 284, 480 bytes a row, the command list gets `2A`, `2B`, `2C`, then the start bit in
  `0xA045000C`. It comes back before the picture is out. The next call waits first (`0x100741d8`).
* Way 1, simple: copy our 240 x 240 picture into the base layer with `GLASS_ROW`, then `ui_blt(0, 0, 239, 283)`.
* Way 2, without a copy: `ui_layer_wrap(2, 0, 22, 240, 240, &layer, picture, 115200)`, `ui_layer_show(base, layer, 0, 0)`, `ui_blt`. Seen: engine
  layer 1 at row 22 with our address. The address goes to the engine unchanged, so it must be the uncached one, and the cache must be
  written back before. Afterwards `ui_layer_show_base` and `ui_layer_free`.
* Two kinds of lock: `0x1008f6a0` and `0x1008f7ac` protect the drawing functions. `0x1006bd64` and `0x1006bd7c` hold back sending (counter at +0x2C
  of the display structure that `0xF0105328` points to). While the counter is above 0 `ui_blt` only notes the area [B].
* While the glass sleeps (+0x29) or is frozen (+0x2A) sending is skipped [B]. Paint once more after waking.
* The place for layers of the software (`0x00064280`, `0x23C00` bytes) holds one full 16 bit picture, not two.

## 3. Touch [A]

* Functions: down `0x10369010`, move `0x10369004`, up `0x1036901c`. They fill the table `0xF011E370` (order down, up, long, repeat, move, abort),
  `0x10337234` calls it. x and y come as one 32 bit value in r0, x in the low half.
* The chip driver (`0x10234ee8`) reads 5 bytes from register 2, the same as ours: fingers, x, y. **It does not mirror and does not swap.**
* Then a correction with scale and offset (`0x10013538`). Its start values come from the table `0xF008D948` and are exactly 1 and 0. Only the
  hidden correction screen (`0x102fb3a0`) sets others. The result is limited to 0..239 and 0..283.
* **Then `0x102fca20` takes 7 off y**, in the last 15 rows step by step less, never below 0. This is meant for the finger, which touches lower than
  it aims. `ui_pen_raw_y()` turns it back, checked for all rows from 7 on.
* So the only difference to our own driver is this 7. If places were wrong on the real watch by more than that, the reason is not a hidden mirror
  in the original. One more candidate: at each start the original compares the program inside the touch chip and replaces it if
  it is another one (`0x10241998`, picture at `0x101bb0a0`, 15360 bytes). Not looked at further.

## 4. The round button [A]

* It is read at `0x100601e0`. The keyboard table (`0xF008ABF8` +0x4C) names it device key 23, which is **END, key 18** in the menus (`0x10349acc`).
* `0x102f9bb8` turns it into key 11 (right soft key, "back") while certain original screens or groups are open, also below us. The list of
  games is one of them. As the first game we get 11, as the home screen 18. Set both.
* Key functions: `0x1037d394` (function, key, 0 down / 1 up / 2 long / 3 repeat), table `0xF011C5B0`.
* Long press comes after 2500 ms (same table, +0x48) [B].
* Nothing set for down: the software closes everything and goes home (`0x10237e44`).
* **Who switches off:** each new screen gets `0x103f7910` as long press function of key 18. It calls `0x1036c508` (srv_shutdown_normal_start), but
  not during a call. So a long press switches off by itself if we set no long function. If we set one, we must call
  `ui_power_off(0)` ourselves. The original home screen has its own rule, 2 seconds longer (`0x10414244`).
* **During the start the table is not asked.** While group `0x9639` (greeting) is open, `0x10237cc8` passes key 18 on, and `0x10237e44` closes
  everything (`0x1006bce8`) [A, repeated in the emulator with and without the group]. `0x102e13f0` closes this group right after it has made
  the home screen, so later it cannot happen this way [B].
* Safe in every state: `ui_screen_key_proc` (`0x1006b3dc`). It is asked first (event `0x21`), returning 1 ends the event [A]. Forgotten at each
  new screen (`0x102fc1e8`), so set it in each entry. The long press then no longer switches off by itself.
* With the glass dark the first press only wakes it and is swallowed (`0x102e1e58`) [B].

## 5. Time and light

* `0x103e5274` (id, ms, function) is exact, `0x10378ad8` may be moved together with others to save power, `0x1037d5b8` stops [A]. Both run once,
  so start again inside the function. Milliseconds become kernel ticks of 4.615 ms: 40 ms are 9 ticks, about 24 calls per second.
  1000 ms are 216 ticks. Timers are not tied to a screen, stop them in leave.
* Light service [B]: `0x1037a548(0)` on until told otherwise, `(1)` on for the time in the settings, `0x1037286c` ends mode 0, `0x103fa5e8` off now.
  The state lies behind the pointer `0xF008C92C`: +3 state, +5 level. The level goes out through `0x1037137c(0, level)`, level 5
  is replaced by +5 of this structure. Each touch and key calls mode 1 by itself, so the glass goes dark and wakes without our help.
* **How a level becomes light [A, light itself not seen].** `0x1037137c(0, level)` sends message `0x36DA`, `0x1008ac00(0, level)` does it: line `level` of a table in memory
  (address in `0xF008D6A0`: 20000 times a second, and 20, 40, 60, 80, 100 percent) goes to PWM 3 (`0x1022ae58`, `0x1030c1e8`), then bit 0 of both channels. Registers after a full
  start: `0xA0740018` 3 (13 MHz / 8), `0xA074001C` 80, `0xA0740020` 16, 32, 48, 64, 81 for level 1 to 5, `0xA0700C10` and `0xA0700C20` `0x51`: 24 mA each (table
  `0x100e83e0`: 4, 8, 12, 16, 20, 24 mA). `0xA0700C00` stays 0: the channels follow the pulses. The current is only set at the start, the table is read at every touch.
* Our own light changes lines 1 and 2 of this table and, below a tenth of full light, the current to 4 mA: `light()` in `port.c`, run in `emu/night.py`. Darkest: 4 mA, 5 of 500
  steps, 3250 times a second, 0.17 percent of full light.
* `0x103fa5e8` [A, run in `emu/alltag.py`]: sets the stage at +0x14 to 2, level 0, and half a second later state 0. Every key event calls mode 1 one kernel tick after our own key function
  (`0x103df206`, `0x1037a5f4`), which takes the switching off back. So wait a moment before calling it.
* Light off also sends the panel to sleep (`0x103df168` to `0x100bb2e0`), light on wakes it (`0x1041ab30` to `0x100bad68`).

## 6. Where we start

**Home screen [A].** The word at `0x1012FC3C` lies in normal flash, not in the packed code. It holds `0x1040A241`, the function that fills the
home object. Chain at start: `0x102e13f0`, `0x102e546c` (group `0x6CEE`), `0x102e82cc` (group `0x6D3F`), `0x103fcafc`, `0x1041175c`, then this word.

1. Our function gets the object and calls the old one.
2. Button pressed (`ui_button_pressed()`), or our program damaged: return. The original home screen and menus work as before.
3. Otherwise put our functions into `paint` (+0x8C), `left` (+0x90) and `update` (+0x94) of the object.

The original code still opens screen `0x6D40` in its own group, so calls, alarms, "go home" and the question "is home on top" (`0x103759e0`) should keep
working. Covering and coming back was run, a real call was not. `paint` is
called inside the entry of that screen: do not call `ui_screen_enter` there. `update` comes again when the network name changes.

Why this keeps the owner safe: one word is changed, the button is read from the pin itself, and nothing of our big program runs
before the question. The small function should lie apart from the program, check its length and sum first, and never be changed again.
Holding the button too long at power on only opens the original menus until the next start.

**First tests [A].** The word at `0x101C0D1C`, also normal flash, is entry 1 of the list of games (`0x1042b085`). Changed to our function, the
original home screen stays, and we are started by a tap. A build that hangs is gone after the next start.

Other places: main menu `0x10411660` (group `0x6D65`, items through `0x10419d80`), go home `0x1037a460` (mmi_idle_display), group function of the home
screen `0x102e172c`. They are packed and give no advantage.

## 7. The 31 games

* Numbers of the names or pictures [C] at `0x101C0CDC`, 31 of 16 bit. Functions at `0x101C0D1C`, 31 words. Conditions at `0x101C0D9C`, 31 words. Read by
  `0x1042e5c0`, started by `0x1042e540` [A].

| Place | Start | What |
|---|---|---|
| 1 to 6 | `0x1042b084`, `b090`, `b09c`, `b0b4`, `b0a8`, `b17c` | older games, shared code from `0x10310080` |
| 7 to 9 | `0x1042bed4`, `bec4`, `becc` | the same kind, shared code from `0x103100e0` |
| 10 to 16 | `0x1042f33c`, `f2d4`, `f3a4`, `f308`, `f370`, `f40c`, `f3d8` | "watch games", groups `0x90B8` to `0x90C5` |
| 17 to 31 | `0x1042dc80` to `0x1042e0a4` | only starters: each program is a file `zmaee\...app` on the storage. Shown only if the file is there |

* The pictures of places 10 to 16 are files in the folder `JH_WG` on the storage, not in the flash [B].
* So the games hold little flash. Code that only the 31 entries reach: 258 functions, about 21.7 KB unpacked, spread over `0x10319844` to
  `0x1044682c`, all of it packed (largest pieces `0x1043371c` to `0x10433fac`, `0x10438cbc` to `0x1043942c`). This is a lower bound: code
  also named elsewhere was not counted. All can be given up, the table entries must then point to a harmless function.

## Open points

* Nothing here has run on the watch. First test: the game entry with a program that only paints and closes.
* How many seconds after power on the home object is made, and whether the owner can hold the button that long without help, must be measured.
* A fault inside our program restarts the watch and it would start us again. The button is the way out. A counter of failed starts would be
  better, its place (file or clock register) is for `boot.md`.
* Status icons: the original may still draw its icon row if a timer of it is left (`0x10376b60`). Not seen, not excluded.
* Which function writes back the cache was not looked for. Way 1 of the picture does not need it.
* The light functions were read, not run.
* Popups that do not cover the glass were read, not run.
* The second dump (Lava A3) was not needed. Its notes agree on the engine registers and the timer kernel, its home screen is another one.
