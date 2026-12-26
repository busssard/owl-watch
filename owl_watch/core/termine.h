/* Kinds of days, school mode, entries of the calendar, routines, and the pages that show them. A part of owl.c, which includes it before draw().
 *
 *   A day has one kind: Schultag, Wochenende, Ferien, Feiertag. It decides the plan of the day and the alarm "Schultage".
 *   School mode shows only the clock on a Schultag between two times, without any sound. Parents and SOS can always be called.
 *   An entry is made in the calendar on the watch, or comes from [termine] in the content file.
 *   A routine is only a line in "Mein Tag" at a time of the day. Nothing is ticked off, counted or remembered. */

enum { ELTERN = 80, T_MEHR, T_ART, T_SCHULE, T_NAME, T_ROUT, T_ROUTE, T_TAG, T_INFO, T_WAS, T_WORT, T_WANN, T_WIE };      /* up to T_ROUTE they belong to the parents */
enum { SCHULE, WOCHENENDE, FERIEN, FEIERTAG };
static const char *const KINDN[] = {"Schultag", "Wochenende", "Ferien", "Feiertag"};
static const uint32_t KINDC[] = {0x2C66D9, 0x6B4FC4, 0x0E7C86, 0xD04A35};

/* ---------- what the content packet has ---------- */
typedef struct { uint32_t tag, min, pic, name; } PcTermin;                 /* tag: 0 to 6 every week, 100 + month * 32 + day every year, otherwise the day since 2000. min 1440: all day */
typedef struct { uint32_t from, to, name; } Ferien;
typedef struct { uint32_t freq, min, pic, name; } Routine;                 /* freq: 0 off, 1 to 3 every so many days, 128 + weekdays (bit 0 is Monday) */
#define N_PARTS   ((int)(CW[5] - 16) / 8)                                    /* old packets have only the first seven */
#define PCTERM  PART(PcTermin, 7)
#define FERI    PART(Ferien, 8)
#define ROUTI   PART(Routine, 9)
#define N_PCTERM (N_PARTS > 7 ? (int)CW[18] : 0)
#define N_FERI   (N_PARTS > 8 ? (int)CW[20] : 0)
#define N_ROUTI  (MIT_ROUTINEN && N_PARTS > 9 ? (int)CW[22] < NROUT ? (int)CW[22] : NROUT : 0)

/* ---------- running state ---------- */
#define MAXL 128                                                           /* lines of one day */
static int zl[MAXL], zn;                                                   /* the lines of the day that is shown: (minute + 1) * 40000 + where it comes from */
enum { Z_PLAN = 0, Z_ROUT = 10000, Z_OWN = 20000, Z_PC = 30000 };
static int dfirst, dnext, tday, epage, tsel, tsure, twas, th, tm, tall, rfirst, rsel, artday;
static int gl, plan_n(void), plan_min(int i), plan_pic(int i); static uint32_t plan_days(int i); static const char *plan_name(int i);      /* tag.h: the plan of the packet, or that of the parents */
static uint8_t tword[15]; static int tlen;

