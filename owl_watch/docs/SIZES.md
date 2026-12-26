# Size of every part in the program inside the original software

Made with `python3 tools/groessen.py` on 26 Dec 2026, version 1.0, gcc 10.3.1. Bytes that the program gets smaller without this part. What two parts share is not counted for
either, so the numbers do not add up. The four tools with sound share `core/klang.h`.

Everything fits, with room left. The one part that is switched off is `SCHIEBEN` (pages that slide with the finger), for another reason, see the head of `stock/build.sh`.

```
as stock/build.sh makes it: 210552 of 255124 bytes, 43.5 KB left
  15252 TELEFON    calls, people, SOS
  11000 LERNEN     clock, numbers, words, knowledge, and the puzzles
  10300 HOEREN     audiobooks and music
   9748 FARBCODE   
   8032 GESICHTER  the nine clock faces beside the first one, and choosing one
   6096 MUEHLE     nine men's morris
   5452 VIER       four in a row
   4296 WUERFEL    
   4164 PLANER     the parents change the plan of the day on the watch
   3672 KLAVIER    keyboard with five sounds and the own voice
   3332 KNOBELN    only the puzzles
   3280 CODEWORT   secret maps for a game on the table
   3188 ATMEN      breathing, also in the evening
   2996 WAAGE      spirit level
   2768 TASCHE     the school bag
   2612 FOKUS      the watch rests for 10 minutes to 3 hours
   2392 SPAREN     battery saver
   2240 BILDER     clock faces from the pictures on the storage of the watch
   2240 ZEITEN     the parents see how long what was used, today and in seven days
   2228 METRONOM   
   2204 KAMERA     
   1848 ROUTINEN   
   1808 MEMO       voice memos
   1448 MALEN      the painted clock face
   1368 SCHULE     school mode
   1360 EINTRAEGE  the child makes entries on the watch. Those from inhalt.txt are always shown
   1344 NOTIZEN    
   1336 WASSER     the sips of water
   1040 RECHNER    
   1020 WECKER     alarms. The timer rings without them too
    652 SCHRITTE   
    640 SCHIEBEN   pages slide with the finger  (not in here now)
    372 STOPPUHR   
    216 KAMERA2    the one that looks at the child
     20 NAME       name of the watch
 127772 all of these together, then 82780 are left
```

The first line counts both rooms of the program ([room.md](../stock/notes/room.md)). It is the state of this repository: the code that connects the telephone needs a private list
([README](../../README.md#not-in-this-repository)) and is not counted. `TELEFON` is the part of the core, pages and rules. Without it, as [INSTALL.md](../../INSTALL.md) builds it,
the program has 195300 bytes, the same number as the output of `stock/build.sh`. Our own version (`linux/hw/`) has no such limit and contains everything.
