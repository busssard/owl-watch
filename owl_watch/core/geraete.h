/* Four gadgets: Wasserwaage, Metronom, Klavier, Atmen. Hidden until the parents switch them on. Included twice by owl.c: in front of Save it gives only
 * the type for the settings, behind row() it gives the rest. Sound comes from klang.h.
 *
 *   level      follows the smoothed acceleration, only bubble and number are drawn again. Zero is kept once for lying flat and once for each edge
 *   metronome  arm and dots ask the sound which sample is heard now, so they cannot run away from it
 *   piano      a key sounds when the finger touches, not when it leaves. Sliding from key to key plays each of them
 *   breathing  one clock in ms for everything: every tone is ordered long ahead for its place on this clock, so 60 minutes are 60 minutes.
 *              After three breaths the light goes out. A touch or the button brings it back for a short time and does nothing else
 *   silence    stumm() is the only place that knows when nothing may sound */
#ifndef GERAETE_H
#define GERAETE_H
typedef struct {
	uint8_t on, laut, abends;                            /* on: a bit for each gadget, not used with seiten.h. laut: 0 to 2, the limit of the parents for everything that sounds. abends: breathing in sleep time */
	uint8_t bpm, per, art, okt, namen, dauer, rhythm;
	int16_t flat[2], edge[4];                            /* zero of the level: thousandths of g, tenths of a degree */
} Geraete;
enum { WAAGE = 100, METRO, TASTEN, ATMEN };              /* more pages for the enum of owl.c, their numbers are not used elsewhere */
#define IS_GERAET(s) (MIT_GERAETE && (s) >= WAAGE && (s) <= ATMEN)
#define ON_WAAGE  (MIT_WAAGE && screen == WAAGE)         /* without one of them its code is left out */
#define ON_METRO  (MIT_METRONOM && screen == METRO)
#define ON_TASTEN (MIT_KLAVIER && screen == TASTEN)
#define ON_ATMEN  (MIT_ATMEN && screen == ATMEN)
static void geraet_sign(int k, int x, int y, uint16_t c, uint16_t bg);
static int geraet_abend(void), geraet_hold(void), geraet_plays(void);
static void geraet_leave(int to);
#elif MIT_GERAETE

#define GERAET_ON(k) ((int)(sv.tools >> (GERAET_NR + (k)) & 1))
#define FOOT (H + TOP)                                   /* the lower edge of the glass */
static int ge_was, ge_down, ge_x, ge_y, dunkel; static uint32_t ge_rang; static int ge_rings;      /* dunkel: the light of the screen is off */

#if MIT_HOEREN                                         /* one setting for all: the parents have chosen it already on the page of the audiobooks */
#define LAUT (hv.vmax + 1)
#else
#define LAUT (sv.g.laut + 1)
#endif
static int stumm(void) { int r = rests(); return r && !(r == REST_NIGHT && ON_ATMEN && sv.g.abends); }      /* no sound now, only the parents can allow breathing in the evening */
static void renew(int x, int y, int w, int h) { changed(x, y, w, h); if (dirty != 1) dirty = 2; }      /* this part of the picture is new */
static uint16_t mix(uint16_t bg, uint16_t c, int a)      /* a 0 to 32 */
{
	uint32_t b = (bg | (uint32_t)bg << 16) & 0x07E0F81F, f = (c | (uint32_t)c << 16) & 0x07E0F81F; b = ((((f - b) * (uint32_t)a) >> 5) + b) & 0x07E0F81F; return (uint16_t)(b | b >> 16);
}
static void ball(int cx, int cy, int r, uint16_t c)      /* disc() for things that move, seven times cheaper. Must lie inside the picture */
{
	int x = r + 1, y, f = 16384 / r, i, k;
	for (y = 0; y <= r; y++) {
		while (x * x + y * y > (r + 1) * (r + 1)) x--;
		for (k = -1; k < (y ? 2 : 0); k += 2) {
			int a = 0, o = (cy + k * y) * W + cx;
			for (i = x; i >= 0 && a < 32; i--) { a = 16 + ((r * r - i * i - y * y) * f >> 10); if (a > 0) { fb[o + i] = mix(fb[o + i], c, a > 32 ? 32 : a); if (i) fb[o - i] = mix(fb[o - i], c, a > 32 ? 32 : a); } }
			for (; i >= 0; i--) fb[o + i] = fb[o - i] = c;
		}
	}
}
static void geraet_sign(int k, int x, int y, uint16_t c, uint16_t bg)      /* pictures for the tiles, like sign() */
{
	int i, cx = x, cy = y; uint16_t col = c; zx = x; zy = y;
	if (k == 0) { zrrect(x - 17, y - 9, 34, 18, 8, c); zrect(x - 9, y - 9, 2, 18, bg); zrect(x + 7, y - 9, 2, 18, bg); zdisc(x, y, 5, bg); }
	else if (k == 1) { ZP(-6, -17, 6, -17, 13, 16, -13, 16); zline(x - 1, y + 9, x + 8, y - 12, 3, bg); zdisc(x + 5, y - 5, 3, bg); }
	else if (k == 2) { zrrect(x - 17, y - 14, 34, 29, 3, c); for (i = 0; i < 3; i++) zrect(x - 9 + i * 8, y - 14, 2, 29, bg); for (i = 0; i < 3; i++) zrect(x - 11 + i * 8, y - 14, 6, 16, bg); }
	else { zdisc(x, y, 16, c); zdisc(x, y, 13, bg); zdisc(x, y, 9, c); }
}