/* ---------- pictures, drawn in a field from -32 to 32 and scaled ---------- */
static int bcx, bcy, bs, pale;                                             /* pale: half paper, for what is over */
#define PAST RGB(0x7A7D96)
static uint16_t bc(uint16_t c) { return pale ? (uint16_t)((c >> 1 & 0x7BEF) + (PAPER >> 1 & 0x7BEF)) : c; }
static int sc(int v) { v *= bs; return (v + (v < 0 ? -16 : 16)) / 32; }
static void bl(int x0, int y0, int x1, int y1, int t, uint16_t c) { line16(bcx * 16 + x0 * bs / 2, bcy * 16 + y0 * bs / 2, bcx * 16 + x1 * bs / 2, bcy * 16 + y1 * bs / 2, t * bs / 2, bc(c)); }
static void bd(int x, int y, int r, uint16_t c) { bl(x, y, x, y, 2 * r, c); }
static void br(int x, int y, int w, int h, int r, uint16_t c) { int a = bcx + sc(x), b = bcy + sc(y); rrect(a, b, bcx + sc(x + w) - a, bcy + sc(y + h) - b, sc(r), bc(c)); }
static void bp(uint16_t c, int n, const int8_t *q) { int16_t p[24]; int i; for (i = 0; i < 2 * n; i++) p[i] = (int16_t)((i & 1 ? bcy : bcx) + sc(q[i])); poly(p, n, bc(c)); }
#define BP(c, ...) do { static const int8_t q_[] = {__VA_ARGS__}; bp(c, COUNT(q_) / 2, q_); } while (0)
#define NBILD 21                                                           /* from here on they are in dinge.h */
static void ding(int n, int cx, int cy, int s);
static void bild(int n, int cx, int cy, int s)
{
	const uint16_t wood = RGB(0x8A5A34), skin = RGB(0xF3C19A), grey = SLATE; int i;
	if (n >= NBILD) { ding(n, cx, cy, s); return; }
	bcx = cx; bcy = cy; bs = s;
	switch (n) {
	case 0: br(-29, 20, 58, 7, 3, grey); br(-24, 0, 48, 20, 4, CORAL); br(-24, -5, 48, 11, 5, RGB(0xF7A8C4)); for (i = -13; i < 14; i += 13) { bl(i, -6, i, -14, 5, BLUE); bd(i, -23, 5, YELLOW); } break;               /* birthday */
	case 1: br(-13, -25, 26, 18, 7, INK); br(-7, -19, 14, 12, 3, WHITE); br(-29, -14, 58, 41, 8, BLUE); br(-5, -7, 10, 27, 2, WHITE); br(-13, 1, 26, 10, 2, WHITE); break;                                      /* doctor's bag */
	case 2: bd(-14, 18, 9, VIOLET); bd(15, 12, 9, VIOLET); bl(-7, 18, -7, -18, 5, VIOLET); bl(22, 12, 22, -24, 5, VIOLET); bl(-6, -18, 21, -24, 9, VIOLET); break;                                             /* music */
	case 3: bd(16, -8, 9, skin); bl(-20, 0, 2, -4, 11, CORAL); bl(0, -5, 4, -23, 6, skin); bl(4, -23, 17, -24, 6, skin); for (i = 0; i < 2; i++) { int k, y = 12 + i * 12; for (k = -28; k < 28; k += 14) bl(k, y + ((k + 28) / 14 % 2) * 6, k + 14, y + ((k + 42) / 14 % 2) * 6, 5, BLUE); } break;   /* swimming */
	case 4: bd(0, 0, 29, INK); bd(0, 0, 26, WHITE); for (i = 0; i < 360; i += 72) bl(isin(i) * 10 / 16384, -icos(i) * 10 / 16384, isin(i) * 26 / 16384, -icos(i) * 26 / 16384, 3, INK); BP(INK, 0, -12, 12, -4, 7, 10, -7, 10, -12, -4); break;    /* ball */
	case 5: bd(-13, -15, 10, CORAL); br(-26, -2, 26, 30, 11, CORAL); bd(15, -9, 9, BLUE); br(4, 3, 23, 25, 10, BLUE); break;                                                                                  /* visitors */
	case 6: bd(0, 0, 30, SKY); bd(-8, -7, 12, WHITE); bd(8, -7, 12, WHITE); BP(WHITE, -20, -5, 20, -5, 15, 6, 11, 22, 5, 22, 0, 8, -5, 22, -11, 22, -15, 6); break;                                          /* tooth */
	case 7: br(-29, -20, 58, 38, 8, YELLOW); for (i = 0; i < 3; i++) br(-24 + i * 17, -13, 14, 13, 2, BLUE); br(-29, 5, 58, 4, 0, CORAL); bd(-15, 18, 8, INK); bd(15, 18, 8, INK); bd(-15, 18, 3, MIST); bd(15, 18, 3, MIST); break;   /* bus */
	case 8: br(-29, 2, 28, 27, 4, BLUE); br(1, 2, 28, 27, 4, GREEN); br(-14, -28, 28, 28, 4, CORAL); bd(0, -14, 7, WHITE); bd(-15, 15, 6, YELLOW); br(9, 10, 12, 12, 1, WHITE); break;                         /* bricks */
	case 9: bl(-10, 12, 13, -11, 15, YELLOW); bl(16, -14, 20, -18, 15, CORAL); BP(skin, -25, 26, -17, 7, -5, 19); BP(INK, -26, 27, -23, 18, -17, 24); break;                                                /* pencil */
	case 10: br(-21, -29, 42, 58, 5, SLATE); br(-18, -26, 36, 52, 3, WHITE); for (i = 0; i < 3; i++) bl(-11, -16 + i * 9, 11, -16 + i * 9, 3, SLATE); bl(-9, 15, -2, 21, 5, GREEN); bl(-2, 21, 11, 8, 5, GREEN); break;    /* test */
	case 11: bd(19, -19, 9, YELLOW); br(-30, 19, 60, 10, 5, RGB(0xF0C070)); bl(-8, -10, 2, 20, 4, wood); BP(CORAL, -30, 4, -28, -10, -16, -21, -1, -22, 11, -12, 15, -7); BP(WHITE, -20, 1, -16, -20, -5, -21, 1, -4); break;        /* parasol */
	case 12: for (i = 0; i < 4; i++) bl(6 + i * 6, -3 - i * 6, -4 + i * 6, -13 - i * 6, 7, i & 1 ? SKY : RGB(0x5BA9E0)); bl(-23, 25, 26, -22, 10, BLUE); bl(-23, 25, -12, 14, 13, CORAL); break;                                                                        /* toothbrush */
	case 13: bl(-22, 27, -22, -20, 5, grey); bl(-22, -20, 4, -25, 5, grey); br(-8, -22, 34, 9, 4, grey); for (i = 0; i < 6; i++) bl(-2 + i % 3 * 11, -4 + i / 3 * 16, -2 + i % 3 * 11, 3 + i / 3 * 16, 5, BLUE); break;       /* shower */
	case 14: bd(0, 8, 19, skin); bd(-16, -8, 10, SKY); bd(0, -15, 13, SKY); bd(16, -8, 10, SKY); bd(-7, -19, 4, WHITE); bd(13, -11, 3, WHITE); bd(-7, 7, 3, INK); bd(7, 7, 3, INK); bl(-6, 17, 6, 17, 3, CORAL); break;         /* washing hair */
	case 15: bl(-13, 14, 13, -26, 6, grey); bl(13, 14, -13, -26, 6, grey); bd(-15, 18, 10, CORAL); bd(15, 18, 10, CORAL); bd(-15, 18, 5, WHITE); bd(15, 18, 5, WHITE); break;                                 /* scissors */
	case 16: bl(20, -28, -3, 5, 6, wood); BP(YELLOW, -13, -4, 9, 11, -8, 29, -29, 16); bl(-13, -2, 8, 12, 6, CORAL); break;                                                                                    /* broom */
	case 17: br(-14, 0, 28, 25, 12, wood); bd(-21, -3, 7, wood); bd(-8, -17, 8, wood); bd(8, -17, 8, wood); bd(21, -3, 7, wood); break;                                                                      /* paw */
	case 18: BP(RGB(0xC8683C), -15, 10, 15, 10, 10, 29, -10, 29); bl(0, 10, 0, -10, 4, GREEN); bl(2, 5, 12, -1, 6, GREEN); for (i = 0; i < 360; i += 72) bd(isin(i) * 10 / 16384, -15 - icos(i) * 10 / 16384, 7, CORAL); bd(0, -15, 6, YELLOW); break;    /* flower */
	case 19: BP(BLUE, -30, -18, 0, -13, 30, -18, 30, 20, 0, 26, -30, 20); BP(WHITE, -26, -20, 0, -14, 26, -20, 26, 15, 0, 21, -26, 15); bl(0, -13, 0, 22, 2, INK); for (i = 0; i < 3; i++) { bl(-20, -10 + i * 9, -6, -7 + i * 9, 2, grey); bl(6, -7 + i * 9, 20, -10 + i * 9, 2, grey); } break;   /* book */
	default: BP(CORAL, 0, -28, 8, -9, 28, -8, 12, 5, 18, 25, 0, 14, -18, 25, -12, 5, -28, -8, -8, -9);
	}
}
#include "dinge.h"
static const char *const WASN[] = {"Geburtstag", "Arzt", "Musik", "Schwimmen", "Sport", "Besuch", "Zahnarzt", "Ausflug", "Spielen", "Eigenes Wort", "Test", "Ferien"};
#define EIGENES 9

