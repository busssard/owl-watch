/* Owl Watch 2: eine Lernuhr, die von selbst aufhört.
 *
 * Rules built into the code, not into good intentions:
 *   1. Every round has a fixed number of tasks and then ends.
 *   2. After a round learning rests. The parent sets how long.
 *   3. There is a limit of rounds per day, and a limit of minutes per day for the camera.
 *   4. No points, no streaks, no surprises. Sounds only when the child starts something that makes sound,
 *      never to call for attention. Exceptions are alarm, timer and calls, one soft bell when the focus is over, and one
 *      soft tone for a sip of water, which parents can switch off.
 *   5. A wrong answer opens an explanation, not a penalty.
 *   6. In sleep mode, in school mode and in the focus the screen is a clock. Only the alarm, a dim night light and the parent PIN work.
 *   7. No radio code at all: nothing can be installed or sent.
 *   9. Parents and SOS can be reached always, the family shares a time per day, friends have a time of their own. Unknown numbers never get through.
 *   8. Steps are a plain number. No goals, no badges, no comparing.
 */
#include "owl.h"
#include "version.h"
#include "teile.h"
#include "inhalt_de.h"

/* ---------- the content packet ---------- */
static const uint8_t *ct; static int ct_new;            /* ct_new: a packet has come, perhaps to the same place in memory */
#define CW ((const uint32_t *)(const void *)ct)
#define T(x) ((const char *)ct + (x))
#define PART(type, i) ((const type *)(const void *)(ct + CW[5 + 2 * (i)]))
#define FRAGE PART(Frage, 0)
#define WORT  PART(Wort, 1)
#define LAND  PART(Land, 2)
#define PLAN  PART(Plan, 3)
#define FEST  PART(Fest, 4)
#define PAUSE PART(uint32_t, 5)
#define PEOPL PART(Kontakt, 6)
#define N_PEOPLE ((int)CW[16])
#define N_FRAGE ((int)CW[4])
#define N_WORT  ((int)CW[6])
#define N_LAND  ((int)CW[8])
#define N_PLAN  ((int)CW[10])
#define N_FEST  ((int)CW[12])
#define N_PAUSE ((int)CW[14])
int os_content(const void *data, uint32_t room)          /* 1 if the packet is whole, otherwise the old content stays */
{
	static const uint8_t len[] = {6, 6, 7, 4, 3, 1, 3, 4, 3, 4, 2};
	const uint8_t *d = data; const uint32_t *w = data; uint32_t a = 1, b = 0, i, n, parts;
	if (room < 76 || w[0] != 0x434C574Fu || w[1] < 76 || w[1] > room || w[1] & 3) return 0;
	for (i = 12, n = w[1]; i < n; i++) { a = (a + d[i]) % 65521; b = (b + a) % 65521; }
	if ((b << 16 | a) != w[2] || d[n - 1]) return 0;
	if (w[16] > 8 || w[5] < 72 || w[5] > n) return 0;
	parts = (w[5] - 16) / 8; if (parts > 11) parts = 11;    /* the first part begins behind the list of parts. Older packets have seven */
	for (i = 0; i < parts; i++) if ((!w[4 + 2 * i] && i < 6) || w[4 + 2 * i] > 5000 || w[5 + 2 * i] & 3 || w[5 + 2 * i] + w[4 + 2 * i] * len[i] * 4 > n) return 0;
	ct = d; ct_new = 1; return 1;
}

#define COUNT(a) ((int)(sizeof(a) / sizeof *(a)))
/* The pages. These here are 0 to 35, the parts of the program have their own numbers: 40 fokus.h, 50 seiten.h, 55 spiele.h, 60 akku.h, 70 hoeren.h, 80 to 99 termine.h (up to T_ROUTE
 * for the parents), 100 klang.h and geraete.h, 110 to 119 alltag.h, 120 kontakte.h. No number twice: this file compares them */
enum { HOME, MENU, LEARN, TOOLS, TASK, DONE, WAIT, DAY, CAM, GALLERY, ALARMS, ALARMSET, RING, CALC, CAL, LIGHT, OPTS, PIN, SETUP, REPORT, SETTIME, TIMER, STOPW, STEPS, PACK, NOTE, MEMO, NLIGHT, PEOPLE, CALL, SOS, FACE, PAINT, DICE, CODE, BRIGHT };
enum { CLOCK, NUMBERS, WORDS, KNOW, PUZZLE, APPS };
enum { Q_CLOCK, Q_ADD, Q_SUB, Q_MUL, Q_LETTER, Q_ARTICLE, Q_ENGLISH, Q_FRENCH, Q_FACT, Q_FLAG, Q_CITY, Q_SERIES, Q_PATTERN, Q_ODD, Q_PAIR };

/* ---------- colours ---------- */
#define INK    RGB(0x1B1A3A)
#define WHITE  RGB(0xFFFFFF)
#define PAPER  RGB(0xFFF6E3)
#define BLUE   RGB(0x2C66D9)
#define CORAL  RGB(0xE5533D)
#define YELLOW RGB(0xFFC22E)
#define GREEN  RGB(0x1F8A5B)
#define VIOLET RGB(0x6B4FC4)
#define MIST   RGB(0xD9DCEB)
#define SLATE  RGB(0x6A6E8C)
#define NIGHT  RGB(0x14153A)
#define PANEL  RGB(0x35365E)
#define SKY    RGB(0x8CC8F2)
static const uint32_t PALETTE[] = {0xFFFFFF, 0x1B1A3A, 0xE5533D, 0xFFC22E, 0x1F8A5B, 0x2C66D9, 0x6B4FC4, 0xF7A8C4};
#include "spiele.h"
#include "geraete.h"                                     /* only the type for Save, the rest comes in front of the settings */
#define GERAET_NR 13                                     /* numbers of the four in KACHEL */
#define IN_GAME (MIT_SPIELE && screen >= MUEHLE && screen <= WORTE)

#include "farbcode.h"
#include "alltag.h"

/* ---------- everything that is kept in flash ---------- */
typedef struct { uint8_t h, m, mode; } Alarm;            /* mode: 0 off, 1 school days, 2 every day */
typedef struct { uint8_t seed, t, secs, used; } Shot;   /* secs 0 is a photo, otherwise a film */
#define NSHOT 12
typedef struct { uint8_t used, secs, slot, h, m, d, mo; } Memo;
#define NMEMO 10
#define MEMO_MAX 30
#define NW 120                                            /* a note: 120 x 142 points, 4 colours, fills the whole glass as the painted clock face does */
#define NH (GLASS_H / 2)
#define NNOTE 3
#define FP 120                                            /* the painted clock face: 120 x 142 points, 8 colours, fills the whole glass */
#define FPH (GLASS_H / 2)
#define FACES 12                                         /* ten built in, then the painted one and the photo */
typedef struct { uint16_t day; uint8_t what, h, m, week, wort[14]; } Termin;     /* an entry of the calendar. what: 0 free, otherwise picture + 1. h 24: all day. More in termine.h */
typedef struct { uint16_t id, min; uint8_t freq, phase; } Rout;                   /* a routine that the parents have changed */
typedef struct { uint8_t name[12], immer; char num[17]; } Kon;                    /* somebody to call: one byte for each letter, +49151... or empty. immer: at any time, and called by SOS */
#define NFAM 8                                           /* places for the family, behind them those for friends */
#define NKON (NFAM + 5)
#define NTERM 48
#define USES 42                                          /* 32 tools and ten more, see zeiten.h */
#define NROUT 24
#define NFLIP 8
typedef struct {
	uint32_t magic;
	uint8_t  tasks_i, rounds_i, rest_i, max_i, times, cam_i;
	uint8_t  sleep, from, to;                            /* sleep: 0 off, 1 by the clock, 2 now until morning */
	uint8_t  bright, loud;
	uint8_t  pin[4];
	uint8_t  level[APPS], run[APPS];
	Alarm    al[3];
	uint16_t day;
	uint8_t  rounds, pos;
	uint16_t tried[APPS], right[APPS], cam_used, kpos;
	uint32_t rest_until, sleep_until;
	Shot     shot[NSHOT];
	uint8_t  memo_on, steps_on;
	uint16_t timer_s;                                    /* seconds, 5 to 3600 */
	Memo     memo[NMEMO];
	uint32_t steps, pin_until;
	uint8_t  grade, pin_bad, pin_today, call_i;
	uint16_t talk, face_day;
	uint8_t  face, painted, die, dice;
	uint8_t  akku, akku_from;                            /* see akku.h */
	uint8_t  fokus, spare;                               /* fokus.h. 0 in blocks that are older than it */
	Shot     face_shot;
	uint8_t  paint[FP * FPH / 2];
	uint8_t  note[NNOTE][NW * NH / 4];
	uint32_t tools, tools_ok; uint8_t wipes;              /* which tools the child sees, its check, and pages turned until now, see seiten.h */
	Termin   term[NTERM];
	Rout     rout[NROUT];
	uint16_t flip[NFLIP];                                /* days that the parents have changed: 0x8000 free of school, otherwise school */
	uint16_t seen;                                       /* the last day with a clock that was right */
	uint16_t s_from, s_to, s_off;                        /* school mode: minutes of the day, and the day for which it is ended */
	uint8_t  school, name[12];
	Code     code;                                       /* farbcode.h */
	uint8_t  siren, school_ring, code_free, code_try;    /* settings: the police car may be heard. Parents who call during school are heard. Farbcode does not count as a round. Number of tries, see TRIES */
	Games    games;                                      /* spiele.h */
	Geraete  g;                                          /* geraete.h */
	uint16_t use[7][USES], use_day[7]; uint8_t code_day[7][2];     /* zeiten.h: seconds for every tool, a row for each of seven days, the dates of the rows, and games of Farbcode: ended, cracked */
	Kon      kon[NKON];                                  /* kontakte.h. The numbers are only here and in the packet from the PC */
	uint32_t kon_sum;                                    /* the packet that has been answered */
	uint16_t ftalk, cc;                                  /* seconds with friends today. Country code for numbers that begin with 0 */
	uint8_t  fcall_i, kon_own;                           /* kon_own: something was changed on the watch */
	Alltag   at;                                         /* alltag.h, tag.h */
	uint8_t  bright_n, fokus_to[3];                      /* the last, stock/emu/night.py looks for it here. bright and bright_n: places of the two sliders for the light, day and night, see nacht.h */
} Save;
#define MAGIC 0x4F574C60u
static Save sv;

static const uint16_t LIMIT[] = {10, 20, 100, 1000};
static const uint8_t TASKS[] = {5, 8, 12}, ROUNDS[] = {1, 2, 3, 5}, REST[] = {15, 30, 60}, CAMMIN[] = {0, 5, 10, 20}, CALLMIN[] = {0, 15, 30, 60}, FRIENDMIN[] = {0, 5, 10, 15, 20, 30, 60}, TRIES[] = {10, 15, 20};

/* ---------- running state ---------- */
static uint32_t now, ms, home_since, feedback_at, active_at, ring_at, film_at, frame_at, new_time;
static int screen, dirty, home_down, home_used, tx, ty, tdown, is_dark, kept;   /* kept: the page that the dark glass has closed. Opening it again goes on where it was */
static int yy, mo, dd, hh, mi, wd;                       /* wd: 0 is Monday, mo: 0 is January */
static int app, kind, picked, answer, opt[3], qa, qb, qhole;
static int setpage, pinmode, npin, pinbad, edit, rung, has_camera;
static int filming, film_mode, view, playing;
static int cy, cm, cd;                                   /* calendar page and chosen day */
static int32_t acc, cur, rem_; static int op, fresh, calc_err, show_rem;
static int st[5];                                        /* clock setting: hour, minute, day, month, year */
static uint8_t pinbuf[4];
static uint32_t timer_end, timer_len, sw_from, sw_sum, step_last, voice_at, shown_s;
static int st_sel, st_free, pin_to, drawn, hold_n, hold_used, fgx, fgy, ring_quiet; static uint32_t hold_at;      /* drawn: the page that has drawn its last change by itself */
static int timer_on, sw_on, has_steps, step_known, has_voice, has_tape, memo_bad, voice, mview, battery, charging, ring_kind;  /* voice: 0 quiet, 1 recording, 2 playing */
static int qs[6], qrule;                                  /* puzzle: what is shown, and why */
static int phone_there, call, who, sos, ring_late;           /* call: 0 none, 1 dialling, 2 talking, 3 it rings. sos: counts the attempts, 0 is no emergency */
static uint32_t call_at;
#define has_phone (MIT_TELEFON && phone_there)
#define NDICE 5
static int thrown[NDICE], dice_sum, has_throw;                          /* 0 nothing thrown, 1 the dice fly, 3 they roll to their place, 2 they lie still */
static int dpx[NDICE], dpy[NDICE], dvx[NDICE], dvy[NDICE], dang[NDICE], dspin[NDICE], dface[NDICE], dsize[NDICE], push_x, push_y, mlast[3], mhave, moved, dbox[NDICE + 1][4], nbox;
static uint32_t kick_at, step_at, motion_at, hard_from, hard_at;
static uint32_t restarts, restarts_since;                /* os_restarts(). Not in Save, the hardware layer keeps it */
static int fview, pcol, pthick, pdraw, ptools, psure, home_bg, home_fg;
#define PARTS 8
static int part[PARTS][4], parts, sent[PARTS][4], sents, whole, cam_side;     /* the parts of the picture that have changed (x, y, x and y behind the end), and those handed out. whole: this page fills the glass by itself */
static int note_page, note_col, nx, ny, ndraw, nthick, ntools, nsure;
static uint32_t rnd_s = 2463534242u;
#if MIT_GERAETE
#include "klang.h"
#endif

static uint32_t rnd(uint32_t n) { rnd_s ^= rnd_s << 13; rnd_s ^= rnd_s >> 17; rnd_s ^= rnd_s << 5; return rnd_s % n; }

/* ---------- small text helpers ---------- */
static char *put(char *p, const char *s) { while (*s) *p++ = *s++; *p = 0; return p; }
static int area(const int *a) { return (a[2] - a[0]) * (a[3] - a[1]); }
static void changed(int x, int y, int w, int h)          /* only what has changed goes to the screen. Two parts become one if that is not more to send */
{
	int a[4] = {x < 0 ? 0 : x, y < -TOP ? -TOP : y, x + w > W ? W : x + w, y + h > H + TOP ? H + TOP : y + h}, u[4], i, k;
	if (a[0] >= a[2] || a[1] >= a[3]) return;
	for (i = 0; i < parts; i++) {
		int *b = part[i];
		for (k = 0; k < 2; k++) { u[k] = a[k] < b[k] ? a[k] : b[k]; u[k + 2] = a[k + 2] > b[k + 2] ? a[k + 2] : b[k + 2]; }
		if (area(u) > area(a) + area(b) + 100 && parts < PARTS) continue;
		parts--; for (k = 0; k < 4; k++) { a[k] = u[k]; b[k] = part[parts][k]; }
		i = -1;                                          /* the bigger part may touch others now */
	}
	for (k = 0; k < 4; k++) part[parts][k] = a[k];
	parts++;
}
static int slen(const char *s) { int n = 0; while (s[n]) n++; return n; }
static char *num(char *p, int v)
{
	char t[12]; int n = 0; uint32_t u = v < 0 ? 0u - (uint32_t)v : (uint32_t)v;
	if (v < 0) p = put(p, "\u2212");
	do { t[n++] = (char)('0' + u % 10); u /= 10; } while (u);
	while (n) *p++ = t[--n];
	*p = 0; return p;
}
static char *hm(char *p, int h, int m) { p = num(p, h); *p++ = ':'; *p++ = (char)('0' + m / 10); *p++ = (char)('0' + m % 10); *p = 0; return p; }
static const Font *fit(const char *s, int w) { return text_w(s, &F26) <= w ? &F26 : text_w(s, &F18) <= w ? &F18 : &F14; }

/* ---------- calendar ---------- */
static const char *const DAYL[] = {"Montag", "Dienstag", "Mittwoch", "Donnerstag", "Freitag", "Samstag", "Sonntag"};
static const char *const DAYN[] = {"Mo", "Di", "Mi", "Do", "Fr", "Sa", "So"};
static const char *const MON[] = {"Jan", "Feb", "März", "Apr", "Mai", "Juni", "Juli", "Aug", "Sep", "Okt", "Nov", "Dez"};
static const char *const MONTH[] = {"Januar", "Februar", "März", "April", "Mai", "Juni", "Juli", "August", "September", "Oktober", "November", "Dezember"};
static int leap(int y) { return y % 4 == 0 && (y % 100 || y % 400 == 0); }
static int mdays(int y, int m) { static const uint8_t ml[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31}; return ml[m] + (m == 1 && leap(y)); }
static uint32_t daynum(int y, int m, int d) { uint32_t n = 0; int i; for (i = 2000; i < y; i++) n += 365u + (uint32_t)leap(i); for (i = 0; i < m; i++) n += (uint32_t)mdays(y, i); return n + (uint32_t)d - 1; }
static void datum(uint32_t n, int *y, int *m, int *d)     /* the date of a day since 2000 */
{
	for (*y = 2000; n >= 365u + (uint32_t)leap(*y); ++*y) n -= 365u + (uint32_t)leap(*y);
	for (*m = 0; n >= (uint32_t)mdays(*y, *m); ++*m) n -= (uint32_t)mdays(*y, *m);
	*d = (int)n + 1;
}
static void calendar(void)
{
	uint32_t d = now / 86400, s = now % 86400;
	hh = (int)(s / 3600); mi = (int)(s / 60 % 60);
	wd = (int)((d + 5) % 7);                             /* 1 Jan 2000 was a Saturday */
	datum(d, &yy, &mo, &dd);
}
#define YEAR0 2026                                       /* an earlier year means that the clock has stopped */
static int night_now(void);
static int clock_wrong(void) { return yy < YEAR0; }
static void by_itself(void) { if (dirty != 1 && !night_now()) drawn = screen; }      /* a tap has drawn what it changes, the page need not be drawn again. At night it must, see night_rest() */
static int fest_free;                                    /* fest() has found a day without school */
static const char *fest(int y, int m, int d)             /* fixed days, and those that follow Easter */
{
	int a = y % 19, b = y / 100, c = y % 100, k, l, o, i;
	int h = (19 * a + b - b / 4 - (b - (b + 8) / 25 + 1) / 3 + 15) % 30;
	l = (32 + 2 * (b % 4) + 2 * (c / 4) - h - c % 4) % 7; k = h + l - 7 * ((a + 11 * h + 22 * l) / 451) + 114;
	o = (int)daynum(y, m, d) - (int)daynum(y, k / 31 - 1, k % 31 + 1);
	fest_free = o == -2 || o == 0 || o == 1 || o == 39 || o == 49 || o == 50;
	if (fest_free) return o == -2 ? "Karfreitag" : o == 0 ? "Ostersonntag" : o == 1 ? "Ostermontag" : o == 39 ? "Himmelfahrt" : o == 49 ? "Pfingsten" : "Pfingstmontag";
	for (i = 0; i < N_FEST; i++) if ((int)(FEST[i].d & 255) == d && (int)FEST[i].m == m + 1) { fest_free = FEST[i].d > 255; return T(FEST[i].name); }
	return 0;
}

/* ---------- limits ---------- */
#include "fokus.h"                                       /* its numbers and focusing(), the pages come behind the contacts */
static int sleep_time(void)
{
	if (sv.sleep == 2) return now < sv.sleep_until;
	return sv.sleep == 1 && (sv.from > sv.to ? hh >= sv.from || hh < sv.to : hh >= sv.from && hh < sv.to);
}
static int asleep(void) { return sleep_time() || focusing(); }      /* the look and the rules of the night. The focus is a night of its own, by day too */
static int in_school(void), for_parents(int s);
static int locked(void) { return asleep() || in_school(); }     /* sleep, focus or school: only the clock, the parents and SOS */
static int night_now(void) { return asleep(); }
static int resting(void) { return now < sv.rest_until && sv.rest_until - now <= 3600u; }
static int rounds_gone(void) { return sv.rounds >= ROUNDS[sv.rounds_i]; }
static int day_full(void) { return rounds_gone() && sv.code.run != 1 && !sv.code_free; }      /* a game that has begun has already paid for its round, so it may be finished */
static int closed(void) { return resting() || day_full(); }
static int cam_left(void) { int l = CAMMIN[sv.cam_i] * 60 - sv.cam_used; return l > 0 ? l : 0; }
static void new_day(void)
{
	uint16_t d = (uint16_t)(now / 86400), p = (uint16_t)(d + (hh >= sv.at.t_ab)); int i;
	if (p != sv.at.t_day) { sv.at.t_day = p; sv.at.t_packed = 0; }      /* the bag of another day. Packed in the evening, it is still ticked in the morning */
	if (!clock_wrong()) sv.seen = d;
	if (d == sv.day) return;
	sv.day = d; sv.rounds = 0; sv.pos = 0; sv.rest_until = 0; sv.cam_used = 0; sv.steps = 0; sv.pin_today = 0; sv.talk = 0; sv.ftalk = 0;
	for (i = 0; i < APPS; i++) sv.tried[i] = sv.right[i] = 0;
	sv.games.used = 0;
	sv.code.run = 0;
}

static int saving(void);
#include "nacht.h"                                       /* the colours of the night and the light, the pages come in front of draw() */
#include "akku.h"

/* ---------- what is allowed now? ----------
 * The only place that knows sleep mode, school mode, focus and battery saver together. New pages ask here and do not look at them themselves.
 * Alarm, timer, calls to the parents and SOS never ask, they always work */
#define MAYBE __attribute__((unused)) static
enum { FREE, REST_NIGHT, REST_SCHOOL, REST_POWER, REST_FOKUS };
static int rests(void) { return saving() ? REST_POWER : in_school() ? REST_SCHOOL : focusing() ? REST_FOKUS : asleep() ? REST_NIGHT : FREE; }      /* why the watch rests, 0: it does not */
static int sound_ok(void) { return !rests(); }           /* sounds of tools and games. Listening to books: hear_why() in hoeren.h, the parents can allow it in the evening */
MAYBE int play_ok(void) { return !rests() && !closed(); }      /* games count like learning: with rounds and breaks */

/* ---------- tasks ---------- */
static void fill_options(int right, const int *cand, int n)
{
	int k = 0, i, c;
	answer = (int)rnd(3);
	for (i = 0; i < 3; i++) opt[i] = -1;
	opt[answer] = right;
	for (i = 0; i < 3; i++) {
		if (i == answer) continue;
		for (;;) {
			c = k < n ? cand[k++] : right + 3 + (int)rnd(9);
			if (c >= 0 && c != opt[0] && c != opt[1] && c != opt[2]) break;
		}
		opt[i] = c;
	}
}


/* A shape is one number: form 0 to 3, colour 0 to 3 times 4, big 16.
 * Every puzzle must have exactly one right answer. sim/test.c checks that by counting, not by trusting this code. */
