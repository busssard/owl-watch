/* Pages that stick to the finger, the pages of tools, and their switches in the parent area. Part of owl.c, included there behind the other pages.
 *
 *   turn     up and down, because the screen chip can do that alone: it keeps 320 rows and shows any 284 of them. So only the rows that come in are
 *            sent, and the chip shows the change with its next whole picture. Sideways every row would have to be sent again, and that tears
 *   before   the pages in front of and behind this one are drawn while nobody touches the glass. While pages move, nothing is drawn, only shifted
 *   finger   6 pixels decide between a tap and a push. Then the page goes with the finger, one to one. A new touch catches it wherever it is
 *   let go   it goes on with the speed of the finger and lies still after a quarter of a second. Everything follows the time, not the number of pictures
 *   edge     where nothing follows, and on every page that stands alone, the picture gives way like rubber, black behind it, and swings back
 *   still    in sleep mode, with the battery saver, while drawing, with the dice, the calculator, an alarm, a call or SOS
 *   tools    at most nine on a page. What the parents have switched off is not there, the others move up. A new tool is one line in KACHEL */

enum { WERK = 50 };                                      /* the page with the switches */

static void draw(void), tool_open(int to); static int up_from(int s);

/* ---------- the tools ---------- */
#define TOOLS_AT_FIRST (0x1FFFu | 1u << FOKUS_NR)       /* the numbers 0 to 12 and the focus are on from the beginning, the others when the parents want them */
#define TOOL_CHECK 0x5EA7E2D1u
static int tpage, wpage, dfirst, dgrid;                  /* the pages of the tools and of their switches, the first line of the day, and the line where the day was opened */
static int tool_on(int i) { return (int)(sv.tools >> KACHEL[i].nr & 1); }
static void tool_save(uint32_t on) { sv.tools = on; sv.tools_ok = on ^ TOOL_CHECK; }
static int tool_at(int k)                                /* which tool is at place k, counted over all pages. Optionen is always the ninth */
{
	int i, o = -1;
	for (i = 0; i < COUNT(KACHEL); i++) if (KACHEL[i].to == OPTS && tool_on(i)) o = i;
	if (o >= 0) { if (k == 8) return o; if (k > 8) k--; }
	for (i = 0; i < COUNT(KACHEL); i++) if (tool_on(i) && KACHEL[i].to != OPTS && !k--) return i;
	return -1;
}
static int tool_pages(void) { int k = COUNT(KACHEL); while (k >= 0 && tool_at(k) < 0) k--; return (k + 9) / 9; }     /* 0: there is no tool at all */

static void draw_tools(void)
{
	static const int16_t Y[] = {-TOP, 74, 166, H + TOP}, S[] = {24, 108, 195}, N[] = {61, 147, 231}; int i;
	whole = 1; rect(0, -TOP, W, GLASS_H, INK); if (tpage >= tool_pages()) tpage = 0;
	for (i = 0; i < 9; i++) {
		int k = tool_at(tpage * 9 + i), x = i % 3 * 80 + 40, r = i / 3; const Kachel *t; uint16_t f;
		if (k < 0) continue;
		t = &KACHEL[k]; f = t->col == YELLOW ? INK : WHITE;
		rect(x - 40 + (i % 3 > 0), Y[r] + (r > 0), 80 - (i % 3 > 0) - (i % 3 < 2), Y[r + 1] - Y[r] - (r > 0) - (r < 2), t->col);
		zoom = 3; sign(t->pic, x, S[r], f, t->col); zoom = 2; text(x, N[r], t->name, &F14, f, 1);
	}
}
static void tool_tap(int x, int y)
{
	int i = tool_at(tpage * 9 + (y < 74 ? 0 : y < 166 ? 3 : 6) + (x < 80 ? 0 : x < 160 ? 1 : 2)); if (i >= 0) tool_open(KACHEL[i].to);
}

/* the parents switch every tool on or off, eight on a page. For the child it is simply there or not */
static void draw_werk(void)
{
	int i; rect(0, 0, W, H, INK); header("Werkzeuge", "Zurück");
	for (i = wpage * 8; i < wpage * 8 + 8 && i < COUNT(KACHEL); i++) {
		int x = i % 2 * 116, y = 44 + i % 8 / 2 * 49, on = tool_on(i); uint16_t c = on ? GREEN : PANEL, f = on ? WHITE : SLATE;
		rrect(x + 2, y + 2, 112, 45, 10, c); sign(KACHEL[i].pic, x + 22, y + 24, f, c); text(x + 40, y + 24, KACHEL[i].name, &F14, f, 0);
	}
}
static void werk_tap(int x, int y)
{
	int i = wpage * 8 + (y - 44) / 49 * 2 + (x >= 117);
	if (y < 44) { if (x > 145) screen = up_from(WERK); return; }
	if (y < 240 && i < COUNT(KACHEL)) tool_save(sv.tools ^ 1u << KACHEL[i].nr);
}