/* ---------- Wasserwaage ---------- */
#define WX 120
#define WY 92
static struct { int have, v[3], flat, edge, dev, deg, level, bx, by, oldx, oldy; uint32_t since; } wg;      /* v, bx, by: sixteenths. dev: tenths of a degree */
static int wg_atan(int s, int c)                         /* angle in tenths of a degree, 0 to 900. s and c are not below 0 */
{
	int lo = 0, hi = 90, f, h; if (!s && !c) return 0;
	while (hi - lo > 1) { int m = (lo + hi) / 2; if (s * icos(m) >= c * isin(m)) lo = m; else hi = m; }
	f = s * icos(lo) - c * isin(lo); h = c * isin(hi) - s * icos(hi); return lo * 10 + (f * 10 + (f + h) / 2) / (f + h);
}
static void turn(int x0, int y0, int n)                  /* a square of the picture a quarter to the right, on the spot */
{
	int x, y; uint16_t *p = fb + y0 * W + x0, t;
	for (y = 0; y < n / 2; y++) for (x = y; x < n - 1 - y; x++) {
		uint16_t *a = p + y * W + x, *b = p + (n - 1 - x) * W + y, *c = p + (n - 1 - y) * W + n - 1 - x, *d = p + x * W + n - 1 - y; t = *a; *a = *b; *b = *c; *c = *d; *d = t;
	}
}
static void waage_bubble(int all)                        /* the place where it was, and where it is now */
{
	static const int8_t UP[4][2] = {{0, -1}, {1, 0}, {0, 1}, {-1, 0}}; uint16_t c = wg.level ? GREEN : YELLOW; char b[8]; int x, y, ux = UP[wg.edge][0], uy = UP[wg.edge][1], i;
	put(num(b, wg.deg), "°");
	if (wg.flat) {
		x = WX + (wg.bx + 8 * (wg.bx > 0 ? 1 : -1)) / 16; y = WY + (wg.by + 8 * (wg.by > 0 ? 1 : -1)) / 16;
		if (!all) { rect(wg.oldx - 26, wg.oldy - 26, 53, 53, c); ball(WX, WY, 34, c); }
		ball(WX, WY, 32, INK); ball(WX, WY, 30, c); rect(WX - 82, WY, 164, 1, INK); rect(WX, WY - 82, 1, 164, INK);
		ball(x, y, 25, INK); ball(x, y, 23, WHITE); text(x + 2, y, b, &F18, INK, 1);
		if (!all) { renew(wg.oldx - 26, wg.oldy - 26, 53, 53); renew(x - 26, y - 26, 53, 53); }
	} else {                                             /* the tube lies on the upper side as the child sees it, the number below it, both turned with the watch */
		int d = (wg.bx + 8 * (wg.bx > 0 ? 1 : -1)) / 16, tx_ = WX + ux * 44, ty_ = WY + uy * 44, nx_ = WX - ux * 46, ny_ = WY - uy * 46, lying = !ux, rw = lying ? 88 : 27, rh = lying ? 27 : 88, w = lying ? 28 : 20, h = lying ? 20 : 28;
		static int deg = -1, up = -1;
		x = tx_ - uy * d; y = ty_ + ux * d;
		if (!all) ellipse(wg.oldx, wg.oldy, w + 3, h + 3, c);
		ellipse(x, y, w, h, WHITE);
		for (i = -1; i < 2; i += 2) if (lying) rect(tx_ + i * 34 - 1, ty_ - rh + 4, 2, 2 * rh - 8, INK); else rect(tx_ - rw + 4, ty_ + i * 34 - 1, 2 * rw - 8, 2, INK);
		if (!all) { renew(wg.oldx - w - 4, wg.oldy - h - 4, 2 * w + 9, 2 * h + 9); renew(x - w - 1, y - h - 1, 2 * w + 3, 2 * h + 3); }
		if (all || deg != wg.deg || up != wg.edge) { deg = wg.deg; up = wg.edge; rect(nx_ - 42, ny_ - 42, 84, 84, PAPER); num(b, wg.deg); i = text_w(b, &F44) / 2; text(nx_ - 3, ny_, b, &F44, wg.level ? GREEN : INK, 1); disc(nx_ + i + 5, ny_ - 12, 6, wg.level ? GREEN : INK); disc(nx_ + i + 5, ny_ - 12, 3, PAPER); for (i = 0; i < wg.edge; i++) turn(nx_ - 42, ny_ - 42, 84); if (!all) renew(nx_ - 42, ny_ - 42, 84, 84); }
	}
	wg.oldx = x; wg.oldy = y;
}
static int waage_zero(void) { return wg.flat ? sv.g.flat[0] || sv.g.flat[1] : sv.g.edge[wg.edge]; }
static void draw_waage(void)
{
	int z = waage_zero(), ok = wg.dev <= 100;
	rect(0, 0, W, H, PAPER);
	if (!wg.have) { if (!wg.since) wrap(120, 100, 200, 26, "Die Uhr lernt das Messen noch.", &F18, INK); return; }
	if (wg.flat) { disc(WX, WY, 88, INK); disc(WX, WY, 85, wg.level ? GREEN : YELLOW); }
	else { static const int8_t X[] = {0, 44, 0, -44}, Y[] = {-44, 0, 44, 0}; int e = wg.edge, x = WX + X[e], y = WY + Y[e], w = e & 1 ? 29 : 90, h = e & 1 ? 90 : 29; rrect(x - w, y - h, 2 * w, 2 * h, 29, INK); rrect(x - w + 3, y - h + 3, 2 * w - 6, 2 * h - 6, 26, wg.level ? GREEN : YELLOW); }
	waage_bubble(1);
	button(z ? 4 : 40, 190, 160, 46, ok ? "Hier ist gerade" : "Zu schief", ok ? BLUE : SLATE, WHITE);
	if (z) { rrect(168, 190, 68, 46, 14, PANEL); text(202, 213, "Löschen", &F14, WHITE, 1); }
}
static void waage_motion(int x, int y, int z)
{
	const int v[3] = {x, y, z}; int i, big = 0, p, q, dev, bx, by = 0, flat, lev, was = wg.have, ok = wg.dev <= 100;
	for (i = 0; i < 3; i++) { int d = v[i] * 16 - wg.v[i]; if (d < 0) d = -d; if (d > big) big = d; }
	big = big > 1600 ? 3 : big > 640 ? 5 : 12;           /* calm while it lies, quick when it is moved */
	for (i = 0; i < 3; i++) wg.v[i] += was ? (v[i] * 16 - wg.v[i]) / big : v[i] * 16 - wg.v[i];
	x = wg.v[0] / 16; y = wg.v[1] / 16; z = wg.v[2] / 16; if (z < 0) z = -z;
	p = (int)k_root((uint32_t)(x * x + y * y)); flat = !was ? p < 700 : wg.flat ? p * 10 < z * 12 : p * 10 < z * 8;      /* changes at 50 and 39 degrees, so it never flutters between both */
	if (flat) {
		x -= sv.g.flat[0]; y -= sv.g.flat[1]; q = (int)k_root((uint32_t)(x * x + y * y)); dev = wg_atan(q, z);
		p = dev * 64 / 10; if (p > 46 * 16) p = 46 * 16;      /* 4 pixels for a degree */
		bx = q ? x * p / q : 0; by = q ? y * p / q : 0;
	} else {                                             /* which way is up, from the upper edge of the glass to the right */
		int a = wg_atan(x < 0 ? -x : x, y < 0 ? -y : y), d; a = y < 0 ? x < 0 ? 3600 - a : a : x < 0 ? 1800 + a : 1800 - a;
		d = (a - wg.edge * 900 + 5400) % 3600 - 1800; if (!was || wg.flat || d > 520 || d < -520) { wg.edge = (a + 450) / 900 % 4; d = (a - wg.edge * 900 + 5400) % 3600 - 1800; dirty = 1; }
		d -= sv.g.edge[wg.edge]; dev = d < 0 ? -d : d; bx = d * 8; if (bx > 54 * 16) bx = 54 * 16; if (bx < -54 * 16) bx = -54 * 16;      /* 5 pixels for a degree */
	}
	lev = dev <= (wg.level ? 14 : 10); wg.dev = dev; i = dev - wg.deg * 10; q = i > 7 || i < -7 || !was;
	if (!was || flat != wg.flat || lev != wg.level || (dev <= 100) != ok) dirty = 1;
	wg.have = 1; wg.flat = flat; wg.level = lev; if (q) wg.deg = (dev + 5) / 10;
	p = bx - wg.bx; i = by - wg.by; if (p * p + i * i < 120 && !q) return;      /* less than a pixel */
	if (q) active_at = ms;                               /* forgotten on the table it goes back to the clock as every page does */
	wg.bx = bx; wg.by = by; if (dirty != 1) waage_bubble(0);
}
static int16_t zero_of(int v) { return (int16_t)(v > 259 ? 259 : v < -259 ? -259 : v); }      /* as much as geraet_ok() allows, also if the watch is shaken just then */
static void waage_tap(int x, int y)
{
	int e = wg.edge, clear = waage_zero() && x >= 166; if (y < 184 || !wg.have || (!clear && wg.dev > 100)) return;
	if (wg.flat) { sv.g.flat[0] = zero_of(clear ? 0 : wg.v[0] / 16); sv.g.flat[1] = zero_of(clear ? 0 : wg.v[1] / 16); }
	else if (clear) sv.g.edge[e] = 0; else sv.g.edge[e] = zero_of(sv.g.edge[e] + wg.bx / 8);
	wg.have = 0;
}

