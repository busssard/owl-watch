/* The night. Part of owl.c, included there twice: the colours and the light early, behind asleep(), and the pages in front of draw().
 *
 * While the child sleeps every page has a black ground, and only signs and thin lines are lit, in warm dark colours. The glass lets a little of its light through
 * black too (about a thousandth), so the light itself has to be low as well, see light_level().
 *   clock, night light, telephone     nothing brighter than EMBER
 *   alarm, call, SOS, parents, books  nothing brighter than GLOW, one step more light
 *   painting for the parents          keeps its colours, they are what it is about
 * sim/test.c looks at every point of every page that can be reached then. */
#ifndef NACHT_H
#define NACHT_H
#define EMBER RGB(0x8A3A10)                              /* has to be read. 8 percent of the light of white */
#define ASH   RGB(0x40180A)                              /* edges and signs. 2 percent */
#define GLOW  RGB(0xC86E30)                              /* 24 percent */
#define LEAF  RGB(0x1A5A2E)                              /* the edge of "yes", 8 percent */

/* How light, in ten thousandths of full light. Each place of a slider is about as much lighter for the eye as the one before: by day times 1.25, at night times 1.5. The
 * last two of the night are not on the slider: for 5 seconds after a touch or the button the light is two places higher, so that the buttons can be found */
static const uint16_t DAYS[] = {1000, 1250, 1600, 2000, 2500, 3200, 4000, 5000, 6300, 8000, 10000}, NIGHTS[] = {17, 28, 42, 67, 100, 150, 220, 330, 500, 750, 990};
#define NDAYS   COUNT(DAYS)
#define NNIGHTS (COUNT(NIGHTS) - 2)
#define READABLE 2000                                     /* level 1 of the original software. The page for the PIN, an alarm and a call are never darker */
#define SAVER 900                                        /* the clock of the battery saver by day, ten seconds after a touch it is READABLE */
#define LIGHT_MOST 300000                                /* page Licht: ms after the last touch, then both switches go off */
static int slide, bright_from, lamp, glow; static uint32_t touched_at;      /* slide: the finger is on the slider 1 day, 2 night. lamp, glow: the switches of the page Licht */
static int light_level(void)                             /* os_level() */
{
	int l = DAYS[sv.bright];
	if (slide == 2) return NIGHTS[sv.bright_n];
	if (slide == 1) return l;
	if (screen == LIGHT && glow) return 10000;           /* the switch "Bildschirm" */
	if (fokus_day() && (ms - touched_at < 5000 || (screen != HOME && screen != NLIGHT))) return screen == HOME || screen == NLIGHT || l < READABLE ? READABLE : l;      /* the eye is used to the light of the day */
	if (asleep()) return screen == HOME || screen == NLIGHT || screen == ATMEN ? NIGHTS[sv.bright_n + (ms - touched_at < 5000 ? 2 : 0)] : READABLE;
	if (saving() && screen == HOME) return ms - active_at < 10000 ? READABLE : SAVER;
	return l < READABLE && (screen == PIN || screen == RING || screen == CALL || screen == SOS) ? READABLE : l;
}
static void light_text(char *b, int l) { l = (l + 5) / 10; b = num(b, l / 10); if (l < 100 && l % 10) b = num(put(b, ","), l % 10); put(b, " %"); }      /* 0,2 % to 100 % */


static void night_button(int x, int y, int w, int h, uint16_t edge, const char *s, const Font *f, uint16_t c)      /* only an edge, two points wide */
{
	rrect(x, y, w, h, 14, edge); rrect(x + 2, y + 2, w - 4, h - 4, 12, 0); text(x + w / 2, y + h / 2, s, f, c, 1);
}
#else

static void night_time(int cy, uint16_t c) { char b[8]; hm(b, hh, mi); text_big(120, cy, b, &F44, 14, c); }      /* 1.75 times as large as the largest font: with little light the eye sees only large things */