/* ---------- which pages belong together. A new row of pages needs one line in each of these two.
 * It must be the same way back: the page behind the page in front of p is p again ---------- */
static int *seite(void)                                  /* where the screen keeps its page, 0: it has only one */
{
#if MIT_HOEREN                                           /* hoeren.h: the shelf with the books */
	if (screen == SHELF) return &hshelf;
#endif
	return screen == TOOLS ? &tpage : screen == WERK ? &wpage : screen == FACE ? &fview : screen == DAY ? &dfirst : screen == REPORT ? &rpage : screen == PACK ? &ppage : screen == A_TASCHE ? &bpage : screen == A_LISTE ? &lpage : screen == A_WOERTER || screen == A_BILDER ? &apage : 0;
}
static int seite_neben(int p, int d)                     /* the page in front of (d -1) or behind (d 1) page p, -1: there is none */
{
	int n;
	switch (screen) {
#if MIT_HOEREN
	case SHELF: p += d; return p < (hbooks() + 1) / 2 ? p : -1;
#endif
	case TOOLS: p += d; return p < tool_pages() ? p : -1;
	case REPORT: p += d; return p < report_pages() ? p : -1;
	case WERK: p += d; return p < (COUNT(KACHEL) + 7) / 8 ? p : -1;
	case FACE: do p += d; while (p >= 0 && p < FACES + PICS && !face_there(p)); return p < FACES + PICS ? p : -1;
	case PACK: p += d; return p < pack_pages() ? p : -1;
	case A_TASCHE: case A_LISTE: case A_WOERTER: case A_BILDER: p += d; return p < alltag_pages() ? p : -1;
	case DAY:
		if (p == DJETZT) return d > 0 && !dnext ? dgrid = day_anchor() : -1;
		if (d < 0 && gl && !gl_dots && dfrom == DJETZT && p == dgrid) return DJETZT;      /* as long as this page still moves in, the page "now" lies in front of it. At rest the earlier lines do */
#ifdef NTERM                                             /* termine.h counts its lines itself */
		n = zn;
#else
		{ int q[24]; n = plan_today(q); }
#endif
		n = n > 5 ? n - 5 : 0; if (p > 0 && p < n && (p - dgrid) % 5) dgrid = p;       /* the pages count from the line where the day was opened */
		if (d < 0) { d = (p - dgrid) % 5; d = p - (d > 0 ? d : d + 5); return p <= 0 ? -1 : d > 0 ? d : 0; }
		d = (dgrid - p) % 5; d = p + (d > 0 ? d : d + 5); return p >= n ? -1 : d < n ? d : n;
	default: return -1;
	}
}

/* ---------- the movement ----------
 * gl: 0 rest, 1 a finger lies there, 2 the page sticks to the finger, 3 it runs to a page, 4 it swings back to an edge.
 * gl_pos: row of the strip of pages at the upper edge of the glass. 0 is this page, GLASS_H the one behind it, below 0 the one in front of it */
#define DEAD 6                                           /* pixels, less than a millimetre */
#define FLICK 250                                        /* pixels a second: faster than this turns the page, however short the way */
#define RUN 240                                          /* ms */
#define PUSHED 9999
static int gl, gl_pos, gl_base, gl_from, gl_to, gl_speed, gl_time, gl_end, gl_grab, gl_dead, gl_far, gl_x, gl_y, gl_n, gl_screen; static uint32_t gl_at, gl_ms;
#if MIT_SCHIEBEN
static int gl_host;                                      /* 1 as soon as the hardware layer asks for the movement */
#else
#define gl_host 0
#endif
static struct { uint32_t t; int y; } gl_way[8];          /* the last places of the finger */
static uint8_t gl_pic[3]; static int gl_have[3];         /* the pictures in front, here and behind, and which page is drawn there. -1: none */
static const int8_t SWING[] = {100, 90, 68, 42, 18, 0, -12, -16, -17, -14, -9, -5, -1, 1, 2, 3, 3, 2, 1, 1, 0};     /* percent of the way, every 15 ms */
#define SWING_MS ((COUNT(SWING) - 1) * 15)

