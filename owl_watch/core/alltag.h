/* What the parents set for every day: the plan of the day, the sips of water, and the school bag. Only the types for Save and the numbers of the pages, owl.c includes it in front of Save.
 * The code is in tag.h, wasser.h and tasche.h */
#ifndef ALLTAG_H
#define ALLTAG_H
#define NPLAN 96                                         /* 24 lines for each of the four kinds of days, as many as tools/inhalt.py lets through */
typedef struct { uint16_t min, days; uint8_t pic, name[27]; } Planz;      /* a line of the plan. days: bits 0 to 3 kinds of days, 8 to 14 only on these weekdays. pic: 0 by the name, otherwise picture + 1. name: one byte a letter, empty: free place */
#define NFERTIG 24                                       /* things for the bag, and own ones */
#define NEIGEN  6
#define NSACHE  (NFERTIG + NEIGEN)
typedef struct {
	Planz   plan[NPLAN];
	uint8_t plan_own, hint, rout_for, kurz;              /* plan_own: this plan counts and not the one of the packet. hint: so many minutes before the next thing the clock page shows it, 0 never. rout_for: a routine is "now" for so many minutes. kurz: a short press of the button, 0 one page back, 1 the glass goes dark */
	uint8_t every, w_from, w_to, w_tone;                 /* water: every so many half hours, 0 never, between two times in half hours. w_tone 1: with a soft tone */
	uint32_t t_packed;                                   /* bag: a bit for each thing that is in */
	uint16_t t_day;                                      /* for this day */
	uint8_t t_ab, t_frei, t_tage[NSACHE], t_eigen[NEIGEN][14];      /* t_ab: from this hour on the bag of tomorrow. t_frei: 1 also on days without school. t_tage: tasche.h */
} Alltag;
/* the pages, between ELTERN and the contacts. All but the last belong to the parents */
enum { A_TAG = 110, A_LISTE, A_ZEILE, A_WOERTER, A_BILDER, A_WORT, A_TRINK, A_TASCHE, A_DING, WASSER };
#define IS_ALLTAG(s) ((s) >= A_TAG && (s) <= WASSER)
#define FOR_ALLTAG(s) ((s) >= A_TAG && (s) < WASSER)     /* behind the PIN */
#endif