#define SH(f, c, s) ((f) | (c) << 2 | (s) << 4)
static int other(int n, int a) { return (a + 1 + (int)rnd((uint32_t)n - 1)) % n; }
static void new_puzzle(int lv)
{
	int i, cand[6], e = lv + (sv.grade > 2) - (sv.grade < 2), f = (int)rnd(4), c = (int)rnd(4), f2 = other(4, f), c2 = other(4, c);
	if (e < 0) e = 0;
	if (e > 3) e = 3;
	kind = Q_SERIES + (int)rnd(e ? 4 : 3);
	if (kind == Q_SERIES) {
		int d, a;
		qrule = e < 2 ? 0 : e == 2 ? (int)rnd(3) : 1 + (int)rnd(3);
		if (qrule == 0) { d = e == 0 ? 1 + (int)rnd(2) : e == 1 ? "\2\3\5\12"[rnd(4)] : 4 + (int)rnd(6); a = (int)rnd(e ? 12 : 6); if (e == 0 && d == 2) a &= ~1; for (i = 0; i < 5; i++) qs[i] = a + i * d; }
		else if (qrule == 1) { d = 2 + (int)rnd(e == 2 ? 4 : 8); a = 4 * d + (int)rnd(20); for (i = 0; i < 5; i++) qs[i] = a - i * d; }
		else if (qrule == 2) { a = 1 + (int)rnd(5); for (i = 0; i < 5; i++) qs[i] = a << i; d = qs[4] / 4; }
		else { a = (int)rnd(6); d = 1; for (i = 0; i < 5; i++) qs[i] = i ? qs[i - 1] + i : a; }
		cand[0] = qs[4] + 1; cand[1] = qs[4] - d > 0 && qs[4] - d != qs[3] ? qs[4] - d : qs[4] + d + 1; cand[2] = qs[4] + 2; cand[3] = qs[4] + 3;
		if (rnd(2) && qs[4] > 1 && qs[4] - 1 != qs[3]) cand[0] = qs[4] - 1;
		fill_options(qs[4], cand, 4);
	} else if (kind == Q_PATTERN) {
		static const uint8_t P[] = {0x10, 0x21, 0x31, 0x32, 0x33};        /* how often it repeats, which kind */
		int f3 = other(4, f), c3 = other(4, c), t = P[e == 0 ? 0 : e == 1 ? 1 + rnd(3) : 2 + rnd(3)], x, y, z;
		while (f3 == f2) f3 = other(4, f);
		while (c3 == c2) c3 = other(4, c);
		x = SH(f, c, 1); y = SH(f2, e ? c2 : c, 1); z = SH(f3, c3, 1); if (!e && rnd(2)) y = SH(f, c2, 1);
		for (i = 0; i < 6; i++) qs[i] = t == 0x10 ? i % 2 ? y : x : t == 0x21 ? i % 3 == 2 ? y : x : t == 0x31 ? i % 3 ? y : x : t == 0x32 ? i % 3 == 0 ? x : i % 3 == 1 ? y : z
		                             : SH(i % 2 ? f2 : f, i % 3 == 0 ? c : i % 3 == 1 ? c2 : c3, 1);
		qrule = t == 0x33;
		cand[0] = qs[5] == x ? y : x; cand[1] = qs[4] != qs[5] ? qs[4] : z; cand[2] = SH(f2, c3, 1); cand[3] = SH(f3, c, 1); cand[4] = SH(f3, c2, 1); cand[5] = z;
		fill_options(qs[5], cand, 6);
	} else if (kind == Q_ODD) {
		int k = (int)rnd(3), c3 = other(4, c), f3 = other(4, f), n = 0;
		while (c3 == c2) c3 = other(4, c);
		while (f3 == f2) f3 = other(4, f);
		answer = k; qrule = (int)rnd(e ? 2 : 3);          /* 0 form, 1 colour, 2 size */
		for (i = 0; i < 3; i++) {
			int o = i == k, m = o ? 2 : n++;
			opt[i] = i;
			if (!e) qs[i] = SH(qrule == 0 && o ? f2 : f, qrule == 1 && o ? c2 : c, qrule == 2 ? o ? 0 : 1 : 1);
			else if (qrule == 0) qs[i] = SH(o ? f2 : f, m == 0 ? c : m == 1 ? c2 : c3, 1);        /* all colours differ, only the form counts */
			else qs[i] = SH(m == 0 ? f : m == 1 ? f2 : f3, o ? c2 : c, 1);
		}
	} else {                                             /* first pair shows the change, the second needs the same */
		int b, d; qrule = e < 3 ? (int)rnd(3) : 3;
		qs[0] = SH(f, c, qrule == 2 || qrule == 3 ? 0 : 1);
		b = qrule == 0 ? SH(f2, c, 1) : qrule == 1 ? SH(f, c2, 1) : qrule == 2 ? SH(f, c, 1) : SH(f, c2, 1);
		qs[1] = b; d = other(4, c); while (qrule == 3 && d == c2) d = other(4, c);
		if (qrule == 0) { qs[2] = SH(f, d, 1); qs[3] = SH(f2, d, 1); }
		else if (qrule == 1) { qs[2] = SH(f2, c, 1); qs[3] = SH(f2, c2, 1); }
		else if (qrule == 2) { qs[2] = SH(f2, d, 0); qs[3] = SH(f2, d, 1); }
		else { qs[2] = SH(f2, c, 0); qs[3] = SH(f2, c2, 1); }
		cand[0] = qs[2]; cand[1] = qs[1]; cand[2] = qs[3] ^ 16; cand[3] = SH(other(4, f2), qs[3] >> 2 & 3, 1); cand[4] = qs[0]; cand[5] = SH(qs[3] & 3, other(4, qs[3] >> 2 & 3), 1);
		if (rnd(2)) cand[0] = cand[2];
		fill_options(qs[3], cand, 6);
	}
}

static void new_task(void)
{
	if (!MIT_LERNEN) return;
	int cand[6], lv = sv.level[app], r, i;
	picked = -1; feedback_at = 0;
	if (app == CLOCK) {
		static const uint8_t step[] = {60, 30, 15, 5};
		int s = step[lv], h = 1 + (int)rnd(12), m = (int)rnd((uint32_t)(60 / s)) * s;
		if (h * 60 + m == qa * 60 + qb) h = h % 12 + 1;
		kind = Q_CLOCK; qa = h; qb = m; r = h * 60 + m;
		cand[0] = (h % 12 + 1) * 60 + m;                                /* next hour, same minutes */
		cand[1] = lv ? h * 60 + (m + 30) % 60 : ((h + 4) % 12 + 1) * 60;/* right hour, wrong minutes */
		cand[2] = ((h + 10) % 12 + 1) * 60 + m;
		if (lv > 1 && rnd(2)) cand[0] = (m / 5 ? m / 5 : 12) * 60 + (h % 12) * 5;   /* hands swapped */
		fill_options(r, cand, 3);
	} else if (app == NUMBERS) {
		int max = LIMIT[sv.max_i], top = lv == 0 ? 10 : lv == 1 ? 20 : lv == 2 ? 50 : max > 100 ? 1000 : 100, oa = qa, ob = qb, d;
		if (top > max) top = max;
		do {
			kind = sv.times && lv && rnd(3) == 0 ? Q_MUL : rnd(2) ? Q_SUB : Q_ADD;
			if (kind == Q_MUL) { qa = 2 + (int)rnd(lv > 1 ? 9 : 4); qb = 2 + (int)rnd(9); }
			else { int sum = 3 + (int)rnd((uint32_t)top - 2); qb = 1 + (int)rnd((uint32_t)sum - 1); qa = kind == Q_SUB ? sum : sum - qb; }
		} while (qa == oa && qb == ob);
		r = kind == Q_MUL ? qa * qb : kind == Q_SUB ? qa - qb : qa + qb;
		d = rnd(2) ? 1 : -1;
		cand[0] = r + d; cand[1] = kind == Q_MUL ? r + d * qa : r > 20 ? r - d * 10 : r - d; cand[2] = r + 2; cand[3] = r + 3;
		fill_options(r, cand, 4);
	} else if (app == WORDS) {
		static const char LET[] = "SMHTFBARNDLPKGW"; int oq = qa;
		do qa = (int)rnd((uint32_t)N_WORT); while (qa == oq || (int)WORT[qa].lv > sv.grade);
		i = (int)rnd(lv == 0 ? 2 : lv == 1 ? 3 : lv == 2 ? 4 : 6);
		kind = i == 0 ? Q_LETTER : i == 1 ? Q_ARTICLE : lv < 2 ? Q_LETTER : i == 2 || i == 4 ? Q_ENGLISH : lv < 3 ? Q_LETTER : Q_FRENCH;
		if (kind == Q_LETTER && WORT[qa].pic > 10) kind = lv > 1 ? Q_ENGLISH : Q_ARTICLE;     /* without a picture nobody can know the word */
		if (kind == Q_ARTICLE) { answer = (int)WORT[qa].art; for (i = 0; i < 3; i++) opt[i] = i; return; }
		if (kind == Q_LETTER) {
			int l = 0; while (T(WORT[qa].de)[l]) l++;
			qhole = lv ? (int)rnd((uint32_t)l) : 0; r = T(WORT[qa].de)[qhole];
			for (i = 0; i < 6; i++) cand[i] = qhole ? LET[rnd(15)] + 32 : LET[rnd(15)];
			for (i = 0; i < 2 && qhole; i++) cand[i] = "eioua"[rnd(5)];
			fill_options(r, cand, 6); return;
		}
		cand[0] = (qa + 1 + (int)rnd((uint32_t)N_WORT - 1)) % N_WORT;
		do cand[1] = (int)rnd((uint32_t)N_WORT); while (cand[1] == qa || cand[1] == cand[0]);
		fill_options(qa, cand, 2);
	} else if (MIT_KNOBELN && app == PUZZLE) new_puzzle(lv);
	else {                                                      /* every question comes once before any comes twice */
		int nf = N_FRAGE, nl = N_LAND, n = nf + 2 * nl, step = n % 29 ? 29 : 31, q, l;
		do {
			q = sv.kpos % n * step % n; sv.kpos = (uint16_t)((sv.kpos + 1) % n);
			kind = q < nf ? Q_FACT : q < nf + nl ? Q_FLAG : Q_CITY; qa = q < nf ? q : (q - nf) % nl;
			l = (int)(kind == Q_FACT ? FRAGE[qa].lv : LAND[qa].lv);
		} while (l > sv.grade);
		if (kind == Q_FACT) { cand[0] = 1; cand[1] = 2; fill_options(0, cand, 2); return; }
		cand[0] = (qa + 1 + (int)rnd((uint32_t)nl - 1)) % nl;
		do cand[1] = (int)rnd((uint32_t)nl); while (cand[1] == qa || cand[1] == cand[0]);
		fill_options(qa, cand, 2);
	}
}

static void use_game(int won);
static void open_app(int a)
{
	if (closed()) { screen = WAIT; return; }
	if (kept == TASK && app == a) { kept = 0; screen = TASK; return; }     /* the open question */
	if (MIT_FARBCODE && rounds_gone()) { screen = CODE; return; }        /* only the game is left for today */
	if (kept == TASK) kept = 0;
	app = a; qa = qb = -1; new_task(); screen = TASK;
}

/* Farbcode: the round is counted when the game starts, the rest begins when it ends. A half finished round of tasks keeps its place, so
 * a game never makes more than ROUNDS possible. The end can be seen as long as the child has not gone on, also while learning rests */
static uint32_t code_at; static int code_x, code_y;      /* the touch that has changed the buttons */
static int code_may(void) { return MIT_FARBCODE && !resting() && (sv.code.run == 1 || sv.code_free || sv.rounds + (sv.pos > 0) < ROUNDS[sv.rounds_i]); }
static void open_code(int x, int y) { if (!MIT_FARBCODE) return; if (!code_may() && sv.code.run != 2) return; screen = CODE; code_at = ms; code_x = x; code_y = y; }
static int code_look(void) { return sv.code.run * 8 + sv.code.seen * 4 + (sv.code.run == 1 && sv.code.at == sv.code.pins) * 2 + (code_moves == 2); }      /* which buttons are there */
static void touch_code(int x, int y)
{
	if (!MIT_FARBCODE) return;
	int r, look = code_look();
	if (ms - code_at < 400 && x - code_x < 40 && code_x - x < 40 && y - code_y < 40 && code_y - y < 40) return;        /* a finger that touches twice does not press the button that has come up there */
	if (!sv.code.run && !code_may()) { screen = HOME; return; }
	rnd_s ^= ms * 2654435761u; if (!rnd_s) rnd_s = 1;
	code_most = TRIES[sv.code_try]; r = code_tap(&sv.code, x, y, ms);
	if (r == 1 && !sv.code_free) sv.rounds++;
	if (r == 2) { use_game(code_won(&sv.code)); sv.tried[PUZZLE]++; sv.right[PUZZLE] = (uint16_t)(sv.right[PUZZLE] + code_won(&sv.code)); sv.rest_until = now + REST[sv.rest_i] * 60u; }
	if (r == 3 && !code_may()) screen = closed() ? WAIT : HOME;
	if (look != code_look()) { code_at = ms; code_x = x; code_y = y; }
}

static void next_task(void)
{
	sv.pos++;
	if (sv.pos >= TASKS[sv.tasks_i]) {
		sv.pos = 0; sv.rounds++; sv.rest_until = now + REST[sv.rest_i] * 60u; screen = DONE;
	} else new_task();
}

static void choose(int i)
{
	if (!MIT_LERNEN) return;
	if (picked >= 0) return;
	picked = i; sv.tried[app]++;
	if (i == answer) {
		sv.right[app]++; feedback_at = ms;
		if (++sv.run[app] >= 4) { sv.run[app] = 0; if (sv.level[app] < 3) sv.level[app]++; }
	} else { sv.run[app] = 0; if (sv.level[app]) sv.level[app]--; }
}
/* knowledge always shows its explanation, the others only after a mistake */
static int explaining(void) { return picked >= 0 && (picked != answer || app == KNOW); }

/* ---------- pictures ---------- */
static void hand(int cx, int cy, int deg, int len, int t, uint16_t c)
{
	line16(cx * 16, cy * 16, cx * 16 + isin(deg) * len / 1024, cy * 16 - icos(deg) * len / 1024, t * 16, c);
}
/* At night the face is drawn without its numbers and hands first (sketch 1), nacht.h keeps only the edges of this picture and draws the time over them. Until then the
 * places of numbers and hands are remembered here: x, y, how far out the hands and the numbers reach, every how manieth number */
static int sketch, sk[5];
static void clock_face(int cx, int cy, int r, int h, int m, int numbers)
{
	int i; char b[4];
	disc(cx, cy, r, WHITE);
	for (i = 0; i < 60; i++) {
		int a = i * 6, l = i % 5 ? 2 : 5;
		if (r < 40 && i % 5) continue;
		line16(cx * 16 + isin(a) * (r - 3) / 1024, cy * 16 - icos(a) * (r - 3) / 1024,
		       cx * 16 + isin(a) * (r - 3 - l) / 1024, cy * 16 - icos(a) * (r - 3 - l) / 1024, i % 5 ? 16 : 40, i % 5 ? SLATE : INK);
	}
	if (sketch) { sk[0] = cx; sk[1] = cy; sk[2] = r; sk[3] = r - 21; sk[4] = 1; return; }
	if (numbers) for (i = 1; i <= 12; i++) {
		const Font *f = r > 80 ? &F18 : &F14; int q = r - (r > 80 ? 21 : 17);
		num(b, i);
		text(cx + isin(i * 30) * q / 16384, cy - icos(i * 30) * q / 16384, b, f, INK, 1);
	}
	hand(cx, cy, (h % 12) * 30 + m / 2, r * 42 / 100, r > 60 ? 9 : 5, CORAL);
	hand(cx, cy, m * 6, r * 64 / 100, r > 60 ? 5 : 3, BLUE);
	disc(cx, cy, r > 60 ? 6 : 3, INK);
}


#define P(...) do { int16_t q[] = {__VA_ARGS__}; for (i = 0; i < COUNT(q); i += 2) { q[i] = (int16_t)(q[i] + cx); q[i + 1] = (int16_t)(q[i + 1] + cy); } poly(q, COUNT(q) / 2, col); } while (0)
static void picture(int w, int cx, int cy, uint16_t bg)
{
	int i; uint16_t col;
	switch (w) {
	case 0: for (i = 0; i < 360; i += 45) line16(cx * 16 + isin(i) * 34 / 1024, cy * 16 - icos(i) * 34 / 1024, cx * 16 + isin(i) * 46 / 1024, cy * 16 - icos(i) * 46 / 1024, 6 * 16, CORAL);
		disc(cx, cy, 26, CORAL); break;
	case 1: disc(cx, cy, 40, BLUE); disc(cx + 19, cy - 11, 34, bg); break;
	case 2: { int16_t p[20]; for (i = 0; i < 10; i++) { int r = i & 1 ? 19 : 46; p[2 * i] = (int16_t)(cx + isin(i * 36) * r / 16384); p[2 * i + 1] = (int16_t)(cy + 3 - icos(i * 36) * r / 16384); } poly(p, 10, CORAL); break; }
	case 3: rect(cx - 36, cy - 6, 72, 46, BLUE); col = CORAL; P(-48, -4, 0, -44, 48, -4); rect(cx - 24, cy + 10, 18, 30, INK); rect(cx + 8, cy + 8, 18, 16, WHITE); break;
	case 4: rect(cx - 6, cy + 8, 12, 36, RGB(0x7A4A2B)); disc(cx - 18, cy + 2, 21, GREEN); disc(cx + 18, cy + 2, 21, GREEN); disc(cx, cy - 20, 24, GREEN); break;
	case 5: col = BLUE; P(22, 0, 50, -24, 50, 24); ellipse(cx - 8, cy, 40, 25, BLUE); disc(cx - 28, cy - 6, 6, WHITE); disc(cx - 29, cy - 6, 3, INK); break;
	case 6: col = CORAL; P(-48, 14, 48, 14, 30, 40, -30, 40); col = BLUE; P(5, -44, 5, 6, 42, 6); P(-5, -34, -5, 6, -34, 6); rect(cx - 2, cy - 46, 4, 60, INK); break;
	case 7: line(cx, cy - 18, cx + 6, cy - 40, 5, INK); ellipse(cx + 20, cy - 32, 14, 7, GREEN); disc(cx - 14, cy + 6, 27, CORAL); disc(cx + 14, cy + 6, 27, CORAL); rect(cx - 14, cy + 10, 28, 24, CORAL); break;
	case 8: line(cx, cy, cx, cy + 44, 6, GREEN); ellipse(cx + 16, cy + 28, 15, 7, GREEN); for (i = 0; i < 360; i += 60) disc(cx + isin(i) * 19 / 16384, cy - 14 - icos(i) * 19 / 16384, 13, CORAL); disc(cx, cy - 14, 11, YELLOW); break;
	case 9: col = BLUE; P(-46, -28, 0, -20, 0, 36, -46, 28); P(46, -28, 0, -20, 0, 36, 46, 28); col = WHITE; P(-41, -30, 0, -22, 0, 28, -41, 20); P(41, -30, 0, -22, 0, 28, 41, 20);
		for (i = 0; i < 3; i++) { line(cx - 33, cy - 16 + i * 12, cx - 8, cy - 11 + i * 12, 2, SLATE); line(cx + 8, cy - 11 + i * 12, cx + 33, cy - 16 + i * 12, 2, SLATE); } line(cx, cy - 21, cx, cy + 32, 2, INK); break;
	default: line(cx, cy - 12, cx, cy - 44, 7, INK); line(cx - 7, cy - 40, cx + 7, cy - 40, 4, INK); ellipse(cx, cy - 4, 17, 15, RGB(0xB5622B)); ellipse(cx, cy + 25, 23, 19, RGB(0xB5622B)); rect(cx - 12, cy - 2, 24, 20, RGB(0xB5622B));
		for (i = -1; i < 2; i += 2) line(cx + i * 2, cy - 40, cx + i * 2, cy + 32, 1, WHITE);
		rect(cx - 8, cy + 12, 16, 3, INK); line(cx + 30, cy - 40, cx + 40, cy + 42, 3, INK); break;
	}
}

static void shape(int id, int cx, int cy, int r)
{
	static const uint32_t C[] = {0xE5533D, 0x2C66D9, 0x1F8A5B, 0xFFC22E};
	int i; uint16_t col = RGB(C[id >> 2 & 3]); int16_t p[20];
	if (!(id & 16)) r = r * 5 / 9;
	switch (id & 3) {
	case 0: disc(cx, cy, r, col); break;
	case 1: rect(cx - r * 7 / 8, cy - r * 7 / 8, r * 7 / 4, r * 7 / 4, col); break;
	case 2: P(0, -r, r, r * 4 / 5, -r, r * 4 / 5); break;
	default: for (i = 0; i < 10; i++) { int q = i & 1 ? r / 2 : r * 9 / 8; p[2 * i] = (int16_t)(cx + isin(i * 36) * q / 16384); p[2 * i + 1] = (int16_t)(cy - icos(i * 36) * q / 16384); } poly(p, 10, col);
	}
}
static void word_pic(int w, int cx, int cy) { if (WORT[w].pic <= 10) picture((int)WORT[w].pic, cx, cy, PAPER); else { disc(cx, cy, 42, YELLOW); text(cx, cy, "Ab", &F44, INK, 1); } }

static void flag(int n, int x, int y, int w, int h)
{
	const Land *l = &LAND[n]; uint16_t a = RGB(l->a), b = RGB(l->b), c = RGB(l->c);
	rect(x - 2, y - 2, w + 4, h + 4, INK);
	switch (l->art) {
	case 0: rect(x, y, w, h / 3, a); rect(x, y + h / 3, w, h / 3, b); rect(x, y + h / 3 * 2, w, h - h / 3 * 2, c); break;
	case 1: rect(x, y, w / 3, h, a); rect(x + w / 3, y, w / 3, h, b); rect(x + w / 3 * 2, y, w - w / 3 * 2, h, c); break;
	case 2: rect(x, y, w, h / 2, a); rect(x, y + h / 2, w, h - h / 2, b); break;
	case 3: rect(x, y, w, h, a); disc(x + w / 2, y + h / 2, h * 3 / 10, b); break;
	case 4: rect(x, y, w, h, a); rect(x + w / 2 - h / 10, y + h / 5, h / 5, h * 3 / 5, b); rect(x + w / 2 - h * 3 / 10, y + h / 2 - h / 10, h * 3 / 5, h / 5, b); break;
	default: rect(x, y, w, h, a); rect(x + w * 5 / 16, y, h / 5, h, b); rect(x, y + h * 2 / 5, w, h / 5, b);
	}
}

/* stands in for the camera picture until the watch can deliver one */
#define SELF 48                                          /* pretended pictures from here on are from the camera that looks at the child */
static void scene(int seed, int t, int h)
{
	int s = seed % 97, i, pan = (seed * 7 + t * 3) % 120;
	rect(0, -TOP, W, h + TOP, s % 3 == 0 ? RGB(0xF59A6E) : SKY); if (h > H) h = H;
	disc(60 + s, 34 + s % 20, 15, YELLOW);
	for (i = 0; i < 2; i++) { int x = 40 + i * 120 + (seed + t) % 60; ellipse(x, 38 + i * 16, 22, 9, WHITE); ellipse(x + 14, 32 + i * 16, 14, 9, WHITE); }
	ellipse(60, h + 34, 170, 88, GREEN); ellipse(220, h + 44, 130, 80, RGB(0x2BA36D));
	picture(3, 160 - pan / 3, h - 62, 0); picture(4, 30 + pan / 2, h - 62, 0);
	if (MIT_KAMERA2 && seed >= SELF) { int x = 112 + t % 12; ellipse(x, 142, 58, 40, CORAL); disc(x, 88, 42, RGB(0x8A5A34)); disc(x, 94, 36, RGB(0xF3C7A0)); disc(x - 13, 90, 4, INK); disc(x + 13, 90, 4, INK); line(x - 11, 108, x, 113, 3, CORAL); line(x, 113, x + 11, 108, 3, CORAL); }
	if (h < H) rect(0, h, W, H - h, INK);
}

static void tick_mark(int cx, int cy, uint16_t c) { line(cx - 9, cy, cx - 3, cy + 7, 5, c); line(cx - 3, cy + 7, cx + 10, cy - 8, 5, c); }


/* ---------- screens ---------- */
/* On a painting or a photo nobody knows the colour below. So everything is drawn twice: a wide light line, then a narrow dark
 * one on it. On dark places the light edge shows the shape, on light places the dark core does. sim/test.c measures it. */