/* ---------- dates and the kinds of days ---------- */
static int today(void) { return (int)(now / 86400); }
static int wday(int day) { return (day + 5) % 7; }
static char *dtext(char *p, int day, const char *const *mon) { int y, m, d; datum((uint32_t)day, &y, &m, &d); p = num(put(put(p, DAYN[wday(day)]), " "), d); return put(put(p, ". "), mon[m]); }
static const Ferien *ferien_on(int day) { int i; for (i = 0; i < N_FERI; i++) if (day >= (int)FERI[i].from && day <= (int)FERI[i].to) return &FERI[i]; return 0; }
static int kind_plain(int day)                           /* what the calendar says */
{
	int y, m, d; datum((uint32_t)day, &y, &m, &d); fest(y, m, d);
	return fest_free ? FEIERTAG : ferien_on(day) ? FERIEN : wday(day) > 4 ? WOCHENENDE : SCHULE;
}
static int kind_of(int day)                              /* and what the parents have made of it */
{
	int i, k = kind_plain(day);
	for (i = 0; i < NFLIP; i++) if (sv.flip[i] && (sv.flip[i] & 0x7FFF) == day) return !(sv.flip[i] & 0x8000) ? SCHULE : k ? k : FERIEN;
	return k;
}
static void flip_day(int day)                            /* the first tap changes the day, the second one takes that back */
{
	int i, k = 0;
	for (i = 0; i < NFLIP; i++) if (sv.flip[i] && (sv.flip[i] & 0x7FFF) == day) { sv.flip[i] = 0; return; }
	for (i = 0; i < NFLIP; i++) if ((sv.flip[i] & 0x7FFF) < (sv.flip[k] & 0x7FFF)) k = i;      /* a free place, or the oldest day */
	sv.flip[k] = (uint16_t)(day | (kind_plain(day) == SCHULE ? 0x8000 : 0));
}
static char *kind_text(char *b, int day)                 /* "Weihnachtsferien", "Schultag, Nikolaus" */
{
	int y, m, d, k = kind_of(day); const char *f; const Ferien *r = ferien_on(day); char *p;
	datum((uint32_t)day, &y, &m, &d); f = fest(y, m, d);
	if (k == FEIERTAG && f) return put(b, f);
	p = put(b, k != FERIEN ? KINDN[k] : r ? T(r->name) : "Schulfrei");
	if (f) { put(put(p, ", "), f); if (text_w(b, &F14) > 210) return put(b, f); }
	return b + slen(b);
}

/* ---------- school mode ---------- */
static int school_today(void) { return MIT_SCHULE && sv.school && kind_of(today()) == SCHULE && hh * 60 + mi < sv.s_to; }      /* there is something to end for today */
static int in_school(void) { int t = hh * 60 + mi; return MIT_SCHULE && sv.school && t >= sv.s_from && t < sv.s_to && sv.s_off != today() && kind_of(today()) == SCHULE; }

/* ---------- entries ---------- */
static int own_on(const Termin *t, int day) { return t->what && (t->week ? day >= t->day && (day - t->day) % 7 == 0 : day == t->day); }
static int pc_on(const PcTermin *t, int day)
{
	int y, m, d;
	if (t->tag < 7) return wday(day) == (int)t->tag;
	if (t->tag >= 600) return (int)t->tag == day;
	datum((uint32_t)day, &y, &m, &d); return (int)t->tag == 100 + m * 32 + d;
}
static int entries(int day) { int i, n = 0; for (i = 0; i < NTERM; i++) n += own_on(&sv.term[i], day); for (i = 0; i < N_PCTERM; i++) n += pc_on(&PCTERM[i], day); return n; }
static int term_slot(void)                               /* a free place, or that of the oldest single entry that is over for more than a week. -1: full */
{
	int i, k = -1;
	for (i = 0; i < NTERM; i++) if (!sv.term[i].what) return i;
	for (i = 0; i < NTERM; i++) if (!sv.term[i].week && sv.term[i].day + 7 < today() && (k < 0 || sv.term[i].day < sv.term[k].day)) k = i;
	return k;
}
static int letter_ok(int c) { return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == ' ' || c == 0xC4 || c == 0xD6 || c == 0xDC || c == 0xE4 || c == 0xF6 || c == 0xFC || c == 0xDF; }
static int word_len(const uint8_t *w, int max)           /* -1 if this cannot come from the keyboard */
{
	int i, k; for (i = 0; i < max && w[i]; i++) if (!letter_ok(w[i])) return -1;
	for (k = i; k < max; k++) if (w[k]) return -1;
	return i && w[0] == ' ' ? -1 : i;
}
static int term_ok(const Termin *t)                      /* for a block that comes back from the flash */
{
	int n = word_len(t->wort, 14);
	if (!t->what) return !t->day && !t->h && !t->m && !t->week && !n;
	if (t->what > COUNT(WASN) || !t->day || t->h > 24 || t->m > 59 || t->week > 1) return 0;
	return t->what == EIGENES + 1 ? n > 0 : n == 0;
}
static char *letters(char *b, const uint8_t *w, int max) /* own words are kept with one byte for each letter */
{
	char *p = b; int i;
	for (i = 0; i < max && w[i]; i++) if (w[i] < 128) *p++ = (char)w[i]; else { *p++ = (char)(0xC0 | w[i] >> 6); *p++ = (char)(0x80 | (w[i] & 63)); }
	*p = 0; return b;
}
static const char *utf(const uint8_t *w) { static char b[32]; return letters(b, w, 14); }
const char *os_name(void) { static char b[28]; return letters(b, sv.name, 12); }

/* ---------- routines ---------- */
static int rout_id(int i)                                /* what the parents set belongs to the words, not to the place in the file */
{
	const char *s; uint32_t h = 5381, j; for (s = T(ROUTI[i].name); *s; s++) h = h * 33 + (uint8_t)*s;
	for (j = 0; j < (uint32_t)i; j++) if (ROUTI[j].name == ROUTI[i].name) h = h * 33 + 1;                    /* in the morning and in the evening: two lines with the same words */
	return (int)(h % 65535 + 1);
}
static Rout rout(int i)
{
	Rout r; int k, id = rout_id(i);
	for (k = 0; k < NROUT; k++) if (sv.rout[k].id == id) return sv.rout[k];
	r.id = (uint16_t)id; r.min = (uint16_t)ROUTI[i].min; r.freq = (uint8_t)ROUTI[i].freq; r.phase = 0; return r;
}
static void rout_keep(Rout r)
{
	int k, i, f = -1;
	for (k = 0; k < NROUT; k++) if (sv.rout[k].id == r.id) { sv.rout[k] = r; return; }
	for (k = 0; k < NROUT && f < 0; k++) { for (i = 0; i < N_ROUTI && rout_id(i) != sv.rout[k].id; i++) { } if (i == N_ROUTI) f = k; }     /* a free place, or a line that is no longer in the file */
	if (f >= 0) sv.rout[f] = r;
}
static int rout_on(int i, int day) { Rout r = rout(i); return r.freq & 128 ? r.freq >> wday(day) & 1 : r.freq && day % r.freq == r.phase % r.freq; }
static int rout_ok(const Rout *r) { return r->min < 1440 && (r->freq < 4 || r->freq > 128) && r->phase < 3; }
static char *freq_text(char *p, int f)
{
	int i, k = 0;
	if (f < 128) return put(p, f == 0 ? "aus" : f == 1 ? "jeden Tag" : f == 2 ? "jeden 2. Tag" : "jeden 3. Tag");
	for (i = 0; i < 7; i++) if (f >> i & 1) { if (k++) p = put(p, " "); p = put(p, DAYN[i]); }
	return p;
}