/* Every face has its own look at night: its picture is drawn as by day, but without numbers and hands. Then only the edges in it stay, as thin lines in one of four dark
 * colours, whatever is nearest to the colour of the day: red, amber, green, violet. So a new face or a painting needs nothing more for its night. Over that the
 * hands as outlines, the numbers where the face has some, and the time in large digits. Of a photo and of the pictures on the storage nothing is shown */
#define DUSK RGB(0x5C2A10)                                /* the numbers, 4 percent */
static const uint16_t EDGES[] = {RGB(0x5A140C), RGB(0x4A240A), RGB(0x0C3418), RGB(0x3C1C50)};
static void night_edges(void)
{
	int i, k; uint16_t *p = glass;
	for (i = 0; i < W * GLASS_H; i++, p++) {
		uint32_t a = *p, b[2], best = a; int d = 0, r, g, u, most = -1;
		b[0] = i % W < W - 1 ? p[1] : a; b[1] = i < W * (GLASS_H - 1) ? p[W] : a;
		for (k = 0; k < 3; k++) {                        /* how different is the point from the ones to the right and below, and which of the three has the strongest colour? */
			uint32_t c = k < 2 ? b[k] : a; int e, lo, hi;
			r = (int)(c >> 11) - (int)(a >> 11); g = (int)(c >> 6 & 31) - (int)(a >> 6 & 31); u = (int)(c & 31) - (int)(a & 31);
			e = (r < 0 ? -r : r) + (g < 0 ? -g : g) + (u < 0 ? -u : u); if (e > d) d = e;
			r = (int)(c >> 11); g = (int)(c >> 6 & 31); u = (int)(c & 31); hi = r > g ? r : g; if (u > hi) hi = u; lo = r < g ? r : g; if (u < lo) lo = u;
			if (hi - lo > most) { most = hi - lo; best = c; }
		}
		d = d < 4 ? 0 : d > 10 ? 32 : d * 3;
		r = (int)(best >> 11); g = (int)(best >> 6 & 31); u = (int)(best & 31);
		{ uint32_t v = EDGES[most < 5 ? 1 : g > r && g >= u ? 2 : u > r ? 3 : r > 2 * g || (u >= g && r > g + 6) ? 0 : 1]; v = (v | v << 16) & 0x07E0F81F; v = v * (uint32_t)d >> 5 & 0x07E0F81F; *p = (uint16_t)(v | v >> 16); }
	}
}
static void night_hand(int deg, int len, int t) { hand(sk[0], sk[1], deg, len, t, EMBER); hand(sk[0], sk[1], deg, len, t - 4, 0); }
static void night_clock(void)
{
	int f = face_there(sv.face) ? sv.face : 0, i; char b[8];
	if (f >= 11) { night_time(120, EMBER); fokus_line(182); return; }      /* a photo, or a picture of the storage */
	sketch = 1; sk[4] = 0; draw_face(f, 0); sketch = 0; if (!whole) bands();
	whole = 1; night_edges();
	if (f == 4) learn_numbers(EDGES[3], DUSK);
	else if (sk[4]) for (i = sk[4]; i <= 12; i += sk[4]) { num(b, i); text(sk[0] + isin(i * 30) * sk[3] / 16384, sk[1] - icos(i * 30) * sk[3] / 16384, b, &F18, DUSK, 1); }
	night_hand((hh % 12) * 30 + mi / 2, sk[2] * 42 / 100, 13); night_hand(mi * 6, sk[2] * 64 / 100, 9); disc(sk[0], sk[1], 6, EMBER);
	hm(b, hh, mi); text(120, focusing() ? 222 : 232, b, &F44, EMBER, 1); fokus_line(250);
}
static void night_light(void)                            /* after a press of the button: what the clock leaves out */
{
	char b[24]; int i, on = 0, n, to;
	for (n = 0; (to = night_way(n)) != 0; n++) night_button(30, 172 - n * 56, 180, 52, ASH, to == PEOPLE ? "Eltern anrufen" : to == ATMEN ? "Ruhig atmen" : "Hören", &F18, EMBER);
	if (n > 2) { hm(b, hh, mi); text(120, 30, b, &F44, EMBER, 1); return; }
	night_time(n == 0 ? 98 : n == 1 ? 78 : 58, EMBER); day_line(b); text(120, n == 0 ? 166 : n == 1 ? 138 : 101, b, &F18, EMBER, 1);
	for (i = 0; i < 3; i++) on |= sv.al[i].mode;
	if (MIT_WECKER && on) { disc(16, 16, 9, ASH); disc(16, 16, 7, 0); line(16, 16, 16, 11, 2, ASH); line(16, 16, 20, 16, 2, ASH); }
}
static void night_people(void)                           /* the same places as by day, see draw_people() */
{
	static const char *const N[] = {"Familie", "Freunde"}; int i, x, y, h, on = friends_on();
	if (!on) ktab = 0;
	whole = 1; rect(0, -TOP, W, GLASS_H, 0);
	for (i = 0; i < 1 + on; i++) text(47 + i * 83, 2, N[i], &F18, i == ktab ? EMBER : ASH, 1);
	rect(12 + ktab * 83, 15, 70, 2, ASH); line(200, 6, 212, -8, 3, ASH); line(198, 9, 200, 6, 2, ASH);        /* the pencil */
	for (i = ktab ? NFAM : 0; i < (ktab ? NKON : NFAM); i++) {
		const char *n = kname(i); if (free_place(i)) continue;
		kon_box(i, &x, &y, &h); if (may_call(i)) night_button(x + 3, y + 1, 114, h - 2, ASH, n, text_w(n, &F18) > 104 ? &F14 : &F18, EMBER); else text(x + 60, y + h / 2, n, &F14, ASH, 1);
	}
	if (ktab) text(120, 194, focusing() ? "Nach dem Fokus geht es." : "Nach dem Schlafen geht es.", &F14, ASH, 1);
	night_button(8, 205, 224, 50, EMBER, "SOS", &F26, EMBER);
}
static void night_call(void)
{
	char b[24]; int t = (int)((ms - call_at) / 1000), f = who >= NFAM, left = f ? friend_left() : talk_left(); const char *n = kname(who), *l = 0; const Kon *k = &sv.kon[who];
	handset(120, 26, GLOW, 0); text(120, 66, n, fit(n, 228), GLOW, 1); put(put(b, "Nummer: ... "), k->num + slen(k->num) - 4); text(120, 90, b, &F14, EMBER, 1);
	if (call == 2) { hm(b, t / 60, t % 60); text(120, 122, b, &F44, GLOW, 1); if (sos) l = "Meldet sich niemand?"; else if (ktest) l = "Das ist ein Test."; else if (!k->immer && left <= 60) l = "Gleich ist die Zeit um."; if (l) text(120, 158, l, &F14, GLOW, 1); }
	else text(120, 126, call == 3 ? "ruft an" : sos ? "Hilfe wird gerufen" : "Es klingelt ...", &F18, GLOW, 1);
	if (call == 3) { night_button(6, 176, 110, 58, EMBER, "Nein", &F18, GLOW); night_button(124, 176, 110, 58, LEAF, "Ja", &F26, GLOW); }
	else if (sos) { night_button(6, 176, 110, 58, ASH, "Auflegen", &F18, GLOW); night_button(124, 176, 110, 58, EMBER, "Nächste", &F18, GLOW); }
	else night_button(40, 176, 160, 58, EMBER, "Auflegen", &F18, GLOW);
}
static void night_sos(void)
{
	char b[4]; int t = 5 - (int)((ms - call_at) / 1000);
	if (!sos_count()) {                                  /* nobody can be called: say so at once */
		text(120, 22, "SOS hat keine Nummer.", &F18, GLOW, 1); wrap(120, 56, 220, 24, "Hol jetzt einen Erwachsenen.", &F26, GLOW); wrap(120, 126, 220, 20, "Eltern müssen hier eine Nummer eintragen.", &F14, GLOW);
		night_button(6, 176, 110, 58, EMBER, "Zurück", &F18, GLOW); night_button(124, 176, 110, 58, EMBER, "Eltern", &F18, GLOW); return;
	}
	text(120, 30, "Hilfe rufen in", &F18, GLOW, 1); num(b, t < 1 ? 1 : t); text_big(120, 100, b, &F44, 14, GLOW); night_button(20, 168, 200, 62, EMBER, "Abbrechen", &F26, GLOW);
}
static void night_ring(void)
{
	if (ring_kind) sign(1, 120, 30, GLOW, 0); else icon(2, 120, 28, GLOW, 0);
	night_time(92, GLOW); text(120, 146, ring_kind ? "Die Zeit ist um!" : hh < 11 ? "Guten Morgen!" : "Es ist so weit!", &F18, GLOW, 1);
	night_button(40, 172, 160, 52, EMBER, "Aus", &F26, GLOW);
}
static int night_page(void)                              /* 1: drawn here, 0: draw() does it */
{
	if (!asleep() || (saving() && screen == HOME) || (screen != HOME && screen != NLIGHT && screen != PEOPLE && screen != CALL && screen != SOS && screen != RING)) return 0;
	rect(0, 0, W, H, 0);
	switch (screen) {
	case HOME: night_clock(); break;
	case NLIGHT: night_light(); break;
	case PEOPLE: if (MIT_TELEFON) night_people(); break;
	case CALL: if (MIT_TELEFON) night_call(); break;
	case SOS: if (MIT_TELEFON) night_sos(); break;
	default: night_ring();
	}
	return 1;
}
/* All other pages that can be open at night (parents, books, battery saver) are drawn as always, then each point keeps only its lightness: their dark ground becomes
 * black, their white becomes GLOW. So a page may not draw a part of itself alone at night, see by_itself(). Not for painting, for the sliders and for the breathing,
 * they look after themselves */