#define SAFE_H RGB(0x8A1408)                             /* dark enough for 3 to 1 against the edge or any background */
#define SAFE_M RGB(0x10308C)
static void safe_text(int x, int cy, const char *s, const Font *f, uint16_t c, int align)
{
	int i; for (i = 0; i < 360; i += 45) text(x + isin(i) * 2 / 16384 + (isin(i) > 8000) - (isin(i) < -8000), cy - icos(i) * 2 / 16384 - (icos(i) > 8000) + (icos(i) < -8000), s, f, WHITE, align);
	text(x, cy, s, f, c, align);
}
static void numbers(int cx, int cy, int q, uint16_t c, int safe, int only)      /* only: 1 every number, 3 just 12, 3, 6, 9 */
{
	int i; char b[4];
	if (sketch) { sk[3] = q; sk[4] = only; return; }
	for (i = only; i <= 12; i += only) { int x = cx + isin(i * 30) * q / 16384, y = cy - icos(i * 30) * q / 16384; num(b, i); if (safe) safe_text(x, y, b, &F18, c, 1); else text(x, y, b, &F18, c, 1); }
}
static void ticks(int cx, int cy, int r, int len, int thick, uint16_t c, int step)
{
	int a; for (a = 0; a < 360; a += step) line16(cx * 16 + isin(a) * (r - 3) / 1024, cy * 16 - icos(a) * (r - 3) / 1024, cx * 16 + isin(a) * (r - 3 - len) / 1024, cy * 16 - icos(a) * (r - 3 - len) / 1024, thick, c);
}
static void hands(int cx, int cy, int r, uint16_t hc, uint16_t mc, uint16_t dot, int safe)
{
	int h = (hh % 12) * 30 + mi / 2, m = mi * 6;
	if (sketch) { sk[0] = cx; sk[1] = cy; sk[2] = r; return; }
	if (safe) { hand(cx, cy, h, r * 42 / 100, 15, WHITE); hand(cx, cy, m, r * 64 / 100, 11, WHITE); disc(cx, cy, 9, WHITE); }
	hand(cx, cy, h, r * 42 / 100, 9, hc); hand(cx, cy, m, r * 64 / 100, 5, mc); disc(cx, cy, 6, dot);
}
static void learn_numbers(uint16_t mc, uint16_t hc)      /* outside the minutes, inside the hours */
{
	int i; char b[4];
	for (i = 1; i <= 12; i++) { num(b, i * 5); text(120 + isin(i * 30) * 89 / 16384, 102 - icos(i * 30) * 89 / 16384, b, &F14, mc, 1); num(b, i); text(120 + isin(i * 30) * 63 / 16384, 102 - icos(i * 30) * 63 / 16384, b, &F18, hc, 1); }
}
static const char *const FACEN[] = {"Klassisch", "Schlicht", "Nacht", "Bahnhof", "Lernuhr", "Blume", "Regenbogen", "Weltall", "Katze", "Eule", "Gemalt", "Foto"};
static void scene(int seed, int t, int h);
#include "bilder.h"
static int face_there(int f) { return !f || !MIT_GESICHTER ? !f : f >= FACES ? pic_is(f - FACES) : f < 10 || (MIT_MALEN && f == 10 && sv.painted) || (f == 11 && (sv.face_shot.used || (has_camera && sv.shot[0].used))); }
static const char *face_name(int f)
{
	static char b[12];
	if (f < FACES) return FACEN[f];
	num(put(b, "Bild "), f - FACES + 1); return b;
}
static void draw_face(int f, const Shot *ph)             /* sets home_bg and home_fg for the line below the clock */
{
	static const uint32_t RB[] = {0xE5533D, 0xF08A3C, 0xFFC22E, 0x8CC152, 0x1F8A5B, 0x2BA39B, 0x8CC8F2, 0x2C66D9, 0x4A4FC4, 0x6B4FC4, 0xA04FB4, 0xD84F8A};
	const int cx = 120, cy0 = 102; int i, x, y; uint16_t col;
	home_fg = INK;
	if (f >= FACES && draw_pic(f - FACES)) { home_bg = -2; return; }      /* it brings its own time and day. Not here yet: the classic one */
	switch (MIT_GESICHTER ? f : 0) {
	default: home_bg = hh < 11 ? YELLOW : hh < 17 ? SKY : RGB(0xF59A6E); rect(0, 0, W, H, (uint16_t)home_bg); clock_face(cx, cy0, 98, hh, mi, 1); return;
	case 1: home_bg = WHITE; rect(0, 0, W, H, WHITE); ticks(cx, cy0, 100, 7, 32, SLATE, 30); ticks(cx, cy0, 100, 14, 64, INK, 90); hands(cx, cy0, 98, INK, INK, INK, 0); return;
	case 2: home_bg = NIGHT; home_fg = MIST; rect(0, 0, W, H, NIGHT); ticks(cx, cy0, 100, 3, 16, SLATE, 6); ticks(cx, cy0, 100, 6, 40, WHITE, 30); numbers(cx, cy0, 77, WHITE, 0, 1); hands(cx, cy0, 98, YELLOW, WHITE, YELLOW, 0); return;
	case 3: home_bg = MIST; rect(0, 0, W, H, MIST); disc(cx, cy0, 100, INK); disc(cx, cy0, 95, WHITE); ticks(cx, cy0, 96, 4, 24, INK, 6); ticks(cx, cy0, 96, 18, 88, INK, 30); hands(cx, cy0, 108, INK, INK, CORAL, 0); return;
	case 4: home_bg = PAPER; rect(0, 0, W, H, PAPER); disc(cx, cy0, 101, BLUE); disc(cx, cy0, 78, WHITE);     /* outside the minutes, inside the hours, in the colours of the hands */
		if (!sketch) learn_numbers(WHITE, CORAL);
		hands(cx, cy0, 98, CORAL, BLUE, INK, 0); return;
	case 5: home_bg = RGB(0xCDEBC5); rect(0, 0, W, H, (uint16_t)home_bg);
		for (i = 0; i < 12; i++) disc(cx + isin(i * 30) * 76 / 16384, cy0 - icos(i * 30) * 76 / 16384, 25, i & 1 ? RGB(0xF7A8C4) : RGB(0xFBC9DA));
		disc(cx, cy0, 62, YELLOW); numbers(cx, cy0, 80, INK, 0, 1); hands(cx, cy0, 90, CORAL, BLUE, INK, 0); return;
	case 6: home_bg = PAPER; rect(0, 0, W, H, PAPER);
		for (i = 0; i < 12; i++) { int16_t p[16]; int k; p[0] = (int16_t)cx; p[1] = (int16_t)cy0; for (k = 0; k < 7; k++) { int a = i * 30 - 15 + k * 5; p[2 * k + 2] = (int16_t)(cx + isin(a) * 100 / 16384); p[2 * k + 3] = (int16_t)(cy0 - icos(a) * 100 / 16384); } poly(p, 8, RGB(RB[i])); }
		disc(cx, cy0, 66, WHITE); numbers(cx, cy0, 83, INK, 1, 1); hands(cx, cy0, 92, INK, SLATE, CORAL, 0); return;
	case 7: home_bg = NIGHT; home_fg = WHITE; rect(0, 0, W, H, NIGHT);
		for (i = 0; i < 40; i++) disc((i * 83 + 17) % 240, (i * 47 + 9) % 200, i % 7 == 0 ? 2 : 1, i % 3 ? MIST : YELLOW);
		disc(38, 32, 20, CORAL); disc(32, 27, 4, RGB(0xF08A3C)); disc(204, 170, 17, SKY); line(178, 178, 230, 162, 4, YELLOW);
		numbers(cx, cy0, 84, WHITE, 0, 1); hands(cx, cy0, 98, YELLOW, SKY, CORAL, 0); return;
	case 8: home_bg = SKY; rect(0, 0, W, H, SKY); col = RGB(0xF08A3C);
		{ const int cy = 112; P(-82, -30, -78, -106, -26, -78); P(82, -30, 78, -106, 26, -78); col = RGB(0xFBC9DA); P(-72, -56, -70, -92, -46, -78); P(72, -56, 70, -92, 46, -78); }
		disc(cx, 112, 88, RGB(0xF08A3C)); ellipse(94, 92, 15, 18, WHITE); ellipse(146, 92, 15, 18, WHITE); ellipse(94, 94, 6, 13, GREEN); ellipse(146, 94, 6, 13, GREEN);
		{ const int cy = 126; col = CORAL; P(-8, -4, 8, -4, 0, 6); line(120, 132, 120, 138, 2, INK); line(120, 138, 110, 144, 2, INK); line(120, 138, 130, 144, 2, INK); }
		for (i = -1; i < 2; i += 2) for (x = -1; x < 2; x++) line(cx + i * 34, 128 + x * 7, cx + i * 66, 128 + x * 13, 2, WHITE);
		numbers(cx, 112, 74, INK, 1, 1); hands(cx, 112, 86, INK, BLUE, INK, 1); return;
	case 9: home_bg = RGB(0x4A4FC4); home_fg = WHITE; rect(0, 0, W, H, (uint16_t)home_bg); disc(205, 28, 18, YELLOW); disc(212, 24, 15, (uint16_t)home_bg);
		ellipse(cx, 116, 92, 88, RGB(0x8A5A34)); col = RGB(0x8A5A34); { const int cy = 60; P(-78, 20, -74, -42, -20, -22); P(78, 20, 74, -42, 20, -22); } ellipse(cx, 142, 56, 56, RGB(0xE6C79A));
		for (i = 0; i < 9; i++) { x = cx - 32 + i % 3 * 32; y = 152 + i / 3 * 15; line(x - 6, y - 3, x, y + 3, 3, RGB(0x8A5A34)); line(x, y + 3, x + 6, y - 3, 3, RGB(0x8A5A34)); }
		disc(80, 84, 33, WHITE); disc(160, 84, 33, WHITE); disc(80, 84, 27, YELLOW); disc(160, 84, 27, YELLOW); disc(86, 84, 13, INK); disc(154, 84, 13, INK); disc(90, 79, 4, WHITE); disc(158, 79, 4, WHITE);
		{ const int cy = 112; col = RGB(0xF08A3C); P(-9, -6, 9, -6, 0, 12); } numbers(cx, 112, 82, INK, 1, 1); hands(cx, 112, 90, CORAL, BLUE, INK, 1); return;
	case 10: if (!MIT_MALEN) break; whole = 1; points(sv.paint, FP, 4, PALETTE, 0, 0, FP, FPH); break;
	case 11: whole = 1; scene(ph->seed, ph->t, H + TOP); break;
	}
	home_bg = -1; numbers(cx, cy0, 84, INK, 1, 1); hands(cx, cy0, 98, SAFE_H, SAFE_M, INK, 1);
}
static void draw_home(void)                              /* at night: night_clock() */
{
	char b[24]; int i, on = 0, own; uint16_t bg, fg;
	if (saving()) { akku_clock(); return; }
	draw_face(face_there(sv.face) ? sv.face : 0, &sv.face_shot);
	for (i = 0; MIT_WECKER && i < 3; i++) on |= sv.al[i].mode;
	own = home_bg == -2;
	if (home_bg < 0) { if (!own) rrect(4, 204, 232, 34, 14, INK); home_bg = INK; home_fg = WHITE; if (on) rrect(4, 4, 24, 24, 10, INK); }
	bg = (uint16_t)home_bg; fg = (uint16_t)home_fg;
	if (on) { disc(16, 16, 9, fg); line(16, 16, 16, 11, 2, bg); line(16, 16, 20, 16, 2, bg); }
	if (in_school()) { rrect(4, 32, 26, 26, 9, INK); disc(17, 42, 6, WHITE); rect(11, 42, 12, 6, WHITE); disc(17, 51, 2, WHITE); line(9, 53, 25, 37, 2, CORAL); }      /* a small bell with a stroke: no sound */
	if (own) return;
	day_line(b); text(14, 221, b, &F18, fg, 0);
	hm(b, hh, mi); text(226, 221, b, &F26, fg, 2);
}
static int gl, gl_edge(int d); static void gl_go(int d), gl_stop(void);     /* seiten.h */
static int face_locked(void) { return sv.face_day == sv.day; }
static void face_step(int d) { fdir = d; do fview = (fview + FACES + PICS + d) % (FACES + PICS); while (!face_there(fview)); }
static void draw_faces(void)                             /* looking is free, taking works once a day */
{
	if (!MIT_GESICHTER) return;
	int lock = face_locked(), low = 0, wait = fview >= FACES && pic_place(fview - FACES) < 0, y;
	if (wait) { whole = 1; if (SHEETS > 1) { rect(0, -TOP, W, GLASS_H, INK); } }      /* the picture is still being read. With one sheet the old one stays above until it comes */
	else draw_face(fview, fview == 11 && !sv.face_shot.used ? &sv.shot[0] : fview == 11 && has_camera && sv.shot[0].used ? &sv.shot[0] : &sv.face_shot);
	if (fview >= FACES && !wait) low = 1;                /* the time may stand far below: a narrower line */
	y = low ? 247 : 218; rect(0, low ? 232 : 196, W, low ? 30 : 44 + TOP, INK);
	{ int cx = 26, cy = y, i; uint16_t col = WHITE; P(-11, 7, 11, 7, 0, -10); cx = 214; P(-11, -7, 11, -7, 0, 10); }
	if (sv.face == fview && fview != 11) text(120, y, face_name(fview), &F18, YELLOW, 1);
	else { rrect(54, low ? 234 : 200, 132, low ? 26 : 36, low ? 10 : 12, lock || wait ? PANEL : GREEN); text(120, y, lock ? "morgen wieder" : face_name(fview), lock ? &F14 : &F18, WHITE, 1); }
}
static void stroke(int x0, int y0, int x1, int y1, int r)        /* where a line on the points was drawn, to be sent */
{
	int x = (x0 < x1 ? x0 : x1) - r, y = (y0 < y1 ? y0 : y1) - r;
	changed(x * 2, y * 2 - TOP, ((x0 > x1 ? x0 : x1) + r + 1 - x) * 2, ((y0 > y1 ? y0 : y1) + r + 1 - y) * 2); active_at = ms; if (dirty != 1) dirty = 2;
}
/* A line with a thick pen, on the points of a painting or a note: the pen is put down at each point of the way, as before, but only the ends of every row are kept,
 * and then each row is filled once. "wide" says how far the pen reaches to the left and right in row b of itself */
static void brush(int x0, int y0, int x1, int y1, int r, int rows, void (*wide)(int r, int b, int *l), void (*fill)(int a, int b, int y))
{
	static int16_t lo[FPH], hi[FPH]; int dx = x1 - x0, dy = y1 - y0, sx = dx < 0 ? -1 : 1, sy = dy < 0 ? -1 : 1, n, x = x0, y = y0, ex = 0, ey = 0, i, b, l[15][2];
	int top = (dy < 0 ? y1 : y0) - r, end = (dy < 0 ? y0 : y1) + r;
	dx *= sx; dy *= sy; n = dx > dy ? dx : dy; if (top < 0) top = 0;
	if (end >= rows) end = rows - 1;
	for (b = top; b <= end; b++) { lo[b] = 32767; hi[b] = -1; }
	for (b = 0; b <= 2 * r; b++) wide(r, b - r, l[b]);
	for (i = 0; i <= n; i++) {
		for (b = -r; b <= r; b++) if (y + b >= top && y + b <= end) { int p = x - l[b + r][0], q = x + l[b + r][1]; if (p < lo[y + b]) lo[y + b] = (int16_t)p; if (q > hi[y + b]) hi[y + b] = (int16_t)q; }
		ex += dx; if (ex >= n) { ex -= n; x += sx; }
		ey += dy; if (ey >= n) { ey -= n; y += sy; }
	}
	for (b = top; b <= end; b++) { i = lo[b] < 0 ? 0 : lo[b]; n = hi[b] < FP ? hi[b] : FP - 1; if (i <= n) fill(i, n, b); }
	stroke(x0, y0, x1, y1, r);
}
static void round_pen(int r, int b, int *l) { int a = 0; while ((a + 1) * (a + 1) + b * b <= r * r + 1) a++; l[0] = l[1] = a; }
static void paint_row(int a, int b, int y)
{
	int x; rect(a * 2, y * 2 - TOP, (b - a + 1) * 2, 2, RGB(PALETTE[pcol]));
	for (x = a; x <= b; x++) { uint8_t *q = &sv.paint[(y * FP + x) / 2]; if (x & 1) *q = (uint8_t)((*q & 15) | pcol << 4); else if (x < b) { *q = (uint8_t)(pcol * 17); x++; } else *q = (uint8_t)((*q & 240) | pcol); }
}
static void paint_line(int x0, int y0, int x1, int y1) { if (!MIT_MALEN) return; brush(x0, y0, x1, y1, pthick == 0 ? 1 : pthick == 1 ? 3 : 7, FPH, round_pen, paint_row); sv.painted = 1; }
/* The whole glass is the canvas. The tools hide behind one round button, and that one steps aside while the finger draws */
#define PBX 212
#define PBY 212
#define NBX PBX                                           /* the button of the notes is at the same place */
#define NBY PBY
static void paint_button(int show)
{
	if (!MIT_MALEN) return;
	if (show) { disc(PBX, PBY, 22, WHITE); disc(PBX, PBY, 20, INK); disc(PBX, PBY, pthick == 0 ? 6 : pthick == 1 ? 10 : 15, RGB(PALETTE[pcol])); }
	else points(sv.paint, FP, 4, PALETTE, (PBX - 24) / 2, (PBY - 24 + TOP) / 2, (PBX + 24) / 2, (PBY + 24 + TOP) / 2);
	changed(PBX - 24, PBY - 24, 48, 48);
}
static void draw_paint(void)
{
	if (!MIT_MALEN) return;
	int i; whole = 1;
	points(sv.paint, FP, 4, PALETTE, 0, 0, FP, ptools ? (104 + TOP) / 2 : FPH);
	if (!ptools) {
		for (i = 0; i < 360; i += 30) disc(120 + isin(i) * 84 / 16384, 102 - icos(i) * 84 / 16384, 2, SLATE);      /* here the numbers will be, only a help, not part of the painting */
		paint_button(1); return;
	}
	rect(0, 104, W, H + TOP - 104, INK);
	for (i = 0; i < 8; i++) { int x = 30 + i % 4 * 60, y = 128 + i / 4 * 42; if (i == pcol) disc(x, y, 20, WHITE); disc(x, y, 17, i == 1 ? SLATE : RGB(PALETTE[i])); if (i == 1) disc(x, y, 15, INK); if (i == 0 && i == pcol) disc(x, y, 14, MIST); }
	rrect(4, 194, 72, 44, 12, PANEL); disc(40, 216, pthick == 0 ? 4 : pthick == 1 ? 9 : 16, WHITE);
	rrect(80, 194, 76, 44, 12, psure ? CORAL : PANEL); text(118, 216, psure ? "Sicher?" : "Leeren", &F14, psure ? WHITE : CORAL, 1);
	rrect(160, 194, 76, 44, 12, GREEN); text(198, 216, "Fertig", &F18, WHITE, 1);
}

static void back_text(char *b)
{
	uint32_t s = sv.rest_until % 86400 + 59;
	if (day_full()) put(b, "morgen wieder"); else hm(put(b, "ab "), (int)(s / 3600 % 24), (int)(s / 60 % 60));
}

static void icon(int n, int x, int y, uint16_t c, uint16_t bg)       /* small signs for the tiles */
{
	int i;
	switch (n) {
	case 0: rrect(x - 28, y - 18, 56, 38, 6, c); rrect(x - 11, y - 26, 22, 14, 5, c); disc(x, y + 1, 13, bg); disc(x, y + 1, 7, c); break;                       /* camera */
	case 1: for (i = 0; i < 360; i += 45) line16(x * 16, y * 16, x * 16 + isin(i) * 27 / 1024, y * 16 - icos(i) * 27 / 1024, 11 * 16, c); disc(x, y, 20, c); disc(x, y, 8, bg); break; /* gear */
	case 2: disc(x, y + 2, 19, c); disc(x - 16, y - 15, 6, c); disc(x + 16, y - 15, 6, c); line(x, y + 2, x, y - 8, 3, bg); line(x, y + 2, x + 8, y + 2, 3, bg); break;           /* alarm */
	case 3: rrect(x - 16, y - 20, 32, 40, 5, c); rect(x - 11, y - 15, 22, 9, bg); for (i = 0; i < 6; i++) rect(x - 11 + i % 3 * 8, y - 1 + i / 3 * 9, 6, 6, bg); break;          /* calculator */
	case 4: rrect(x - 19, y - 17, 38, 36, 5, c); rect(x - 14, y - 6, 28, 20, bg); rect(x - 10, y - 2, 8, 6, c); rect(x + 2, y - 2, 8, 6, c); rect(x - 10, y + 6, 8, 5, c); break; /* calendar */
	default: disc(x, y - 6, 14, c); rect(x - 7, y + 6, 14, 10, c); rect(x - 5, y + 18, 10, 3, c); break;                                                                    /* light */
	}
}
static void tile(int x, int y, int w, int h, uint16_t bg, const char *name, uint16_t fg) { rect(x, y, w, h, bg); text(x + w / 2, y + h - 19, name, &F18, fg, 1); }

static void handset(int x, int y, uint16_t c, uint16_t bg) { rrect(x - 9, y - 18, 18, 36, 5, c); rect(x - 6, y - 12, 12, 19, bg); disc(x, y + 12, 2, bg); }
static int menu_box(int k, int *x, int *y, int *w, int *h)      /* 0 learning, 1 the day, 2 camera, 3 tools. What is missing makes room for the others. 0: not there */
{
	static const uint8_t there[] = {MIT_LERNEN || MIT_FARBCODE, 1, MIT_KAMERA, 1}; int i, n = 0, p = 0;
	for (i = 0; i < 4; i++) { if (i == k) p = n; n += there[i]; }
	*h = has_phone ? 94 : 120; *x = p % 2 * 120; *y = p / 2 * *h; *w = n % 2 && p == n - 1 ? 240 : 120; return there[k];
}
static int tool_pages(void);
static void draw_menu(void)
{
	char b[24]; int c = closed(), k = cam_left() > 0, h, x, y, w, i, m, cx, cy; uint16_t col = WHITE;
	if (menu_box(0, &x, &y, &w, &h)) {
		if (c) back_text(b);
		tile(x, y, w, h, c ? SLATE : BLUE, c ? "" : "Lernen", WHITE); if (c) text(x + w / 2, y + h - 19, b, &F14, WHITE, 1);
		cx = x + w / 2; cy = y + h / 2 - (has_phone ? 14 : 12); P(-32, -18, 0, -11, 0, 26, -32, 19); P(32, -18, 0, -11, 0, 26, 32, 19); line(cx, cy - 11, cx, cy + 25, 3, c ? SLATE : BLUE);
	}
	m = h / 2 - (has_phone ? 14 : 12);
	menu_box(1, &x, &y, &w, &h); tile(x, y, w, h, VIOLET, "Mein Tag", WHITE); x += w / 2; y += m; disc(x, y, 26, YELLOW); disc(x, y, 19, WHITE); tick_mark(x, y, VIOLET);
	if (menu_box(2, &x, &y, &w, &h)) {
		tile(x, y, w, h, k ? CORAL : SLATE, k ? "Kamera" : "", WHITE); x += w / 2; icon(0, x, y + m, WHITE, k ? CORAL : SLATE);
		if (!k) text(x, y + h - 19, sv.cam_i ? "morgen wieder" : "aus", &F14, WHITE, 1);
	}
	menu_box(3, &x, &y, &w, &h); if (tool_pages()) { tile(x, y, w, h, YELLOW, "Werkzeug", INK); icon(1, x + w / 2, y + m, INK, YELLOW); } else rect(x, y, w, h, INK);
	rect(119, 0, 2, w > 120 ? h : 2 * h, INK); rect(0, h - 1, W, 2, INK);
	if (has_phone) { rect(0, 188, W, 52, GREEN); handset(56, 214, WHITE, GREEN); text(136, 214, "Anrufen", &F26, WHITE, 1); rect(0, 187, W, 2, INK); }
}

#define KNOBEL_W (MIT_FARBCODE ? 120 : 240)
static void draw_learn(void)
{
	static const char *const N[] = {"Uhr", "Rechnen", "Wörter", "Wissen"}; const uint16_t c[] = {BLUE, CORAL, YELLOW, VIOLET}; const int h = MIT_KNOBELN || MIT_FARBCODE ? 92 : 120, d = (h - 92) / 2; int i;
	for (i = 0; MIT_LERNEN && i < 4; i++) { rect(i % 2 * 120, i / 2 * h, 120, h, c[i]); text(i % 2 * 120 + 60, i / 2 * h + h - 16, N[i], &F18, i == 2 ? INK : WHITE, 1); }
	if (MIT_LERNEN) {
		int y = h + d + 35;
		clock_face(60, 35 + d, 28, 10, 10, 0); text(180, 36 + d, "1+2", &F44, WHITE, 1); text(60, y + 1, "Ab", &F44, INK, 1);
		disc(180, y, 26, WHITE); ellipse(180, y, 11, 26, SKY); line(155, y, 205, y, 2, VIOLET); line(180, y - 25, 180, y + 25, 2, VIOLET); line(159, y - 14, 201, y - 14, 2, VIOLET); line(159, y + 14, 201, y + 14, 2, VIOLET);
	} else rect(0, 0, W, 184, INK);
	if (MIT_KNOBELN) { i = KNOBEL_W / 2; rect(0, 184, KNOBEL_W, 56, GREEN); disc(i - 14, 200, 9, WHITE); rect(i + 4, 192, 17, 17, YELLOW); text(i, 224, "Knobeln", &F18, WHITE, 1); }
	if (MIT_FARBCODE) code_tile(MIT_KNOBELN ? 120 : 0, 184, MIT_KNOBELN ? 120 : 240, 56, code_may() || sv.code.run == 2 ? 0 : "morgen wieder");
	if (MIT_KNOBELN && MIT_FARBCODE) rect(119, 184, 2, 56, INK);
	rect(119, 0, 2, 2 * h, INK); rect(0, h - 1, 240, 2, INK); if (h == 92) rect(0, 183, 240, 2, INK);
}