/* ---------- Metronom ---------- */
#define MX 120
#define MY 172
static struct { int run, hold, touch, taps, tapped, dot, x; uint32_t tap[5], next, since; } me;      /* hold: -1 or 1 while the finger stays on minus or plus. touch: it has just beaten the time */
static int bpm_step(int b, int d)                        /* the old steps of real metronomes: small when slow, large when fast */
{
	int k = d < 0 ? b - 1 : b, s = k < 60 ? 2 : k < 72 ? 3 : k < 120 ? 4 : k < 144 ? 6 : 8; b = d < 0 ? k / s * s : (k / s + 1) * s; return b < 40 ? 40 : b > 208 ? 208 : b;
}
static void metro_set(int b) { if (b == sv.g.bpm) return; sv.g.bpm = (uint8_t)b; if (me.run) takt_change(b, sv.g.per); dirty = 1; }
static void metro_run(int on) { me.run = on; me.since = ms; me.dot = -1; klang_takt(on ? sv.g.bpm : 0, sv.g.per, 256, 0); dirty = 1; }
static void stick(int x0, int y0, int x1, int y1, uint16_t c, uint16_t bg)      /* a steep line from (x0, y0) down to (x1, y1), 4.5 pixels wide, x in sixteenths. Row by row, 25 times cheaper than line16() */
{
	int d = (x1 - x0) * 256 / (y1 - y0), x = x0 * 256, i;
	for (; y0 < y1; y0++, x += d) {
		int l = x / 256 - 36, h = l + 72; uint16_t *p = fb + y0 * W;
		for (i = l >> 4; i <= h >> 4; i++) { int a = (h < i * 16 + 16 ? h : i * 16 + 16) - (l > i * 16 ? l : i * 16); p[i] = a > 15 ? c : mix(bg, c, a * 2); }
	}
}
static void metro_arm(int all)
{
	uint32_t n; int p = me.run ? takt_where(&n) : -1, c = p < 0 ? 0 : k_wave(((uint32_t)p << 19) + (1u << 30)) * (n & 1 ? -1 : 1), a = 21845 * c;      /* at the sides on the beat */
	int s = k_wave((uint32_t)a), k = k_wave((uint32_t)a + (1u << 30)), x = MX * 16 + 86 * s / 1024, y = MY * 16 - 86 * k / 1024, r = 34 + (208 - sv.g.bpm) / 4, l, h;
	if (!all && (x - me.x) * (x - me.x) < 64) return;
	l = (x < me.x ? x : me.x) / 16; h = (x > me.x ? x : me.x) / 16; if (l > MX) l = MX; if (h < MX) h = MX; if (all) { l = MX - 46; h = MX + 46; }
	l -= 11; h += 12; rect(l, 82, h - l, 82, PAPER);
	y /= 16; stick(x, y, x + (MX * 16 - x) * (164 - y) / (MY - y), 164, INK, PAPER); ball(MX + r * s / 16384, MY - r * k / 16384, 10, CORAL);
	if (all) rrect(MX - 34, 164, 68, 12, 5, INK); else renew(l, 82, h - l, 82);
	me.x = x;
}
static void metro_dots(void)
{
	int i, n = sv.g.per; rect(60, 60, 120, 21, PAPER);
	for (i = 0; i < n; i++) disc(120 - (n - 1) * 10 + i * 20, 70, i == me.dot ? 9 : 5, i == me.dot ? i ? BLUE : CORAL : MIST);
}
static void draw_metro(void)
{
	char b[16];
	rect(0, 0, W, H, PAPER);
	button(6, 6, 58, 58, "−", BLUE, WHITE); button(176, 6, 58, 58, "+", BLUE, WHITE);
	num(b, sv.g.bpm); text(120, 30, b, &F44, INK, 1);
	metro_dots(); metro_arm(1);
	if (!me.run) text(120, 184, "Tippe hier den Takt", &F14, SLATE, 1);
	button(6, 194, 140, 44, me.run ? "Stopp" : "Start", me.run ? CORAL : GREEN, WHITE);
	put(num(b, sv.g.per), "er Takt"); button(154, 194, 80, 44, "", VIOLET, WHITE); text(194, 216, b, &F14, WHITE, 1);
}
static void metro_tap(void)                              /* the finger beats the time: the mean of the last four gaps */
{
	int i, n;
	if (me.taps && ms - me.tap[me.taps - 1] > 2000) me.taps = 0;
	if (me.taps && ms - me.tap[me.taps - 1] < 150) return;
	if (me.taps == 5) { for (i = 0; i < 4; i++) me.tap[i] = me.tap[i + 1]; me.taps = 4; }
	me.tap[me.taps++] = ms; me.tapped++; if (me.taps == 1) me.tapped = 0;
	n = me.taps - 1; if (n < 2) return;
	n = (int)((60000u * (uint32_t)n + (ms - me.tap[0]) / 2) / (ms - me.tap[0])); n = n < 40 ? 40 : n > 208 ? 208 : n;
	sv.g.bpm = (uint8_t)n; dirty = 1;
	if (me.run) { klang_takt(n, sv.g.per, 256, k_now() | 1); k_takt.n = (uint32_t)me.tapped; }      /* from now on the beats fall together with the finger */
}
static void metro_step(void)
{
	uint32_t n = 0; int d;
	if (me.touch) { me.touch = 0; metro_tap(); }
	if (me.hold && (int32_t)(ms - me.next) >= 0) { me.next = ms + 170; metro_set(bpm_step(sv.g.bpm, me.hold)); }
	if (!me.run) return;
	if (ms - me.since > 45 * 60000u) { metro_run(0); return; }      /* forgotten */
	active_at = ms; d = takt_where(&n) < 0 ? -1 : (int)(n % sv.g.per);
	if (dirty == 1) { me.dot = d; return; }
	if (d != me.dot) { me.dot = d; metro_dots(); renew(60, 60, 120, 21); }
	metro_arm(0);
}

