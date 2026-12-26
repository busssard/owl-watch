/* Focus, "Fokus" for the child: for 10 minutes to 3 hours the watch is nothing but the night clock, by day too. Part of owl.c, included there twice: the numbers and the
 * state in front of asleep(), and the pages behind the contacts.
 *
 *   mode     asleep() is also true while it runs. So the look, the light and all rules of the night count, and nothing of nacht.h is here a second time. rests() gives
 *            REST_FOKUS, then books and breathing, which the parents can allow at night, rest too
 *   start    choose a length, then hold a button for a second and a half: one tap never starts it. The page says until when
 *   goes on  alarm, a running timer, calls of and to those who can always be reached, SOS, the PIN: as at night
 *   ends     by itself at the full minute that the page has named, with one soft bell. Earlier only with "Fokus beenden" in the menu behind the PIN
 *   clock    it lasts as long as was chosen. If somebody sets the clock meanwhile, the end moves with it. After a restart only the clock knows how much is left: more
 *            than the chosen length cannot be, then it is over
 *   kept     sv.fokus: the length that was chosen last, from 1 on, and FOKUS_RUNS. 0: a block from before there was a focus. sv.fokus_to: the end in minutes since
 *            2000, the lower 24 bits. These four bytes were free before, so the block has kept its size, and old settings stay valid */
#ifndef FOKUS_H
#define FOKUS_H
enum { FOKUS = 40, FOKUS_JA };                           /* the pages: how long, and the start */
#define FOKUS_NR 24                                      /* the number of the tool, see KACHEL */
#define FOKUS_RUNS 128
#if MIT_FOKUS
static uint32_t fo_end, fo_at, fo_now, fo_ms, fo_hold, fo_sign, fo_menu;      /* fo_end: when it ends, by the clock. fo_at: the same in ms. fo_now, fo_ms: both clocks at the last look. fo_hold: the finger is on "Start" since. fo_menu: when the menu of the parents came */
static int fo_known, fo_fill;                            /* fo_known: 0 after a restart, until the first look at the clock. fo_fill: so far the button "Start" is full */
static int focusing(void) { return sv.fokus >= FOKUS_RUNS; }
#else
static int focusing(void) { return 0; }
#endif
static int sleep_time(void);
static int fokus_day(void) { return focusing() && !sleep_time(); }      /* by day: who looks at the clock needs more light than at night */
#elif MIT_FOKUS

static const uint8_t FOKUS_MIN[] = {10, 20, 30, 45, 60, 90, 120, 180};
#define FOKUS_FIRST 3                                    /* the third one, 30 minutes, until the child has chosen another */
#define FOKUS_HOLD 1500                                  /* ms */
#define FOKUS_JUMP 30                                    /* seconds: if the clock is more beside the milliseconds between two looks, somebody has set it */
static uint32_t fokus_long(void) { return FOKUS_MIN[(sv.fokus & 127) - 1] * 60u; }
static uint32_t fokus_until(void) { return (now + fokus_long()) / 60 * 60; }      /* the end, if it begins now */
static void fokus_go(uint32_t end) { fo_end = end; fo_at = ms + (end - now) * 1000; fo_now = now; fo_ms = ms; fo_known = 1; }
static void fokus_keep(void) { uint32_t m = fo_end / 60; int i; for (i = 0; i < 3; i++, m >>= 8) sv.fokus_to[i] = (uint8_t)m; }
static void fokus_reset(void) { sv.fokus = FOKUS_FIRST; fo_known = fo_fill = 0; fo_sign = 0; }
static void fokus_loaded(void)                           /* a wrong number is no reason to lose the other settings */
{
	int n = sv.fokus & 127; fo_known = 0;
	if (!n) tool_save(sv.tools | 1u << FOKUS_NR);        /* settings from before there was a focus: its tile is there from the beginning, like the first twelve */
	if (!n || n > COUNT(FOKUS_MIN)) sv.fokus = FOKUS_FIRST;
}
static void fokus_start(void)
{
	leave(HOME); screen = HOME; sv.fokus |= FOKUS_RUNS; fokus_go(fokus_until()); fokus_keep(); fo_fill = 0; fo_sign = 0; hold_used = 1; dirty = 1;
}
static void fokus_over(int sign)
{
	sv.fokus &= 127; fo_known = 0; dirty = 1;
	if (sign && sound_ok() && !call && screen != SOS && screen != RING) fo_sign = (ms - 1) | 1; /* at night, at school and with an empty battery without a sound */
}
static int fokus_sign(void) { return fo_sign && ms - fo_sign < 1600; }      /* os_alarm(): softly, and only so long that the bell of 1.5 seconds is heard once */