/* ---------- the lines of a day in order of time ---------- */
static int plan_on(int i, int kind, int w)               /* bits 0 to 3: kinds of days, bits 8 to 14: only on these weekdays */
{
	uint32_t d = plan_days(i);
	return (d >> kind & 1) && (!(d >> 8) || (d >> (8 + w) & 1));
}
static void line_add(int min, int src)
{
	int i, k = (min + 1) * 40000 + src;
	if (zn == MAXL) { if (k > zl[zn - 1]) return; zn--; }
	for (i = zn++; i && zl[i - 1] > k; i--) zl[i] = zl[i - 1];
	zl[i] = k;
}
static void day_list(int day, int all)                   /* all: with the plan and the routines */
{
	int i, k = kind_of(day); zn = 0;
	for (i = 0; i < NTERM; i++) if (own_on(&sv.term[i], day)) line_add(sv.term[i].h > 23 ? -1 : sv.term[i].h * 60 + sv.term[i].m, Z_OWN + i);
	for (i = 0; i < N_PCTERM; i++) if (pc_on(&PCTERM[i], day)) line_add(PCTERM[i].min > 1439 ? -1 : (int)PCTERM[i].min, Z_PC + i);
	for (i = 0; all && i < N_ROUTI; i++) if (rout_on(i, day)) line_add(rout(i).min, Z_ROUT + i);
	for (i = 0; all && i < plan_n(); i++) if (plan_min(i) >= 0 && plan_on(i, k, wday(day))) line_add(plan_min(i), Z_PLAN + i);
}
typedef struct { int src, min, pic, week; const char *name; } Zeile;       /* src: one of Z_, min -1: all day, pic -1: none */
static Zeile zeile(int key)
{
	Zeile z; int s = key % 40000, i = s % 10000;
	z.src = s - i; z.min = key / 40000 - 1; z.pic = -1; z.week = 0;
	if (z.src == Z_PLAN) { z.name = plan_name(i); z.pic = plan_pic(i); }
	else if (z.src == Z_ROUT) { z.name = T(ROUTI[i].name); z.pic = (int)ROUTI[i].pic; }
	else if (z.src == Z_PC) { z.name = T(PCTERM[i].name); z.pic = (int)PCTERM[i].pic; z.week = PCTERM[i].tag < 7; }
	else { const Termin *t = &sv.term[i]; z.pic = t->what - 1; z.name = z.pic == EIGENES ? utf(t->wort) : WASN[z.pic]; z.week = t->week; }
	return z;
}
static void draw_wort(void), word_key(int x, int y), to_clock(void); static int code_moves;
#include "tag.h"

/* ---------- the calendar ---------- */
static void draw_cal(void)
{
	char b[64]; int i, one = (int)daynum(cy, cm, 1), first = wday(one), n = mdays(cy, cm), e;
	rect(0, 0, W, H, PAPER); rect(0, 0, W, 36, GREEN);
	num(put(put(b, MONTH[cm]), " "), cy); text(120, 18, b, &F18, WHITE, 1);
	{ int cx = 18, cy = 18; uint16_t col = WHITE; P(6, -9, 6, 9, -8, 0); } { int cx = 222, cy = 18; uint16_t col = WHITE; P(-6, -9, -6, 9, 8, 0); }
	for (i = 0; i < 7; i++) text(18 + i * 34, 45, DAYN[i], &F14, i > 4 ? CORAL : SLATE, 1);
	for (i = 1; i <= n; i++) {
		int c = first + i - 1, x = 18 + c % 7 * 34, y = 65 + c / 7 * 24, now_ = one + i - 1 == today(), k = kind_of(one + i - 1), sel = i == cd;
		if (k > WOCHENENDE) rect(x - 17, y - 12, 34, 24, k == FERIEN ? RGB(0xC4E6EA) : RGB(0xFAD0C8));                                      /* free of school */
		if (sel) rrect(x - 16, y - 12, 32, 24, 8, YELLOW);
		if (now_) rrect(x - (sel ? 13 : 15), y - (sel ? 9 : 11), sel ? 26 : 30, sel ? 18 : 22, 7, GREEN);
		num(b, i); text(x, y - 1, b, &F14, now_ ? WHITE : (c % 7 > 4 || k == FEIERTAG) && !sel ? RGB(0xB83420) : INK, 1);
		if (entries(one + i - 1)) rrect(x - 8, y + 6, 16, 4, 2, now_ ? YELLOW : BLUE);                                                    /* something is planned */
		if (fest(cy, cm, i)) disc(x + 12, y - 8, 3, CORAL);
	}
	rrect(3, 200, 234, 38, 12, BLUE); dtext(b, one + cd - 1, MONTH); text(14, 210, b, &F14, WHITE, 0);
	{ int cx = 222, cy = 219; uint16_t col = WHITE; P(-6, -10, -6, 10, 8, 0); }
	e = entries(one + cd - 1); if (e) put(num(b, e), e == 1 ? " Eintrag" : " Einträge"); else kind_text(b, one + cd - 1);
	text(14, 227, b, &F14, YELLOW, 0);
}
static void cal_tap(int x, int y)
{
	int i;
	if (y < 38) {
		if (x >= 80 && x <= 160) { cy = yy; cm = mo; cd = dd; return; }
		i = cy * 12 + cm + (x < 80 ? -1 : 1); if (i >= 2024 * 12 && i < 2070 * 12) { cy = i / 12; cm = i % 12; cd = 1; }
		return;
	}
	if (y < 198) {
		if (y < 53) return;
		i = (y - 53) / 24 * 7 + (x - 1) / 34 - wday((int)daynum(cy, cm, 1)) + 1;
		if (i < 1 || i > mdays(cy, cm)) return;
		if (i != cd) { cd = i; return; }                 /* the second tap on a day opens it */
	}
	tday = (int)daynum(cy, cm, cd); epage = 0; screen = T_TAG;
}