/* the signs are drawn for 34 pixels. The pages of tools show them larger: zoom halves of that, around zx and zy */
static int zoom = 2, zx, zy;
static int zq(int v, int m) { return m + (v - m) * zoom / 2; }
static void zrect(int x, int y, int w, int h, uint16_t c) { int x0 = zq(x, zx), y0 = zq(y, zy); rect(x0, y0, zq(x + w, zx) - x0, zq(y + h, zy) - y0, c); }
static void zrrect(int x, int y, int w, int h, int r, uint16_t c) { int x0 = zq(x, zx), y0 = zq(y, zy); rrect(x0, y0, zq(x + w, zx) - x0, zq(y + h, zy) - y0, r * zoom / 2, c); }
static void zdisc(int x, int y, int r, uint16_t c) { disc(zq(x, zx), zq(y, zy), r * zoom / 2, c); }
static void zellipse(int x, int y, int rx, int ry, uint16_t c) { ellipse(zq(x, zx), zq(y, zy), rx * zoom / 2, ry * zoom / 2, c); }
static void zline16(int x0, int y0, int x1, int y1, int t, uint16_t c) { line16(zq(x0, zx * 16), zq(y0, zy * 16), zq(x1, zx * 16), zq(y1, zy * 16), t * zoom / 2, c); }
static void zline(int x0, int y0, int x1, int y1, int t, uint16_t c) { zline16(x0 * 16, y0 * 16, x1 * 16, y1 * 16, t * 16, c); }
#define ZP(...) do { int16_t q[] = {__VA_ARGS__}; for (i = 0; i < COUNT(q); i += 2) { q[i] = (int16_t)(q[i] * zoom / 2 + cx); q[i + 1] = (int16_t)(q[i + 1] * zoom / 2 + cy); } poly(q, COUNT(q) / 2, col); } while (0)

/* small signs for the twelve fields of the tool page, about 34 pixels high */
static void sign(int n, int x, int y, uint16_t c, uint16_t bg)
{
	int i, cx = x, cy = y; uint16_t col = c; zx = x; zy = y;
	switch (n) {
	case 0: zdisc(x, y + 2, 14, c); zdisc(x - 12, y - 11, 4, c); zdisc(x + 12, y - 11, 4, c); zline(x, y + 2, x, y - 5, 3, bg); zline(x, y + 2, x + 6, y + 2, 3, bg); break;                    /* alarm */
	case 1: zrect(x - 12, y - 16, 24, 4, c); zrect(x - 12, y + 13, 24, 4, c); ZP(-10, -12, 10, -12, 0, 2); ZP(-10, 13, 10, 13, 0, -1); break;                                                 /* hourglass */
	case 2: zdisc(x, y + 2, 14, c); zrect(x - 3, y - 17, 6, 6, c); zdisc(x, y + 2, 10, bg); zline(x, y + 2, x + 5, y - 4, 3, c); break;                                                         /* stopwatch */
	case 3: zellipse(x - 8, y + 2, 6, 10, c); zdisc(x - 8, y + 13, 5, c); zellipse(x + 8, y - 7, 6, 10, c); zdisc(x + 8, y + 5, 5, c); break;                                                 /* feet */
	case 4: zrrect(x - 13, y - 9, 26, 25, 6, c); zrrect(x - 7, y - 16, 14, 10, 4, c); zrrect(x - 4, y - 13, 8, 5, 2, bg); zrect(x - 8, y + 4, 16, 3, bg); break;                                /* school bag */
	case 5: zrrect(x - 13, y - 15, 26, 31, 4, c); zline(x - 6, y + 9, x + 6, y - 5, 5, bg); break;                                                                                              /* note */
	case 6: zrrect(x - 6, y - 17, 12, 21, 6, c); zline(x, y + 6, x, y + 13, 3, c); zrect(x - 8, y + 13, 16, 3, c); zline(x - 11, y - 1, x - 7, y + 7, 3, c); zline(x + 11, y - 1, x + 7, y + 7, 3, c); zline(x - 7, y + 7, x + 7, y + 7, 3, c); break;  /* microphone */
	case 7: zrrect(x - 12, y - 16, 24, 32, 4, c); zrect(x - 8, y - 12, 16, 7, bg); for (i = 0; i < 6; i++) zrect(x - 8 + i % 3 * 6, y - 1 + i / 3 * 7, 4, 4, bg); break;                      /* calculator */
	case 8: zrrect(x - 15, y - 13, 30, 28, 4, c); zrect(x - 11, y - 5, 22, 16, bg); zrect(x - 8, y - 2, 6, 4, c); zrect(x + 2, y - 2, 6, 4, c); zrect(x - 8, y + 5, 6, 4, c); break;            /* calendar */
	case 9: zdisc(x, y - 5, 11, c); zrect(x - 5, y + 4, 10, 7, c); zrect(x - 4, y + 13, 8, 3, c); break;                                                                                        /* light */
	case 10: ZP(0, -18, 15, -9, 15, 9, 0, 18, -15, 9, -15, -9); zline(x, y - 9, x - 9, y + 7, 2, bg); zline(x - 9, y + 7, x + 9, y + 7, 2, bg); zline(x + 9, y + 7, x, y - 9, 2, bg); break;    /* dice */
	case 12: zdisc(x, y - 1, 16, c); zdisc(x, y - 1, 12, bg); zrect(x - 16, y + 2, 32, 14, bg); zrrect(x - 17, y - 1, 9, 16, 4, c); zrrect(x + 8, y - 1, 9, 16, 4, c); break;                    /* headphones */
	case 40: zdisc(x - 2, y + 1, 16, c); zdisc(x + 6, y - 5, 13, bg); break;                                                                                                                   /* moon */
	case 30: case 31: case 32: case 33: if (MIT_GERAETE) geraet_sign(n - 30, x, y, c, bg); break;
	case 20: case 21: case 22: if (MIT_SPIELE) game_picture(n - 20, x, y, zoom, c, bg); break;                                                                                                    /* the games */
	default: for (i = 0; i < 360; i += 45) zline16(x * 16, y * 16, x * 16 + isin(i) * 13 / 1024, y * 16 - icos(i) * 13 / 1024, 7 * 16, c); zdisc(x, y, 11, c); zdisc(x, y, 5, bg);              /* gear */
	}
}

/* The tools, in the order of the page. The stopwatch is behind the timer, 12 have room. A new tool is one line here. pic: see sign(). nr: never used twice, it can be kept in flash */
enum { SHELF = 70, PLAYER, HSLEEP, HSTOP };              /* the pages of hoeren.h */
typedef struct { const char *name; uint8_t pic; uint16_t col; uint8_t to, nr; } Kachel;
static const Kachel KACHEL[] = {
#if MIT_HOEREN
	{"Hören",    12, GREEN,  SHELF,  12},
#endif
#if MIT_WECKER
	{"Wecker",    0, CORAL,  ALARMS,  0},
#endif
	{"Timer",     1, BLUE,   TIMER,   1},
	{"Licht",     9, YELLOW, LIGHT,   9},
#if MIT_NOTIZEN
	{"Notizen",   5, VIOLET, NOTE,    5},
#endif
#if MIT_WUERFEL
	{"Würfel",   10, CORAL,  DICE,   10},
#endif
	{"Kalender",  8, BLUE,   CAL,     8},
#if MIT_RECHNER
	{"Rechner",   7, GREEN,  CALC,    7},
#endif
	{"Optionen", 11, SLATE,  OPTS,   11},
#if MIT_FOKUS
	{"Fokus",    40, GREEN,  FOKUS,  FOKUS_NR},
#endif
#if MIT_STOPPUHR
	{"Stoppuhr",  2, BLUE,   STOPW,   2},
#endif
#if MIT_TASCHE
	{"Tasche",    4, VIOLET, PACK,    4},
#endif
#if MIT_SCHRITTE
	{"Schritte",  3, YELLOW, STEPS,   3},
#endif
#if MIT_MEMO
	{"Sprache",   6, CORAL,  MEMO,    6},
#endif
#if MIT_KLAVIER
	{"Klavier",  32, BLUE,   TASTEN, 15},
#endif
#if MIT_METRONOM
	{"Metronom", 31, GREEN,  METRO,  14},
#endif
#if MIT_ATMEN
	{"Atmen",    33, VIOLET, ATMEN,  16},
#endif
#if MIT_WAAGE
	{"Waage",    30, GREEN,  WAAGE,  13},
#endif
#if MIT_MUEHLE
	{"Mühle",    20, GREEN,  MUEHLE, 20},
#endif
#if MIT_VIER
	{"Vier",     21, BLUE,   VIER,   21},
#endif
#if MIT_CODEWORT
	{"Codewort", 22, VIOLET, WORTE,  22},
#endif
};
static int is_tool(int s) { int i; for (i = 0; i < COUNT(KACHEL); i++) if (KACHEL[i].to == s) return 1; return 0; }      /* the button leads back to the tools */
static const char *word_of(int k, int v)
{
	return k == Q_ARTICLE ? ART[v] : k == Q_ENGLISH ? T(WORT[v].en) : k == Q_FRENCH ? T(WORT[v].fr) : k == Q_FLAG ? T(LAND[v].name) : k == Q_CITY ? T(LAND[v].stadt) :
	       v == 0 ? T(FRAGE[qa].ja) : v == 1 ? T(FRAGE[qa].nein1) : T(FRAGE[qa].nein2);
}
static void opt_text(char *b, int v)
{
	if (kind == Q_CLOCK) hm(b, v / 60, v % 60);
	else if (kind <= Q_MUL || kind == Q_SERIES) num(b, v);
	else if (kind == Q_LETTER) { b[0] = (char)v; b[1] = 0; }
	else put(b, word_of(kind, v));
}
static void equation(char *b, int full)
{
	char *p = put(num(b, qa), kind == Q_MUL ? " × " : kind == Q_SUB ? " − " : " + "); p = num(p, qb);
	if (full) num(put(p, " = "), kind == Q_MUL ? qa * qb : kind == Q_SUB ? qa - qb : qa + qb);
}
static void spoken(char *b)                               /* so sagt man die Uhrzeit */
{
	char *p = put(b, "Man sagt: "); int n = qa % 12 + 1;
	if (qb == 0) put(num(p, qa), " Uhr");
	else if (qb == 30) num(put(p, "halb "), n);
	else if (qb == 15) num(put(p, "Viertel nach "), qa);
	else if (qb == 45) num(put(p, "Viertel vor "), n);
	else num(put(num(p, qa), " Uhr "), qb);
}

static void puzzle_row(int solved)
{
	int i; char b[8];
	if (kind == Q_SERIES) for (i = 0; i < 5; i++) { int x = 24 + i * 48, q = i == 4; if (q) rrect(x - 23, 72, 46, 40, 10, solved ? GREEN : YELLOW); if (q && !solved) text(x, 92, "?", &F26, INK, 1); else { num(b, qs[i]); text(x, 92, b, qs[4] > 99 || qs[0] > 99 ? &F18 : &F26, q ? WHITE : INK, 1); } }
	else if (kind == Q_PATTERN) for (i = 0; i < 6; i++) { int x = 20 + i * 40; if (i == 5) rrect(x - 19, 73, 38, 38, 8, solved ? MIST : INK); if (i == 5 && !solved) text(x, 92, "?", &F26, WHITE, 1); else shape(qs[i], x, 92, 15); }
	else if (kind == Q_ODD) for (i = 0; i < 3; i++) { int x = 42 + i * 78; rrect(x - 36, 56, 72, 76, 14, solved && i == answer ? MIST : WHITE); shape(qs[i], x, 94, 24); }
	else for (i = 0; i < 4; i++) { int x = i % 2 ? 160 : 80, y = 66 + i / 2 * 56; if (i == 3) rrect(x - 27, y - 26, 54, 52, 10, solved ? MIST : INK); if (i == 3 && !solved) text(x, y, "?", &F26, WHITE, 1); else shape(qs[i], x, y, 20); if (i % 2 == 0) { int cx = 120, cy = y; uint16_t col = SLATE; int j = i; rect(106, y - 2, 18, 4, col); P(4, -8, 4, 8, 15, 0); i = j; } }
}

static void draw_help(void)
{
	char b[48], *p; int i, j;
	rect(0, 0, W, H, PAPER);
	if (app == CLOCK) {
		clock_face(66, 72, 60, qa, qb, 1);
		hm(b, qa, qb); text(186, 48, b, &F26, INK, 1);
		text(186, 80, "Rot: Stunde", &F14, CORAL, 1); text(186, 100, "Blau: Minuten", &F14, BLUE, 1);
		spoken(b); text(120, 157, b, fit(b, 226) == &F26 ? &F18 : fit(b, 226), INK, 1);
	} else if (app == NUMBERS) {
		equation(b, 1); text(120, 32, b, &F26, INK, 1);
		if (kind == Q_MUL) {
			int s = qa > 7 ? 11 : 13;
			for (j = 0; j < qa; j++) for (i = 0; i < qb; i++) disc(120 - (qb - 1) * s / 2 + i * s, 112 - (qa - 1) * s / 2 + j * s, s / 2 - 1, j & 1 ? BLUE : CORAL);
		} else if (kind == Q_ADD && qa + qb <= 20) {
			for (i = 0; i < qa + qb; i++) disc(30 + i % 10 * 20, 88 + i / 10 * 26, 8, i < qa ? BLUE : CORAL);
			text(120, 156, "Zähle alle zusammen.", &F14, SLATE, 1);
		} else if (kind == Q_SUB && qa <= 20) {
			for (i = 0; i < qa; i++) { int x = 30 + i % 10 * 20, y = 88 + i / 10 * 26; disc(x, y, 8, i < qa - qb ? BLUE : MIST); if (i >= qa - qb) line(x - 5, y + 5, x + 5, y - 5, 2, CORAL); }
			text(120, 156, "Die gestrichenen fallen weg.", &F14, SLATE, 1);
		} else if (kind == Q_ADD) {
			int t = qa / 10 * 10 + qb / 10 * 10, o = qa % 10 + qb % 10;
			p = put(num(put(b, "Zehner: "), qa / 10 * 10), " + "); num(put(num(p, qb / 10 * 10), " = "), t); text(120, 76, b, &F18, BLUE, 1);
			p = put(num(put(b, "Einer: "), qa % 10), " + "); num(put(num(p, qb % 10), " = "), o); text(120, 108, b, &F18, CORAL, 1);
			p = put(num(b, t), " + "); num(put(num(p, o), " = "), t + o); text(120, 142, b, &F18, INK, 1);
		} else {
			int t = (qb + 9) / 10 * 10; if (t > qa) t = qa;
			text(120, 70, "Zähle hoch:", &F14, SLATE, 1);
			p = put(num(put(b, "von "), qb), " bis "); num(put(num(p, t), ": "), t - qb); text(120, 96, b, &F18, BLUE, 1);
			p = put(num(put(b, "von "), t), " bis "); num(put(num(p, qa), ": "), qa - t); text(120, 122, b, &F18, CORAL, 1);
			p = put(num(b, t - qb), " + "); num(put(num(p, qa - t), " = "), qa - qb); text(120, 150, b, &F18, INK, 1);
		}
	} else if (app == WORDS) {
		word_pic(qa, 120, 54);
		p = put(put(b, ART[WORT[qa].art]), " "); put(p, T(WORT[qa].de)); text(120, 120, b, &F26, INK, 1);
		put(put(b, "Englisch: "), T(WORT[qa].en)); text(120, 146, b, &F14, BLUE, 1);
		put(put(b, "Französisch: "), T(WORT[qa].fr)); text(120, 166, b, &F14, CORAL, 1);
	} else if (MIT_KNOBELN && app == PUZZLE) {
		static const char *const PAIR[] = {"Die Form ändert sich.", "Die Farbe ändert sich.", "Aus klein wird groß.", "Größe und Farbe ändern sich."};
		static const char *const ODD[] = {"Die Form ist anders.", "Die Farbe ist anders.", "Die Größe ist anders."};
		text(120, 24, "So passt es:", &F18, INK, 1); puzzle_row(1);
		if (kind == Q_SERIES) {
			int d = qs[1] - qs[0];
			if (qrule == 2) put(b, "Immer das Doppelte."); else if (qrule == 3) put(b, "Erst plus 1, dann plus 2, plus 3 ..."); else { p = put(b, d < 0 ? "Immer minus " : "Immer plus "); put(num(p, d < 0 ? -d : d), "."); }
			text(120, 146, b, fit(b, 230) == &F26 ? &F18 : fit(b, 230), INK, 1);
		} else { const char *w = kind == Q_PATTERN ? qrule ? "Form und Farbe wechseln getrennt." : "Das Muster fängt neu an." : kind == Q_ODD ? ODD[qrule] : PAIR[qrule]; text(120, 162, w, text_w(w, &F18) > 222 ? &F14 : &F18, INK, 1); }
	} else {
		rect(0, 0, W, 40, picked == answer ? GREEN : INK); text(120, 20, picked == answer ? "Genau!" : "Die Antwort:", &F18, WHITE, 1);
		if (kind == Q_FACT) { const char *a = T(FRAGE[qa].ja); text(120, 66, a, fit(a, 228), INK, 1); wrap(120, 100, 224, 23, T(FRAGE[qa].mehr), &F18, SLATE); }
		else { flag(qa, 66, 56, 108, 66); text(120, 143, T(LAND[qa].name), &F18, INK, 1); put(put(b, "Hauptstadt: "), T(LAND[qa].stadt)); text(120, 166, b, &F14, SLATE, 1); }
	}
	rrect(50, 184, 140, 44, 22, INK); text(120, 206, "Weiter", &F18, WHITE, 1);
}

static void draw_task(void)
{
	if (!MIT_LERNEN) return;
	char b[48]; int i, n = TASKS[sv.tasks_i], step = n > 8 ? 14 : 18;
	if (explaining()) { draw_help(); return; }
	rect(0, 0, W, H, PAPER);
	for (i = 0; i < n; i++) disc(120 - (n - 1) * step / 2 + i * step, 11, 4, i < sv.pos ? INK : i == sv.pos ? CORAL : MIST);
	if (app == KNOW) {
		if (kind == Q_FACT) wrap(120, 40, 226, 23, T(FRAGE[qa].frage), &F18, INK);
		else { flag(qa, 14, 34, 96, 60); if (kind == Q_FLAG) wrap(178, 52, 110, 23, "Welches Land?", &F18, INK); else { wrap(178, 48, 118, 22, T(LAND[qa].name), text_w(T(LAND[qa].name), &F18) > 118 ? &F14 : &F18, INK); text(178, 74, "Hauptstadt?", &F14, SLATE, 1); } }
		for (i = 0; i < 3; i++) { opt_text(b, opt[i]); rrect(8, 109 + i * 44, 224, 40, 12, BLUE); text(120, 129 + i * 44, b, &F18, WHITE, 1); }
		return;
	}
	if (MIT_KNOBELN && app == PUZZLE) {
		text(120, 34, kind == Q_ODD ? "Was passt nicht dazu?" : kind == Q_PAIR ? "Was fehlt?" : "Wie geht es weiter?", &F18, INK, 1);
		if (kind == Q_ODD) {
			for (i = 0; i < 3; i++) { int x = 6 + i * 78; rrect(x, 64, 72, 110, 14, picked == i ? GREEN : BLUE); rrect(x + 4, 68, 64, 102, 11, WHITE); shape(qs[i], x + 36, 119, 25); }
			text(120, 206, "Tippe darauf.", &F14, SLATE, 1); return;
		}
		puzzle_row(0);
		if (kind != Q_SERIES) { for (i = 0; i < 3; i++) { int x = 6 + i * 78; rrect(x, 176, 72, 58, 14, picked == i ? GREEN : BLUE); rrect(x + 4, 180, 64, 50, 11, WHITE); shape(opt[i], x + 36, 205, 19); } return; }
	} else if (app == CLOCK) clock_face(120, 96, 72, qa, qb, 1);
	else if (app == NUMBERS) { equation(b, 0); text(120, 92, b, text_w(b, &F44) > 224 ? &F26 : &F44, INK, 1); }
	else {
		const char *w = T(WORT[qa].de);
		word_pic(qa, 120, 70);
		if (kind == Q_LETTER) {
			int l = 0, x; char c[2] = {0, 0};
			while (w[l]) l++;
			for (i = 0, x = 120 - (l - 1) * 13; i < l; i++, x += 26) {
				if (i == qhole && picked < 0) { rrect(x - 11, 130, 22, 32, 5, YELLOW); continue; }
				c[0] = w[i]; text(x, 146, c, &F26, i == qhole ? GREEN : INK, 1);
			}
		} else if (kind == Q_ARTICLE) {
			int tw = text_w(w, &F26), x = 120 - (tw + 56) / 2;
			if (picked < 0) rrect(x, 130, 48, 32, 5, YELLOW); else text(x + 24, 146, ART[WORT[qa].art], &F26, GREEN, 1);
			text(x + 56, 146, w, &F26, INK, 0);
		} else { put(put(b, w), kind == Q_ENGLISH ? " auf Englisch?" : " auf Französisch?"); text(120, 146, b, fit(b, 228) == &F26 ? &F18 : fit(b, 228), INK, 1); }
	}
	{ const Font *f = &F26, *g;                              /* one size for all three answers */
	for (i = 0; i < 3; i++) { opt_text(b, opt[i]); g = fit(b, 66); if (g->cap < f->cap) f = g; }
	for (i = 0; i < 3; i++) {
		int x = 6 + i * 78, on = picked == i;
		rrect(x, 178, 72, 56, 14, on ? GREEN : BLUE);
		opt_text(b, opt[i]); text(x + 36, 206, b, f, WHITE, 1);
	} }
}

static void draw_wait(int done)
{
	if (!(MIT_LERNEN || MIT_FARBCODE)) return;
	char b[40];
	rect(0, 0, W, H, SKY);
	picture(0, 182, 58, 0); ellipse(60, 226, 150, 88, GREEN); ellipse(210, 236, 120, 84, RGB(0x2BA36D)); rect(0, 200, W, 40, GREEN); picture(4, 58, 96, 0);
	if (done) put(num(b, TASKS[sv.tasks_i]), " Aufgaben geschafft"); else put(b, "Zeit für eine Pause");
	text(120, 163, b, &F18, WHITE, 1);
	text(120, 191, T(PAUSE[(sv.day * 3 + sv.rounds) % N_PAUSE]), &F18, YELLOW, 1);
	{ char *p = put(b, "Weiter "); back_text(p); if (day_full()) put(b, "Morgen geht es weiter"); }
	text(120, 219, b, &F14, WHITE, 1);
}

