# Design: a calm watch that stops by itself

> Remarks like "only simulated" on this page are from 25 December 2026. What has been seen on the real watch since then is in the [README](../../README.md#what-works), it is newer.

These rules are built into `core/owl.c`, not into good intentions. The list at the top of that file is the source. Below, each
rule has the numbers from the code. Parents change the choices in the parent area, the defaults are in `os_init()`.

## The rules

| # | Rule | How the code does it |
|---|---|---|
| 1 | Every round has a fixed number of tasks, then it ends | `TASKS[] = {5, 8, 12}`, default 8. At the end `sv.pos` resets, `sv.rounds` goes up, the screen `DONE` shows |
| 2 | After a round, learning rests | `REST[] = {15, 30, 60}` minutes, default 30. `resting()` blocks the learn screen. A rest longer than 3600 s is ignored, so turning the clock back does not lock the watch |
| 3 | A limit of rounds per day, and of camera minutes per day | `ROUNDS[] = {1, 2, 3, 5}`, default 3. `CAMMIN[] = {0, 5, 10, 20}` minutes, default 10. Both reset when the date changes (`new_day()`) |
| 4 | No points, no streaks, no surprises. Sounds only when the child starts something that makes sound, never to call for attention. Exceptions are alarm, timer and calls, one soft bell when the focus is over, and one soft tone for a sip of water, which parents can switch off | The child sees no score. The counts "right of tried" per subject are kept only for the parent report (`sv.tried`, `sv.right`, reset each day). `os_alarm()` is only above 0 for an alarm, the timer, an incoming call, and for 1.6 seconds at the end of the focus. `os_note()` is the police car at the end of Farbcode, parents can switch it off (Mehr, Töne). Sleep mode, school mode and battery saver keep it quiet: `sound_ok()` |
| 5 | A wrong answer opens an explanation, not a penalty | Every question has a text "Erklärung" (last column of `inhalt.txt`). The test checks it opens (`explaining()`) |
| 6 | In sleep mode, in school mode and in the focus the screen is a clock | `locked()`. In school mode the clock of the day. In sleep mode a black ground, only dark warm digits and edges (`core/nacht.h`, `sim/test.c` checks every point). Only alarm, night light and the parent PIN work. Default sleep 20:00 to 08:00 by the clock (`sv.from = 20`, `sv.to = 8`). The light comes from the slider "Nacht" for the clock and the night light, all other pages have 20 percent (`light_level()`). The focus is the same black clock by day too (`core/fokus.h`) |
| 7 | No radio code at all | The core has no network code. Nothing can be installed or sent. The phone is only an interface (`os_call_*`) the hardware layer may or may not provide |
| 8 | Steps are a plain number | `sv.steps`, capped at 99999, reset each day. No goals, badges or comparing |
| 9 | Parents and SOS can always be reached, the family shares a time per day, friends have their own | Contacts marked "immer" ring any time. The rest of the family shares `CALLMIN[] = {0, 15, 30, 60}` minutes, default 30. Up to 5 friends have `FRIENDMIN[] = {0, 5, 10, 15, 20, 30, 60}` minutes of their own, default 10. Unknown numbers never get through (`os_call_incoming()` returns 0) |

## Numbers the parents can choose (defaults in bold)

| Setting | Values |
|---|---|
| Tasks per round | 5, **8**, 12 |
| Rounds per day | 1, 2, **3**, 5 |
| Pause after a round | 15, **30**, 60 minutes |
| Numbers up to | 10, **20**, 100, 1000 (`LIMIT[]`) |
| Camera per day | 0 (off), 5, **10**, 20 minutes |
| Telephone time per day, family | 0, 15, **30**, 60 minutes |
| Telephone time per day, friends | 0 (no friends), 5, **10**, 15, 20, 30, 60 minutes. The two times do not touch each other |
| Contacts | 8 places for the family ("immer" or "mit Zeit"), 5 for friends. Name up to 12 letters, number |
| Country code | **+49**, any other. Only for numbers that are typed or announced with a 0 in front |
| School year | 1 to 6, default 2 (`sv.grade`) |
| Timer | 5 seconds to 60 minutes, in steps of a minute or of 5 seconds, default 5 minutes |
| Battery saver begins at | never, 10, **20**, 30 percent |
| Listening per day | no limit, 30, **60**, 90 minutes (`HLIM[]` in `core/hoeren.h`) |
| Listening in the evening | **yes**, always with a sleep timer, or no |
| Loudest step | quiet, **medium**, loud. The child has three steps below it |
| Parents call during school | **silent**, only on the screen, or heard softly |
| Police car of Mastermind | **heard softly**, or silent |
| A game of Mastermind | **counts as a round**, or does not. The break after it always comes |
| Tries in Mastermind | 10, 15, **20** |
| Focus (chosen by the child) | 10, 20, **30**, 45 minutes, 1, 1:30, 2, 3 hours. The last choice is remembered |
| School mode | **off** or on, from **8:00** to **13:00** in steps of 15 minutes, can be ended for today with one tap |
| Kind of a day | today, tomorrow or a day chosen in the calendar: school or free, one tap (8 changed days are kept) |
| Routines | off, every day, every 2nd or 3rd day (from today or from tomorrow), or any weekdays, and the time in steps of 5 minutes |
| Plan of the day, hint on the clock, length of a routine | see [ALLTAG.md](ALLTAG.md) |
| Name of the watch | up to 12 letters, **empty**. Only in the morning alarm and in "Optionen", so that nobody can read it in passing |
| Light | two sliders, page "Helligkeit": day 10 to 100 percent, start 63. Night 0.17 to 5 percent, start 1, two places more for 5 s after a touch or the button. PIN, alarm, call and SOS never below 20 percent |

## Parent area and PIN

* A short press on the clock switches the light off, elsewhere it goes one page back, see [ALLTAG.md](ALLTAG.md).
* Hold the round button for 2 seconds (`ms - home_since >= 2000`) to ask for the PIN.
* The default PIN is 1 2 3 4 (`os_init()`). Change it.
* After the PIN a menu opens: "Uhr stellen" first, then the pages. Every page leads back to this menu, with "Zurück" or the round button.
* "Uhr stellen": tap a field, change it with the two big buttons. A button that is held counts faster. Days that do not exist cannot be chosen.
* If the year is before 2026 the clock has stopped (`clock_wrong()`). Only then a tap on the clock opens "Uhr stellen" without the PIN, and leads back to the clock, not to the menu.
* Three wrong tries are free. Then the wait is 1, 5, 15 and then 60 minutes (`WAITS[]` in `pin_wrong()`). The state is kept in
  the saved block, so a restart does not help. A wait longer than 3600 s is cut to 3600 s.
* The report screen shows "PIN falsch" with today's wrong tries (`pin_today`).

## Kinds of days, calendar, routines, school mode

All of this is in `core/termine.h`.

* Every date is one of Schultag, Wochenende, Ferien, Feiertag (`kind_of()`): public holidays marked "frei" in `[feste]` and those that follow
  Easter come first, then `[ferien]`, then the weekday. The kind decides which lines of `[tagesplan]` count and whether the alarm "Schultage" rings.
* "Mein Tag" opens with what is now and what comes next, and moves on by itself every minute. A push up shows the plan, the routines and the entries of the day in
  order of time, five lines at once, entries for the whole day first. The present line is green, what is over is paler, entries have a yellow line. One tap shows
  tomorrow. Parents change the plan on the watch. All of this is in [ALLTAG.md](ALLTAG.md).
* Routines are only lines with a time. Nothing is ticked off, counted or stored about the child. "Every 2nd day" counts by the calendar.
* A child makes an entry in the calendar in four taps: Neu, what, when, once or every week. 48 entries fit. If all places are taken, the oldest
  single entry that is over for more than a week makes room, weekly ones never do. There is no sound and no reminder for entries.
* School mode shows the normal clock with a small crossed out bell, and nothing else, on days of the kind Schultag between two times.
  Alarm, timer and calls stay silent (`os_alarm()` is 0). An alarm is shown on the screen only. Parents can call and be called, SOS works, the
  others are refused. `locked()` is the common part of sleep and school mode.

## Focus

All of this is in `core/fokus.h`. The child asks the watch to be quiet, and then it is: for 10 minutes to 3 hours there is only the black clock of the night.

* The tile "Fokus" is there from the beginning, also with older settings. Parents can hide it like every tool.
* The start is deliberate: choose a length, read "bis 16:40", and hold a button for 1.5 seconds while it fills. A tap, a double tap or a finger that slides away starts nothing.
* It is one more mode in `rests()`, and while it runs `asleep()` is true. So it has no clock, no light and no rules of its own. Books and the breathing exercise rest as well.
* By day the clock is as dark as at night. For 5 seconds after a touch, the button or waking the light is at 20 percent, because an eye that is used to daylight could not read it otherwise.
* Below the time stands "bis 16:40", nothing else. No countdown, no praise, no list. The report does not mention it.
* It ends at the beginning of the minute that was named, so up to 59 seconds earlier than the length, never later. One soft bell, none at night, at school or with the battery saver.
* Earlier it ends only in the menu behind the PIN: "Fokus beenden", beside "Uhr stellen". Looking into this menu ends nothing.
* Alarm, a running timer, the calls that also work at night, and SOS do not ask it.
* Setting the clock moves the end with it, so it always lasts as long as was chosen. After a restart only the clock knows how much is left. If that is more than the chosen length, the clock was changed
  and it is over.

## SOS and calls

* Keep holding the button for 5 seconds (`ms - home_since >= 5000`) and the SOS screen opens, but only if `os_phone(1)` was called.
* SOS calls the contacts marked "immer" one after the other, three times round, never a friend (`is_sos()`). Without such a number it says so at once, and the parent menu shows "SOS fehlt". After 5 seconds with no answer it moves on.
  The text tells the child to keep going, because a mailbox can answer too.
* Dialling the emergency number 112 automatically is not built in, on purpose.
* A call that nobody answers ends after 30 seconds (`call == 1 ... 30000`). A call from a number that is not on the watch, or
  from a limited contact when the time is used up or in sleep time, is refused (`may_call()`). Friends are refused with the battery saver too.
* Contacts are changed on the watch: "Anrufen", then the pencil, or a contact held for a second, then the PIN. Typed numbers become +49151... by
  themselves. 112, 110 and other short numbers are refused with an explanation, numbers that are too short or too long are named.
* Children see the last four digits of a number, the whole number is only behind the PIN. All of this is in `core/kontakte.h`.
* The version without the original software cannot use the 2G modem, so none of this is shown there (`os_phone(0)` in `main.c`). Inside the original software it is connected (`stock/telefon.h`), but only tested in the emulator, and it needs a list that is not public. See [owl_watch/stock/README.md](../stock/README.md).

## Other limits

| What | Number | Where |
|---|---|---|
| Screen goes back to the clock after no touch | 120 s | `ms - active_at > 120000` |
| Night light ends after | 60 s, or when sleep time ends | `NLIGHT` handling in `os_tick()` |
| Voice memo | at most 30 s each, 10 memos | `MEMO_MAX`, `NMEMO` |
| Film | at most 15 s, 12 pictures kept | `film_at >= 15000`, `NSHOT` |
| Contacts | 8 | `tools/inhalt.py`, `os_content()` |
| Alarms | 3 | `Alarm al[3]` |
| Alarm buzz | half a second in every two seconds | `(t >> 14 & 3) == 0` in `main.c` |
| Plan of the day | 5 to 24 lines for every kind of day | `tools/inhalt.py` |
| Calendar | 48 entries on the watch, 60 from the content file | `NTERM`, `tools/inhalt.py` |
| Routines | 24, every time of day counts as one | `NROUT` |
| Words | at most 8 letters, no umlauts | `inhalt.txt` header |
| Puzzles fair | Exactly one answer must fit | `one_odd()` in `sim/test.c` |

## Report for the parents

Page "Bericht" behind the PIN. First the day as before: right answers, rounds, steps, minutes. Then how long each tool, game and learning area was used today, and in the last seven
days (`core/zeiten.h`). Only facts, the longest first, nothing in red or green. A second counts while the glass is on and the last touch is less than 20 seconds ago, calls and films to
their end, books as long as they can be heard. Mastermind also shows games and cracked codes. A row belongs to its date, so a clock that jumps makes no nonsense.

## How the code is tested against its own rules

`sim/test.c` (run by `build.sh`) includes `owl.c` and walks through the screens. Among the checks, from the last run
in this repository (25 Dec 2026):

* Random tapping once per second for 24 hours gave 23 tasks (limit 24 = 3 rounds of 8), 600 s of camera (limit 600), and no screen
  opened in sleep mode.
* The dice are checked with a chi square test over 60,000 throws per die size, all below the limit.
* Clock faces on a painted background or photo: worst text contrast 3.08 to 1 over all 65,536 colours.
* All 66 knowledge questions are unique.

All of this is simulated. None of it has run on the real watch. On the real watch only the screens named in the next part ran.

## App features

These are in `core/owl.c`. In the status table of the [README](../../README.md), "simulated" and "seen on the watch" are kept apart. Here too.

### Dice

* Dice with 4, 6, 8, 10, 12 or 20 sides (`SIDES[] = {4, 6, 8, 10, 12, 20}`, shown as W4 to W20). Default: one die with 6 sides.
* One to four dice at once. The two buttons at the bottom change the count (`sv.dice`, 1 to 4).
* Throw by shaking the watch, or by finger. A tap on the table throws with `wild = 700`. A swipe longer than 30 points throws in the direction
  of the swipe (speed is 6 times the swipe, `wild = 250`). A shake throws with `wild = 900` (`os_shake()`) or, through `os_motion()`, with `wild = 150`.
* What counts as a shake (`os_motion()`): the sum of the changes of x, y and z between two readings is more than 900 thousandths of g. One
  such reading adds 4 to a score (at most 12), every quiet reading takes 1 away, and at 7 or more the dice fly. So one bump is not
  shaking, two hard changes in a row are.
* The result is decided by the random generator at the last push (`kick()`: `thrown[i] = 1 + rnd(SIDES[sv.die])`). The flight is only
  the picture of it, so every side stays equally likely. A new push while the dice fly draws a new result. The generator is seeded again
  with the time of the push (`rnd_s ^= ms * 2654435761u`).
* Simulated: a chi square test over 60,000 throws per die size (see above).
* Real watch (run 2): the dice screen opened and the dice flew when the owner shook the watch. Measured then: 3 pictures a second,
  drawing at most 65 ms, sending at most 288 ms. The finger throw and the fairness test were not done on the watch.

### Audiobooks and music

* All in `core/hoeren.h`. `hear_why()` is the only place that decides whether listening is allowed now.
* Every book keeps its place. It is written down every 10 seconds of listening and whenever it gets quiet, and going on starts 5 seconds earlier. The shelf shows a line without numbers.
* Every end is soft: the last 30 seconds get quieter. After the last chapter it is quiet, no other book starts by itself.
* In the evening (from the start of sleep mode until midnight) it always ends with the sleep timer. After midnight nothing new can be started.
* Calls, alarms, memos and the camera pause it, then it goes on.
* `tools/hoerbuch.py` makes the files. They are private copies and never belong into this project.
* Simulated only. How loud the steps are, and how long a jump takes, must be measured on the watch.

### Gadgets and sound

* `core/geraete.h`: Wasserwaage, Metronom, Klavier, Atmen. All four are hidden until parents switch them on. `core/klang.h` makes every sound, nothing is a file.
* One limit of loudness for everything, three steps, set by the parents (`LAUT`). No sample is ever above `K_TOP[]`, only the alarm may be louder. How loud that is for an ear must be measured on the watch.
* `stumm()` is the only place that decides when nothing may sound: sleep mode, battery saver, school mode. The breathing exercise may sound in the evening if parents allow it.
* Breathing: 5, 10, 15, 20, 30 or 60 minutes. After three breaths the light goes out. The tones get quieter after 3, 10 and 20 minutes. From 20 minutes on each breath is a
  little longer than the one before, up to a quarter. The last breath ends exactly in time, then a gong, a very soft one after long times.
* The voice for the piano (one second) lies in a block of its own, `os_tape()`, not in the settings. It never leaves the watch.
* Tested with numbers by `sim/klang.c`: pitch, loudness, clicks, beats over 10 minutes, breathing over 60 minutes, angles, invented voices, random tapping. Simulated only.

### Clock face painter

* A child can paint the clock face. The whole picture is the canvas. It is a coarse grid of points (`FP` in `owl.c`), each shown as a 2 by 2 block.
* 8 colours (`PALETTE[]`), 3 brush sizes (radius 1, 3 and 7 points).
* The tools are hidden behind one round button at the lower right. While the finger draws, the button steps aside so that it does not cover
  the painting. Touch the button, and colour, brush size, clear (asks twice) and back are shown.
* Dots at the hour places are drawn as a help while painting. They are not part of the painting. On the home screen the numbers and hands are drawn over it, each twice (a wide light line, then a narrow dark one), because the colour below is not known.
* Twelve faces in all: ten built in, the painted one and a photo (the photo needs the camera, which this watch does not have a driver for).
  The face can be changed once a day (`face_locked()`), looking is free.
* Parents open the painter in the setup, under "Selbst malen".
* Simulated only. On the real watch the drawing test of run 2 ran (123 touch points a second), but the painter screen itself was not walked through.

### Only changed parts are sent

* After drawing, `changed()` collects the rectangle that changed, and `os_area()` hands it out. The hardware layer sends only that part
  (`show()` in `main.c`). Painting and the flying dice use it.
* On the real watch a full picture takes 217 ms to draw and 57 ms to send (run 2). Drawing with the finger reached 123 touch points
  a second with the longest pause 11 ms, and the owner calls it smooth.

### Battery and light

The code is in `core/akku.h`.

**The sign.** One function draws it everywhere (`draw_battery()`). Clock page, night light, pages menu, learn and tools show it in the middle of the upper edge, red below 15 percent.
While the cable is in, a bolt stands in it, white with a dark edge, 3 to 1 or more against the filling and the empty part, and the sign appears on every page that leaves the upper row
free. It comes and goes at once with the cable. At night it is as dark as the rest, there the bolt has 2.7 to 1 against the black around it.

**The saver.** It begins at 20 percent (parents: never, 10, 20 or 30, page "Akku" in the parent area) and ends when the watch charges for 5 seconds or has 5 percent
more than the limit again. The number is a slow average over two minutes. Nothing is measured during a call and 30 seconds after it, because the voltage drops then.
The average must be low for a whole minute before the saver begins, so one wrong measurement does nothing.

* First a notice, once: "Akku fast leer. Bitte laden." At night and at school there is no notice.
* Then a black page with the time and a red battery, drawn once a minute. A touch makes it lighter for 10 seconds.
* The button leads to the parents and SOS (only with telephone) and to the parent area.
* Alarm, timer, calls and SOS go on. Learning, camera, dice, drawing and voice memo rest. After charging the child finds the same question, dice or drawing again.
* In sleep mode the black page takes the place of the night clock and the night light, in the colours of the night. Parents, SOS and alarm work as always.
* Parents can switch it off until the next charging.

**What saves power, and what only looks darker.** This screen is an LCD: a light shines from behind through a filter. A black point only holds the light back, it
does not switch it off. So black pages save **nothing**. They are pleasant for the eyes at night, no more. Only less light saves power. If the light is at
its lowest, light digits on black are therefore better than dark ones: same power, easier to read.

| Level | Both light channels together | How |
|---|---|---|
| 3 | 48 mA or more | steady, highest step |
| 2 | about 40 mA | steady, 20 mA each |
| 1 | about 16 mA | steady, 8 mA each |
| **0, new** | about 0.4 mA | 4 mA each, but only 5 percent of the time, 1587 times a second |
| Original software, 1 to 5 | about 10, 19, 29, 38, 48 mA | 24 mA each, 20 to 100 percent of the time, 20,000 times a second |
| Level 0 inside the original | about 1.6 mA | its lowest level, but with 4 mA each |

These numbers come from the registers, nothing was measured, and level 0 has not been seen on the real watch. `sudo ./owl light` goes through ten levels, asks "Can you
still read the clock?" and writes the number for `LIGHT_LOW` in `linux/hw/a23.c`. One channel alone brings nothing more: with the short pulses the light can be made as weak as
one likes, and with both it stays even.

How light it is by day and at night the parents choose with two sliders (`light_level()` in `core/nacht.h`). The clock of the saver takes 9 percent, after a touch 20.

**What would save much more:**

| What | Our program alone (`linux/`) | Inside the original software (`stock/`) |
|---|---|---|
| Light and screen off after some seconds. By far the most | not there, the light is always on | done by the original: after the time in its settings it goes to its lowest level, then light off and the screen sleeps. A touch or the button wakes it |
| Slower ticks | not there, the loop runs about 290 times a second | 25 times a second with light, 2 times a second when dark (`TICK`, `TICK_DARK` in `port.c`), and nothing is sent to a dark screen |
| Chip sleep between the ticks | not there, the chip always runs | done by the original when no task has work. While the light is on it seems to forbid the deep sleep (`0x1006CC02` on, `0x1006CC3E` off, read and run in the emulator, not measured) |

So inside the original the saver mostly gains by the rest of camera, games and sound, and by less light in the seconds after a touch. The percent of the original never go below
10 (3.45 V), so there 20 is a better limit than 10.

## Look and feel

* Fonts: Lexend in four sizes (14, 18, 26, 44 pixels), 4 bit alpha (`core/font.c`, generated by `tools/make_font.py`).
* Colours: a fixed palette in `core/owl.c` (INK, PAPER, BLUE, CORAL, YELLOW, GREEN, VIOLET, MIST, SLATE, NIGHT, PANEL, SKY).
* Touch targets are large: in the tests the learn answers are three columns 78 pixels apart, the knowledge answers rows 44 pixels apart.
* The content is German. Questions are marked with the school year in which they appear (1 to 6).