/* ---------- the page of one day ---------- */
static void time_text(char *b, int min, int week) { char *p = min < 0 ? put(b, "ganzer Tag") : put(hm(b, min / 60, min % 60), " Uhr"); if (week) put(p, ", jede Woche"); }
static void draw_tag(void)
{
	char b[80]; int i, w, k = kind_of(tday), pages;
	day_list(tday, 0); pages = zn ? (zn + 2) / 3 : 1; if (epage >= pages) epage = 0;
	rect(0, 0, W, H, PAPER); rect(0, 0, W, 45, RGB(KINDC[k])); dtext(b, tday, MONTH); text(120, 12, b, &F18, WHITE, 1);
	kind_text(b, tday); w = text_w(b, &F14) + 20; rrect(120 - w / 2, 23, w, 19, 9, WHITE); text(120, 32, b, &F14, RGB(KINDC[k]), 1);
	if (!zn) text(120, 112, "Noch nichts geplant", &F18, SLATE, 1);
	for (i = 0; i < 3 && epage * 3 + i < zn; i++) {
		int y = 47 + i * 48; Zeile z = zeile(zl[epage * 3 + i]);
		rrect(4, y + 1, 232, 46, 11, WHITE); bild(z.pic, 29, y + 24, 17);
		text(56, y + 16, z.name, text_w(z.name, &F18) > 174 ? &F14 : &F18, INK, 0); time_text(b, z.min, z.week); text(56, y + 35, b, &F14, SLATE, 0);
	}
	w = pages > 1 ? 146 : 232;
	if (!MIT_EINTRAEGE) ;                                /* only what comes from inhalt.txt */
	else if (term_slot() < 0) { rrect(4, 194, w, 44, 13, MIST); text(4 + w / 2, 216, "Alles voll", &F18, SLATE, 1); }
	else { rrect(4, 194, w, 44, 13, GREEN); text(4 + w / 2, 216, "+ Neu", &F26, WHITE, 1); }
	if (pages > 1) { rrect(154, 194, 82, 44, 13, BLUE); arrow(176, 216, 0, WHITE); num(put(num(b, epage + 1), "/"), pages); text(212, 216, b, &F18, WHITE, 1); }
}
static void draw_info(void)                              /* one entry, large. Here it can be deleted */
{
	char b[48]; Zeile z = zeile(tsel); int own = z.src == Z_OWN;
	rect(0, 0, W, H, PAPER); disc(120, 48, 45, WHITE); bild(z.pic, 120, 48, 34);
	text(120, 112, z.name, fit(z.name, 228), INK, 1);
	if (tsure) { text(120, 146, "Löschen?", &F26, RGB(0xB83420), 1); if (z.week) text(120, 172, "Dann ist es in jeder Woche weg.", &F14, SLATE, 1); }
	else { time_text(b, z.min, 0); text(120, 142, b, &F18, INK, 1); if (z.week) put(put(b, "jede Woche, "), DAYL[wday(tday)]); else dtext(b, tday, MONTH); text(120, 168, b, &F14, SLATE, 1); }
	if (!own) button(4, 188, 232, 50, "Gut", GREEN, WHITE);
	else if (tsure) { button(4, 188, 113, 50, "Nein", BLUE, WHITE); button(123, 188, 113, 50, "Ja", CORAL, WHITE); }     /* a double tap on "Löschen" ends on "Nein" */
	else { button(4, 188, 113, 50, "Löschen", CORAL, WHITE); button(123, 188, 113, 50, "Gut", GREEN, WHITE); }
}