static void night_rest(void)
{
	uint16_t c[32]; int i;
	if (!asleep() || screen == PAINT || screen == BRIGHT || screen == ATMEN || (saving() && screen == HOME)) return;
	for (i = 0; i < 32; i++) { int v = i > 4 ? i - 4 : 0; c[i] = (uint16_t)((v * 25 / 27) << 11 | v << 5 | v * 6 / 27); }      /* 4: INK */
	for (i = 0; i < W * GLASS_H; i++) { uint32_t p = glass[i]; glass[i] = c[((p >> 11) + (p >> 5 & 63) + (p & 31)) >> 2]; }
}

/* ---------- the page "Licht" ----------
 * Two switches: the lamp of the watch, and the glass as a lamp. On is a filled bright button, off only its edge */
static void draw_light(void)
{
	int i; whole = 1; rect(0, -TOP, W, GLASS_H, glow ? WHITE : INK);
	if (!glow) text(120, 20, "Licht", &F26, MIST, 1);
	for (i = 0; i < 2; i++) {
		int x = 6 + i * 117, on = i ? glow : lamp; uint16_t edge = glow ? INK : on ? YELLOW : MIST, back = on ? YELLOW : glow ? WHITE : INK, ink = on || glow ? INK : MIST;
		rrect(x, 176, 111, 74, 16, edge); rrect(x + 3, 179, 105, 68, 13, back);
		text(x + 55, 199, i ? "Bildschirm" : "Lampe", &F14, ink, 1); text(x + 55, 226, on ? "an" : "aus", &F26, ink, 1);
	}
}