static uint32_t gl_now(void) { return (int32_t)(gl_ms - ms) > 0 && gl_ms - ms < 1000 ? gl_ms : ms; }
static int gl_may(void)                                  /* here nothing gives way: a push means something else, or every touch must count at once */
{
#ifdef AKKU_SLOW
	if (saving()) return 0;
#endif
	if (asleep() || ndraw || pdraw || call || filming || voice == 1 || (screen == PAINT && !ptools) || (screen == NOTE && !ntools)) return 0;
	if (IS_GERAET(screen) || screen == FOKUS_JA) return 0;
	if (IN_GAME) return 0;   /* here every touch counts at once, and the secret map may not swing on when the finger is gone */
	return (gl_host || seite()) && screen != DICE && screen != CALC && screen != RING && screen != CALL && screen != SOS && screen != NLIGHT;
}
static int gl_edge(int d) { int *v = seite(); return v && seite_neben(*v, d) >= 0 ? d * GLASS_H : 0; }      /* how far it goes without rubber */
static int gl_rubber(int p)                              /* p: where the finger has pulled it. Behind the edge it follows less and less, at most 40 */
{
	int d = p < 0 ? -1 : 1, e = gl_edge(d), o = (p - e) * d;
	if (o <= 0) return p;
	if (e && seite_neben(seite_neben(*seite(), d), d) >= 0) return e;       /* there is one more page, but one push turns only one */
	return e + d * (44 * o / (o + 56));
}
static void gl_paint(int k, int p)                       /* page p into the picture in front (k 0) or behind (k 2) */
{
	int *v = seite(), was = *v, w = whole, unsent = parts;
	sheet = &sheets[gl_pic[k]]; *v = p; draw(); *v = was; sheet = &sheets[gl_pic[1]]; whole = w; if (!unsent) parts = 0; gl_have[k] = p;
}
static int gl_prepare(void)                              /* draws one neighbour that is still missing. 0: all are there. With two sheets only one has room: the one it moves to */
{
	int *v = seite(), n, k, p;
	if (!v || !gl_host) return 0;
	for (n = 0; n < 2; n++) {
		k = n ^ (gl_pos < 0) ? 0 : 2; p = seite_neben(*v, k - 1);
		if (p < 0) { gl_have[k] = -1; continue; }
		if (gl_have[k] != p) { gl_paint(k, p); if (SHEETS < 3) gl_have[2 - k] = -1; return 1; }
		if (SHEETS < 3) return 0;
	}
	return 0;
}
static void gl_drawn(void) { int *v = seite(); gl_have[0] = gl_have[2] = -1; gl_have[1] = v ? *v : 0; }        /* this page is new, so the others may be too */
static void gl_turn(int d)                               /* the page behind (1) or in front (-1) is the page of the screen from now on */
{
	int *v = seite(), k = 1 - d, p; uint8_t free_ = gl_pic[k];
	if (!d || !v) return;
	if ((p = seite_neben(*v, d)) < 0) { dirty = 1; return; }       /* there was one when the finger let go, but the day is another now */
	*v = p; gl_pic[k] = gl_pic[1]; gl_have[k] = gl_have[1]; gl_pic[1] = gl_pic[1 + d]; gl_have[1] = gl_have[1 + d]; gl_pic[1 + d] = SHEETS < 3 ? gl_pic[k] : free_; gl_have[1 + d] = -1;
	sheet = &sheets[gl_pic[1]]; gl_base += d * GLASS_H; gl_pos -= d * GLASS_H; gl_to -= d;
	if (gl_have[1] != *v || !gl_host) dirty = 1;
	if (gl_far && sv.wipes < 4 && ++sv.wipes == 4) dirty = 1;       /* now it is known, the arrow goes */
}
static void gl_stop(void) { if (gl > 1 || gl_pos) { dirty = 1; changed(0, -TOP, W, GLASS_H); } gl = gl_pos = gl_to = gl_end = 0; }
static void gl_run(int to, int v)                        /* to page to, beginning with v pixels a second */
{
	int way = to * GLASS_H - gl_pos, d = way < 0 ? -1 : 1;
	if (!gl_host) { gl_turn(to); gl_stop(); return; }    /* a screen that cannot move them: the page changes at once */
	way *= d; v *= d; gl = 3; gl_end = 0; gl_to = to; gl_from = gl_pos; gl_at = gl_now(); gl_time = RUN; if (v < 0) v = 0;
	if (v * RUN > 3000 * way) { gl_time = 3000 * way / v; if (gl_time < 120) gl_time = 120; if (v * gl_time > 3000 * way) v = 3000 * way / gl_time; }      /* faster would go beyond the page and come back */
	gl_speed = v * gl_time / 1000;
}
static void gl_go(int d) { if (!gl_edge(d)) return; gl_stop(); gl_screen = screen; gl_far = gl_grab = 0; gl_run(d, 0); }      /* a button turns the page */