/* ---------- Klavier ---------- */
#define KY 96
#define KS 34                                            /* width of a white key. 34 points are 4.3 mm on this glass */
static const uint32_t MHZ[12] = {261626, 277183, 293665, 311127, 329628, 349228, 369994, 391995, 415305, 440000, 466164, 493883};      /* C to H in thousandths of a hertz */
static const uint8_t WHITES[7] = {0, 2, 4, 5, 7, 9, 11}, BLACKS[5] = {1, 3, 6, 8, 10}, BLACK_AT[5] = {1, 2, 4, 5, 6};
static const char *const SOUNDN[] = {"Klavier", "Flöte", "Glockenspiel", "Orgel", "8 Bit", "Meine Stimme"};
static struct { int key, want, id, play, page, fail; uint32_t at; } ta;      /* page: 0 the keys, 1 record?, 2 it records, 3 it works. want: the key under the finger */
static int key_at(int x, int y)
{
	int i; if (y < KY) return -1;
	if (y < KY + 88) for (i = 0; i < 5; i++) { int d = x - BLACK_AT[i] * KS - 1; if (d >= -13 && d <= 13) return BLACKS[i]; }
	i = (x - 1) / KS; return WHITES[i < 0 ? 0 : i > 6 ? 6 : i];
}
static void draw_keys(int from, int to)                  /* the white keys from to to, and the black ones that lie on them */
{
	static const char NAME[] = "CDEFGAH"; int i; char b[2] = {0, 0};
	for (i = from; i <= to; i++) {
		rect(i * KS + 1, KY, KS, FOOT - KY, INK); rect(i * KS + 2, KY, KS - 2, FOOT - KY, ta.key == WHITES[i] ? YELLOW : WHITE);
		if (sv.g.namen) { b[0] = NAME[i]; text(i * KS + 18, 218, b, &F18, INK, 1); }
	}
	for (i = 0; i < 5; i++) if (BLACK_AT[i] >= from && BLACK_AT[i] <= to + 1) {
		int x = BLACK_AT[i] * KS - 10, w = 23; if (BLACK_AT[i] == from) { w -= from * KS + 1 - x; x = from * KS + 1; } else if (BLACK_AT[i] == to + 1) w = (to + 1) * KS + 1 - x;
		rect(x, KY, w, 82, INK); if (ta.key == BLACKS[i]) rect(BLACK_AT[i] == from ? x : x + 3, KY, BLACK_AT[i] == from || BLACK_AT[i] == to + 1 ? w - 3 : w - 6, 79, CORAL);
	}
}
static void key_show(int k)                              /* only this key goes to the screen */
{
	int i, a = 0, b = 0; if (k < 0 || dirty == 1) return;
	for (i = 0; i < 7; i++) if (WHITES[i] == k) a = b = i;
	for (i = 0; i < 5; i++) if (BLACKS[i] == k) { b = BLACK_AT[i]; a = b - 1; }
	draw_keys(a, b); renew(a * KS + 1, KY, (b - a + 1) * KS, FOOT - KY);
}
static void key_press(int k)
{
	int was = ta.key; ta.want = k; if (k == was) return;
	if (ta.id) klang_end(ta.id, 0);
	ta.id = 0; ta.key = k; active_at = ms;
	if (k >= 0) { uint32_t f = MHZ[k]; f = sv.g.okt == 0 ? (f + 1) / 2 : f << (sv.g.okt - 1); ta.id = klang(K_KLAVIER + sv.g.art, f, 256); if (!ta.id && k_rate && !k_quiet) ta.key = -1; }      /* no room for one more: the next step tries again */
	key_show(was); key_show(ta.key);
}
static int may_record(void) { return has_tape && sv.memo_on; }
static void draw_tasten(void)
{
	static const char *const OKT[] = {"tief", "mittel", "hoch"}; int mine = sv.g.art == K_STIMME, cx, cy = 24, i; uint16_t col = WHITE;
	rect(0, 0, W, H, INK);
	if (ta.page == 2) {                                  /* everybody around can see that it records */
		rect(0, 0, W, H, CORAL); text(120, 34, "Sing einen Ton!", &F26, WHITE, 1); disc(120, 120, 58, WHITE); rrect(98, 98, 44, 44, 8, CORAL); text(120, 210, "Aufnahme läuft", &F18, WHITE, 1); return;
	}
	rrect(4, 4, 46, 40, 12, PANEL); cx = 27; P(7, -11, 7, 11, -10, 0); rrect(190, 4, 46, 40, 12, PANEL); cx = 213; P(-7, -11, -7, 11, 10, 0);
	if (mine && !ta.page && may_record()) { rrect(54, 4, 132, 40, 12, CORAL); text(120, 24, SOUNDN[5], &F14, WHITE, 1); } else text(120, 24, SOUNDN[sv.g.art], &F18, WHITE, 1);
	if (ta.page) {
		if (!may_record()) { sign(6, 120, 96, WHITE, INK); wrap(120, 148, 210, 26, sv.memo_on ? "Die Uhr lernt das Aufnehmen noch." : "Aufnehmen ist aus.", &F18, WHITE); return; }
		if (ta.page == 3) { text(120, 140, "Moment ...", &F26, WHITE, 1); return; }
		disc(120, 118, 48, WHITE); disc(120, 118, 41, CORAL); sign(6, 120, 118, WHITE, CORAL);
		text(120, 188, ta.fail ? "Ich habe nichts gehört." : "Tippen und einen Ton singen", ta.fail ? &F18 : &F14, ta.fail ? YELLOW : MIST, 1);
		if (tape_there) button(60, 200, 120, 38, "Zurück", PANEL, WHITE);
		return;
	}
	rrect(4, 50, 46, 40, 12, BLUE); text(27, 70, "−", &F26, WHITE, 1); rrect(118, 50, 46, 40, 12, BLUE); text(141, 70, "+", &F26, WHITE, 1);
	text(84, 70, k_rate && !k_quiet ? OKT[sv.g.okt] : "ohne Ton", &F14, WHITE, 1);
	rrect(172, 50, 64, 40, 12, sv.g.namen ? GREEN : PANEL); text(204, 70, "CDE", &F18, WHITE, 1);
	draw_keys(0, 6);
}
static void tasten_record(int on) { if (on) { klang_off(0); tape_start(); } ta.page = on ? 2 : 3; ta.at = ms; ta.fail = 0; dirty = 1; }
static void tasten_tap(int x, int y)
{
	if (ta.page == 2) { if (ms - ta.at > 400) tasten_record(0); return; }
	if (ta.page == 3) return;
	if (y < 47) {
		if (x < 52 || x >= 188) { sv.g.art = (uint8_t)((sv.g.art + (x < 52 ? 5 : 1)) % 6); ta.fail = 0; ta.page = sv.g.art == K_STIMME && !tape_there; klang_off(0); }
		else if (sv.g.art == K_STIMME && may_record()) { ta.page = 1; ta.fail = 0; }
	} else if (ta.page) { if (y >= 196 && tape_there) ta.page = 0; else if (y < 170 && may_record()) tasten_record(1); }
	else if (y < KY) { if (x < 52) { if (sv.g.okt) sv.g.okt--; } else if (x >= 170) sv.g.namen ^= 1; else if (x >= 116 && sv.g.okt < 2) sv.g.okt++; }
}
static void tasten_step(void)
{
	if (ta.play && ta.want >= 0 && ta.key != ta.want) key_press(ta.want);
	if (ta.page == 2) { active_at = ms; if (ms - ta.at >= 2000) tasten_record(0); }
	if (ta.page == 3) {                                  /* now the hardware layer hands over what it has recorded, then the work goes on in small steps */
		if (k_raw.step > 1 && !(tape_work() && tape_work())) { ta.fail = k_raw.step != 7; ta.page = ta.fail; k_raw.step = 0; dirty = 1; }
		else if (k_raw.step < 2 && ms - ta.at > 4000) { k_raw.step = 0; ta.page = ta.fail = 1; dirty = 1; }
	}
}