/* ---------- the page "Helligkeit": two sliders, the light follows the finger at once ----------
 * While the finger is on the lower one the page looks as at night, in the real light of the night. In the night it always looks so */
#define BAR 46                                            /* how high, enough for a finger */
static const uint8_t BARY[2] = {72, 172};
static int at_night(void) { return slide == 2 || asleep(); }
static void moon(int x, int y, uint16_t c, uint16_t bg) { disc(x, y, 13, c); disc(x + 7, y - 4, 11, bg); }
static void sun(int x, int y, uint16_t c) { int i; for (i = 0; i < 360; i += 45) line16(x * 16 + isin(i) * 11 / 1024, y * 16 - icos(i) * 11 / 1024, x * 16 + isin(i) * 14 / 1024, y * 16 - icos(i) * 14 / 1024, 48, c); disc(x, y, 8, c); }
static void draw_bar(int k)                              /* 0 day, 1 night, with its number above */
{
	int n = at_night(), y = BARY[k], pos = k ? sv.bright_n : sv.bright, most = k ? NNIGHTS - 1 : NDAYS - 1, x = 12 + pos * (216 - BAR) / most; char b[8];
	uint16_t ground = n ? 0 : INK, bar = n ? ASH : PANEL, full = n ? EMBER : k ? VIOLET : YELLOW, sign = n ? 0 : k ? WHITE : INK;
	rect(150, y - 28, 80, 26, ground); rect(12, y, 216, BAR, ground); light_text(b, k ? NIGHTS[pos] : DAYS[pos]); text(226, y - 15, b, &F18, n ? EMBER : WHITE, 2);
	rrect(12, y, 216, BAR, BAR / 2, bar); if (n) rrect(14, y + 2, 212, BAR - 4, BAR / 2 - 2, 0);
	if (n) { rrect(x, y, BAR, BAR, BAR / 2, full); } else rrect(12, y, x + BAR - 12, BAR, BAR / 2, full);
	if (k) moon(x + BAR / 2, y + BAR / 2, sign, full); else sun(x + BAR / 2, y + BAR / 2, sign);
}
static void draw_bright(void)
{
	int n = at_night(), k; uint16_t c = n ? EMBER : WHITE;
	rect(0, 0, W, H, n ? 0 : INK);
	text(12, 20, "Helligkeit", &F18, c, 0); if (n) night_button(154, 4, 80, 32, ASH, "Zurück", &F14, EMBER); else { rrect(154, 4, 80, 32, 10, YELLOW); text(194, 20, "Zurück", &F14, INK, 1); }
	for (k = 0; k < 2; k++) { text(14, BARY[k] - 15, k ? "Nacht" : "Tag", &F18, c, 0); draw_bar(k); }
}
static int slide_touch(int x, int y, int down)           /* 1: the finger is on a slider */
{
	int k = slide - 1, most, pos; uint8_t *p;
	if (!down) { if (!slide) return 0; if (at_night() != asleep()) dirty = 1; slide = 0; active_at = ms; return 1; }
	if (!slide) {
		if (tdown) return 0;                             /* it came down somewhere else */
		for (k = 0; k < 2; k++) if (y >= BARY[k] - 10 && y < BARY[k] + BAR + 10) break;
		if (k == 2) return 0;
		pos = at_night(); slide = k + 1; if (at_night() != pos) dirty = 1;
	}
	most = k ? NNIGHTS - 1 : NDAYS - 1; p = k ? &sv.bright_n : &sv.bright; active_at = ms;
	pos = ((x - 12 - BAR / 2) * most * 2 + 216 - BAR) / (2 * (216 - BAR)); if (x < 12 + BAR / 2) pos = 0;
	if (pos > most) pos = most;
	if (pos == *p) return 1;
	*p = (uint8_t)pos; if (dirty == 1) return 1;
	draw_bar(k); changed(12, BARY[k] - 28, 216, BAR + 28); dirty = 2; return 1;
}
#endif
