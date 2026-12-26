/* A sip of water: a friendly page now and then, and its page for the parents. Part of owl.c, included by termine.h behind tag.h.
 *
 *   when      every so many minutes between two times of the day, counted from the first one. Nothing is counted, nobody hears whether the child has drunk
 *   shows     a glass that fills, less than three seconds, then it stands still. One soft tone. A tap, the button or 30 seconds close it, and the page of before is there again
 *   not       in sleep mode, with the battery saver, and before the child has touched the watch today or walked with it: who still sleeps is not woken
 *   waits     during a call, SOS, an alarm, a recording, painting, a game for two, the lamp and the parents' pages. After ten minutes it is left out
 *   school    only the picture */
#define WA_FILL  2600                                    /* ms: so long the glass fills */
#define WA_SHOW  30000                                   /* the page closes by itself */
#define WA_WAIT  600000u                                 /* the longest it waits until a page is left */
#define WA_AIR   RGB(0xDDEFFB)
#define WA_X 68                                          /* the part of the page that moves: the glass and the drops above it */
#define WA_W 104
#define WA_H 162
static int w_back, w_wait, w_min, w_day, w_chime; static uint32_t w_at, w_seen, w_steps, w_frame;      /* w_back: the page of before. w_min: the last minute that was looked at. w_day: on this day the child is awake. w_seen: active_at of before */

static void wasser_reset(void) { sv.at.every = 2; sv.at.w_from = 16; sv.at.w_to = 38; sv.at.w_tone = 1; w_wait = w_day = w_chime = w_back = 0; w_min = -1; w_seen = active_at; w_steps = 0; }
static int wasser_ok(void) { return sv.at.every < 5 && sv.at.w_from < sv.at.w_to && sv.at.w_to < 48 && sv.at.w_tone < 2; }

static void wasser_tone(void)                            /* one stroke of a small bell. Without a speaker of our own the hardware layer plays it, see os_chime() */
{
	w_chime = 1;
#if MIT_KLANG
	if (k_rate) { w_chime = 0; klang(K_GLOCKEN, 523251, 110); }
#endif
}
static int wasser_time(int t) { int a = sv.at.w_from * 30; return MIT_WASSER && sv.at.every && t >= a && t <= sv.at.w_to * 30 && (t - a) % (sv.at.every * 30) == 0; }
static int wasser_busy(void)                             /* something that must not be interrupted. A finger on the glass or the button is part of it */
{
	return call || screen == SOS || screen == RING || screen == CALL || screen == PEOPLE || voice || filming || screen == CAM || screen == PAINT || screen == NOTE || for_parents(screen) || screen == T_NAME || IS_GERAET(screen) || IN_GAME || rolling()
	    || (MIT_FARBCODE && screen == CODE && code_moves) || os_shines() || tdown || home_down || gl || ndraw || pdraw;
}
static void darkness(void);
static void wasser_close(void) { screen = w_back; dirty = 1; if (is_dark) darkness(); }
static void wasser_picture(int t)                        /* the glass t ms after the beginning, only this part of the page */
{
	int16_t p[22]; int i, k = t < 400 ? 0 : t >= WA_FILL - 700 ? 1024 : (t - 400) * 1024 / (WA_FILL - 1100), level, amp, half;
	k = k * k / 1024 * (3072 - 2 * k) / 1024; level = 104 - 84 * k / 1024; amp = t >= WA_FILL || t < 400 ? 0 : 6 * (WA_FILL - t) / (WA_FILL - 400); half = 32 + (134 - level) / 10;
	rect(WA_X, -TOP, WA_W, WA_H, WA_AIR);
	p[0] = 71; p[1] = -8; p[2] = 169; p[3] = -8; p[4] = 156; p[5] = 139; p[6] = 84; p[7] = 139; poly(p, 4, RGB(0x6E93BC));
	p[0] = 76; p[1] = -8; p[2] = 164; p[3] = -8; p[4] = 152; p[5] = 134; p[6] = 88; p[7] = 134; poly(p, 4, WHITE);
	for (i = 0; i < 3 && t < WA_FILL; i++) {             /* three drops, each falls for 400 ms */
		int f = t - i * 600, y; if (f < 0 || f > 400) continue;
		y = f * f * (level + 8) / 160000 - 8; disc(120, y, 7, BLUE); { int16_t q[6] = {113, (int16_t)(y - 2), 127, (int16_t)(y - 2), 120, (int16_t)(y - 14)}; poly(q, 3, BLUE); }
	}
	for (i = 0; i < 9; i++) { p[2 * i] = (int16_t)(120 - half + 2 * half * i / 8); p[2 * i + 1] = (int16_t)(level + isin((t / 2 + i * 55) % 360) * amp / 16384); }
	p[18] = 152; p[19] = 134; p[20] = 88; p[21] = 134; poly(p, 11, RGB(0x5BA9E0)); line(98, 40, 102, 112, 6, RGB(0xF2FAFF));
}
static void draw_wasser(void)
{
	whole = 1; rect(0, -TOP, W, GLASS_H, WA_AIR); wasser_picture((int)(ms - w_at)); w_frame = ms;
	text(120, 161, "Zeit für einen", &F26, INK, 1); text(120, 190, "Schluck Wasser", &F26, INK, 1); rrect(60, 211, 120, 42, 21, GREEN); text(120, 231, "Gut", &F18, WHITE, 1);
}
static void wasser_tick(void)                            /* from termin_tick() */
{
	int t = hh * 60 + mi, day = today(); if (!MIT_WASSER) return;
	if (sv.steps < w_steps) w_steps = sv.steps;
	if (asleep()) { w_day = 0; w_steps = sv.steps; w_seen = active_at; } else if (active_at != w_seen || sv.steps > w_steps + 200) { w_seen = active_at; w_day = day; }
	if (t != w_min) { w_min = t; if (wasser_time(t) && !clock_wrong() && screen != WASSER) { w_wait = 1; w_at = ms; } }
	if (w_wait) {
		if (!sv.at.every || asleep() || saving() || w_day != day || ms - w_at > WA_WAIT) w_wait = 0;
		else if (!wasser_busy()) { w_wait = 0; w_back = screen; w_at = ms; screen = WASSER; dirty = 1; if (sv.at.w_tone && sound_ok() && !os_hear_want()) wasser_tone(); }
	}
	if (screen != WASSER) return;
	if (ms - w_at >= WA_SHOW || asleep() || saving()) { wasser_close(); return; }
	if (ms - w_frame >= 50 && w_frame - w_at <= WA_FILL && dirty != 1 && !gl) { w_frame = ms; wasser_picture((int)(ms - w_at)); changed(WA_X, -TOP, WA_W, WA_H); dirty = 2; }      /* the last one is the still picture */
}
int os_wake(void) { return MIT_WASSER && screen == WASSER && ms - w_at < WA_SHOW; }
int os_chime(void) { int c = w_chime; w_chime = 0; return c; }