/* ---------- camera ---------- */
static int shots(void) { int i, n = 0; for (i = 0; i < NSHOT; i++) n += sv.shot[i].used; return n; }
static void pill(const char *s, uint16_t bg, uint16_t fg) { int w = text_w(s, &F14) + 20; rrect(232 - w, 6, w, 24, 12, bg); text(232 - w / 2, 18, s, &F14, fg, 1); }
static int cam_seed(void) { return (int)(ms / 9000 % 40) + cam_side * SELF; }
static void draw_cam(void)
{
	if (!MIT_KAMERA) return;
	char b[24];
	if (!has_camera) {
		rect(0, 0, W, H, INK); icon(0, 120, 80, WHITE, INK);
		wrap(120, 140, 210, 24, "Die Kamera lernt diese Uhr noch.", &F18, WHITE); return;
	}
	scene(cam_seed(), (int)(ms / 250 % 36), 176);
	if (MIT_KAMERA2 && !filming) { rrect(8, 6, 92, 34, 12, INK); text(54, 23, cam_side ? "zu mir" : "nach vorn", &F14, YELLOW, 1); }
	if (filming) { int s = (int)((ms - film_at) / 1000); put(num(b, 15 - s), " s"); pill(b, CORAL, WHITE); disc(20, 18, 7, CORAL); }
	else { int l = (cam_left() + 59) / 60; put(num(put(b, "noch "), l), " min"); pill(b, INK, WHITE); }
	rrect(6, 186, 72, 44, 22, PANEL); text(42, 208, film_mode ? "Film" : "Foto", &F14, YELLOW, 1);
	disc(120, 208, 27, WHITE); if (filming) rrect(110, 198, 20, 20, 4, CORAL); else disc(120, 208, 22, film_mode ? CORAL : MIST);
	rrect(162, 186, 72, 44, 22, PANEL); num(put(b, "Bilder "), shots()); text(198, 208, b, &F14, WHITE, 1);
}
static void draw_gallery(void)
{
	if (!MIT_KAMERA) return;
	char b[24]; Shot *s = &sv.shot[view];
	if (!shots()) { rect(0, 0, W, H, INK); text(120, 110, "Noch keine Bilder", &F18, WHITE, 1); return; }
	scene(s->seed, s->t + (playing ? (int)((ms - film_at) / 250) : 0), 176);
	num(put(num(b, view + 1), " von "), shots()); pill(b, INK, WHITE);
	if (s->secs && !playing) { int cx = 120, cy = 88, i; uint16_t col = CORAL; disc(cx, cy, 30, WHITE); P(-9, -15, -9, 15, 17, 0); }
	rrect(6, 186, 54, 44, 14, PANEL); { int cx = 33, cy = 208, i; uint16_t col = WHITE; P(7, -11, 7, 11, -10, 0); }
	rrect(180, 186, 54, 44, 14, PANEL); { int cx = 207, cy = 208, i; uint16_t col = WHITE; P(-7, -11, -7, 11, 10, 0); }
	rrect(68, 186, 104, 44, 14, PANEL); text(120, 208, "Löschen", &F18, YELLOW, 1);
}
static void take(int secs)
{
	if (!MIT_KAMERA) return;
	int i;
	for (i = NSHOT - 1; i > 0; i--) sv.shot[i] = sv.shot[i - 1];
	sv.shot[0].seed = (uint8_t)cam_seed(); sv.shot[0].t = (uint8_t)(ms / 250 % 36); sv.shot[0].secs = (uint8_t)secs; sv.shot[0].used = 1;
}
static void film_end(void) { if (!MIT_KAMERA) return; if (filming) { int s = (int)((ms - film_at) / 1000); filming = 0; take(s < 1 ? 1 : s); } }

/* ---------- tools ---------- */
static const char *const AMODE[] = {"aus", "Schultage", "täglich"};
static void header(const char *t, const char *btn) { text(12, 22, t, &F18, WHITE, 0); if (btn) { rrect(154, 6, 80, 32, 10, YELLOW); text(194, 22, btn, &F14, INK, 1); } }
static void draw_alarms(void)
{
	if (!MIT_WECKER) return;
	int i; char b[8];
	rect(0, 0, W, H, INK); header("Wecker", 0);
	for (i = 0; i < 3; i++) {
		int y = 44 + i * 65, on = sv.al[i].mode;
		rrect(4, y + 2, 232, 61, 12, PANEL);
		hm(b, sv.al[i].h, sv.al[i].m); text(16, y + 32, b, &F26, on ? WHITE : SLATE, 0);
		rrect(124, y + 13, 104, 40, 12, on ? GREEN : SLATE); text(176, y + 33, AMODE[sv.al[i].mode], &F14, WHITE, 1);
	}
}
static void plusminus(int x, int y, int up)
{
	int cx = x, cy = y, i; uint16_t col = WHITE;
	rrect(x - 44, y - 25, 88, 50, 12, BLUE);
	if (up) P(-14, 8, 14, 8, 0, -11); else P(-14, -8, 14, -8, 0, 11);
}
static void draw_alarmset(void)
{
	if (!MIT_WECKER) return;
	char b[8];
	rect(0, 0, W, H, INK); header("Wann?", "Fertig");
	plusminus(68, 72, 1); plusminus(172, 72, 1); plusminus(68, 208, 0); plusminus(172, 208, 0);
	num(b, sv.al[edit].h); text(68, 140, b, &F44, WHITE, 1); b[0] = (char)('0' + sv.al[edit].m / 10); b[1] = (char)('0' + sv.al[edit].m % 10); b[2] = 0; text(172, 140, b, &F44, WHITE, 1); text(120, 138, ":", &F44, WHITE, 1);
}
static void draw_ring(void)
{
	char b[8];
	rect(0, 0, W, H, YELLOW); if (ring_kind) sign(1, 120, 48, INK, YELLOW); else icon(2, 120, 48, INK, YELLOW); hm(b, hh, mi); text(120, 100, b, &F44, INK, 1);
	if (!ring_kind && hh < 11 && sv.name[0]) { char n[30]; put(put(n, os_name()), "!"); text(120, 131, "Guten Morgen,", &F18, INK, 1); text(120, 153, n, fit(n, 228), INK, 1); }
	else text(120, 142, ring_kind ? "Die Zeit ist um!" : hh < 11 ? "Guten Morgen!" : "Es ist so weit!", &F18, INK, 1);
	rrect(40, 172, 160, 52, 26, INK); text(120, 198, "Aus", &F26, WHITE, 1);
}
static const char KEYS[] = "789/456x123-C0=+";
static void draw_calc(void)
{
	if (!MIT_RECHNER) return;
	char b[40]; int i;
	rect(0, 0, W, H, INK);
	if (calc_err) put(b, calc_err == 1 ? "zu groß" : "geht nicht");
	else { char *p = num(b, fresh == 2 || !op || !fresh ? cur : acc); if (show_rem && rem_) num(put(p, " Rest "), rem_); }
	text(228, 24, b, text_w(b, &F26) > 200 ? &F18 : &F26, WHITE, 2);
	if (op) text(12, 24, op == '/' ? "÷" : op == 'x' ? "×" : op == '-' ? "−" : "+", &F26, YELLOW, 0);
	for (i = 0; i < 16; i++) {
		int x = i % 4 * 60, y = 48 + i / 4 * 48; char k = KEYS[i], c[2] = {k, 0};
		int sign = i % 4 == 3 || k == '=';
		rrect(x + 2, y + 2, 56, 44, 10, sign ? YELLOW : k == 'C' ? CORAL : PANEL);
		text(x + 30, y + 24, k == '/' ? "÷" : k == 'x' ? "×" : k == '-' ? "−" : c, &F26, sign ? INK : WHITE, 1);
	}
}
#define BIGGEST 999999999
static void calc_do(void)
{
	int32_t a = acc, b = cur; rem_ = 0; show_rem = 0;
	if (op == '+') a += b; else if (op == '-') a -= b;
	else if (op == 'x') { int32_t x = a < 0 ? -a : a, y = b < 0 ? -b : b; if (y && x > BIGGEST / y) calc_err = 1; else a *= b; }
	else if (op == '/') { if (!b) calc_err = 2; else { rem_ = a % b; a /= b; show_rem = 1; } }
	if (a > BIGGEST || a < -BIGGEST) calc_err = 1;
	cur = a;
}
static void calc_key(char k)
{
	if (!MIT_RECHNER) return;
	if (k == 'C' || calc_err) { acc = cur = rem_ = 0; op = 0; fresh = 2; calc_err = show_rem = 0; if (k < '0' || k > '9') return; }
	if (k >= '0' && k <= '9') {
		if (fresh) { cur = 0; fresh = 0; show_rem = 0; }
		if (cur <= BIGGEST / 10 - 1) cur = cur * 10 + k - '0';
	} else if (k == '=') { if (op && fresh != 1) { calc_do(); op = 0; } else op = 0; fresh = 2; }
	else { if (op && !fresh) calc_do(); acc = cur; op = k; fresh = 1; show_rem = 0; }
}
/* ---------- timer, stopwatch, steps ---------- */
static void button(int x, int y, int w, int h, const char *t, uint16_t bg, uint16_t fg) { rrect(x, y, w, h, 14, bg); text(x + w / 2, y + h / 2, t, w < 60 ? &F26 : &F18, fg, 1); }
static char *mmss(char *p, uint32_t s) { return hm(p, (int)(s / 60), (int)(s % 60)); }
static uint32_t timer_left(void) { return timer_on ? (int32_t)(timer_end - ms) > 0 ? timer_end - ms : 0 : sv.timer_s * 1000u; }
static uint32_t sw_time(void) { return sw_sum + (sw_on ? ms - sw_from : 0); }
static int tm_sel;                                       /* the field that minus and plus change: 0 minutes, 1 seconds */
static void timer_fields(void)                           /* the time to set, two fields in the middle of the red one */
{
	int i; rect(54, 64, 132, 48, CORAL);
	for (i = 0; i < 2; i++) { char b[4]; int v = i ? sv.timer_s % 60 : sv.timer_s / 60; b[0] = (char)('0' + v / 10); b[1] = (char)('0' + v % 10); b[2] = 0; rrect(54 + i * 76, 64, 56, 48, 12, i == tm_sel ? YELLOW : INK); text(82 + i * 76, 88, b, &F26, i == tm_sel ? INK : WHITE, 1); }
	text(120, 87, ":", &F26, INK, 1);
}
static int timer_step(int x, int y)                      /* a minute, or five seconds. Also called again and again while the finger stays there. 1: something has changed */
{
	int v;
	if (timer_on || y < 178 || (x >= 66 && x < 174)) return 0;
	v = sv.timer_s + (x < 66 ? -1 : 1) * (tm_sel ? 5 : 60); sv.timer_s = (uint16_t)(v < 5 ? 5 : v > 3600 ? 3600 : v);
	timer_fields(); changed(54, 64, 132, 48); return 1;
}
static void pie(int cx, int cy, int r, int deg, uint16_t c)      /* a part of a disc, from the top to the right */
{
	int i, k; int16_t q[128];
	if (deg >= 360) { disc(cx, cy, r, c); return; }
	if (deg <= 0) return;
	q[0] = (int16_t)cx; q[1] = (int16_t)cy;
	for (i = 0, k = 1; i < deg; i += 6, k++) { q[2 * k] = (int16_t)(cx + isin(i) * r / 16384); q[2 * k + 1] = (int16_t)(cy - icos(i) * r / 16384); }
	q[2 * k] = (int16_t)(cx + isin(deg) * r / 16384); q[2 * k + 1] = (int16_t)(cy - icos(deg) * r / 16384); poly(q, k + 1, c);
}
static void draw_timer(void)                             /* a red field that gets smaller: no reading needed */
{
	char b[8]; uint32_t l = timer_left(), all = timer_on ? timer_len : l; int i;
	rect(0, 0, W, H, PAPER); disc(120, 88, 84, WHITE);
	for (i = 0; i < 12; i++) line16(1920 + isin(i * 30) * 78 / 1024, 1408 - icos(i * 30) * 78 / 1024, 1920 + isin(i * 30) * 83 / 1024, 1408 - icos(i * 30) * 83 / 1024, 40, SLATE);
	pie(120, 88, 74, (int)(l / 100 * 360 / (all / 100)), CORAL);
	if (timer_on) { mmss(b, (l + 999) / 1000); rrect(72, 68, 96, 40, 12, INK); text(120, 88, b, &F26, WHITE, 1); button(40, 186, 160, 48, "Stopp", INK, WHITE); }
	else { timer_fields(); button(6, 186, 56, 48, "−", BLUE, WHITE); button(70, 186, 100, 48, "Start", GREEN, WHITE); button(178, 186, 56, 48, "+", BLUE, WHITE); }
}
static void draw_stopw(void)
{
	if (!MIT_STOPPUHR) return;
	char b[16], *p; uint32_t t = sw_time();
	rect(0, 0, W, H, PAPER); sign(2, 120, 36, INK, PAPER);
	p = mmss(b, t / 1000); if (!sw_on && t) { *p++ = ','; *p++ = (char)('0' + t / 100 % 10); *p = 0; }
	text(120, 108, b, &F44, INK, 1);
	button(6, 178, 110, 56, sw_on ? "Stopp" : t ? "Weiter" : "Start", sw_on ? CORAL : GREEN, WHITE);
	button(124, 178, 110, 56, "Null", !sw_on && t ? BLUE : MIST, !sw_on && t ? WHITE : SLATE);
}
static void draw_steps(void)
{
	if (!MIT_SCHRITTE) return;
	char b[48], *p; uint32_t n = sv.steps, m = n * 9 / 20;     /* 45 cm for a child's step */
	rect(0, 0, W, H, GREEN); disc(120, 58, 40, WHITE); sign(3, 120, 58, GREEN, WHITE);
	if (!has_steps || !sv.steps_on) { wrap(120, 134, 200, 26, sv.steps_on ? "Die Uhr lernt das Zählen noch." : "Schritte sind aus.", &F18, WHITE); return; }
	p = b; if (n >= 1000) { p = num(p, (int)(n / 1000)); *p++ = '.'; n %= 1000; *p++ = (char)('0' + n / 100); *p++ = (char)('0' + n / 10 % 10); *p++ = (char)('0' + n % 10); *p = 0; } else num(p, (int)n);
	text(120, 134, b, &F44, WHITE, 1); text(120, 176, "Schritte heute", &F18, WHITE, 1);
	p = put(b, "Das sind etwa "); if (m >= 1000) { p = num(p, (int)(m / 1000)); *p++ = ','; *p++ = (char)('0' + m / 100 % 10); put(p, " km."); } else put(num(p, (int)(m / 10 * 10)), " Meter.");
	text(120, 206, b, &F14, WHITE, 1);
}

/* ---------- drawn notes ---------- */
static const uint32_t NCOL[] = {0xFFFFFF, 0x1B1A3A, 0xE5533D, 0x2C66D9};
static void note_row(int a, int b, int y)
{
	int x; rect(a * 2, y * 2 - TOP, (b - a + 1) * 2, 2, RGB(NCOL[note_col]));
	for (x = a; x <= b; x++) { uint8_t *q = &sv.note[note_page][(y * NW + x) / 4]; int s = x % 4 * 2; *q = (uint8_t)((*q & ~(3 << s)) | note_col << s); }
}
static void note_pen(int r, int b, int *l) { l[0] = r - (r == 1 && b < 0); l[1] = r - (r == 1 && b > 0); }      /* the pen for writing leans a little, the rubber is a square */
static void note_line(int x0, int y0, int x1, int y1) { if (!MIT_NOTIZEN) return; static const uint8_t R[2][3] = {{4, 5, 7}, {1, 2, 4}}; brush(x0, y0, x1, y1, R[!!note_col][nthick], NH, note_col && nthick ? round_pen : note_pen, note_row); }
/* The same way as on the painted clock face: the whole glass is paper, and one round button opens the tools */
static void note_button(int show)
{
	if (!MIT_NOTIZEN) return;
	if (show) { disc(NBX, NBY, 22, note_col == 1 ? SLATE : INK); disc(NBX, NBY, 20, WHITE); if (note_col) disc(NBX, NBY, nthick == 0 ? 6 : nthick == 1 ? 10 : 15, RGB(NCOL[note_col])); else { rrect(NBX - 13, NBY - 11, 26, 22, 6, YELLOW); rect(NBX - 13, NBY - 2, 26, 3, INK); } }
	else points(sv.note[note_page], NW, 2, NCOL, (NBX - 24) / 2, (NBY - 24 + TOP) / 2, (NBX + 24) / 2, (NBY + 24 + TOP) / 2);
	changed(NBX - 24, NBY - 24, 48, 48);
}
static void draw_note(void)
{
	if (!MIT_NOTIZEN) return;
	int i; char b[8]; whole = 1;
	points(sv.note[note_page], NW, 2, NCOL, 0, 0, NW, ntools ? (104 + TOP) / 2 : NH);
	if (!ntools) { note_button(1); return; }
	rect(0, 104, W, H + TOP - 104, INK);
	for (i = 1; i < 4; i++) { int x = i * 60 - 30; if (note_col == i) disc(x, 128, 20, WHITE); disc(x, 128, 17, i == 1 ? SLATE : RGB(NCOL[i])); if (i == 1) disc(x, 128, 15, INK); }
	if (!note_col) rrect(187, 108, 46, 40, 10, WHITE);
	rrect(191, 112, 38, 32, 8, YELLOW); rect(191, 124, 38, 4, INK);                     /* rubber */
	for (i = 0; i < NNOTE; i++) { num(put(b, "Seite "), i + 1); rrect(4 + i * 78, 154, 74, 34, 10, i == note_page ? BLUE : PANEL); text(41 + i * 78, 171, b, &F14, WHITE, 1); }
	rrect(4, 194, 72, 44, 12, PANEL); disc(40, 216, nthick == 0 ? 4 : nthick == 1 ? 9 : 16, WHITE);
	rrect(80, 194, 76, 44, 12, nsure ? CORAL : PANEL); text(118, 216, nsure ? "Sicher?" : "Leeren", &F14, nsure ? WHITE : CORAL, 1);
	rrect(160, 194, 76, 44, 12, GREEN); text(198, 216, "Zurück", &F18, WHITE, 1);
}
static void note_tap(int x, int y)
{
	int i;
	if (!ntools) { ntools = 1; nsure = 0; return; }        /* only the round button comes here, everything else is drawing */
	if (y >= 190 && x >= 78 && x < 158) { if (!nsure) { nsure = 1; return; } for (i = 0; i < NW * NH / 4; i++) sv.note[note_page][i] = 0; ntools = nsure = 0; return; }      /* only this page, and it asks once */
	nsure = 0;
	if (y < 104) ntools = 0;
	else if (y < 150) { note_col = (x / 60 + 1) & 3; ntools = 0; }
	else if (y < 190) { note_page = x / 80 > 2 ? 2 : x / 80; ntools = 0; }
	else if (x < 78) nthick = (nthick + 1) % 3;
	else screen = TOOLS;
}

/* ---------- voice memo ---------- */
static int memos(void) { int i, n = 0; for (i = 0; i < NMEMO; i++) n += sv.memo[i].used; return n; }
static void voice_end(void)
{
	if (!MIT_MEMO) return;
	if (voice == 1) {
		int i, k, s = (int)((ms - voice_at) / 1000); Memo m;
		m.used = 1; m.secs = (uint8_t)(s < 1 ? 1 : s > MEMO_MAX ? MEMO_MAX : s); m.h = (uint8_t)hh; m.m = (uint8_t)mi; m.d = (uint8_t)dd; m.mo = (uint8_t)mo;
		m.slot = (uint8_t)mview;
		for (k = memos(), i = k < NMEMO ? k : NMEMO - 1; i > 0; i--) sv.memo[i] = sv.memo[i - 1];
		sv.memo[0] = m; mview = 0; dirty = 1;
	}
	voice = 0;
}
static void voice_start(void)                            /* the newest recording gets a free place in the storage */
{
	if (!MIT_MEMO) return;
	int i, s; for (s = 0; s < NMEMO; s++) { for (i = 0; i < NMEMO; i++) if (sv.memo[i].used && sv.memo[i].slot == s) break; if (i == NMEMO) break; }
	memo_bad = 0; if (s < NMEMO) { mview = s; voice = 1; voice_at = ms; }
}
static void draw_memo(void)
{
	if (!MIT_MEMO) return;
	char b[32], *p; int n = memos(), s = (int)((ms - voice_at) / 1000), i;
	if (voice == 1) {                                   /* everybody around can see that it records */
		rect(0, 0, W, H, CORAL); text(120, 34, "Aufnahme läuft", &F18, WHITE, 1);
		disc(120, 112, 58, WHITE); rrect(98, 90, 44, 44, 8, CORAL);
		put(num(put(b, "noch "), MEMO_MAX - s), " s"); text(120, 204, b, &F26, WHITE, 1); return;
	}
	rect(0, 0, W, H, INK);
	if (!has_voice || !sv.memo_on) { sign(6, 120, 70, WHITE, INK); wrap(120, 128, 210, 26, sv.memo_on ? "Die Uhr lernt das Aufnehmen noch." : "Sprachmemos sind aus.", &F18, WHITE); return; }
	if (n < NMEMO) { disc(120, 56, 44, WHITE); disc(120, 56, 37, CORAL); sign(6, 120, 56, WHITE, CORAL); text(120, 118, memo_bad ? "Das ging gerade nicht." : "Tippen und sprechen", &F14, memo_bad ? YELLOW : MIST, 1); }
	else wrap(120, 44, 200, 26, "Alles voll. Lösche zuerst eine.", &F18, YELLOW);
	if (!n) return;
	if (mview >= n) mview = 0;
	{ const Memo *m = &sv.memo[mview]; p = num(b, m->d); p = put(p, ". "); p = put(p, MON[m->mo]); p = put(p, ", "); p = hm(p, m->h, m->m); p = put(p, ", "); put(num(p, m->secs), " s"); }
	rrect(4, 136, 232, 46, 12, PANEL); text(120, 159, b, &F14, WHITE, 1);
	rrect(4, 188, 56, 46, 12, PANEL); { int cx = 32, cy = 211; uint16_t col = WHITE; P(7, -11, 7, 11, -10, 0); }
	rrect(66, 188, 56, 46, 12, GREEN); if (voice == 2) rect(86, 203, 16, 16, WHITE); else { int cx = 94, cy = 211; uint16_t col = WHITE; P(-8, -12, -8, 12, 12, 0); }
	rrect(128, 188, 46, 46, 12, PANEL); line(143, 203, 159, 219, 4, CORAL); line(159, 203, 143, 219, 4, CORAL);
	rrect(180, 188, 56, 46, 12, PANEL); { int cx = 208, cy = 211; uint16_t col = WHITE; P(-7, -11, -7, 11, 10, 0); }
}
static int hear_night(void);
static int night_way(int n)                              /* the buttons on the night light, from the bottom to the top. 0: no more */
{
	if (has_phone && !n--) return PEOPLE;
	if (focusing()) return 0;                            /* no books and no breathing */
	if (hear_night() && !n--) return SHELF;
	return geraet_abend() && !n ? ATMEN : 0;
}
static void draw_nlight(void)                            /* in school mode. At night: night_light() in nacht.h */
{
	char b[24]; if (!MIT_SCHULE) return;
	rect(0, 0, W, H, PAPER); hm(b, hh, mi); text(120, 74, b, &F44, INK, 1); put(hm(put(b, "Schule bis "), sv.s_to / 60, sv.s_to % 60), " Uhr"); text(120, 124, b, &F18, SLATE, 1);
	rrect(20, 166, 200, 62, 22, GREEN); text(120, 197, "Eltern anrufen", &F18, WHITE, 1);
}

/* ---------- dice: W4 to W20, up to five at once. Shake the watch or tap. The sum waits behind the button "Resultat", so that
 * the children can work it out first (dice_sum: 1 it was asked for, every throw hides it again) ---------- */