/* ---------- Atmen ---------- */
static const uint8_t DAUER[] = {5, 10, 15, 20, 30, 60}, RHYTHM[3][3] = {{4, 0, 4}, {4, 0, 6}, {4, 7, 8}};
#define AX 120
#define AY 100
#define A_LEAD 3500                                      /* the gong has this time alone */
static struct { int run, pause, n, all, cyc, len, snd, part, r, min; uint32_t t0, seen, last, paused; } at_;      /* run: 1 it goes on, 2 it is over. n: this breath of all, snd: the next tone */
static int at_edge(int n) { return at_.cyc * n + (at_.len - at_.cyc * at_.all) * n / at_.all * n / at_.all; }      /* begin of breath n in ms. From 20 minutes on each one is a little longer than the one before, and the last one ends exactly in time */
static int at_part(int n, int k)                         /* k 0: breath in, 1 hold, 2 out, 3 the next one: when it begins */
{
	const uint8_t *r = RHYTHM[sv.g.rhythm]; int a = at_edge(n), l = at_edge(n + 1) - a; return a + (k == 0 ? 0 : k == 3 ? l : l * (r[0] + (k == 2 ? r[1] : 0)) / (r[0] + r[1] + r[2]));
}
static int at_loud(int e)                                /* the tones fade into the background: after 3, 10 and 20 minutes */
{
	int s = e / 1000; return s < 180 ? 256 : s < 600 ? 256 - 128 * (s - 180) / 420 : s < 1200 ? 128 - 38 * (s - 600) / 600 : 90;
}
static void at_start(void)
{
	const uint8_t *r = RHYTHM[sv.g.rhythm]; int m = DAUER[sv.g.dauer];
	at_.cyc = (r[0] + r[1] + r[2]) * 1000; at_.len = m * 60000; at_.all = at_.len / (m >= 20 && !r[1] ? at_.cyc * 9 / 8 : at_.cyc);      /* 4 7 8 is slow enough */
	at_.run = 1; at_.n = at_.snd = at_.pause = 0; at_.t0 = ms + A_LEAD; at_.seen = at_.last = ms; at_.part = at_.min = -1; at_.r = 30;
	klang(K_GONG, 293665, 180); dirty = 1;
}
/* at night a black ground and nothing brighter than EMBER, see nacht.h */
#define AT_RING   (asleep() ? EMBER : RGB(0x5B8FC9))
#define AT_GROUND (asleep() ? 0 : NIGHT)
#define AT_TEXT   (asleep() ? EMBER : WHITE)
#define AT_DIM    (asleep() ? ASH : SLATE)
#define AT_BACK   (asleep() ? 0 : PANEL)
static void at_ring(int from, int r)                     /* the circle had the radius from and gets r: only its edge is written, four places at once */
{
	int lo = (from < r ? from : r) - 2, hi = (from > r ? from : r) + 1, x, y, xi = lo, xo = hi, f = 16384 / r, i, m = AY * W + AX; uint16_t tone[33];
	for (i = 0; i <= 32; i++) tone[i] = mix(AT_GROUND, AT_RING, i);
	for (y = 0; y <= hi; y++) {
		while (xo * xo + y * y > hi * hi) xo--;
		while (xi >= 0 && xi * xi + y * y >= lo * lo) xi--;
		for (x = xi + 1; x <= xo; x++) { int a = 16 + ((r * r - x * x - y * y) * f >> 10); uint16_t c = tone[a < 0 ? 0 : a > 32 ? 32 : a]; fb[m + y * W + x] = fb[m + y * W - x] = fb[m - y * W + x] = fb[m - y * W - x] = c; }
	}
}
static void at_circle(int all)
{
	static const char *const WORD[] = {"ein", "halten", "aus"}; int e = (int)(ms - at_.t0), p = 0, x, r = 30, a, b;
	if (e >= 0) { while (p < 2 && e >= at_part(at_.n, p + 1)) p++; a = at_part(at_.n, p); b = at_part(at_.n, p + 1); x = k_soft((uint32_t)((e - a) * 1024 / (b - a) * 32)); r = p == 1 ? 82 : 30 + 52 * (p ? 32768 - x : x) / 32768; }
	a = e < 0 ? 3 : p; b = r > at_.r ? r : at_.r;
	if (!all && r == at_.r && a == at_.part) return;
	if (all) ball(AX, AY, r, AT_RING); else if (r != at_.r) at_ring(at_.r, r);
	if (all || a != at_.part) { if (!all) rect(AX - 26, AY - 11, 53, 23, AT_RING); if (a < 3) text(AX, AY, WORD[a], &F18, AT_GROUND, 1); }
	if (!all) renew(AX - b - 1, AY - b - 1, 2 * b + 3, 2 * b + 3);
	at_.r = r; at_.part = a;
}
static int at_left(void) { int e = (int)(ms - at_.t0); return ((at_.len - (e < 0 ? 0 : e)) + 59999) / 60000; }
static void at_minutes(void) { char b[12]; rect(80, 214, 80, 22, AT_GROUND); at_.min = at_left(); put(num(b, at_.min), " min"); text(120, 225, b, &F14, AT_DIM, 1); }
static void draw_atmen(void)
{
	static const char *const R[] = {"4 ein, 4 aus", "4 ein, 6 aus", "4 ein, 7 halten, 8 aus"}; char b[12]; int i, n = sv.grade >= 4 ? 3 : 2, h = n == 3 ? 38 : 58;
	rect(0, 0, W, H, AT_GROUND);
	if (at_.run == 1) { at_circle(1); at_minutes(); return; }
	if (at_.run == 2) { text(120, 104, "Fertig", &F26, AT_TEXT, 1); return; }
	for (i = 0; i < n; i++) { int on = i == sv.g.rhythm; rrect(4, 4 + i * h, 232, h - 4, 12, on ? AT_RING : AT_BACK); text(120, 2 + i * h + h / 2, R[i], &F18, on ? AT_GROUND : AT_TEXT, 1); }
	if (asleep()) night_button(40, 128, 160, 52, EMBER, "Start", &F18, EMBER); else button(40, 128, 160, 52, "Start", GREEN, WHITE);
	rrect(20, 194, 48, 42, 12, AT_BACK); text(44, 214, "−", &F26, AT_TEXT, 1); rrect(172, 194, 48, 42, 12, AT_BACK); text(196, 214, "+", &F26, AT_TEXT, 1);
	put(num(b, DAUER[sv.g.dauer]), " min"); text(120, 215, b, &F18, AT_TEXT, 1);
}
static void atmen_tap(int x, int y)
{
	int n = sv.grade >= 4 ? 3 : 2, h = n == 3 ? 38 : 58;
	if (at_.run == 1) return;                            /* it only gave light. The button ends it */
	if (at_.run == 2) { at_.run = 0; return; }
	if (y < n * h) sv.g.rhythm = (uint8_t)(y < 0 ? 0 : y / h); else if (y >= 124 && y < 184) at_start();
	else if (y >= 190) { if (x < 80 && sv.g.dauer) sv.g.dauer--; if (x >= 160 && sv.g.dauer < COUNT(DAUER) - 1) sv.g.dauer++; }
}
static void at_again(void) { at_.t0 = ms + 1500 - (uint32_t)at_edge(at_.n); at_.snd = at_.n * 2; at_.pause = 0; at_.seen = ms; at_.part = -1; at_.r = 30; dunkel = 0; dirty = 1; }      /* the interrupted breath begins once more, no minute is lost */
static void atmen_step(void)                             /* also while an alarm or a call is in front */
{
	int e, gap = (int)(ms - at_.last); at_.last = ms;
	if (at_.run == 2 && ON_ATMEN && !dunkel && ms - at_.seen > 12000) dunkel = 1;      /* the child may sleep, so the last page does not stay bright either */
	if (at_.run != 1) return;
	if (at_.pause) {
		if (screen != HOME || call) return;
		if (ms - at_.paused > 3600000u || (asleep() && !sv.g.abends)) { at_.run = at_.pause = 0; return; }
		screen = ge_was = ATMEN; at_again(); gap = 0;
	}
	if (screen != ATMEN) { at_.run = 0; klang_off(0); return; }
	if (gap > 2500) at_again();                          /* the original software was in front, or the watch slept */
	active_at = ms; e = (int)(ms - at_.t0);
	while (at_.n < at_.all - 1 && e >= at_edge(at_.n + 1)) at_.n++;
	while (at_.snd <= at_.all * 2) {                     /* order the tones of the next twelve seconds, each for its place on the clock. The original software plays long pieces that begin and end between two tones */
		int k = at_.snd / 2, out = at_.snd & 1, end = at_.snd == at_.all * 2, t = end ? at_.len : at_part(k, out * 2), l;
		if (t - e > 12000) break;
		at_.snd++; if (e - t > 400) continue;
		if (end) { klang_at(K_GONG, 293665, 0, 0, at_.len >= 1200000 ? 60 : 150, k_when(at_.t0 + (uint32_t)t) | 1); break; }      /* the child may be asleep */
		l = at_part(k, out * 2 + 1) - t;                /* the short silence after it is the place where the original software may begin a new piece of sound */
		klang_at(K_ATEM, out ? 523251 : 349228, out ? 349228 : 523251, l - 400, at_loud(t), k_when(at_.t0 + (uint32_t)t) | 1);
	}
	if (e >= at_.len) { at_.run = 2; dirty = 1; return; }
	if (!dunkel && e >= at_edge(3) && ms - at_.seen > 12000) dunkel = 1;
	if (dunkel || dirty == 1) return;
	at_circle(0); if (at_left() != at_.min) { at_minutes(); renew(80, 214, 80, 22); }
}