/* ---------- for the parents ---------- */
static void trink_line(void) { char b[8]; int i; for (i = 0; i < 2; i++) { int t = (i ? sv.at.w_to : sv.at.w_from) * 30; rect(114, 87 + i * 48, 60, 46, INK); hm(b, t / 60, t % 60); text(144, 110 + i * 48, b, &F18, sv.at.every ? YELLOW : SLATE, 1); } }
static void draw_trink(void)
{
	if (!MIT_WASSER) return;
	char b[24]; int i; rect(0, 0, W, H, INK); header("Trinken", "Zurück"); put(num(put(b, "alle "), sv.at.every * 30), " min");
	rrect(4, 42, 232, 42, 10, sv.at.every ? GREEN : PANEL); bild(GLAS, 24, 63, 14); text(44, 63, "Erinnern", &F14, WHITE, 0); text(224, 63, sv.at.every ? b : "aus", &F18, YELLOW, 2);
	for (i = 0; i < 2; i++) { text(8, 110 + i * 48, i ? "bis" : "von", &F18, WHITE, 0); pm(52, 87 + i * 48, 60, 45); }
	trink_line(); rrect(4, 184, 232, 36, 10, PANEL); text(14, 202, "Ton", &F14, WHITE, 0); text(226, 202, sv.at.w_tone ? "leise" : "aus", &F18, YELLOW, 2);
	text(120, 231, "In der Schule nur als Bild.", &F14, MIST, 1);
}
static int trink_step(int x, int y)
{
	int k = y >= 134, v; if (y < 86 || y >= 182 || x < 48 || (x >= 116 && x < 172)) return 0;
	v = (k ? sv.at.w_to : sv.at.w_from) + (x < 116 ? -1 : 1);
	if (v >= 0 && v < 48 && (k ? v > sv.at.w_from : v < sv.at.w_to)) { if (k) sv.at.w_to = (uint8_t)v; else sv.at.w_from = (uint8_t)v; }      /* the end always comes after the beginning */
	trink_line(); changed(114, 87, 60, 94); return 1;
}
static void trink_tap(int x, int y)
{
	if (y < 42) { if (x > 145) screen = T_MEHR; } else if (y < 85) sv.at.every = (uint8_t)((sv.at.every + 1) % 5);
	else if (trink_step(x, y)) by_itself(); else if (y >= 183) sv.at.w_tone ^= 1;
}