static const uint8_t SIDES[] = {4, 6, 8, 10, 12, 20};
static int dext[4];
static void one_die(int k, int cx, int cy, int r, int deg, int value, uint16_t col, uint16_t fg)
{
	static const int8_t FORM[6][13] = {{3, 0, -64, 64, 48, -64, 48}, {4, -51, -51, 51, -51, 51, 51, -51, 51}, {4, 0, -64, 51, 0, 0, 64, -51, 0}, {6, 0, -64, 64, -11, 64, 13, 0, 64, -64, 13, -64, -11},
		{5, 0, -64, 61, -19, 38, 51, -38, 51, -61, -19}, {6, 0, -64, 55, -32, 55, 32, 0, 64, -55, 32, -55, -32}};
	int i, n = FORM[k][0], s = isin(deg), c = icos(deg); int16_t p[12]; char b[4];
	dext[0] = dext[1] = 999; dext[2] = dext[3] = -999;     /* the box around it */
	if (k == 1 && deg % 90 == 0) { rrect(cx - r * 4 / 5, cy - r * 4 / 5, r * 8 / 5, r * 8 / 5, r / 5, col); dext[0] = cx - r * 4 / 5; dext[1] = cy - r * 4 / 5; dext[2] = dext[0] + r * 8 / 5; dext[3] = dext[1] + r * 8 / 5; }
	else {
		for (i = 0; i < n; i++) { int x = FORM[k][1 + 2 * i] * r / 64, y = FORM[k][2 + 2 * i] * r / 64; p[2 * i] = (int16_t)(cx + (x * c - y * s) / 16384); p[2 * i + 1] = (int16_t)(cy + (x * s + y * c) / 16384); }
		poly(p, n, col);
		for (i = 0; i < 2 * n; i++) { if (p[i] < dext[i & 1]) dext[i & 1] = p[i]; if (p[i] >= dext[(i & 1) + 2]) dext[(i & 1) + 2] = p[i] + 1; }
	}
	if (value) num(b, value); else { b[0] = '?'; b[1] = 0; }
	text(cx, cy + (k == 0 && deg == 0 ? r / 4 : 0), b, r > 40 ? &F44 : r > 25 ? &F26 : &F18, fg, 1);
}
#define TABLE 154                                        /* the dice fly in the upper part of the glass, down to this row */
#define STEP 16                                          /* the flight goes on in steps of 16 ms, however long a picture takes */
#define FORCE 8000                                       /* 1 g moves a die with so many pixels per second and second */
#define FASTEST 1100                                     /* pixels per second */
static int rolling(void) { return MIT_WUERFEL && (has_throw == 1 || has_throw == 3); }
static void die_place(int i, int *x, int *y, int *r)     /* where a die lies when it is still */
{
	int n = sv.dice;
	if (n == 5) { *x = i < 3 ? 46 + i * 74 : 83 + (i - 3) * 74; *y = i < 3 ? 10 : 70; *r = 28; return; }      /* three above two */
	*x = n == 1 ? 120 : n == 2 ? 64 + i * 112 : n == 3 ? 44 + i * 76 : 32 + i * 59; *y = n == 1 ? 72 : 58; *r = n == 1 ? 64 : n == 2 ? 48 : n == 3 ? 35 : 28;
}
static int fly_r(void) { int x, y, r; die_place(0, &x, &y, &r); return r > 36 ? 36 : r; }
static int reach(void) { static const uint8_t R[] = {80, 73, 64, 66, 64, 64}; return fly_r() * R[sv.die] / 64 + 1; }     /* from the centre to the farthest corner */
/* The result is drawn by the random generator at the last push, the flight is only the picture of it. So every side stays equally likely */
static void kick(int vx, int vy, int wild, uint32_t t)
{
	if (!MIT_WUERFEL) return;
	int i, x, y, r;
	rnd_s ^= t * 2654435761u; if (!rnd_s) rnd_s = 1;      /* the moment of the hand decides */
	dice_sum = 0;
	for (i = 0; i < NDICE; i++) {
		thrown[i] = 1 + (int)rnd(SIDES[sv.die]);
		if (!rolling()) { die_place(i, &x, &y, &r); dpx[i] = x * 16; dpy[i] = y * 16; dvx[i] = dvy[i] = dang[i] = 0; dface[i] = thrown[i]; }
		if (has_throw != 1) dsize[i] = fly_r();
		if (wild) { dvx[i] += vx + (int)rnd(2 * (uint32_t)wild + 1) - wild; dvy[i] += vy + (int)rnd(2 * (uint32_t)wild + 1) - wild; dspin[i] = (int)rnd(1441) - 720; }
	}
	if (!rolling()) step_at = t;
	has_throw = 1; kick_at = t; active_at = ms; moved = 1;
}
static void throw_dice(void) { if (!rolling()) kick(0, 0, 700, ms); }
static int wall(int *p, int *v, int low, int high)       /* 1 if a die has hit it */
{
	int side = *p < low ? -1 : *p > high ? 1 : 0, s = *v * side;
	if (!side) return 0;
	*p = side < 0 ? low : high;
	if (s <= 0) return 0;                                /* on its way back already */
	*v = s > 200 ? -*v * 3 / 4 : 0; return s > 200;      /* a slow one stays at the wall */
}
static void fly(uint32_t t)                              /* moves the dice on to the time t */
{
	if (!MIT_WUERFEL) return;
	int i, j, r = fly_r(), e = reach() * 16, near = r * 15 / 8;
	if (!rolling()) return;
	if ((int32_t)(t - step_at) > 500) step_at = t - 500;
	for (; (int32_t)(t - step_at) >= STEP; ) {
		int calm, fast = 0, hit = 0, rub;
		step_at += STEP; calm = (int)(step_at - kick_at); moved = 1;
		if (has_throw == 3) {                             /* each one rolls to its place, in 220 ms */
			int left = 220 - calm + STEP, x, y, z;
			if (left <= STEP) { has_throw = 2; return; }
			for (i = 0; i < sv.dice; i++) { die_place(i, &x, &y, &z); dpx[i] += (x * 16 - dpx[i]) * STEP / left; dpy[i] += (y * 16 - dpy[i]) * STEP / left; dsize[i] += (z - dsize[i]) * STEP / left; dang[i] -= (dang[i] > 180 ? dang[i] - 360 : dang[i]) * STEP / left; if (dang[i] >= 360) dang[i] -= 360; }
			continue;
		}
		rub = calm > 450 ? 63 : 15;                       /* rubs little while the hand moves, much when it rests: 1/1024 of the speed in a step */
		if ((int32_t)(step_at - motion_at) > 100) { push_x = push_x * 3 / 4; push_y = push_y * 3 / 4; }      /* the sensor is silent */
		for (i = 0; i < sv.dice; i++) {
			int m = FORCE * STEP / 1000 * (17 - i), v;        /* the watch goes one way, the dice stay behind, and not all in the same way */
			dvx[i] -= push_x * m / 16000 + dvx[i] * rub / 1024; dvy[i] -= push_y * m / 16000 + dvy[i] * rub / 1024; dspin[i] -= dspin[i] * rub / 1024;
			if (dvx[i] > FASTEST) dvx[i] = FASTEST;
			if (dvx[i] < -FASTEST) dvx[i] = -FASTEST;
			if (dvy[i] > FASTEST) dvy[i] = FASTEST;
			if (dvy[i] < -FASTEST) dvy[i] = -FASTEST;
			dpx[i] += dvx[i] * 262 / 1024; dpy[i] += dvy[i] * 262 / 1024; dang[i] += dspin[i] * STEP / 1024; if (dang[i] < 0) dang[i] += 360; if (dang[i] >= 360) dang[i] -= 360;
			for (j = 0; j < i; j++) {                      /* two dice meet: they swap their speed and step apart */
				int dx = (dpx[i] - dpx[j]) / 16, dy = (dpy[i] - dpy[j]) / 16, ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy, d = ax > ay ? ax + ay * 3 / 8 : ay + ax * 3 / 8;
				if (d >= near) continue;
				if ((dvx[i] - dvx[j]) * dx + (dvy[i] - dvy[j]) * dy < 0) { v = dvx[i]; dvx[i] = dvx[j]; dvx[j] = v; v = dvy[i]; dvy[i] = dvy[j]; dvy[j] = v; hit |= 1 << i | 1 << j; }
				if (!d) dx = d = 1;
				v = (near - d) * 8 / d; dpx[i] += dx * v; dpy[i] += dy * v; dpx[j] -= dx * v; dpy[j] -= dy * v;
			}
		}
		for (i = 0; i < sv.dice; i++) {
			int v;
			if (wall(&dpx[i], &dvx[i], e, W * 16 - e) | wall(&dpy[i], &dvy[i], e - TOP * 8, TABLE * 16 - e)) hit |= 1 << i;
			v = (dvx[i] < 0 ? -dvx[i] : dvx[i]) + (dvy[i] < 0 ? -dvy[i] : dvy[i]); if (v > fast) fast = v;
			if (hit >> i & 1 && v > 60) { dspin[i] = dspin[i] > 0 ? -(int)rnd(900) : (int)rnd(900); dface[i] = 1 + (int)rnd(SIDES[sv.die]); }
		}
		if ((calm > 500 && fast < 70) || calm > 2000) { has_throw = 3; kick_at = step_at; for (i = 0; i < NDICE; i++) dface[i] = thrown[i]; }
	}
}
static void on_table(int x, int y, int x1, int y1) { int *b = dbox[nbox++]; b[0] = x; b[1] = y; b[2] = x1 - x; b[3] = y1 - y; changed(b[0], b[1], b[2], b[3]); }
#define RESX 60                                          /* the button "Resultat", below the dice */
#define RESY 114
#define RESH 32
static int result_at(int x, int y) { return has_throw == 2 && sv.dice > 1 && x >= RESX - 4 && x < W - RESX + 4 && y >= RESY - 2 && y < RESY + RESH + 4; }
static void draw_table(void)                             /* the dice, flying or still, and the words below them */
{
	static const uint32_t C[] = {0xE5533D, 0x2C66D9, 0x1F8A5B, 0x6B4FC4, 0x0E7C86}; int i, n = sv.dice, sum = 0, x, y, r; char b[40]; const Font *f = &F14;
	nbox = 0;
	for (i = 0; i < n; i++) {
		die_place(i, &x, &y, &r); sum += thrown[i];
		if (rolling()) one_die(sv.die, dpx[i] / 16, dpy[i] / 16, dsize[i], dang[i], dface[i], RGB(C[i]), WHITE); else one_die(sv.die, x, y, r, 0, has_throw ? thrown[i] : 0, RGB(C[i]), WHITE);
		on_table(dext[0], dext[1], dext[2], dext[3]);
	}
	if (rolling() || (has_throw && n == 1)) return;
	if (has_throw && !dice_sum) { rrect(RESX, RESY, W - 2 * RESX, RESH, 14, GREEN); text(120, RESY + RESH / 2, "Resultat", &F18, WHITE, 1); on_table(RESX, RESY, W - RESX, RESY + RESH); return; }
	if (has_throw) { num(put(b, "Zusammen "), sum); f = &F26; y = RESY + RESH / 2; } else { put(b, "Schütteln, wischen, tippen"); y = n == 1 ? 146 : 124; }
	i = text_w(b, f) / 2; text(120, y, b, f, has_throw ? INK : SLATE, 1); on_table(118 - i, y - f->cap, 122 + i, y + f->cap);
}
static void dice_picture(void)                           /* only the places where they were and where they are */
{
	if (!MIT_WUERFEL) return;
	int i;
	for (i = 0; i < nbox; i++) { rect(dbox[i][0], dbox[i][1], dbox[i][2], dbox[i][3], PAPER); changed(dbox[i][0], dbox[i][1], dbox[i][2], dbox[i][3]); }
	draw_table(); moved = 0; dirty = 2;
}
static void draw_dice(void)
{
	if (!MIT_WUERFEL) return;
	char b[24], *p; int i, x;
	whole = 1; rect(0, -TOP, W, GLASS_H, PAPER); draw_table();
	for (i = 0; i < 6; i++) { x = i * 40; rrect(x + 1, 158, 38, 36, 9, i == sv.die ? INK : MIST); num(put(b, "W"), SIDES[i]); text(x + 20, 176, b, &F14, i == sv.die ? WHITE : INK, 1); }
	rrect(6, 198, 56, 40, 12, BLUE); text(34, 218, "−", &F26, WHITE, 1); rrect(178, 198, 56, 40, 12, BLUE); text(206, 218, "+", &F26, WHITE, 1);
	p = num(b, sv.dice); put(p, " Würfel"); text(120, 218, b, &F18, INK, 1);
}

static void row(int i, const char *k, const char *v);
#include "hoeren.h"
#include "geraete.h"

/* ---------- settings ---------- */
static int rowh = 49;                                     /* 39 on pages with five lines */
static void row(int i, const char *k, const char *v)
{
	int y = 44 + i * rowh;
	rrect(4, y + 2, 232, rowh - 4, 10, PANEL);
	text(14, y + rowh / 2, k, &F14, WHITE, 0);
	if (v) text(226, y + rowh / 2, v, &F18, YELLOW, 2);
}
static void draw_opts(void)
{
	char b[8];
	rect(0, 0, W, H, INK); if (sv.name[0]) { text(12, 11, "Optionen", &F14, MIST, 0); text(12, 32, os_name(), &F18, WHITE, 0); } else header("Optionen", 0);
	light_text(b, DAYS[sv.bright]); row(0, "Helligkeit", b); row(1, "Weckton", sv.loud ? "laut" : "leise"); if (MIT_GESICHTER) row(2, "Zifferblatt", face_name(face_there(sv.face) ? sv.face : 0)); row(2 + MIT_GESICHTER, "Eltern", ">");
}
static uint32_t pin_wait(void);
static void ask_pin(int mode) { screen = PIN; pinmode = mode; npin = 0; pinbad = 0; pin_to = 0; }      /* pin_to: where the right PIN leads, 0 is the parents' menu */
static void kontakt_setup(void);
static void draw_pin(void)
{
	int i; char b[2] = {0, 0}, l[24]; uint32_t w = pinmode ? 0 : pin_wait();
	rect(0, 0, W, H, INK);
	if (w) {
		wrap(120, 60, 210, 26, "Zu oft falsch.", &F18, WHITE); put(num(put(l, "Warte noch "), (int)((w + 59) / 60)), " min"); text(120, 104, l, &F18, YELLOW, 1);
		rrect(50, 178, 140, 48, 14, PANEL); text(120, 202, "Zurück", &F18, WHITE, 1); return;
	}
	text(12, 22, pinmode ? "Neue PIN" : pinbad ? "Falsch" : "Eltern PIN", &F18, pinbad ? YELLOW : WHITE, 0);
	for (i = 0; i < 4; i++) disc(166 + i * 20, 22, 6, i < npin ? YELLOW : SLATE);
	for (i = 0; i < 12; i++) {
		int x = i % 3 * 80, y = 44 + i / 3 * 49;
		rrect(x + 3, y + 2, 74, 45, 10, PANEL);
		if (i == 9) text(x + 40, y + 24, "Zurück", &F14, MIST, 1);
		else if (i == 11) text(x + 40, y + 24, "Weg", &F14, MIST, 1);
		else { b[0] = (char)(i == 10 ? '0' : '1' + i); text(x + 40, y + 24, b, &F26, WHITE, 1); }
	}
}
static int five_rows(void) { return setpage == 0 || setpage == 4 || setpage == 5 || (MIT_BRETT && setpage == 10); }
static int tool_on(int i); static void tool_save(uint32_t on);
static const uint8_t SPIELNR[] = {20, 21, 22};             /* the games that parents can switch on, by their numbers in KACHEL */
static int spiel_there(int k) { int i; for (i = 0; i < COUNT(KACHEL); i++) if (KACHEL[i].nr == SPIELNR[k]) return i; return -1; }
static int extra(int i) { static const uint8_t on[] = {MIT_SCHRITTE, MIT_MEMO, MIT_LERNEN, MIT_NAME}; int k; for (k = 0; k < 4; k++) if (on[k] && !i--) return k; return -1; }      /* what is in line i of "Extras" */
static void draw_setup(void)
{
	static const char *const N[] = {"Lernen", "Grenzen", "", "", "Extras", "Telefon", "Zifferblatt", "Akku", "Hören", "Töne", "Spiele"}; char b[28]; int i, k;
	rect(0, 0, W, H, INK); header(N[setpage], "Zurück"); rowh = five_rows() ? 39 : 49;
	if (setpage == 0) {
		num(b, TASKS[sv.tasks_i]); row(0, "Aufgaben je Runde", b);
		num(b, ROUNDS[sv.rounds_i]); row(1, "Runden am Tag", b);
		put(num(b, REST[sv.rest_i]), " min"); row(2, "Pause danach", b);
		num(b, LIMIT[sv.max_i]); row(3, "Zahlen bis", b);
		row(4, "Einmaleins", sv.times ? "an" : "aus");
	} else if (setpage == 1) {
		row(0, "Schlafmodus", sv.sleep == 0 ? "aus" : sv.sleep == 1 ? "nach Uhr" : "jetzt an");
		hm(b, sv.from, 0); row(1, "Schlaf ab", b);
		hm(b, sv.to, 0); row(2, "Schlaf bis", b);
		if (MIT_KAMERA) { put(num(b, CAMMIN[sv.cam_i]), " min"); row(3, "Kamera am Tag", sv.cam_i ? b : "aus"); }
	} else if (setpage == 7) akku_setup();
	else if (setpage == HEAR_PAGE) hear_setup();
	else if (setpage == 6) {
		if (MIT_MALEN) row(0, "Selbst malen", ">");
		row(1, "Wechsel heute", face_locked() ? "verbraucht" : "noch 1"); row(2, "Helligkeit", ">"); row(3, "Kurzer Druck", sv.at.kurz ? "Bild aus" : "zurück");
		bands(); whole = 1; text(120, 249, "Wahl: Werkzeug, Optionen", &F14, MIST, 1);      /* below the page, the four lines need all of it */
	}
	else if (setpage == 9) {
		if (MIT_FARBCODE) row(0, "Polizei im Mastermind", sv.siren ? "an" : "aus");
		if (MIT_SCHULE && MIT_TELEFON) row(MIT_FARBCODE, "Anruf zur Schulzeit", sv.school_ring ? "leise" : "still");
		if (MIT_KLANG) draw_klang(MIT_FARBCODE + (MIT_SCHULE && MIT_TELEFON)); else wrap(120, 170, 214, 21, "Von selbst klingen nur Wecker, Timer und Anrufe.", &F14, MIST);
	} else if (setpage == 10) {
		if (MIT_FARBCODE) { row(0, "Mastermind als Runde", sv.code_free ? "nein" : "ja"); num(b, TRIES[sv.code_try]); row(1, "Mastermind Versuche", b); }
		if (MIT_BRETT) {                                 /* the same switches as under "Werkzeuge", here where everybody looks for them */
			game_setup(&sv.games, 2 * MIT_FARBCODE);
			for (i = 0; i < 3; i++) if ((k = spiel_there(i)) >= 0) { int on = tool_on(k); rrect(4 + i * 78, 202, 74, 36, 10, on ? GREEN : PANEL); text(41 + i * 78, 220, KACHEL[k].name, &F14, on ? WHITE : SLATE, 1); }
		}
	} else if (setpage == 5) kontakt_setup();
	else {
		for (i = 0; (k = extra(i)) >= 0; i++) {
			static const char *const E[] = {"Schritte zählen", "Sprachmemo", "Fragen bis Klasse", "Name der Uhr"}; const char *n = os_name(); num(b, sv.grade);
			row(i, E[k], k == 0 ? sv.steps_on ? "an" : "aus" : k == 1 ? sv.memo_on ? "an" : "aus" : k == 2 ? b : !n[0] ? "ohne" : text_w(n, &F18) <= 116 ? n : ">");
		}
		text(14, 219, "Inhalt:", &F14, SLATE, 0); text(66, 219, T(CW[3]), &F14, MIST, 0);
	}
	rowh = 49;
}
static void draw_report(void)
{
	static const char *const N[] = {"Uhr", "Rechnen", "Wörter", "Wissen", "Knobeln"}; char b[40], *p; int i;
	rect(0, 0, W, H, INK); header("Heute", "Zurück");
	for (i = 0; MIT_LERNEN && i < APPS - !(MIT_KNOBELN || MIT_FARBCODE); i++) {
		int y = 42 + i * 25;
		text(12, y + 9, N[i], &F14, WHITE, 0);
		p = put(num(b, sv.right[i]), " von "); num(p, sv.tried[i]); text(228, y + 9, b, &F14, YELLOW, 2);
		rrect(12, y + 19, 216, 5, 2, PANEL);
		if (sv.tried[i] && sv.right[i]) { int w = 216 * sv.right[i] / sv.tried[i]; rrect(12, y + 19, w < 5 ? 5 : w, 5, 2, GREEN); }
	}
	if (MIT_SCHRITTE) {
		text(12, 175, "Schritte", &F14, WHITE, 0);
		if (!sv.steps_on) put(b, "aus"); else if (!has_steps) put(b, "kein Sensor"); else num(b, (int)sv.steps);
		text(228, 175, b, &F14, YELLOW, 2);
	}
	if (has_phone) for (i = 0; i < 2; i++) { text(12, 189 + i * 14, i ? "Anrufe Freunde" : "Anrufe Familie", &F14, WHITE, 0); p = put(num(b, ((i ? sv.ftalk : sv.talk) + 59) / 60), " von "); put(num(p, i ? FRIENDMIN[sv.fcall_i] : CALLMIN[sv.call_i]), " min"); text(228, 189 + i * 14, b, &F14, YELLOW, 2); }
	p = put(num(put(b, "Runden "), sv.rounds), " von "); num(p, ROUNDS[sv.rounds_i]); text(12, 218, b, &F14, MIST, 0);
	if (MIT_KAMERA) { p = put(num(put(b, "Kamera "), (sv.cam_used + 59) / 60), " von "); put(num(p, CAMMIN[sv.cam_i]), " min"); text(12, 233, b, &F14, MIST, 0); }
	num(put(b, "PIN falsch "), sv.pin_today); text(228, 218, b, &F14, sv.pin_today ? CORAL : MIST, 2);
}
/* The clock: a tap chooses the yellow field, the two big buttons change it. Only days that exist can be chosen.
 * Normally this is behind the PIN. While the clock is wrong, everybody may set it, and nothing else (st_free) */
static void settime_open(int nopin)
{
	int y = yy, m = mo, d = dd;
	st[0] = hh; st[1] = mi;
	if (clock_wrong()) { st[0] = 12; st[1] = 0; y = YEAR0; m = 0; d = 1; if (sv.seen >= daynum(YEAR0, 0, 1)) datum(sv.seen, &y, &m, &d); }
	st[2] = d; st[3] = m + 1; st[4] = y > 2060 ? 2060 : y; st_sel = 0; st_free = nopin; screen = SETTIME;
}
static void st_field(int i, int x, int y, int w, int h, const char *t, const Font *f) { rrect(x, y, w, h, 10, st_sel == i ? YELLOW : PANEL); text(x + w / 2, y + h / 2, t, f, st_sel == i ? INK : WHITE, 1); }
static void settime_fields(void)
{
	char b[16];
	rect(0, 42, W, 130, INK);
	num(b, st[0]); st_field(0, 20, 43, 90, 54, b, &F44); text(120, 68, ":", &F44, WHITE, 1); b[0] = (char)('0' + st[1] / 10); b[1] = (char)('0' + st[1] % 10); b[2] = 0; st_field(1, 130, 43, 90, 54, b, &F44);
	text(120, 111, DAYL[(daynum(st[4], st[3] - 1, st[2]) + 5) % 7], &F18, MIST, 1);
	put(num(b, st[2]), "."); st_field(2, 4, 125, 62, 44, b, &F26); st_field(3, 70, 125, 84, 44, MON[st[3] - 1], &F26); num(b, st[4]); st_field(4, 158, 125, 78, 44, b, &F26);
}
static void draw_settime(void)
{
	rect(0, 0, W, H, INK); header("Uhr stellen", "Fertig"); settime_fields();
	rrect(4, 175, 114, 62, 16, BLUE); rrect(122, 175, 114, 62, 16, BLUE); text(61, 205, "−", &F44, WHITE, 1); text(179, 205, "+", &F44, WHITE, 1);
}
static void settime_step(int d)
{
	const int lo[] = {0, 0, 1, 1, YEAR0}, hi[] = {23, 59, mdays(st[4], st[3] - 1), 12, 2060};
	st[st_sel] += d; if (st[st_sel] < lo[st_sel]) st[st_sel] = hi[st_sel]; if (st[st_sel] > hi[st_sel]) st[st_sel] = lo[st_sel];
	d = mdays(st[4], st[3] - 1); if (st[2] > d) st[2] = d;
	settime_fields(); changed(0, 42, W, 130);
}

#include "termine.h"
#include "zeiten.h"
#include "seiten.h"
#include "kontakte.h"
#include "fokus.h"
/* The menu of the parents. A new page for them is one line here. more 0: below the clock, room for 12. more 1: behind "Mehr", room for 8, the names may be longer there.
 * to SETUP: page nr of draw_setup(). The other pages see feld_open(). The fields stand in the order of the table */