/* the button "Start" fills while the finger stays there */
#define FOY 178
#define FOH 58
static int fokus_there(int x, int y) { return x >= 20 && x < 220 && y >= FOY && y < FOY + FOH; }
static void fokus_button(void)
{
	rect(20, FOY, 200, FOH, NIGHT); rrect(20, FOY, 200, FOH, 16, GREEN); rrect(23, FOY + 3, 194, FOH - 6, 13, NIGHT); if (fo_fill) rrect(23, FOY + 3, fo_fill, FOH - 6, 13, GREEN);
	text(120, FOY + 20, "Start", &F26, WHITE, 1); text(120, FOY + 43, "gedrückt halten", &F14, WHITE, 1);
}
static void fokus_finger(void)
{
	int w;
	if (screen != FOKUS_JA || !tdown || !fokus_there(tx, ty) || !fokus_there(fgx, fgy)) { if (fo_fill) { fo_fill = 0; dirty = 1; } return; }
	if (!fo_fill) fo_hold = ms;
	active_at = ms; if (ms - fo_hold >= FOKUS_HOLD) { fokus_start(); return; }
	w = 26 + (int)(ms - fo_hold) * 168 / FOKUS_HOLD; if (w == fo_fill) return;
	fo_fill = w; fokus_button(); changed(20, FOY, 200, FOH); if (dirty != 1) dirty = 2;
}
static void fokus_tick(void)                             /* in os_tick(), as soon as the time is known */
{
	int d;
	if (screen != ELTERN) fo_menu = ms;
	fokus_finger(); if (!focusing()) return;
	if (!fo_known) {
		d = (int)((((uint32_t)sv.fokus_to[0] | (uint32_t)sv.fokus_to[1] << 8 | (uint32_t)sv.fokus_to[2] << 16) - now / 60) & 0xFFFFFF);
		if (!d || (uint32_t)d * 60 > fokus_long()) { fokus_over(0); return; }
		fokus_go((now / 60 + (uint32_t)d) * 60);
	}
	/* The clock counts, and it may be a little beside the milliseconds, they can stand still while the chip sleeps. Only a jump is somebody who sets it */
	d = (int)(now - fo_now) - (int)((ms - fo_ms) / 1000); fo_now = now; fo_ms = ms;
	if (d > FOKUS_JUMP || d < -FOKUS_JUMP) { fo_end += (uint32_t)d; fokus_keep(); dirty = 1; }
	if ((int32_t)(now - fo_end) >= 0) fokus_over(now - fo_end < 120);        /* the original software was in front for a long time: too late for a sign */
	else if ((int32_t)(ms - fo_at) >= 1000) fokus_over(1);
}

/* ---------- the pages ---------- */
static const char *fokus_words(char *b, int i)           /* the number into b, and what it counts */
{
	int m = FOKUS_MIN[i]; if (m < 60) { num(b, m); return "Minuten"; }
	if (m % 60) hm(b, m / 60, m % 60); else num(b, m / 60);
	return m == 60 ? "Stunde" : "Stunden";
}
static char *fokus_time(char *p, uint32_t t) { return hm(p, (int)(t / 3600 % 24), (int)(t / 60 % 60)); }
static void draw_fokus(void)
{
	char b[24]; int i, w; const char *s;
	if (screen == FOKUS) {
		whole = 1; rect(0, -TOP, W, GLASS_H, NIGHT); text(120, -2, "Fokus", &F26, WHITE, 1); text(120, 22, "Wie lange?", &F14, MIST, 1);
		for (i = 0; i < COUNT(FOKUS_MIN); i++) {
			int x = i % 2 * 120, y = 36 + i / 2 * 56, on = i + 1 == sv.fokus; uint16_t c = on ? INK : WHITE;
			s = fokus_words(b, i); rrect(x + 3, y + 2, 114, 52, 12, on ? YELLOW : PANEL); text(x + 60, y + 19, b, &F26, c, 1); text(x + 60, y + 41, s, &F14, c, 1);
		}
		return;
	}
	rect(0, 0, W, H, NIGHT); header("Fokus", "Zurück");
	s = fokus_words(b, sv.fokus - 1); put(put(b + slen(b), " "), s); text(120, 62, b, &F18, WHITE, 1);
	fokus_time(b, fokus_until()); w = text_w(b, &F44); i = 120 - (w + 48) / 2; text(i, 101, "bis", &F26, MIST, 0); text(i + 48, 98, b, &F44, YELLOW, 0);
	text(120, 136, "So lange ruht die Uhr.", &F14, MIST, 1); text(120, 156, "Nur Eltern können sie wecken.", &F14, MIST, 1);
	fokus_button();
}
static void fokus_tap(int x, int y)
{
	int i = (ty - 36) / 56 * 2 + (x >= 120);
	if (screen == FOKUS) { if (ty >= 36 && i < COUNT(FOKUS_MIN)) { sv.fokus = (uint8_t)(i + 1); screen = FOKUS_JA; } }
	else if (y < 44 && x > 145) screen = FOKUS;
}
static void fokus_line(int y)                            /* on the clock: until when. A time and no countdown, there is nothing to watch */
{
	char b[16]; if (!focusing()) return;
	fokus_time(put(b, "bis "), fo_end); text(120, y, b, &F18, EMBER, 1);
}

/* In the menu of the parents it shares the place of "Uhr stellen" while it runs */
static int fokus_eltern(void)                            /* 1: drawn here */
{
	char b[24]; int i;
	if (!focusing()) return 0;
	for (i = 0; i < 2; i++) rrect(2 + i * 119, 2, 117, 50, 12, i ? CORAL : BLUE);
	text(60, 18, "Uhr stellen", &F14, WHITE, 1); hm(b, hh, mi); text(60, 38, b, &F14, YELLOW, 1);
	text(179, 18, "Fokus beenden", &F14, WHITE, 1); fokus_time(put(b, "läuft bis "), fo_end); text(179, 38, b, &F14, WHITE, 1); return 1;
}
static int fokus_eltern_tap(int x)                       /* 1: done. Not at once: the last touch for the PIN can count twice */
{
	if (!focusing() || x < 120) return 0;
	if (ms - fo_menu >= 400) { fokus_over(0); screen = HOME; }
	return 1;
}
int os_fokus(void) { return focusing(); }
#else                                                    /* without it: the core asks these and nothing happens */
static void fokus_reset(void) { }
static void fokus_loaded(void) { }
static void fokus_tick(void) { }
static int fokus_sign(void) { return 0; }
static void draw_fokus(void) { }
static void fokus_tap(int x, int y) { (void)x; (void)y; }
static void fokus_line(int y) { (void)y; }
static int fokus_eltern(void) { return 0; }
static int fokus_eltern_tap(int x) { (void)x; return 0; }
int os_fokus(void) { return 0; }
#endif