/* ---------- a new entry: what, when, how often ---------- */
static int was_x(int c) { return c ? 24 + c * 72 : 0; }                    /* the first column is wider, for the long words */
static void draw_was(void)
{
	if (!MIT_EINTRAEGE) return;
	int i; rect(0, 0, W, H, MIST);
	for (i = 0; i < 12; i++) { int x = was_x(i % 3), y = i / 3 * 60, w = i % 3 ? 72 : 96; rrect(x + 1, y + 1, w - 2, 58, 8, WHITE); bild(i, x + w / 2, y + 23, 19); text(x + w / 2, y + 51, WASN[i], &F14, INK, 1); }
}
static const uint8_t ABC[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ\xC4\xD6\xDC ";
static int other_form(int c) { return c == 's' ? 0xDF : c == 0xDF ? 'S' : c == ' ' ? 0 : (c >= 'a' && c <= 'z') || c >= 0xE0 ? c - 32 : c + 32; }      /* a and A, but s, ß and S */
static int naming(void); static void kon_named(void); static int kon_split(const char *s), kontakt_hold(void);      /* the same keyboard writes the names in kontakte.h */
static void word_line(void)
{
	if (!MIT_TASTATUR) return;
	const char *s = utf(tword); int w = text_w(s, &F18), big = w <= 90, ok = tlen || (naming() && naming() != 3), o = tlen && letter_ok(tword[tlen - 1]) ? other_form(tword[tlen - 1]) : 0; uint8_t c[2]; char b[4]; c[0] = (uint8_t)o; c[1] = 0;
	rect(0, 0, W, 40, INK); rrect(2, 3, 103, 34, 8, WHITE); if (!big) w = text_w(s, &F14);
	if (!tlen) text(8, 20, naming() && naming() != 3 ? "Name" : "Dein Wort", &F14, SLATE, 0);
	else if (w <= 92) text(6, 20, s, big ? &F18 : &F14, INK, 0); else { text(98, 20, s, &F14, INK, 2); w = 92; }      /* the end of a long word is what counts while typing */
	rect(tlen ? 7 + w : 5, 10, 2, 20, CORAL);
	rrect(108, 3, 39, 34, 8, o ? BLUE : PANEL); letters(b, c, 1); text(127, 20, b, &F26, WHITE, 1);          /* what the last letter could be instead */
	rrect(149, 3, 43, 34, 8, tlen ? CORAL : PANEL); { int cx = 170, cy = 20, i; uint16_t col = WHITE; P(-15, 0, -5, -10, 14, -10, 14, 10, -5, 10); } line(169, 16, 177, 24, 3, tlen ? CORAL : PANEL); line(177, 16, 169, 24, 3, tlen ? CORAL : PANEL);
	rrect(195, 3, 43, 34, 8, ok ? GREEN : PANEL); tick_mark(216, 20, ok ? WHITE : SLATE);
}
static void draw_wort(void)                              /* every field is 40 x 40 */
{
	if (!MIT_TASTATUR) return;
	int i; char b[4];
	rect(0, 0, W, H, INK); word_line();
	for (i = 0; i < 30; i++) {
		int x = i % 6 * 40, y = 40 + i / 6 * 40; uint8_t c[2]; c[0] = ABC[i]; c[1] = 0; letters(b, c, 1);
		rrect(x + 1, y + 1, 38, 38, 8, i > 28 ? BLUE : PANEL);
		if (i > 28) { line(x + 11, y + 21, x + 11, y + 26, 3, WHITE); line(x + 11, y + 26, x + 29, y + 26, 3, WHITE); line(x + 29, y + 26, x + 29, y + 21, 3, WHITE); } else text(x + 20, y + 20, b, &F26, WHITE, 1);
	}
}
static const char *was_name(void) { return twas == EIGENES ? utf(tword) : WASN[twas]; }
static void wann_open(void) { th = hh < 23 ? hh + 1 : 23; tm = tall = 0; screen = T_WANN; }
static void wann_line(void)
{
	char b[4]; rect(18, 87, 204, 47, PAPER);
	num(b, th); text(68, 110, b, &F44, INK, 1); text(120, 108, ":", &F44, INK, 1); b[0] = (char)('0' + tm / 10); b[1] = (char)('0' + tm % 10); b[2] = 0; text(172, 110, b, &F44, INK, 1);
}
static void draw_wann(void)
{
	if (!MIT_EINTRAEGE) return;
	const char *s = was_name();
	rect(0, 0, W, H, PAPER); disc(26, 19, 18, WHITE); bild(twas, 26, 19, 15); text(52, 19, s, &F18, INK, 0); if (text_w(s, &F18) < 110) text(230, 19, "Wann?", &F18, SLATE, 2);
	plusminus(68, 62, 1); plusminus(172, 62, 1); plusminus(68, 159, 0); plusminus(172, 159, 0); wann_line();
	button(4, 190, 113, 48, "ganzer Tag", VIOLET, WHITE); button(123, 190, 113, 48, "Weiter", GREEN, WHITE);
}
static void draw_wie(void)
{
	if (!MIT_EINTRAEGE) return;
	char b[48]; const char *s = was_name();
	rect(0, 0, W, H, PAPER); disc(34, 36, 29, WHITE); bild(twas, 34, 36, 23); text(74, 24, s, text_w(s, &F18) > 160 ? &F14 : &F18, INK, 0);
	time_text(b, tall ? -1 : th * 60 + tm, 0); text(74, 52, b, &F18, SLATE, 0);
	rrect(4, 74, 232, 78, 16, BLUE); text(120, 102, "einmal", &F26, WHITE, 1); dtext(put(b, "nur "), tday, MONTH); text(120, 132, b, &F14, WHITE, 1);
	rrect(4, 158, 232, 78, 16, VIOLET); text(120, 186, "jede Woche", &F26, WHITE, 1); put(put(b, "immer am "), DAYL[wday(tday)]); text(120, 216, b, &F14, WHITE, 1);
}
static void term_keep(int week)
{
	if (!MIT_EINTRAEGE) return;
	int i, k = term_slot(); Termin *t; if (k < 0) return;
	t = &sv.term[k]; t->day = (uint16_t)tday; t->what = (uint8_t)(twas + 1); t->week = (uint8_t)week; t->h = (uint8_t)(tall ? 24 : th); t->m = (uint8_t)(tall ? 0 : tm);
	for (i = 0; i < 14; i++) t->wort[i] = twas == EIGENES ? tword[i] : 0;
	day_list(tday, 0); for (i = 0; i < zn; i++) if (zl[i] % 40000 == Z_OWN + k) epage = i / 3;               /* show the page where it stands */
}
static void word_open(int to, const uint8_t *old) { int i; if (kept >= T_WORT) kept = 0; for (i = 0; i < 15; i++) tword[i] = old && i < 12 ? old[i] : 0; for (tlen = 0; tword[tlen]; tlen++) { } screen = to; }
static void word_key(int x, int y)
{
	if (!MIT_TASTATUR) return;
	int c, k, name = naming(), full = tlen >= (name && name != 3 ? 12 : 14);
	if (y < 40) {
		if (x >= 193) {
			while (tlen && tword[tlen - 1] == ' ') tword[--tlen] = 0;
			if (name == 2) { kon_named(); return; }
			if (name == 3) { plan_named(); return; }
			if (name) { for (k = 0; k < 12; k++) sv.name[k] = tword[k]; screen = SETUP; return; }
			if (tlen) { wann_open(); return; }
		} else if (x >= 148) { if (tlen) tword[--tlen] = 0; }
		else if (x >= 106 && tlen && letter_ok(tword[tlen - 1]) && (c = other_form(tword[tlen - 1])) != 0) tword[tlen - 1] = (uint8_t)c;
	} else if (!full) {
		k = (y - 40) / 40 * 6 + x / 40; c = ABC[k > 29 ? 29 : k];
		if (c == ' ') { if (!tlen || tword[tlen - 1] == ' ') c = 0; }
		else if (tlen && tword[tlen - 1] != ' ') c += 32;                                                       /* the first letter of a word is large, the others are small */
		if (c) tword[tlen++] = (uint8_t)c;
	}
	if (((!name || name == 3) && text_w(utf(tword), &F14) > (name && wding ? 108 : 140)) || (name == 2 && kon_split(utf(tword)) < 0)) tword[--tlen] = 0;      /* it has to fit into "Mein Tag" or next to the picture of a contact */
	word_line(); changed(0, 0, W, 40); by_itself();
}

/* ---------- for the parents: kinds of days, routines ---------- */
static void art_open(int day) { artday = day; screen = T_ART; }            /* a third line for a day that was chosen in the calendar */
static int art_day(int i) { return i == 0 ? today() : i == 1 ? today() + 1 : artday > today() + 1 || (artday && artday < today()) ? artday : 0; }
static void draw_art(void)
{
	int i, d, k; char b[40];
	rect(0, 0, W, H, INK); header("Schulfrei?", "Zurück");
	for (i = 0; i < 3; i++) {
		if (!(d = art_day(i))) continue;
		k = kind_of(d); rrect(4, 44 + i * 50, 232, 47, 10, PANEL); if (i < 2) text(12, 58 + i * 50, i ? "Morgen" : "Heute", &F14, WHITE, 0);
		dtext(b, d, MON); text(12, (i < 2 ? 77 : 67) + i * 50, b, &F14, i < 2 ? MIST : WHITE, 0);
		rrect(110, 49 + i * 50, 120, 37, 10, RGB(KINDC[k])); text(170, 67 + i * 50, KINDN[k], &F18, WHITE, 1);
	}
	wrap(120, art_day(2) ? 207 : 166, 228, 20, "Antippen wechselt zwischen Schule und frei.", &F14, MIST);
	if (!art_day(2)) text(120, 220, "Plan und Wecker folgen.", &F14, MIST, 1);
}
static void pm(int x, int y, int w, int h) { rrect(x, y, w, h, 14, BLUE); text(x + w / 2, y + h / 2, "−", &F26, WHITE, 1); x = x < 10 ? W - x - w : W - 4 - w; rrect(x, y, w, h, 14, BLUE); text(x + w / 2, y + h / 2, "+", &F26, WHITE, 1); }      /* minus here, plus at the right edge */
static void school_line(void)
{
	char b[8]; int i;
	for (i = 0; i < 2; i++) { int t = i ? sv.s_to : sv.s_from; rect(114, 87 + i * 48, 60, 46, INK); hm(b, t / 60, t % 60); text(144, 110 + i * 48, b, &F18, sv.school ? YELLOW : SLATE, 1); }
}
static void draw_schule(void)
{
	if (!MIT_SCHULE) return;
	int i, off = sv.s_off == today();
	rect(0, 0, W, H, INK); header("Schulmodus", "Zurück");
	rrect(4, 42, 232, 42, 10, sv.school ? GREEN : PANEL); text(14, 63, "Schulmodus", &F18, WHITE, 0); text(224, 63, sv.school ? "an" : "aus", &F18, YELLOW, 2);
	for (i = 0; i < 2; i++) { text(8, 110 + i * 48, i ? "bis" : "von", &F18, WHITE, 0); pm(52, 87 + i * 48, 60, 45); }
	school_line();
	if (school_today()) button(4, 187, 232, 50, off ? "Heute wieder an" : "Für heute beenden", off ? BLUE : CORAL, WHITE);
	else wrap(120, 196, 230, 18, "Nur an Schultagen. Dann gibt es die Uhr, die Eltern und SOS, alles ohne Ton.", &F14, MIST);
}
static void draw_rout(void)
{
	if (!MIT_ROUTINEN) return;
	int i; char b[48], *p;
	rect(0, 0, W, H, INK); header("Routinen", "Zurück");
	if (!N_ROUTI) { wrap(120, 90, 210, 24, "In der Datei inhalt.txt stehen noch keine.", &F18, WHITE); return; }
	for (i = 0; i < 4 && rfirst + i < N_ROUTI; i++) {
		int y = 42 + i * 39, k = rfirst + i; Rout r = rout(k);
		rrect(4, y + 1, 232, 37, 9, PANEL); disc(24, y + 19, 17, r.freq ? WHITE : SLATE); bild((int)ROUTI[k].pic, 24, y + 19, 13);
		text(48, y + 11, T(ROUTI[k].name), &F14, r.freq ? WHITE : MIST, 0);
		p = freq_text(b, r.freq); if (r.freq) hm(put(p, ", "), r.min / 60, r.min % 60); text(48, y + 28, b, &F14, r.freq ? YELLOW : MIST, 0);
	}
	if (N_ROUTI > 4) {
		rrect(4, 200, 74, 38, 10, rfirst ? BLUE : PANEL); arrow(41, 219, 1, rfirst ? WHITE : SLATE); rrect(162, 200, 74, 38, 10, rfirst + 4 < N_ROUTI ? BLUE : PANEL); arrow(199, 219, 0, rfirst + 4 < N_ROUTI ? WHITE : SLATE);
		num(put(num(b, rfirst / 4 + 1), " von "), (N_ROUTI + 3) / 4); text(120, 219, b, &F14, WHITE, 1);
	}
}
static void chip(int x, int y, int w, const char *s, int on) { rrect(x + 1, y + 1, w - 2, 34, 9, on ? GREEN : PANEL); text(x + w / 2, y + 18, s, &F14, on ? WHITE : MIST, 1); }
static void rout_line(void) { char b[8]; Rout r = rout(rsel); rect(74, 191, 92, 48, INK); hm(b, r.min / 60, r.min % 60); text(120, 215, b, &F26, r.freq ? YELLOW : SLATE, 1); }
static void draw_route(void)
{
	if (!MIT_ROUTINEN) return;
	Rout r = rout(rsel); int i, t = r.freq && r.freq < 4 ? today() % r.freq : -1;
	rect(0, 0, W, H, INK); text(10, 21, T(ROUTI[rsel].name), text_w(T(ROUTI[rsel].name), &F18) > 138 ? &F14 : &F18, WHITE, 0); header("", "Fertig");
	chip(3, 42, 116, "aus", !r.freq); chip(121, 42, 116, "jeden Tag", r.freq == 1); chip(3, 79, 116, "jeden 2. Tag", r.freq == 2); chip(121, 79, 116, "jeden 3. Tag", r.freq == 3);
	for (i = 0; i < 7; i++) chip(1 + i * 34, 116, 34, DAYN[i], r.freq & 128 && r.freq >> i & 1);
	if (r.freq == 2 || r.freq == 3) { chip(3, 153, 116, "ab heute", r.phase == t); chip(121, 153, 116, "ab morgen", r.phase == (today() + 1) % r.freq); }
	pm(3, 191, 70, 48); rout_line();
}
static void route_tap(int x, int y)
{
	if (!MIT_ROUTINEN) return;
	Rout r = rout(rsel); int i = (y - 42) / 37, right = x >= 120;
	if (y < 42) { if (x > 145) screen = T_ROUT; return; }
	if (i == 0) r.freq = (uint8_t)right;
	else if (i == 1) { r.freq = (uint8_t)(2 + right); r.phase = (uint8_t)(today() % r.freq); }                /* it counts from the day on which it is set */
	else if (i == 2) { int k = x / 34 > 6 ? 6 : x / 34; r.freq = (uint8_t)(r.freq & 128 ? r.freq ^ 1 << k : 128 | 1 << k); if (r.freq == 128) r.freq = 0; }
	else if (i == 3) { if (r.freq == 2 || r.freq == 3) r.phase = (uint8_t)((today() + right) % r.freq); }
	else return;
	rout_keep(r);
}

/* ---------- buttons that count on while they are held. 1: something has changed ---------- */
static int termin_step(int x, int y)
{
	if (screen == T_WANN) {
		int up = y < 90; if (y < 36 || y >= 186 || (!up && y < 132)) return 0;
		if (x < 120) th = (th + (up ? 1 : 23)) % 24; else tm = (tm + (up ? 5 : 55)) % 60;
		wann_line(); changed(18, 87, 204, 47); return 1;
	}
	if (screen == T_SCHULE && y >= 86 && y < 182 && x >= 48 && (x < 116 || x >= 172)) {                      /* the end always comes after the beginning */
		uint16_t *t = y < 134 ? &sv.s_from : &sv.s_to; int v = *t + (x < 116 ? -15 : 15);
		if (v >= 0 && v < 1440 && (t == &sv.s_from ? v < sv.s_to : v > sv.s_from)) *t = (uint16_t)v;
		school_line(); changed(114, 87, 60, 94); return 1;
	}
	if (IS_ALLTAG(screen)) return alltag_step(x, y);
	if (screen == T_ROUTE && y >= 190 && (x < 76 || x >= 164)) { Rout r = rout(rsel); r.min = (uint16_t)((r.min / 5 * 5 + (x < 120 ? 1435 : 5)) % 1440); rout_keep(r); rout_line(); changed(74, 191, 92, 48); return 1; }
	return 0;
}

/* ---------- everything together ---------- */
static int gone(void)                                    /* a new content packet can take away the line that is open */
{
	int s = screen; if (s == T_ROUTE && rsel >= N_ROUTI) screen = T_ROUT; else if (s == T_INFO && tsel % 40000 - Z_PC >= N_PCTERM) screen = T_TAG;
	return s != screen;
}
static int hold_step(void) { if (gone()) return 0; if (screen == PEOPLE || screen >= 120) return kontakt_hold(); if (screen == TIMER) return timer_step(tx, ty); if (screen != SETTIME) return termin_step(tx, ty); if (ty < 172) return 0; settime_step(tx < 120 ? -1 : 1); return 1; }
static void termin_tick(void)
{
	uint32_t t; int n, off = gl > 1 || (fgx - tx) * (fgx - tx) + (fgy - ty) * (fgy - ty) > 900;
	if (drawn) { if (dirty == 1 && drawn == screen) dirty = 2; drawn = 0; }                    /* none of these pages shows the time, so nothing else can be missing */
	day_tick(); wasser_tick();
	if (screen != RING) ring_quiet = 0; else if (in_school()) ring_quiet = 1;                  /* it stays silent if the school ends meanwhile */
	if (screen == SETTIME && st_free && !clock_wrong()) { screen = HOME; dirty = 1; }         /* the clock is right again: from now on only with the PIN */
	/* a button that is held counts by itself, first slowly, then faster. The steps follow the time, not the pictures per second */
	if (!tdown) hold_used = 0;
	if (!tdown || off || screen < SETTIME) { hold_at = ms; hold_n = 0; return; }
	t = ms - hold_at; n = t < 600 ? 0 : t < 2000 ? (int)(t - 600) / 200 + 1 : 8 + (int)(t - 2000) / 100;
	for (; hold_n < n && hold_step(); hold_n++) { hold_used = 1; active_at = ms; if (asleep()) dirty = 1; else if (!dirty) dirty = 2; }
}
static int termin_loaded(void)                           /* is the part of the saved block that belongs to this file whole? */
{
	int i, ok = sv.school < 2 && sv.s_from < sv.s_to && sv.s_to < 1440 && word_len(sv.name, 12) >= 0;
	for (i = 0; ok && i < NTERM; i++) ok = term_ok(&sv.term[i]);
	for (i = 0; ok && i < NROUT; i++) ok = rout_ok(&sv.rout[i]);
	return ok;
}
static void termin_draw(void)
{
	if (IS_ALLTAG(screen)) { alltag_draw(); return; }
	gone();
	switch (screen) {
	case T_ART: draw_art(); break;
	case T_SCHULE: draw_schule(); break;
	case T_ROUT: draw_rout(); break;
	case T_ROUTE: draw_route(); break;
	case T_TAG: draw_tag(); break;
	case T_INFO: draw_info(); break;
	case T_WAS: draw_was(); break;
	case T_WORT: case T_NAME: draw_wort(); break;
	case T_WANN: draw_wann(); break;
	default: draw_wie();
	}
}
static void termin_tap(int x, int y)
{
	int i; if (IS_ALLTAG(screen)) { alltag_tap(x, y); return; }
	if (gone()) return;
	switch (screen) {
	case T_ART: i = (y - 44) / 50; if (y < 44) { if (x > 145) screen = ELTERN; } else if (i < 3 && art_day(i)) flip_day(art_day(i)); break;
	case T_SCHULE:
		if (y < 42) { if (x > 145) screen = ELTERN; }
		else if (y < 85) sv.school ^= 1; else if (termin_step(x, y)) by_itself(); else if (y >= 185 && school_today()) sv.s_off = (uint16_t)(sv.s_off == today() ? 0 : today());
		break;
	case T_ROUT:
		if (y < 42) { if (x > 145) screen = ELTERN; }
		else if (y < 198) { i = rfirst + (y - 42) / 39; if ((y - 42) / 39 < 4 && i < N_ROUTI) { rsel = i; screen = T_ROUTE; } }
		else if (x < 80) { if (rfirst) rfirst -= 4; } else if (x >= 160 && rfirst + 4 < N_ROUTI) rfirst += 4;
		break;
	case T_ROUTE: if (termin_step(x, y)) by_itself(); else route_tap(x, y); break;
	case T_TAG:
		if (y < 46) { ask_pin(0); pin_to = T_ART; break; }           /* only parents decide whether there is school */
		day_list(tday, 0);
		if (y < 192) { i = epage * 3 + (y - 47) / 48; if (y >= 47 && i < epage * 3 + 3 && i < zn) { tsel = zl[i]; tsure = 0; screen = T_INFO; } }
		else if (zn > 3 && x >= 152) epage = (epage + 1) % ((zn + 2) / 3);
		else if (MIT_EINTRAEGE && term_slot() >= 0) screen = T_WAS;
		break;
	case T_INFO:
		if (y < 184) break;
		if (tsel % 40000 < Z_OWN || tsel % 40000 >= Z_PC) screen = T_TAG;
		else if (!tsure) { if (x < 120) tsure = 1; else screen = T_TAG; }
		else { if (x >= 120) { uint8_t *p = (uint8_t *)&sv.term[tsel % 10000]; for (i = 0; i < (int)sizeof(Termin); i++) p[i] = 0; } screen = T_TAG; }
		break;
	case T_WAS: twas = y / 60 * 3 + (x < 96 ? 0 : x < 168 ? 1 : 2); if (twas != EIGENES) wann_open(); else word_open(T_WORT, 0); break;
	case T_WORT: case T_NAME: word_key(x, y); break;
	case T_WANN: if (y >= 187) { tall = x < 120; screen = T_WIE; } else if (termin_step(x, y)) by_itself(); break;
	default: if (y >= 72) { term_keep(y >= 155); screen = T_TAG; }
	}
}
static int termin_up(int s) { return s == ELTERN ? HOME : s == T_MEHR ? ELTERN : s == T_NAME ? SETUP : s < T_ROUTE ? ELTERN : s == T_ROUTE ? T_ROUT : s == T_TAG ? CAL : s == T_INFO || s == T_WAS ? T_TAG : s == T_WIE ? T_WANN : T_WAS; }