typedef struct { const char *name; uint32_t col; uint8_t more, to, nr; } Feld;
static const Feld FELD[] = {
#if MIT_SCHULE
	{"Schulmodus", 0x6B4FC4, 0, T_SCHULE, 0},
#endif
#if MIT_SCHULE
	{"Schule", 0xE5533D, 0, ELTERN, 0},      /* the second one ends school mode for today, it is only there while there is something to end */
#endif
	{"Schulfrei", 0x0E7C86, 0, T_ART, 0},
#if MIT_LERNEN || MIT_FARBCODE
	{"Lernen", 0x1F8A5B, 0, SETUP, 0},
#endif
	{"Grenzen", 0x6A6E8C, 0, SETUP, 1},
#if MIT_ROUTINEN
	{"Routinen", 0x0E7C86, 0, T_ROUT, 0},
#endif
#if MIT_TELEFON
	{"Telefon", 0x1F8A5B, 0, SETUP, 5},
#endif
#if MIT_TASCHE
	{"Tasche", 0x2C66D9, 0, A_TASCHE, 0},
#endif
#if MIT_SPAREN
	{"Akku", 0x6B4FC4, 0, SETUP, 7},
#endif
	{"PIN ändern", 0x6A6E8C, 0, PIN, 0},
	{"Bericht", 0x6B4FC4, 0, REPORT, 0},
	{"Mehr", 0x2C66D9, 0, T_MEHR, 0},
#if MIT_GESICHTER
	{"Zifferblatt", 0x6B4FC4, 1, SETUP, 6},
#endif
	{"Mein Tag", 0x0E7C86, 1, A_TAG, 0},
#if MIT_WASSER
	{"Trinken", 0x2C66D9, 1, A_TRINK, 0},
#endif
	{"Extras", 0x2C66D9, 1, SETUP, 4},
	{"Werkzeuge", 0x6A6E8C, 1, WERK, 0},
#if MIT_HOEREN
	{"Hören", 0x1F8A5B, 1, SETUP, HEAR_PAGE},
#endif
#if MIT_FARBCODE || (MIT_SCHULE && MIT_TELEFON) || MIT_KLANG
	{"Töne", 0x0E7C86, 1, SETUP, 9},
#endif
#if MIT_FARBCODE || MIT_BRETT
	{"Spiele", 0xB4432F, 1, SETUP, 10},
#endif
};
static int feld_box(int f, int *x, int *y, int *w)       /* where field f is on the page that is shown. 0: not there */
{
	static const uint8_t X[] = {0, 94, 167, 240}; int i, k = 0, more = screen == T_MEHR, s = school_today(); const Feld *q = &FELD[f];
	if (q->more != more || (q->to == ELTERN && !s)) return 0;
	for (i = 0; i < f; i++) k += FELD[i].more == more;
	*x = more ? k % 2 * 120 : X[k % 3]; *w = more ? 120 : X[k % 3 + 1] - *x; *y = more ? 44 + k / 2 * 49 : 54 + k / 3 * 46;
	if (q->to == T_SCHULE && !s) *w = X[2];
	return 1;
}
static int feld_menu(int to, int nr) { int i; for (i = 0; i < COUNT(FELD); i++) if (FELD[i].to == to && FELD[i].nr == nr) return FELD[i].more ? T_MEHR : ELTERN; return ELTERN; }      /* which menu leads to this page, so also where it goes back to */
static int for_parents(int s) { return s == PIN || s == PAINT || s == SETUP || s == WERK || s == REPORT || s == SETTIME || (s >= ELTERN && s <= T_ROUTE) || FOR_ALLTAG(s) || (s >= K_LISTE && s <= K_NEU); }      /* behind the PIN: sleep and school mode do not close them */
static void draw_eltern(void)
{
	int i, x, y, w, h = screen == T_MEHR ? 45 : 44, std = sv.pin[0] == 1 && sv.pin[1] == 2 && sv.pin[2] == 3 && sv.pin[3] == 4; char b[8];
	rect(0, 0, W, H, INK);
	if (screen == T_MEHR) header("Mehr", "Zurück"); else if (!fokus_eltern()) { rrect(2, 2, 236, 50, 12, BLUE); sign(2, 28, 25, WHITE, BLUE); text(54, 27, "Uhr stellen", &F18, WHITE, 0); hm(b, hh, mi); text(226, 27, b, &F18, YELLOW, 2); }
	for (i = 0; i < COUNT(FELD); i++) {
		const char *l = FELD[i].to == ELTERN ? sv.s_off == today() ? "heute an" : "heute aus" : FELD[i].to == PIN && std ? "noch 1234" : FELD[i].to == SETUP && FELD[i].nr == 5 ? kon_warn() : 0;
		if (!feld_box(i, &x, &y, &w)) continue;
		rrect(x + 1, y + 1, w - 2, h, 10, RGB(FELD[i].col)); x += w / 2; y += h / 2 + 1;
		text(x, y - (l ? 9 : 0), FELD[i].name, &F14, WHITE, 1); if (l) text(x, y + 9, l, &F14, FELD[i].to == ELTERN ? WHITE : YELLOW, 1);
	}
}

#include "nacht.h"
static void draw(void)
{
	int night_drawn; whole = 0;
	night_drawn = night_page(); if (!night_drawn) switch (screen) {
	case HOME: draw_home(); hear_sign(); tag_hint(); break;
	case SHELF: case PLAYER: case HSLEEP: case HSTOP: hear_page(); break;
	case AKKU: case AKKUNOTE: akku_page(); break;
	case FOKUS: case FOKUS_JA: draw_fokus(); break;
	case MENU: draw_menu(); break;
	case LEARN: draw_learn(); break;
	case TOOLS: draw_tools(); break;
	case WERK: draw_werk(); break;
	case TASK: draw_task(); break;
	case DONE: draw_wait(1); break;
	case WAIT: draw_wait(0); break;
	case DAY: draw_day(); break;
	case CAM: draw_cam(); break;
	case GALLERY: draw_gallery(); break;
	case ALARMS: draw_alarms(); break;
	case ALARMSET: draw_alarmset(); break;
	case RING: draw_ring(); break;
	case CALC: draw_calc(); break;
	case CAL: draw_cal(); break;
	case LIGHT: draw_light(); break;
	case BRIGHT: draw_bright(); break;
	case OPTS: draw_opts(); break;
	case PIN: draw_pin(); break;
	case SETUP: draw_setup(); break;
	case SETTIME: draw_settime(); break;
	case TIMER: draw_timer(); break;
	case STOPW: draw_stopw(); break;
	case STEPS: draw_steps(); break;
	case PACK: draw_pack(); break;
	case NOTE: draw_note(); break;
	case MEMO: draw_memo(); break;
	case NLIGHT: draw_nlight(); break;
	case PEOPLE: draw_people(); break;
	case CALL: draw_call(); break;
	case SOS: draw_sos(); break;
	case FACE: draw_faces(); break;
	case PAINT: draw_paint(); break;
	case MUEHLE: case VIER: case WORTE: if (MIT_SPIELE) game_draw(&sv.games, screen - MUEHLE); break;
	case DICE: draw_dice(); break;
	case WAAGE: case METRO: case TASTEN: case ATMEN: geraet_draw(); break;
	case CODE: if (MIT_FARBCODE) code_draw(&sv.code, ms); break;
	case REPORT: if (rpage) draw_times(); else draw_report(); break;
	case ELTERN: case T_MEHR: draw_eltern(); break;
	default: if (screen >= K_LISTE) kontakt_draw(); else termin_draw();
	}
	if (!whole) bands();
	gl_marks();
	akku_sign();
	if (!night_drawn) night_rest();
	parts = 0; changed(0, -TOP, W, GLASS_H); moved = 0;
}

/* ---------- input ---------- */
/* three free tries, then 1, 5, 15 and from then on 60 minutes of waiting. Kept in sv, so a restart does not help */
static uint32_t pin_wait(void)
{
	if (sv.pin_until > now + 3600) sv.pin_until = now + 3600;     /* somebody turned the clock back: wait the longest time */
	return now < sv.pin_until ? sv.pin_until - now : 0;
}
static void pin_wrong(void)
{
	static const uint8_t WAITS[] = {1, 5, 15, 60};
	pinbad = 1; if (sv.pin_bad < 250) sv.pin_bad++;
	if (sv.pin_today < 250) sv.pin_today++;
	if (sv.pin_bad >= 3) sv.pin_until = now + WAITS[sv.pin_bad > 6 ? 3 : sv.pin_bad - 3] * 60u;
}
static void pin_key(int k)
{
	int i, ok = 1;
	pinbad = 0;
	if (k == 9) { screen = pinmode ? ELTERN : pin_to == T_ART ? T_TAG : pin_to ? PEOPLE : HOME; return; }
	if (!pinmode && pin_wait()) { npin = 0; return; }
	if (k == 11) { if (npin) npin--; return; }
	pinbuf[npin++] = (uint8_t)(k == 10 ? 0 : k + 1);
	if (npin < 4) return;
	npin = 0;
	if (pinmode) { for (i = 0; i < 4; i++) sv.pin[i] = pinbuf[i]; screen = ELTERN; return; }
	for (i = 0; i < 4; i++) ok &= pinbuf[i] == sv.pin[i];
	if (ok) { if (pin_to == T_ART) art_open(tday); else screen = kon_after_pin(); sv.pin_bad = 0; sv.pin_until = 0; } else pin_wrong();
}
static void setup_tap(int i, int x)
{
	if (setpage == 7) { akku_setup_tap(i); return; }
	if (MIT_BRETT && setpage == 10 && i == 4) { int k = x / 80 > 2 ? 2 : x / 80; if (spiel_there(k) >= 0) tool_save(sv.tools ^ 1u << SPIELNR[k]); return; }
	if (setpage == HEAR_PAGE) { hear_setup_tap(i); return; }
	if (setpage == 9) { if (MIT_FARBCODE && i == 0) sv.siren ^= 1; if (MIT_SCHULE && MIT_TELEFON && i == MIT_FARBCODE) sv.school_ring ^= 1; i -= MIT_FARBCODE + (MIT_SCHULE && MIT_TELEFON); if (MIT_KLANG && i >= 0) klang_tap(i); return; }
	if (MIT_BRETT && setpage == 10 && i >= 2 * MIT_FARBCODE) { game_setup_tap(&sv.games, i - 2 * MIT_FARBCODE); return; }
	if (MIT_FARBCODE && setpage == 10) { if (i == 0) sv.code_free ^= 1; if (i == 1) sv.code_try = (uint8_t)((sv.code_try + 1) % 3); return; }
	if (setpage == 6) { if (MIT_MALEN && i == 0) { screen = PAINT; ptools = 0; } if (i == 1) sv.face_day = 0; if (i == 2) { bright_from = SETUP; screen = BRIGHT; } if (i == 3) sv.at.kurz ^= 1; return; }
	if (setpage == 5) { kontakt_setup_tap(i); return; }
	if (setpage == 4) { i = extra(i); if (i == 0) sv.steps_on ^= 1; if (i == 1) sv.memo_on ^= 1; if (i == 2) sv.grade = (uint8_t)(sv.grade % 6 + 1); if (MIT_NAME && i == 3) word_open(T_NAME, sv.name); return; }
	if (setpage == 0 && i == 4) { sv.times ^= 1; return; }
	switch (setpage * 4 + i) {
	case 0: sv.tasks_i = (uint8_t)((sv.tasks_i + 1) % 3); if (sv.pos >= TASKS[sv.tasks_i]) sv.pos = 0; break;
	case 1: sv.rounds_i = (uint8_t)((sv.rounds_i + 1) % 4); break;
	case 2: sv.rest_i = (uint8_t)((sv.rest_i + 1) % 3); break;
	case 3: sv.max_i = (uint8_t)((sv.max_i + 1) % 4); break;
	case 4: sv.sleep = (uint8_t)((sv.sleep + 1) % 3);
		if (sv.sleep == 2) { sv.sleep_until = now - now % 86400 + sv.to * 3600u; if (sv.sleep_until <= now) sv.sleep_until += 86400; } break;
	case 5: sv.from = (uint8_t)(sv.from >= 22 ? 18 : sv.from + 1); break;
	case 6: sv.to = (uint8_t)(sv.to >= 10 ? 6 : sv.to + 1); break;
	default: sv.cam_i = (uint8_t)((sv.cam_i + 1) % 4);
	}
}
static void feld_open(const Feld *f)
{
	if (f->to == ELTERN) { sv.s_off = (uint16_t)(sv.s_off == today() ? 0 : today()); return; }
	if (f->to == PIN) { ask_pin(1); return; }
	if (f->to == T_ART) { art_open(0); return; }
	if (f->to == T_ROUT) rfirst = 0;
	if (f->to == REPORT) rpage = 0;
	if (f->to == SETUP) setpage = f->nr;
	screen = f->to;
}
static void eltern_tap(int x, int y)
{
	int i, a, b, w;
	if (screen == T_MEHR) { if (y < 44) { if (x > 145) screen = ELTERN; return; } } else if (y < 54) { if (!fokus_eltern_tap(x)) settime_open(0); return; }
	for (i = 0; i < COUNT(FELD); i++) if (feld_box(i, &a, &b, &w) && x >= a && x < a + w && y >= b && y < b + 46 + 3 * (screen == T_MEHR)) { feld_open(&FELD[i]); return; }
}
static void settime_tap(int x, int y)
{
	if (y < 42) { if (x > 145) { new_time = daynum(st[4], st[3] - 1, st[2]) * 86400u + (uint32_t)(st[0] * 3600 + st[1] * 60); screen = st_free ? HOME : ELTERN; } return; }
	if (y >= 172) settime_step(x < 120 ? -1 : 1);
	else { if (y < 102) st_sel = x >= 120; else if (y >= 120) st_sel = x < 68 ? 2 : x < 156 ? 3 : 4; settime_fields(); changed(0, 42, W, 130); }
	by_itself();
}

static void tool_open(int to)
{
	screen = to;
	if (to == NOTE) { ntools = nsure = 0; if (!note_col) note_col = 1; }
	if (to == kept || (to == CAL && kept > CAL)) { screen = kept; kept = 0; return; }
	if (to == CAL) { cy = yy; cm = mo; cd = dd; }
	if (to == CALC) calc_key('C');
	if (to == MEMO) mview = 0;
	if (to == TIMER) tm_sel = 0;
	if (to == LIGHT) { lamp = 1; glow = 0; }
	if (to == DICE) has_throw = 0;
	if (IN_GAME) game_open(&sv.games, to - MUEHLE);
}

static void tap(int x, int y)
{
	int i = y < 44 ? -1 : (y - 44) / 49, col = x / 80 > 2 ? 2 : x / 80;
	if (i > 3) i = 3;
	if (akku_tap(x, y) || hear_tap(x, y)) return;
	switch (screen) {
	case HOME: if (clock_wrong()) settime_open(1); else if (!locked()) screen = MENU; break;
	case MENU:
		if (has_phone && y >= 188) { screen = PEOPLE; break; }
		for (i = 0; i < 4; i++) { int a, b, w, h; if (menu_box(i, &a, &b, &w, &h) && x >= a && x < a + w && y >= b && y < b + h) break; }
		if (i == 0) screen = closed() ? WAIT : LEARN; else if (i == 1) { screen = DAY; day_open(0); } else if (i == 3) { if (tool_pages()) { screen = TOOLS; tpage = 0; } } else if (i == 2 && cam_left()) { screen = CAM; filming = 0; }
		break;
	case CODE: touch_code(x, y); break;
	case LEARN:
		if (y >= 184 && MIT_FARBCODE && (x >= 120 || !MIT_KNOBELN)) open_code(x, y); else if (y >= 184 && MIT_KNOBELN) open_app(PUZZLE);
		else if (MIT_LERNEN) open_app((y >= (MIT_KNOBELN || MIT_FARBCODE ? 92 : 120) ? 2 : 0) + (x >= 120));
		break;
	case TOOLS: tool_tap(x, y); break;
	case WERK: werk_tap(x, y); break;
	case FOKUS: case FOKUS_JA: fokus_tap(x, y); break;
	case TIMER:
		if (timer_step(x, y)) by_itself();
		else if (timer_on) { if (y >= 178) timer_on = 0; }
		else if (y >= 178) { timer_on = 1; timer_len = sv.timer_s * 1000u; timer_end = ms + timer_len; }
		else if (y >= 50 && y < 126) tm_sel = x >= 120;
		break;
	case STOPW:
		if (!MIT_STOPPUHR) break;
		if (y < 170) break;
		if (x < 120) { if (sw_on) { sw_sum += ms - sw_from; sw_on = 0; } else { sw_from = ms; sw_on = 1; } }
		else if (!sw_on) sw_sum = 0;
		break;
	case PACK: pack_tap(x); break;
	case NOTE:
		note_tap(x, y);
		break;
	case MEMO:
		if (!MIT_MEMO) break;
		if (voice == 1) { voice_end(); break; }
		if (!has_voice || !sv.memo_on) break;
		if (y < 130) { voice = 0; if (memos() < NMEMO) voice_start(); break; }
		if (y < 184 || !memos()) break;
		i = x < 63 ? 0 : x < 125 ? 1 : x < 177 ? 2 : 3;
		if (i == 1) { memo_bad = 0; if (voice) voice = 0; else { voice = 2; voice_at = ms; } break; }
		voice = 0;
		if (i == 0) mview = mview ? mview - 1 : memos() - 1; else if (i == 3) mview = (mview + 1) % memos();
		else { for (i = mview; i < NMEMO - 1; i++) sv.memo[i] = sv.memo[i + 1]; sv.memo[NMEMO - 1].used = 0; if (mview >= memos()) mview = 0; }
		break;
	case STEPS: break;
	case DICE:
		if (!MIT_WUERFEL) break;
		if (y < 196) { sv.die = (uint8_t)(x / 40); has_throw = 0; }
		else if (x < 80) { if (sv.dice > 1) sv.dice--; has_throw = 0; } else if (x >= 160) { if (sv.dice < NDICE) sv.dice++; has_throw = 0; }
		break;
	case FACE:
		if (!MIT_GESICHTER || y < 190) break;
		if (x < 52 || x >= 188) { fdir = x < 52 ? -1 : 1; if (gl_edge(fdir)) gl_go(fdir); else { face_step(fdir); gl_stop(); dirty = 1; } }      /* the buttons go round, so the pictures are close to the first face */
		else if (!face_locked() && (fview < FACES || pic_place(fview - FACES) >= 0) && (fview != sv.face || fview == 11)) { if (fview == 11 && has_camera && sv.shot[0].used) sv.face_shot = sv.shot[0]; sv.face = (uint8_t)fview; sv.face_day = sv.day; screen = HOME; }
		break;
	case PAINT:
		if (!MIT_MALEN) break;
		if (!ptools) { ptools = 1; psure = 0; break; }         /* only the round button comes here, everything else is drawing */
		if (y < 104) ptools = 0;
		else if (y < 190) { pcol = (y < 149 ? 0 : 4) + x / 60; ptools = 0; }
		else if (x < 78) { pthick = (pthick + 1) % 3; psure = 0; }
		else if (x < 158) { if (!psure) psure = 1; else { for (i = 0; i < FP * FPH / 2; i++) sv.paint[i] = 0; sv.painted = 0; ptools = psure = 0; } }
		else screen = SETUP;
		break;
	case NLIGHT:
		if (!asleep()) { screen = has_phone && y >= 160 ? PEOPLE : HOME; break; }      /* in school mode */
		i = y >= 170 ? 0 : y >= 114 ? 1 : y >= 58 ? 2 : 3; i = i < 3 ? night_way(i) : 0; if (i == SHELF) hear_night_open(); else screen = i ? i : HOME;
		break;
	case PEOPLE: people_tap(x, y); break;
	case CALL:
		if (!MIT_TELEFON || y < 168) break;
		if (call == 3) { if (x >= 120) { call = 2; call_at = ms; } else hang_up(); }
		else if (sos && x >= 120) sos_next(); else hang_up();
		break;
	case SOS: sos_tap(x, y); break;
	case TASK:
		if (!MIT_LERNEN) break;
		if (explaining()) { if (y >= 170) next_task(); }
		else if (picked < 0 && app == KNOW) { if (y >= 107) { i = (y - 107) / 44; choose(i > 2 ? 2 : i); } }
		else if (picked < 0 && (y >= 170 || (app == PUZZLE && kind == Q_ODD && y >= 60))) choose(col);
		break;
	case CAM:
		if (!MIT_KAMERA || !has_camera) { screen = HOME; break; }
		if (MIT_KAMERA2 && y < 60 && x < 110 && !filming) cam_side ^= 1;    /* the other camera, on the same minutes */
		if (y < 176) break;
		if (col == 1) { if (filming) film_end(); else if (film_mode) { filming = 1; film_at = ms; } else take(0); }
		else if (!filming && col == 0) film_mode ^= 1;
		else if (!filming) { screen = GALLERY; view = 0; playing = 0; }
		break;
	case GALLERY:
		if (!MIT_KAMERA || !shots()) { screen = CAM; break; }
		if (y < 176) { if (sv.shot[view].secs) { playing = 1; film_at = ms; } break; }
		playing = 0;
		if (x < 64) view = view ? view - 1 : shots() - 1; else if (x >= 176) view = (view + 1) % shots();
		else { for (i = view; i < NSHOT - 1; i++) sv.shot[i] = sv.shot[i + 1]; sv.shot[NSHOT - 1].used = 0; if (view >= shots()) view = 0; }
		break;
	case ALARMS: if (MIT_WECKER && y >= 44) { edit = (y - 44) / 65; if (edit > 2) edit = 2; if (x < 118) screen = ALARMSET; else sv.al[edit].mode = (uint8_t)((sv.al[edit].mode + 1) % 3); } break;
	case ALARMSET: {
		if (!MIT_WECKER) break;
		Alarm *a = &sv.al[edit]; int up = y < 105;
		if (y < 44) { if (x > 145) { screen = ALARMS; if (!a->mode) a->mode = 2; } break; }
		if (!up && y < 175) break;
		if (x < 120) a->h = (uint8_t)((a->h + (up ? 1 : 23)) % 24); else a->m = (uint8_t)((a->m + (up ? 5 : 55)) % 60);
		break; }
	case RING: if (y > 160) screen = HOME; break;
	case CALC: if (y >= 48) calc_key(KEYS[(y - 48) / 48 * 4 + x / 60]); break;
	case CAL: cal_tap(x, y); break;
	case DAY: day_tap(x, y); break;
	case MUEHLE: case VIER: case WORTE: if (MIT_SPIELE && game_tap(&sv.games, screen - MUEHLE, x, ty)) screen = TOOLS; break;
	case BRIGHT: if (y < 40 && x > 145) screen = bright_from; break;
	case LIGHT: if (y >= 170) { if (x < 120) lamp ^= 1; else glow ^= 1; } break;
	case OPTS: if (i == 0) { bright_from = OPTS; screen = BRIGHT; } if (i == 1) sv.loud ^= 1; if (MIT_GESICHTER && i == 2) { fview = face_there(sv.face) ? sv.face : 0; screen = FACE; } if (i == 2 + MIT_GESICHTER) ask_pin(0); break;
	case PIN: if (!pinmode && pin_wait()) { if (y >= 170) screen = HOME; } else if (i >= 0) pin_key(i * 3 + col); break;
	case ELTERN: case T_MEHR: eltern_tap(x, y); break;
	case SETUP: if (i < 0) { if (x > 145) screen = feld_menu(SETUP, setpage); } else { if (five_rows()) i = y > 238 ? 4 : (y - 44) / 39; setup_tap(i, x); } break;
	case SETTIME: settime_tap(x, y); break;
	case REPORT: if (y < 44) { if (x > 145) screen = ELTERN; } else if (gl_edge(1)) gl_go(1); else rpage = 0; break;      /* a tap leads on too, at the end back to the first */
	default: if (screen >= K_LISTE) kontakt_page_tap(x, y); else if (screen > ELTERN) termin_tap(x, y); else screen = HOME;
	}
}

