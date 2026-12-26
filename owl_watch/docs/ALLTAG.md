# Every day: the day plan and what the parents set for it

What two children and their mother asked for after using the watch for a whole day (25 December 2026). The rules of [DESIGN.md](DESIGN.md) hold here too:
remind, do not control. Nothing is ticked off, counted, reported or judged.

Everything here is simulated on the PC (`sim/test_alltag.h`). The page "now", the sip of water and the button also ran inside the original software in the emulator
(`stock/emu/alltag.py`, 15 checks). On the evening of 25 December none of it had run on the real watch. For what was seen there since, the [README](../../README.md#what-works) counts.

## 1. "Mein Tag" (`core/tag.h`)

The wish: "The MyDay app is still very static and dumb. It doesn't even switch with the current time."

### What the child sees

| Page | How to get there | What it shows |
|---|---|---|
| Now | Opening "Mein Tag" | The present activity as one large picture with its name. Below it "Danach: Abendessen" with "in 25 min, 18:00 Uhr". Around the picture a red ring that gets smaller until the next change |
| The day | Push up, the arrow, or a tap on "Danach" | All lines, five at once, opened at the present one. That one is green, what is over is paler |
| Tomorrow | "Morgen" | The list of tomorrow |

* "Jetzt" and the round button lead from a list back to the page "now", from there the button leads to the menu.
* The page is worked out from the time whenever it is drawn, once a minute. So it moves on by itself, over midnight and after the clock was set. If "Morgen" is open at
  midnight, that day is today now and the page "now" opens.
* The list follows the time too. Who has turned its pages has 20 seconds (`DAY_FREE`), then it goes back to the present line. Never while a finger lies on the glass.
* In the evening the next thing is the first line of tomorrow ("morgen um 6:45 Uhr"). In the early morning the present thing is still the last one of yesterday.
* A calendar entry with a time is an activity like the lines of the plan. Entries for the whole day stand as small pictures beside the ring, at most four, all of them are in the list.
* A routine is "now" for 15 minutes, then what was before goes on. It has no end of its own in the plan, so this length is a setting.

Why it looks like this: one large picture for now and a small one for next is the "now and next" board of schools and speech therapists, for example
[Now and Next Boards](https://www.structural-learning.com/post/now-next-boards-complete-visual-support), the list is their visual timetable. The ring takes the idea of the red
disc of a Time Timer. For the boards there is research, mostly with autistic children. For the shrinking disc alone we found none, so take that part as a
plausible idea and watch whether the children understand it. All pictures are drawn by us.

### What parents set: Eltern, Mehr, "Mein Tag"

| Setting | Values, start in bold |
|---|---|
| Tagesplan ändern | the pages below |
| Vorbereiteter Plan | "holen" throws the own plan away and takes the one of the content packet again. Asks once |
| Hinweis auf der Uhr | **aus**, 5, 10, 15 minutes: so long before the next thing the clock page shows its small picture with a ring, at the upper right |
| Routine ist jetzt für | 5, 10, **15**, 20, 25, 30 minutes |

**The plan on the watch.** Choose the kind of day (Schule, Sa So, Ferien, Feiertag), tap a line or "+ Neu". Every line has

* a word: 31 ready ones with pictures, or an own one with the keyboard, up to 14 letters,
* a picture: it follows the word by itself, any of the 59 can be chosen instead,
* a time, in steps of 5 minutes, held buttons count on,
* the kinds of days, at least one, and weekdays if it is only for some of them. "So kommt es nie vor" warns of school on a Sunday,
* "Löschen", which asks once. A double tap does not delete.

**Who wins.** Until the first change the plan of the content packet counts. The first change copies all its lines into the watch (`Alltag.plan`, 96 places, as many as
`tools/inhalt.py` lets through). From then on that copy counts and later packets do not touch it, until "Vorbereiteter Plan" is fetched. Contacts ask about a new packet, the plan does not.

### Fixed in the code, could become settings

20 seconds of rest for the list (`DAY_FREE`), 15:00 as the time of a new line (`PLAN_NEW`), 5 minutes as the step of the time.

### For developers

* `jetzt()` is the only place that decides what is now and next. It looks at yesterday, today and tomorrow.
* The plan is only read through `plan_n()`, `plan_min()`, `plan_days()`, `plan_name()` and `plan_pic()`, so nobody else needs to know where it comes from.
* `wort_bild()` finds a picture for a word: the first key in `KEYW` that is part of the word. So old packets get pictures too, and the packet did not change.
* Pictures 21 to 58 are data in `core/dinge.h`: lines, discs, boxes and shapes, 42 bytes each on average.
* The page "now" is page 500 (`DJETZT`) of the row of pages. While the list slides in, "now" lies in front of it, at rest the earlier lines do (`seite_neben()`).

## 2. A sip of water (`core/wasser.h`)

The wish: "They want a water alarm every 1 h." It is a reminder and not an alarm: a glass fills in less than three seconds, "Zeit für einen Schluck Wasser", one soft tone.
A tap, the button or 30 seconds close it, then the page of before is there again. Nothing is counted, and nobody hears whether the child has drunk.

Parents set it under Eltern, Mehr, "Trinken":

| Setting | Values, start in bold |
|---|---|
| Erinnern | aus, alle 30, **60**, 90, 120 min |
| von, bis | **8:00** to **19:00**, in steps of 30 minutes. It comes at the first time, then in the distance that was chosen, the last one at the second time or before |
| Ton | **leise**, aus |

When it does not come, or comes later:

| Situation | What happens |
|---|---|
| Sleep mode, battery saver | Nothing |
| The child still sleeps although sleep mode is over (Saturday, 9:00) | Nothing, until somebody has touched the watch on this day or has walked 200 steps with it |
| School mode | The picture, without the tone. The light goes on for it as well |
| An audiobook plays | The picture, without the tone |
| Call, SOS, contacts, alarm, recording, camera, painting, notes, a sound tool, Mühle and Vier, codewords, rolling dice, the lamp, the pages of the parents, a finger on the glass | It waits until that is over, at most 10 minutes, then it is left out |
| The glass is dark | The light goes on once. Afterwards there is the clock, as always after the dark |

Touches in the first 0.6 seconds do not count: a finger that was on its way to something else would close the page unseen.

Fixed in the code, could become settings: 30 seconds on the glass (`WA_SHOW`), 10 minutes of waiting (`WA_WAIT`), the 200 steps.

**For the hardware layer.** `os_wake()` is 1 while the page is there: when it turns 1, switch the light on once. `os_chime()` is 1 once if a single soft stroke of a bell should
sound, for hardware that does not fetch `os_sound()`. `stock/port.c` does both, it plays its bell of the alarm at a quarter of the volume. How loud that is must be heard on the watch.

## 3. The school bag (`core/tasche.h`)

The wish: "The mom wants some more options for the bag menu." There were 8 fixed things, now there are 24 with their own pictures and 6 that parents name themselves:

Brotdose, Flasche, Hausaufgaben, Turnbeutel, Mäppchen, Jacke, Noten, Schlüssel, Schwimmsachen, Regenjacke, Gummistiefel, Mütze, Handschuhe, Sonnencreme, Buch, Bücherei, Instrument,
Malsachen, Taschentücher, Hefte, Geld, Fahrradhelm, Kuscheltier, Hausschuhe.

**The child** opens "Tasche" among the tools. The page says for which day it is ("Für morgen, Dienstag"). A tap marks what is in already, a second one takes that back. Up to 8 things
stand on one page, more on several pages that turn like the tools. The marks are only for the child: no report, no reminder, and with the bag of the next day they are gone.

**Parents** find everything under Eltern, "Tasche":

| Setting | Values, start in bold |
|---|---|
| Every thing | aus, immer, or any weekdays from Mo to So. **immer** for Brotdose, Flasche, Hausaufgaben, Mäppchen and Jacke, **aus** for all others |
| Eigenes | up to 14 letters, the page shows a label with the first one |
| Für morgen ab | 12:00 to 21:00, **17:00**: from then on the page shows the bag for tomorrow |
| An freien Tagen | **leer**, wie sonst |

* "immer" means every day with school. On a day without school (weekend, holidays, or a day that parents have changed) the bag is empty: the page says so and has a button "Tasche
  zeigen", which shows it for this day all the same. What is chosen for Sa or So is there on that day, for example the things for a sports club.
* A thing for Tuesday is not there on a Tuesday in the holidays.
* What is ticked in the evening is still ticked in the morning. The marks go at the hour of "Für morgen ab", before it was 14:00.

## 4. The button

The wish: "They want to be able to shut off the screen when pressing it shortly."

| Where | A short press |
|---|---|
| Clock | The light of the glass goes off. A tap on the clock opens the menu, as before |
| Clock at night, at school (with telephone), with the battery saver | As before: the way to the parents, SOS and the night light |
| All other pages | One page back, as before |

Parents can choose under Eltern, Mehr, "Zifferblatt", line "Kurzer Druck": **zurück** or "Bild aus". With "Bild aus" the light goes off from every page of the child too, and what was open waits
as always after the dark (`keeps()`). An alarm, a sip of water, a recording and the pages of the parents keep the old way. A held button is not changed: 2 seconds parents, 5 seconds SOS.

**For the hardware layer.** `os_off_now()` is 1 once. `stock/port.c` then calls `ui_light_off_now()` of the original software, 60 ms later: the original switches the light on for every key by
itself, one tick behind our own function, and that would take it back. The glass is dark after half a second. Seen in the emulator (`stock/emu/alltag.py`), not on the watch. Whoever cannot switch the light off does not ask, for example `linux/hw/main.c`: then the button leads to
the menu and one page back everywhere, whatever is set. The simulator page makes its glass dark, a touch or the button brings it back.

## Kept in flash

`Alltag` at the end of `Save` (`core/alltag.h`). The new mark of the block (`MAGIC`) means that settings of an older version are refused as a whole and everything starts fresh. If only
a part of it is damaged, only this part goes back to its start (`tag_ok()`, `wasser_ok()`, `tasche_ok()`), the other settings stay.

## Tests

`TEIL=11 ./build/test` runs only these, about 3 seconds. `LONG=1` in addition makes the random tapping ten times as long.

* What is now and next is compared with a second, simple calculation for every minute of eight days of all kinds.
* The ring never grows within an activity and is full right after a change.
* Midnight, clock set forward, back and by whole days, a changed kind of day, while the page is open.
* Catching a sliding page at any moment, no torn picture, nothing sent between two minutes.
* Water: every minute of a day for 20 settings, all pages that make it wait, the sleeping child, school, saver, dark glass, alarm at the same minute, a clock that is set.
  The tone is measured: 1.4 seconds, at most a sixth of the limit of the parents.
* Bag: every number of things from 1 to 30, every tile hits its own thing and is at least 55 points high, evening, midnight, weekday, holidays, own names, both settings, damage.
* Button: the clock by day, at night, at school, with the saver, both settings, every page of the child, held for two seconds.
* Every step of the editor, double taps, a full and an empty plan, old and new packets, restart.
* Ten kinds of damage to the block, an old block, random tapping over all pages with the block checked again and again.

Inside the original software, in the emulator, with an image that leaves out four games so that it fits: `alltag.py` 15 checks (short press, dark, light again, the sip of water that comes in
the dark), and the older ones `play`, `home`, `lamp`, `hang` and `night` with a tap instead of the button on the clock. `faces.py` was not run, it needs a copy of the storage chip.

## For the owner to confirm

Decided while building, all of it easy to change:

1. On days without school the bag is empty and has a button "Tasche zeigen".
2. A sip of water switches the light on at school too, without a tone.
3. No sip of water until the child has touched the watch on that day or has walked with it.
4. The marks in the bag go at 17:00 instead of 14:00.
5. A routine is "now" for 15 minutes.
6. The own plan of the parents is not asked about a new content packet, contacts are.
7. On the clock the short press switches the light off in every case. The setting is only for the other pages.

## Size

Measured with `tools/groessen.py`, inside the original software: 14.9 KB more than before. Of these the plan editor takes 4.1 KB (`MIT_PLANER`), the bag 2.7 KB (`MIT_TASCHE`, before 1.4), the
water 1.3 KB (`MIT_WASSER`), the pages of "Mein Tag" with all pictures the rest. The saved block grew by 3.1 KB to 23.3 KB. The room of today is 13.2 KB too small, see [SIZES.md](SIZES.md).
