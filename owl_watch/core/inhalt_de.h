/* Texts that belong to the program. Everything that changes over the years (questions, words, countries, plan of the day,
 * holidays, ideas for a break) is in inhalt.txt and reaches the watch as a packet of its own, made by tools/inhalt.py. */
static const char *const ART[] = {"der", "die", "das"};
typedef struct { uint32_t lv, frage, ja, nein1, nein2, mehr; } Frage;      /* texts are places in the packet, T() makes a string */
typedef struct { uint32_t lv, art, pic, de, en, fr; } Wort;
typedef struct { uint32_t lv, art, a, b, c, name, stadt; } Land;           /* art: 0 quer, 1 hoch, 2 zwei Streifen, 3 Kreis, 4 Schweizer Kreuz, 5 nordisches Kreuz */
typedef struct { uint32_t h, m, days, name; } Plan;                        /* days: 1 Schultage, 2 Wochenende, 3 immer */
typedef struct { uint32_t d, m, name; } Fest;
typedef struct { uint32_t always, name, number; } Kontakt;
typedef struct { uint32_t name, number; } Freund;