void os_touch(int x, int y, int down)
{
	int k;
	touched_at = ms;
	if (screen == BRIGHT && slide_touch(x, y, down)) { tdown = 0; return; }
	if (geraet_finger(x, y, down)) return;
	if (MIT_CODEWORT && screen == WORTE && tdown != !!down) dirty = 1;   /* the secret map is only there while the finger is */
	if (down) { fgx = x; fgy = y; }
	if (down) {
		int cx = x / 2, cy = (y + TOP) / 2;
		if (!tdown) { tx = x; ty = y; tdown = 1; if (MIT_NOTIZEN && screen == NOTE && !ntools && (x - NBX) * (x - NBX) + (y - NBY) * (y - NBY) > 26 * 26) { ndraw = 1; note_button(0); nx = cx; ny = cy; note_line(cx, cy, cx, cy); }
			if (MIT_MALEN && screen == PAINT && !ptools && (x - PBX) * (x - PBX) + (y - PBY) * (y - PBY) > 26 * 26) { pdraw = 1; paint_button(0); nx = cx; ny = cy; paint_line(cx, cy, cx, cy); } }
		else if (pdraw && (cx != nx || cy != ny)) { if (cx >= FP) cx = FP - 1; if (cy >= FPH) cy = FPH - 1; paint_line(nx, ny, cx, cy); nx = cx; ny = cy; }
		else if (ndraw && (cx != nx || cy != ny)) { if (cx >= NW) cx = NW - 1; if (cy >= NH) cy = NH - 1; note_line(nx, ny, cx, cy); nx = cx; ny = cy; }
		gl_touch(x, y);
		return;
	}
	if (!tdown) return;
	k = gl_up(x, y);
	if (hold_used) { hold_used = tdown = 0; active_at = ms; return; }      /* it has counted already */
	tdown = 0; active_at = ms;
	if (k == PUSHED) return;                             /* the page was moved, that is no tap */
	y += k; ty += k; if (k) ty = ty < -TOP ? -TOP : ty >= H + TOP ? H + TOP - 1 : ty;      /* a tap on a page that still swings counts where the child has seen it */
	if (pdraw) { paint_button(1); if (dirty != 1) dirty = 2; }
	if (ndraw) { note_button(1); if (dirty != 1) dirty = 2; }
	if (ndraw || pdraw) { ndraw = pdraw = 0; return; }
	if (MIT_WUERFEL && screen == DICE && ty < TABLE && (x - tx) * (x - tx) + (y - ty) * (y - ty) > 900) { kick((x - tx) * 6, (y - ty) * 6, 250, ms); return; }    /* the finger throws them */
	if ((x - tx) * (x - tx) + (y - ty) * (y - ty) > 900) return;   /* a slide is not a tap */
	if (tx < 0 || ty < -TOP || tx >= W || ty >= H + TOP) return;
	if (MIT_WUERFEL && screen == DICE && ty < TABLE) { if (result_at(tx, ty)) { if (!dice_sum) dice_sum = dirty = 1; } else throw_dice(); return; }      /* a second tap on the sum throws nothing */
	tap(tx, ty < 0 ? 0 : ty >= H ? H - 1 : ty); dirty = 1;       /* above and below the page counts as its edge */
}

/* leaving in the middle still counts the task, so the limit cannot be dodged */
static void leave(int to)
{
	slide = 0; film_end(); voice_end(); ndraw = pdraw = 0; geraet_leave(to);
	if (screen == TASK && picked >= 0) next_task();
	if (screen != DONE || to == PIN) screen = to;
}

static int up_from(int s)                                /* where the round button leads */
{
	if (s == SETTIME) return st_free ? HOME : ELTERN;
	if (s >= SHELF && s <= HSTOP) return hear_up(s);
	if (IS_GERAET(s)) return asleep() ? HOME : TOOLS;
	if (s == DAY) return day_up();
	if (IS_ALLTAG(s)) return alltag_up(s);
	if (s >= ELTERN && s <= T_WIE) return termin_up(s);
	if (s == WERK) return feld_menu(WERK, 0);
	if (s == FOKUS_JA) return FOKUS;
	if (s >= K_LISTE && s <= K_NEU) return kontakt_up(s);
	return s == HOME ? (saving() ? AKKU : asleep() || (in_school() && has_phone) ? NLIGHT : in_school() ? HOME : MENU) : s == GALLERY ? CAM : s == ALARMSET ? ALARMS : s == LEARN || s == TOOLS || s == CAM ? MENU :
	       is_tool(s) ? TOOLS : s == REPORT ? ELTERN : s == SETUP ? feld_menu(SETUP, setpage) : s == PAINT ? SETUP : s == FACE ? OPTS : s == BRIGHT ? bright_from : s == PEOPLE ? (locked() ? HOME : MENU) : s == PIN && pinmode ? ELTERN : HOME;
}

/* A short press on the clock switches the light of the glass off, a tap opens the menu. At night, at school and with the battery saver the button leads to the parents and SOS there,
 * as always. On all other pages it goes one page back, or the parents have chosen that it switches the light off there too. Not where it would cut something off or lock somebody in:
 * an alarm, the sip of water, a recording and the parents' own pages. If nobody has fetched the wish at the second tick, this hardware cannot do it: then the button leads on as before */
static int off_wish;
static int goes_dark(void)
{
	if (screen == HOME) return up_from(HOME) == MENU || up_from(HOME) == HOME;
	return sv.at.kurz && screen != RING && screen != WASSER && screen != DONE && !filming && voice != 1 && !for_parents(screen) && !locked() && !saving();
}
int os_off_now(void) { int o = off_wish > 0; off_wish = 0; return o; }
static void page_back(void) { if (screen == DONE) screen = HOME; else leave(up_from(screen)); dirty = 1; }
void os_home(int down)
{
	touched_at = active_at = ms;                         /* active_at: a page opened by holding the button must not be closed at once because nobody has touched the watch before */
	if (down) { if (!home_down) { home_down = 1; home_used = geraet_licht(); home_since = down > 1 ? ms - 2000 : ms; } return; }
	if (!home_down) return;
	home_down = 0; active_at = ms;
	if (screen == CALL || screen == SOS) return;               /* only the screen ends a call, not a bump on the button */
	if (home_used) return;
	if (goes_dark()) { off_wish = 1; return; }           /* to_clock() does the rest as soon as it is dark */
	page_back();
}

/* The glass has gone dark, or nobody has touched it for two minutes: back to the clock, so that waking shows the time. What rings, talks or records stays
 * until it is over (os_tick looks again). Nothing is lost: drawings, notes, timer, stopwatch, a game of Farbcode and a book lie in their own places. An open
 * question, a sum, the dice and an entry of the calendar that is not finished wait in "kept" for the next opening. The parents' pages close and want the PIN again */
static int keeps(int s) { return s == TASK ? picked < 0 : s == CALC || s == CAL || s == DICE || s == MEMO || (s >= T_TAG && s <= T_WIE); }
static void to_clock(void)
{
	if (screen == HOME || screen == RING || screen == CALL || screen == SOS || call || voice || geraet_plays() || os_wake()) return;
	if (keeps(screen)) kept = screen; else if (kept == screen) kept = 0;
	leave(HOME); screen = HOME; tdown = 0; dirty = 1;
}
/* Or, if the hardware layer has asked for it with os_back_time(): what somebody was doing stays open for so long in the dark, waking shows it again. Not the menus, the page Licht
 * (its lamp would come back too), the cameras and the pages of the parents: they close at once, as always */
static uint32_t back_ms, dark_at;
void os_back_time(uint32_t t) { back_ms = t; }
static int stays(void) { return back_ms && ms - dark_at < back_ms && screen != MENU && screen != TOOLS && screen != LEARN && screen != LIGHT && screen != CAM && screen != GALLERY && screen != NLIGHT && screen != BRIGHT && screen != PEOPLE && !for_parents(screen); }
static void darkness(void) { if (!stays()) to_clock(); }
void os_dark(int dark) { if (dark && !is_dark) dark_at = ms; is_dark = dark; if (dark) { tdown = 0; darkness(); } else { active_at = ms; geraet_licht(); if (fokus_day()) touched_at = ms; } }
int os_torch(void) { return screen == LIGHT && lamp && !is_dark; }
int os_shines(void) { return screen == LIGHT && (lamp || glow) && !is_dark; }
int os_long_light(void) { return IS_GERAET(screen) || IN_GAME || screen == PAINT || screen == NOTE || screen == TASK || screen == CODE || screen == DICE || screen == LIGHT || (screen == TIMER && timer_on) || (screen == STOPW && sw_on) || voice; }

/* ---------- life cycle ---------- */
void os_init(uint32_t seed)
{
	int i; uint8_t *p = (uint8_t *)&sv;
	if (!ct) ct = (const uint8_t *)INHALT;
	hold_n = hold_used = drawn = ring_quiet = dnext = epage = rfirst = 0;
	for (i = 0; i < (int)sizeof sv; i++) p[i] = 0;
	sv.magic = MAGIC; sv.tasks_i = 1; sv.rounds_i = 2; sv.rest_i = 1; sv.max_i = 1; sv.cam_i = 2;
	sv.sleep = 1; sv.from = 20; sv.to = 8; sv.bright = 8; sv.bright_n = 4; sv.loud = 1; sv.memo_on = 1; sv.steps_on = 1; sv.timer_s = 300; sv.grade = 2; sv.call_i = 2; sv.die = 1; sv.dice = 1; sv.s_from = 480; sv.s_to = 780;
	sv.al[0].h = 7; sv.al[1].h = 7; sv.al[1].m = 30; sv.al[2].h = 8;
	for (i = 0; i < 4; i++) sv.pin[i] = (uint8_t)(i + 1);
	game_reset(&sv.games);
	code_reset(&sv.code); code_at = 0; sv.siren = 1; sv.code_try = 2;
	tool_save(TOOLS_AT_FIRST); gl_reset(); rpage = 0; geraet_reset();
	rnd_s = seed ? seed : 1; sv.kpos = (uint16_t)rnd((uint32_t)(N_FRAGE + 2 * N_LAND));
	is_dark = kept = slide = lamp = glow = 0; touched_at = ms - 5000; screen = HOME; dirty = 1; cam_side = mhave = moved = nbox = parts = sents = 0; npin = pinmode = pinbad = tdown = home_down = filming = playing = film_mode = 0; qa = qb = -1; picked = -1; rung = -1; new_time = 0; active_at = ms;
	timer_on = sw_on = voice = memo_bad = mview = ring_kind = note_page = ntools = nsure = nthick = ndraw = pdraw = ptools = psure = fview = step_known = 0; sw_sum = 0; note_col = 1; call = sos = ring_late = 0; pcol = 2; pthick = 1; home_down = 0; has_throw = 0; battery = -1;
	akku_reset(); hear_init(); kontakt_reset(); tag_reset(); wasser_reset(); tasche_reset(); fokus_reset(); ppage = bpage = pshow = wding = off_wish = 0; day_open(0); psel = pkind = lpage = apage = psure = 0;
}

static void check_alarm(void)
{
	int i, t = hh * 60 + mi;
	if (rung != t) rung = -1;
	for (i = 0; MIT_WECKER && i < 3 && rung < 0; i++)
		if (sv.al[i].mode && sv.al[i].h * 60 + sv.al[i].m == t && (sv.al[i].mode == 2 || kind_of(today()) == SCHULE)) { rung = t; ring_at = ms; ring_kind = 0; if (call || screen == SOS) ring_late = 1; else { leave(RING); screen = RING; dirty = 1; } }
	if (screen == RING && ms - ring_at > 120000) { screen = HOME; dirty = 1; }
}

void os_tick(uint32_t s, uint32_t m)
{
	int was = hh * 60 + mi, parent; uint32_t old = now;
	now = s; ms = m; calendar(); new_day(); fokus_tick(); akku_tick();
	if (sv.sleep == 2 && !asleep()) { sv.sleep = 1; dirty = 1; }
	if (hh * 60 + mi != was) { if (screen != PAINT && screen != NOTE) dirty = 1; check_alarm(); }      /* painting and notes show no time, and nothing may stop a finger that draws */
	 else if (screen == RING) check_alarm();
	if (MIT_WUERFEL && screen == DICE) { fly(ms); if (moved && dirty != 1) dice_picture(); } else if (rolling()) has_throw = 0;
	geraet_step();
	if (timer_on && (int32_t)(timer_end - ms) <= 0) { timer_on = 0; ring_at = ms; ring_kind = 1; if (call || screen == SOS) ring_late = 1; else { leave(RING); screen = RING; dirty = 1; } }
	if (voice == 1 && ms - voice_at >= MEMO_MAX * 1000u) voice_end();
	if (voice == 2 && ms - voice_at >= sv.memo[mview].secs * 1000u) { voice = 0; dirty = 1; }
	if (ms / 1000 != shown_s) { shown_s = ms / 1000; if ((screen == PIN && sv.pin_until && now <= sv.pin_until + 1) || (screen == TIMER && timer_on) || (screen == STOPW && sw_on) || voice == 1 || screen == CALL || screen == SOS) dirty = 1; }
	if (off_wish && ++off_wish > 2) { off_wish = 0; if (goes_dark()) page_back(); }
	termin_tick();
	parent = saving() || screen == BRIGHT || for_parents(screen);                 /* the saver has its own rules, see akku.h */
	if (home_down && !home_used && screen != CALL && screen != SOS && ms - home_since >= 2000) { home_used = 1; leave(PIN); ask_pin(0); dirty = 1; parent = 1; }
	if (home_down && has_phone && ms - home_since >= 5000 && screen != SOS && !call) { home_used = 1; sos_ask(); }          /* keep holding: help */
	if (locked() && screen != HOME && screen != RING && screen != WASSER && screen != NLIGHT && screen != PEOPLE && screen != CALL && screen != SOS && (focusing() || (!hear_page_ok() && !(ON_ATMEN && sv.g.abends && !in_school()))) && !parent) { leave(HOME); screen = HOME; dirty = 1; }
	if (screen == TASK && picked >= 0 && !explaining() && ms - feedback_at > 900) { next_task(); dirty = 1; }
	if ((screen == WAIT || screen == DONE) && !closed()) { screen = HOME; dirty = 1; }
	if (MIT_KAMERA && (screen == CAM || screen == GALLERY) && has_camera) {
		if (now > old && now - old < 5) sv.cam_used = (uint16_t)(sv.cam_used + now - old);
		if (filming && ms - film_at >= 15000) { film_end(); dirty = 1; }
		if (playing && ms - film_at >= sv.shot[view].secs * 1000u) { playing = 0; dirty = 1; }
		if (!cam_left()) { film_end(); playing = 0; screen = MENU; dirty = 1; }
		else if ((screen == CAM || playing) && ms - frame_at > 240) { frame_at = ms; dirty = 1; }
	}
	if (IN_GAME) game_tick(&sv.games, screen - MUEHLE, !is_dark && now > old && now - old < 5 ? (int)(now - old) : 0);
	kontakt_tick(old);
	if (screen == NLIGHT && (!locked() || ms - active_at > 60000)) { screen = HOME; dirty = 1; }
	if (!(is_dark && stays()) && screen != HOME && screen != RING && !filming && !voice && screen != CALL && screen != SOS && ms - active_at > (screen == LIGHT && (lamp || glow) ? LIGHT_MOST : 120000)) { to_clock(); active_at = ms; }
	if (MIT_FARBCODE && ((screen == WAIT && sv.code.run == 2) || (screen == LEARN && rounds_gone() && !closed()))) { open_code(tx, ty); dirty = 1; }      /* the game that has begun, or its end, is all that is left now */
	if (!MIT_FARBCODE || screen != CODE) code_moves = 0; else { int k = code_tick(&sv.code, ms); if (k == 1) dirty = 1; else if (k && dirty != 1) dirty = 2; }
	hear_tick(); use_tick();
	if (screen == FACE && !face_there(fview)) { face_step(fdir); dirty = 1; }       /* this picture cannot be read: the next one */
	if (is_dark) darkness();
	if (gl_tick()) return;                               /* seiten.h: while pages move nothing is drawn */
	if (dirty == 1) { draw(); dirty = 2; gl_drawn(); }        /* 1: draw everything again, 2: the picture is ready to be sent */
}

int os_dirty(void)
{
	int i, k;
	if (dirty != 2) return 0;
	for (i = 0; i < parts; i++) for (k = 0; k < 4; k++) sent[i][k] = part[i][k];
	sents = parts; parts = dirty = 0; return 1;
}
int os_area(int *x, int *y, int *w, int *h)
{
	const int *a;
	if (!sents) return 0;
	a = sent[--sents]; *x = a[0]; *y = a[1]; *w = a[2] - a[0]; *h = a[3] - a[1]; return 1;
}
uint16_t *os_fb(void) { return glass; }
uint8_t *os_save(void) { return (uint8_t *)&sv; }
int os_save_size(void) { return (int)sizeof sv; }
int os_alarm(void) { return in_school() && call == 3 && sv.school_ring ? 1 : in_school() || (screen == RING && ring_quiet) ? 0 : screen == RING || call == 3 ? 1 + sv.loud : fokus_sign(); }
#if MIT_KLANG
#define SELF_MADE (k_rate > 0)
#else
#define SELF_MADE 0
#endif
int os_note(void) { return MIT_FARBCODE && screen == CODE && sv.siren && sound_ok() && !SELF_MADE ? code_note(ms) : 0; }      /* who fetches os_sound() hears it there */
int os_level(void) { return light_level(); }
int os_light(void) { int l = light_level(); return l < 1000 ? 0 : l < 2600 ? 1 : l < 7000 ? 2 : 3; }
void os_again(void) { draw(); if (!dirty) parts = 0; }
uint32_t os_new_time(void) { uint32_t t = new_time; new_time = 0; return t; }
void os_camera(int present) { has_camera = present; }
int os_camera_side(void) { return cam_side; }
void os_voice(int present) { has_voice = present & 1; has_tape = present >> 1 & 1; }
void os_voice_over(int good)                             /* from the hardware layer: it was played to its end, or something went wrong. Then nothing is kept of a recording */
{
	if (!voice) return;
	if (voice == 1 && good) voice_end(); else { memo_bad = !good; voice = 0; }
	if (mview >= NMEMO || !sv.memo[mview].used) mview = 0;
	dirty = 1;
}
int os_where(void) { return screen; }
int os_thinks(void) { return MIT_BRETT && IN_GAME && think; }
void os_restarts(uint32_t n, uint32_t since) { restarts = n; restarts_since = since; if (screen == SETUP) dirty = 1; }
void os_careful(void)                                    /* after several faults in a row: what was going on is put away, the settings, drawings and notes stay */
{
	game_reset(&sv.games); code_reset(&sv.code); if (sv.face >= FACES) sv.face = 0;
	kept = 0; screen = HOME; dirty = 1;
}
int os_wants_shake(void) { return (MIT_WUERFEL && screen == DICE) || ON_WAAGE; }
void os_shake(void) { if (screen == DICE) kick(0, 0, 900, ms); }
/* thousandths of g, x to the right, y down on the glass, and when it was measured. The dice stay behind when the hand moves, and they fall to the
 * side that is held lower: both is the same for the sensor. A bump is short. Shaking or throwing goes on for a tenth of a second at least */
void os_motion(int x, int y, int z, uint32_t t)
{
	const int v[3] = {x, y, z}; int i, d = 0, dt = (int)(t - motion_at), had = mhave;
	if (MIT_WAAGE && screen == WAAGE) waage_motion(x, y, z);
	if (!MIT_WUERFEL || screen != DICE) { mhave = 0; return; }
	for (i = 0; i < 3; i++) { int e = v[i] - mlast[i]; d += e < 0 ? -e : e; mlast[i] = v[i]; }
	mhave = 1; motion_at = t;
	if (!had || dt <= 0 || dt > 400) { hard_from = hard_at = t - 1000; push_x = x; push_y = y; return; }
	if (dt < 40) d = d * 40 / (dt < 10 ? 10 : dt);       /* the change in 40 ms, however often the sensor is asked */
	fly(t); push_x = x; push_y = y;                      /* until now the old push was at work */
	if (d < 600) return;
	if (t - hard_at > 200) hard_from = t;
	hard_at = t;
	if (rolling()) kick(0, 0, 0, t); else if (t - hard_from >= 90) kick(0, 0, 150, t);
}
int os_parents(void) { return for_parents(screen) && screen != PIN; }      /* 1 on the pages behind the PIN */
void os_phone(int present) { phone_there = MIT_TELEFON && present; if (!present && (call || screen == SOS || screen == PEOPLE)) hang_up(); }
int os_voice_state(void)
{
#if MIT_KLAVIER
	if (screen == TASTEN && ta.page == 2) return 0x300;
#endif
	return voice == 1 ? 0x100 | mview : voice == 2 ? 0x200 | sv.memo[mview].slot : 0;
}
void os_battery(int percent, int plugged) { akku_measured(percent, plugged); }
void os_steps(uint32_t total)                            /* the counter of the sensor, it starts again at 0 after a restart */
{
	uint32_t n = step_known && total >= step_last ? total - step_last : step_known ? total : 0;
	has_steps = 1; step_known = 1; step_last = total;
	if (!n || !sv.steps_on || n > 5000) return;
	sv.steps += n; if (sv.steps > 99999) sv.steps = 99999;
	if (screen == STEPS && !dirty) dirty = 1;
}
int os_loaded(void)
{
	int i, ok = sv.magic == MAGIC && sv.tasks_i < 3 && sv.rounds_i < 4 && sv.rest_i < 3 && sv.max_i < 4 && sv.cam_i < 4 && sv.sleep < 3 && sv.from < 24 && sv.to < 24 && sv.loud < 2;
	ok = ok && sv.siren < 2 && sv.school_ring < 2 && sv.code_free < 2 && sv.code_try < 3;
	if (!code_ok(&sv.code)) code_reset(&sv.code);            /* a broken game is no reason to lose the settings of the parents */
	game_check(&sv.games);
	for (i = 0; ok && i < APPS; i++) ok = sv.level[i] < 4;
	for (i = 0; ok && i < 3; i++) ok = sv.al[i].h < 24 && sv.al[i].m < 60 && sv.al[i].mode < 3;
	ok = ok && termin_loaded();
	for (i = 0; ok && i < NSHOT; i++) ok = sv.shot[i].used < 2;
	for (i = 0; ok && i < NMEMO; i++) ok = sv.memo[i].used < 2 && sv.memo[i].slot < NMEMO && sv.memo[i].mo < 12;
	if (!geraet_ok()) geraet_reset();                    /* wrong settings of a gadget are no reason to lose the others */
	ok = ok && sv.memo_on < 2 && sv.steps_on < 2 && sv.timer_s >= 5 && sv.timer_s <= 3600 && sv.grade >= 1 && sv.grade <= 6 && sv.call_i < 4 && sv.face < FACES + PICS && sv.bright < NDAYS && sv.bright_n < NNIGHTS && sv.die < 6 && sv.dice >= 1 && sv.dice <= NDICE;
	for (i = 0; MIT_MALEN && ok && i < FP * FPH / 2; i++) ok = !(sv.paint[i] & 0x88);
	if (ok && !akku_ok()) akku_reset();
	if (ok && (sv.tools ^ sv.tools_ok) != TOOL_CHECK) tool_save(TOOLS_AT_FIRST);     /* no reason to lose the other settings */
	if (ok) fokus_loaded();
	if (ok && !tag_ok()) tag_reset();
	if (ok && !wasser_ok()) wasser_reset();
	if (ok && !tasche_ok()) tasche_reset();
	if (ok) kontakt_loaded();
	if (ok && sv.pos < TASKS[sv.tasks_i]) { dirty = 1; return 1; }
	os_init(rnd_s); return 0;
}

#ifdef __wasm__                                          /* the page puts a packet or a phone number here */
static uint32_t room_[16384];
void *os_pack_room(void) { return room_; }
int os_call_incoming_code(void) { return os_call_incoming((const char *)room_); }
/* For the presentation (site/): opens a page of the watch as a child would find it. The page sets the clock before. Only in the browser, the watch has no such door */
void os_demo(int n)
{
	int i; leave(HOME); screen = HOME; kept = 0; timer_on = 0; sv.school = 0; sv.sleep = 1; sv.to = n == 1 ? 6 : 8; sv.s_off = 0; is_dark = 0; tool_save(0xFFFFFFFFu); active_at = touched_at = ms;
	if (n == 1) { screen = DAY; day_open(0); }
	if (n == 2) sv.school = 1;
	if (n == 3) { sv.rounds = sv.pos = 0; sv.rest_until = 0; sv.grade = 3; open_app(KNOW); }
	if (n == 4) { sv.die = 1; sv.dice = 5; tool_open(DICE); throw_dice(); }
	if (n == 5) { static const uint8_t C[] = {3, 3, 2, 4, 4, 2, 5, 3, 1}; sv.games.used = 0; four_new(&sv.games.four); sv.games.four.play.solo = 0; sv.games.four.play.run = sv.games.four.play.seen = 1; for (i = 0; i < COUNT(C); i++) four_move(&sv.games.four, C[i]); tool_open(VIER); game_page = G_RUN; }
	if (n == 6) { note_page = 0; for (i = 0; i < NW * NH / 4; i++) sv.note[0][i] = 0; nthick = 1; note_col = 1; tool_open(NOTE); }
	if (n == 7) tool_open(PACK);
	if (n == 8) tool_open(SHELF);
	if (n == 9) { hold_used = 0; screen = ELTERN; }
	if (n == 10) tool_open(FOKUS);
	dirty = 1;
}
/* The wheel of a mouse, or a click on the small arrow: turns to the page behind (1) or in front (-1). 0: there is none, 2: one is moving already */
int os_turn(int d) { if (gl > 1 || gl_pos) return 2; if (!gl_may() || !gl_edge(d)) return 0; gl_go(d); return 1; }
void os_demo_pen(int colour, int thick) { note_col = colour & 3; nthick = thick % 3; ntools = 0; dirty = 1; }
#endif