/* ---------- where owl.c calls ---------- */
static void geraet_draw(void) { if (ON_WAAGE) draw_waage(); else if (ON_METRO) draw_metro(); else if (ON_TASTEN) draw_tasten(); else if (MIT_ATMEN) draw_atmen(); }
static int geraet_licht(void) { if (!dunkel) return 0; dunkel = 0; at_.seen = active_at = ms; dirty = 1; return 1; }      /* 1: it was dark, and this touch only gave light */
static int geraet_finger(int x, int y, int down)         /* first in os_touch(). 1: done, nobody else needs it */
{
	int first = down && !ge_down;
	if (first && geraet_licht()) { ge_down = 2; tdown = 0; return 1; }
	if (ge_down == 2) { if (!down) ge_down = 0; return 1; }
	if (!IS_GERAET(screen)) { ge_down = 0; return 0; }
	if (!down && !ge_down) return 1;
	ge_down = down; active_at = ms;
	if (first) {
		ge_x = x; ge_y = y; ta.play = ON_TASTEN && !ta.page && y >= KY; me.hold = 0; at_.seen = ms;
		if (ON_METRO && y < 72 && (x < 72 || x >= 168)) { me.hold = x < 72 ? -1 : 1; me.next = ms + 450; metro_set(bpm_step(sv.g.bpm, me.hold)); }
		me.touch = ON_METRO && y >= 72 && y < 190;
	}
	if (ta.play) key_press(down ? key_at(x, y) : -1);
	if (down) return 1;
	first = me.hold; me.hold = 0; if (ta.play) { ta.play = 0; return 1; }
	if (first || (x - ge_x) * (x - ge_x) + (y - ge_y) * (y - ge_y) > 900) return 1;
	if (ON_WAAGE) waage_tap(x, y); else if (ON_TASTEN) tasten_tap(x, y); else if (ON_ATMEN) atmen_tap(x, y);
	else if (MIT_METRONOM && y >= 190) { if (x < 150) metro_run(!me.run); else { static const uint8_t NEXT[] = {2, 3, 4, 4, 6, 6, 2}; sv.g.per = NEXT[sv.g.per]; if (me.run) takt_change(sv.g.bpm, sv.g.per); } }
	dirty = 1; return 1;
}
static void geraet_leave(int to)                         /* in leave(), while screen is still the old page */
{
	if (!IS_GERAET(screen)) return;
	if (ON_ATMEN && at_.run == 1 && (to == RING || to == CALL)) { at_.pause = 1; at_.paused = ms; } else at_.run = 0;
	if (ON_TASTEN) { k_raw.step = 0; ta.page = ta.play = ta.id = 0; ta.key = ta.want = -1; }
	me.run = me.hold = 0; if (to == RING || to == CALL) dunkel = 0;
	if (MIT_KLANG) klang_off(0);
}
static void geraet_step(void)                            /* in os_tick(), before anything is drawn */
{
	int a;
	if (MIT_KLANG) klang_limit(LAUT, stumm());
	if (screen != ge_was) {                              /* a page has just been opened */
		ge_was = screen; ge_down = ge_down == 2 ? 2 : 0;
		if (ON_WAAGE) { wg.have = wg.dev = wg.deg = 0; wg.since = ms | 1; }
		if (ON_METRO) { me.run = me.hold = me.touch = me.taps = 0; me.dot = -1; }
		if (ON_TASTEN) { tape_there = tape_ok(); ta.play = ta.id = ta.fail = 0; ta.key = ta.want = -1; ta.page = sv.g.art == K_STIMME && !tape_there; }
	}
	if (dunkel && (screen == RING || screen == CALL || screen == SOS)) dunkel = 0;
	if (ON_WAAGE && !wg.have && wg.since && ms - wg.since > 1600) { wg.since = 0; dirty = 1; }
	if (ON_METRO) metro_step();
	if (MIT_KLANG) k_keep = (ON_TASTEN && !ta.page) || (ON_ATMEN && at_.run == 1);      /* the speaker stays awake: the first key would come late, and in the dark it must not crack */
	if (ON_TASTEN) tasten_step();
	if (MIT_ATMEN) atmen_step();
	if (!MIT_KLANG) return;
	if (MIT_FARBCODE && k_rate) { static int was; a = screen == CODE && sv.siren && !stumm() ? code_note(ms) : 0; if (a != was) { was = a; klang_off(0); if (a) klang(K_FLOETE, (uint32_t)a * 1000, 128); } }      /* the police car of Farbcode */
	a = os_alarm();                                      /* two strokes of a bell every two seconds. The limit of the parents is not for the alarm */
	if (a && (!ge_rings || ms - ge_rang >= 2000)) { ge_rang = ms; klang_at(K_WECKER, 784000, 0, 0, a == 1 ? 60 : 256, 0); klang_at(K_WECKER, 587330, 0, 0, a == 1 ? 60 : 256, (k_now() + k_ms(750)) | 1); }
	if (!a && ge_rings) klang_off(1);
	ge_rings = a;
}
static void geraet_reset(void)
{
	static const Geraete G0 = {0, 1, 0, 100, 4, 0, 1, 1, 0, 0, {0, 0}, {0, 0, 0, 0}};
	sv.g = G0; me.run = at_.run = at_.pause = dunkel = ge_rings = ge_down = ge_was = ta.page = 0; if (MIT_KLANG) { k_raw.step = 0; klang_init(); }
}
static int geraet_ok(void)
{
	const Geraete *g = &sv.g; int i, ok = g->on < 16 && g->laut < K_LIMITS && g->abends < 2 && g->bpm >= 40 && g->bpm <= 208 && (g->per == 2 || g->per == 3 || g->per == 4 || g->per == 6) && g->art < 6 && g->okt < 3 && g->namen < 2 && g->dauer < COUNT(DAUER) && g->rhythm < 3;
	for (i = 0; i < 2; i++) ok &= g->flat[i] > -260 && g->flat[i] < 260;
	for (i = 0; i < 4; i++) ok &= g->edge[i] > -260 && g->edge[i] < 260;
	return ok;
}
static int geraet_abend(void) { return MIT_ATMEN && sv.g.abends && GERAET_ON(3); }      /* a way to the breathing from the night light */

