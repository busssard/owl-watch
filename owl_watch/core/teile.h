/* Which parts are built in: 1 with, 0 without. Every part can be left out alone, from outside, without a change here:
 *     OWL_TEILE="-DMIT_HOEREN=0 -DMIT_FARBCODE=0" ./stock/build.sh        the same for linux/hw/build.sh
 * tools/groessen.py builds without each one and prints how many bytes it needs. What is missing is not shown anywhere, not even as a grey field.
 * The saved block and the hooks of owl.h stay the same, so settings survive a change of the parts.
 * Without a switch, always there: the clock, the PIN and the parents' menu, sleep mode, "Mein Tag", calendar, timer, light, battery sign. */
#ifndef TEILE_H
#define TEILE_H

/* essential for the owner. The switches are only here to measure them */
#ifndef MIT_TELEFON
#define MIT_TELEFON 1      /* calls, people, SOS */
#endif
#ifndef MIT_WECKER
#define MIT_WECKER 1       /* alarms. The timer rings without them too */
#endif

/* school and day */
#ifndef MIT_SCHULE
#define MIT_SCHULE 1       /* school mode */
#endif
#ifndef MIT_EINTRAEGE
#define MIT_EINTRAEGE 1    /* the child makes entries on the watch. Those from inhalt.txt are always shown */
#endif
#ifndef MIT_ROUTINEN
#define MIT_ROUTINEN 1
#endif
#ifndef MIT_PLANER
#define MIT_PLANER 1       /* the parents change the plan of the day on the watch */
#endif
#ifndef MIT_WASSER
#define MIT_WASSER 1       /* the sips of water */
#endif
#ifndef MIT_NAME
#define MIT_NAME 1         /* name of the watch */
#endif
#ifndef MIT_TASCHE
#define MIT_TASCHE 1       /* the school bag */
#endif

/* learning and games */
#ifndef MIT_LERNEN
#define MIT_LERNEN 1       /* clock, numbers, words, knowledge, and the puzzles */
#endif
#ifndef MIT_KNOBELN
#define MIT_KNOBELN 1      /* only the puzzles */
#endif
#ifndef MIT_FARBCODE
#define MIT_FARBCODE 1
#endif
#ifndef MIT_WUERFEL
#define MIT_WUERFEL 1
#endif

#ifndef MIT_MUEHLE
#define MIT_MUEHLE 1       /* nine men's morris */
#endif
#ifndef MIT_VIER
#define MIT_VIER 1         /* four in a row */
#endif
#ifndef MIT_CODEWORT
#define MIT_CODEWORT 1     /* secret maps for a game on the table */
#endif

/* camera, sound, pictures */
#ifndef MIT_KAMERA
#define MIT_KAMERA 1
#endif
#ifndef MIT_KAMERA2
#define MIT_KAMERA2 1      /* the one that looks at the child */
#endif
#ifndef MIT_HOEREN
#define MIT_HOEREN 1       /* audiobooks and music */
#endif
#ifndef MIT_MEMO
#define MIT_MEMO 1         /* voice memos */
#endif
#ifndef MIT_GESICHTER
#define MIT_GESICHTER 1    /* the nine clock faces beside the first one, and choosing one */
#endif
#ifndef MIT_BILDER
#define MIT_BILDER 1       /* clock faces from the pictures on the storage of the watch */
#endif
#ifndef MIT_MALEN
#define MIT_MALEN 1        /* the painted clock face */
#endif

/* tools */
#ifndef MIT_NOTIZEN
#define MIT_NOTIZEN 1
#endif
#ifndef MIT_RECHNER
#define MIT_RECHNER 1
#endif
#ifndef MIT_STOPPUHR
#define MIT_STOPPUHR 1
#endif
#ifndef MIT_SCHRITTE
#define MIT_SCHRITTE 1
#endif
#ifndef MIT_SPAREN
#define MIT_SPAREN 1       /* battery saver */
#endif
#ifndef MIT_FOKUS
#define MIT_FOKUS 1        /* the watch rests for 10 minutes to 3 hours */
#endif

/* sound tools. The first of the last three also brings core/klang.h, which makes every sound, the bell of the alarm too */
#ifndef MIT_WAAGE
#define MIT_WAAGE 1        /* spirit level */
#endif
#ifndef MIT_METRONOM
#define MIT_METRONOM 1
#endif
#ifndef MIT_KLAVIER
#define MIT_KLAVIER 1      /* keyboard with five sounds and the own voice */
#endif
#ifndef MIT_ATMEN
#define MIT_ATMEN 1        /* breathing, also in the evening */
#endif

#ifndef MIT_ZEITEN
#define MIT_ZEITEN 1       /* the parents see how long what was used, today and in seven days */
#endif

/* the pages stick to the finger and slide. Needs two or three pictures in memory (SHEETS in owl.h) and a hardware layer that asks os_shift(). Without it a push
 * up or down turns the page at once, and one picture is enough */
#ifndef MIT_SCHIEBEN
#define MIT_SCHIEBEN 1     /* pages slide with the finger */
#endif

/* what needs another part goes with it */
#if !MIT_LERNEN
#undef MIT_KNOBELN
#define MIT_KNOBELN 0
#endif
#if !MIT_KAMERA
#undef MIT_KAMERA2
#define MIT_KAMERA2 0
#endif
#if !MIT_GESICHTER
#undef MIT_MALEN
#define MIT_MALEN 0
#undef MIT_BILDER
#define MIT_BILDER 0
#endif
#define MIT_BRETT (MIT_MUEHLE || MIT_VIER)            /* they share their pages and the minutes of the day */
#define MIT_SPIELE (MIT_BRETT || MIT_CODEWORT)
#define MIT_KLANG (MIT_METRONOM || MIT_KLAVIER || MIT_ATMEN)      /* they need the sound of klang.h */
#define MIT_GERAETE (MIT_WAAGE || MIT_KLANG)
#define MIT_TASTATUR (MIT_EINTRAEGE || MIT_NAME || MIT_TELEFON || MIT_PLANER)      /* the page for typing */
#endif