static void gl_touch(int x, int y)                       /* down, and every place after it */
{
	int dx = x - gl_x, dy = y - gl_y, t; uint32_t n = gl_now();
	if (!gl_n) {
		gl_x = x; gl_y = y; gl_far = dx = dy = 0;
		if (!gl_may()) gl_stop();                        /* a line on the notes begins while the page still swings */
		else if (gl) { t = gl_pos; gl_turn(t > GLASS_H / 2 ? 1 : t < -GLASS_H / 2 ? -1 : 0); gl_end = 0; gl = 1; }      /* caught */
		else { gl = 1; gl_at = n; gl_screen = screen; gl_pos = gl_to = 0; }
		t = gl_edge(gl_pos < 0 ? -1 : 1); dx = gl_pos < 0 ? t - gl_pos : gl_pos - t; if (dx > 43) dx = 43;
		gl_grab = dx > 0 ? t + (gl_pos < 0 ? -1 : 1) * ((55 * dx + 43) / (44 - dx)) : gl_pos; dx = 0;                     /* gl_rubber() backwards */
	}
	if (!gl_n || gl_way[(gl_n - 1) & 7].t != n) gl_n++;
	gl_way[(gl_n - 1) & 7].t = n; gl_way[(gl_n - 1) & 7].y = y;
	t = dx * dx + dy * dy; if (t > gl_far) gl_far = t;
	if (gl == 1) {
		int ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
		if (ay >= DEAD && ay >= ax) { gl = 2; gl_dead = dy < 0 ? -DEAD : DEAD; }
		else if (ax > 30) { if (gl_pos) gl_run(gl_to, 0); else gl = 0; }                                          /* sideways there is nothing */
	}
	if (gl == 2) gl_pos = gl_rubber(gl_grab - dy + gl_dead);
}
static int gl_flick(void)                                /* speed of the strip in the last 80 ms, pixels a second */
{
	int i = gl_n - 1, k = i, t; uint32_t last = gl_way[i & 7].t;
	if (gl_now() - last > 60) return 0;                  /* the finger had stopped */
	while (k > 0 && k > i - 7 && last - gl_way[(k - 1) & 7].t <= 80) k--;
	t = (int)(last - gl_way[k & 7].t); if (t < 12) t = 12;
	t = (gl_way[k & 7].y - gl_way[i & 7].y) * 1000 / t; return t > 6000 ? 6000 : t < -6000 ? -6000 : t;
}
static int gl_up(int x, int y)                           /* PUSHED, or it was a tap: then how far the page lay beside its place */
{
	int v, d, t, n = gl_n, dy = y - gl_y, was;
	gl_n = 0; if (!gl || !n || gl > 2) return gl > 2 ? PUSHED : 0;
	gl_n = n; v = gl_flick(); gl_n = 0;
	if (x < 0 || y < -TOP) { gl_far = 99999; v = dy = 0; }                                                         /* taken away by the system, this counts for nothing */
	t = (x - gl_x) * (x - gl_x) + dy * dy; if (t > gl_far && gl_far < 99999) gl_far = t;
	d = v < 0 ? -1 : 1; was = gl_rubber(gl_grab); if (v < FLICK && v > -FLICK) d = 0;
	if (gl_far <= 900 && !(d && seite() && dy * dy > 256) && was <= 40 && was >= -40) { gl_stop(); return was; }
	if (gl == 1) { gl_run(gl_to, 0); return PUSHED; }                                                             /* touched on its way, and nothing more */
	for (t = -1; t < 2; t += 2) if (gl_edge(t) * t < gl_pos * t) { gl = 4; gl_end = 0; gl_at = gl_now(); gl_to = gl_edge(t) / GLASS_H; gl_from = gl_pos - gl_edge(t); return PUSHED; }
	if (d) t = gl_pos * d < -GLASS_H / 4 ? 0 : d; else t = gl_pos > GLASS_H * 2 / 5 ? 1 : gl_pos < -GLASS_H * 2 / 5 ? -1 : 0;
	gl_run(t && gl_edge(t) ? t : 0, v); return PUSHED;
}
static int gl_tick(void)                                 /* 1: pages are moving. What has changed meanwhile is drawn when they lie still */
{
	int t = (int)(ms - gl_at), s;
	if (!tdown) { gl_n = 0; if (gl == 1 || gl == 2) gl_stop(); }           /* the finger was forgotten, because the glass went dark */
	if (gl && screen != gl_screen) gl_stop();            /* an alarm, a call, the button */
	if (gl == 1 && !gl_pos && !seite() && ms - gl_at > 500) gl = 0;       /* a finger that rests there holds a button */
	if (gl < 2 && !dirty) gl_prepare();
	if (gl < 2) return gl_pos != 0;
	if (gl_end) { t = gl_to; gl_turn(t); gl = gl_pos = gl_end = 0; return 0; }
	if (t < 0) t = 0;
	if (gl == 4) {
		if (t >= SWING_MS) gl_end = 1;
		s = t / 15; t %= 15; gl_pos = gl_to * GLASS_H + (gl_end ? 0 : gl_from * (SWING[s] * (15 - t) + SWING[s + 1] * t) / 1500);
	} else if (gl == 3) {
		if (t >= gl_time) { gl_end = 1; t = gl_time; }
		s = t * 4096 / gl_time; t = gl_to * GLASS_H - gl_from;             /* what is left of the way: a curve that begins with the speed of the finger and ends with none */
		s = (int)((uint64_t)((4096 - s) * (4096 - s)) * (uint32_t)((t < 0 ? -t : t) * (4096 + 2 * s) - gl_speed * s) >> 36); gl_pos = gl_to * GLASS_H + (t < 0 ? s : -s);
	}
	while (gl_prepare()) ;                               /* only if the finger was faster than the drawing */
	return 1;
}
static void gl_marks(void)                               /* at the right edge a dot for every page, and below an arrow until the child has turned four pages */
{
	int *v = seite(), a = 0, b = 0, i, p, y;
	if (!v || (screen == DAY && *v == DJETZT)) return;
	gl_dots = 1; for (p = *v; (p = seite_neben(p, -1)) >= 0; ) a++;
	for (p = *v; (p = seite_neben(p, 1)) >= 0; ) b++;
	gl_dots = 0;
	if (!(a + b)) return;
	if (a + b < 14) {                                    /* with the pictures of the storage there can be 76 faces, too many for dots */
		y = 120 - (a + b) * 11 / 2; rrect(229, y - 7, 10, (a + b) * 11 + 14, 5, INK);
		for (i = 0; i <= a + b; i++) disc(234, y + i * 11, i == a ? 3 : 2, i == a ? WHITE : SLATE);
	}
	if (b && sv.wipes < 4 && screen != FACE && screen != A_LISTE) { rrect(102, 242, 36, 17, 8, INK); line(112, 247, 120, 254, 3, WHITE); line(120, 254, 128, 247, 3, WHITE); }
}
static void gl_reset(void)
{
	int i; gl = gl_pos = gl_base = gl_to = gl_end = gl_n = tpage = wpage = dfirst = 0; gl_ms = 0;
	for (i = 0; i < 3; i++) { gl_pic[i] = (uint8_t)(SHEETS < 2 ? 0 : SHEETS < 3 ? i & 1 : i); gl_have[i] = -1; }
	sheet = &sheets[gl_pic[1]];
}
int os_shift(int *row)
{
#if MIT_SCHIEBEN
	gl_host = 1; if (gl < 2 && !gl_pos) { gl_base = 0; return 0; } *row = gl_base + gl_pos; return 1;
#else
	(void)row; return 0;
#endif
}
const uint16_t *os_line(int k)
{
	static uint16_t black[W]; int p;
	k -= gl_base; p = k < 0 ? 0 : k < GLASS_H ? 1 : 2; k += (1 - p) * GLASS_H;
	return k < 0 || k >= GLASS_H || (p != 1 && gl_have[p] < 0) ? black : sheets[gl_pic[p]] + k * W;
}
uint16_t *os_spare(void) { gl_have[0] = gl_have[2] = -1; return sheets[gl_pic[2]]; }
void os_touch_at(int x, int y, int down, uint32_t t) { gl_ms = t; os_touch(x, y, down); }