/* two lines for the page "Töne" of the parents, beginning with line r */
static void draw_klang(int r)
{
	static const char *const L[] = {"leise", "mittel", "laut"};
	row(r, "Höchstens so laut", L[LAUT - 1]); if (MIT_ATMEN) row(r + 1, "Atmen am Abend", sv.g.abends ? "an" : "aus");
}
static void klang_tap(int i)
{
	if (i == 0) {                                        /* the bell shows how loud it can get */
#if MIT_HOEREN
		hv.vmax = (uint8_t)((hv.vmax + 1) % 3); hsave = 1;
#else
		sv.g.laut = (uint8_t)((sv.g.laut + 1) % 3);
#endif
		k_step = LAUT; klang_off(0); klang(K_GLOCKEN, 523251, 256);
	} else if (MIT_ATMEN && i == 1) sv.g.abends ^= 1;
}

int os_lights_off(void) { return dunkel; }
static int geraet_plays(void) { return (ON_ATMEN && at_.run && (int32_t)(ms - at_.t0) < at_.len + 5000) || (ON_METRO && me.run); }      /* goes on in the dark, with the gong at the end */
__attribute__((unused)) static int geraet_hold(void) { return ON_TASTEN || geraet_plays(); }      /* an audiobook has to wait. Belongs into hear_holds() of hoeren.h */
#else                                                    /* without all four: the core asks these and nothing happens */
static void geraet_sign(int k, int x, int y, uint16_t c, uint16_t bg) { (void)k; (void)x; (void)y; (void)c; (void)bg; }
static void waage_motion(int x, int y, int z) { (void)x; (void)y; (void)z; }
static void geraet_leave(int to) { (void)to; }
static void geraet_step(void) { }
static void geraet_draw(void) { }
static void geraet_reset(void) { }
static int geraet_ok(void) { return 1; }
static int geraet_finger(int x, int y, int down) { (void)x; (void)y; (void)down; return 0; }
static int geraet_licht(void) { return 0; }
static int geraet_abend(void) { return 0; }
static int geraet_plays(void) { return 0; }
__attribute__((unused)) static int geraet_hold(void) { return 0; }
static void draw_klang(int r) { (void)r; }
static void klang_tap(int i) { (void)i; }
int os_lights_off(void) { return 0; }
void os_sound_rate(int hz) { (void)hz; }
int os_sound(int16_t *to, int n, uint32_t at, uint32_t heard) { (void)at; (void)heard; while (n-- > 0) *to++ = 0; return 0; }
uint32_t os_sound_gap(uint32_t from, uint32_t to, int silence) { (void)from; (void)to; (void)silence; return 0; }
int os_tone(int *hz) { *hz = 0; return 0; }
void os_record(const int16_t *v, int n) { (void)v; (void)n; }
uint8_t *os_tape(int *bytes, int *fresh) { static uint8_t none; *bytes = *fresh = 0; return &none; }
#endif
