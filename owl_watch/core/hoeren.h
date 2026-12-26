/* Audiobooks and music, a calm player. Part of owl.c, included there before the settings.
 *
 *   shelf    two books on a page, with picture and title. A thin line shows how far the book is, without numbers
 *   player   play and pause, 30 seconds back and on, chapter back and on, three steps of loudness, sleep timer. A book goes on when the glass gets dark and on
 *            all other pages. A green sign on the clock page leads back here
 *   place    kept for every book by itself: every 10 seconds of listening and whenever it gets quiet. Going on starts 5 seconds earlier.
 *            A book that was heard to its end begins again from the start, and nothing starts by itself after it
 *   pauses   for calls, alarms, voice memos and the camera, and goes on afterwards
 *   ends     softly, with the time of the day, the sleep timer or the evening. No other limits, no lists of what was heard, no praise
 *
 * hear_why() is the only function that says whether listening is allowed now. The list of the books comes from tools/hoerbuch.py. A book is cut into
 * pieces (files), because the player of the original software looks for a place by reading the file from its beginning. */

#define HEAR_PAGE 8                                      /* number of the page in the parent area, see FELD in owl.c */
static void row(int i, const char *k, const char *v);

#if MIT_HOEREN
/* ---------- the list of the books ---------- */
typedef struct { uint32_t title, dir, key, chap, chaps, piece, pieces, pic; } HBook;       /* chap and piece: the first one in the long lists */
typedef struct { uint32_t title, piece; } HChap;         /* piece: counted inside of the book */
#define HPIC 100                                         /* a picture: 16 colours of 16 bits, then two points in a byte */
#define HPIC_BYTES (32 + HPIC * HPIC / 2)
static const uint8_t *hb;
#define HW ((const uint32_t *)(const void *)hb)
#define HBOOKS ((const HBook *)(const void *)(hb + HW[5]))
#define HCHAPS ((const HChap *)(const void *)(hb + HW[7]))
#define HPIECES ((const uint32_t *)(const void *)(hb + HW[9]))
#define HT(x) ((const char *)hb + (x))
static int hbooks(void) { return hb ? (int)HW[4] : 0; }

/* ---------- what is kept, in a small block by itself because it is written often ---------- */
#define HMAGIC 0x31524148u
#define HPLACES 40
static struct {
	uint32_t magic, count;                               /* count goes up with every saving, so the newer one of two copies can be found */
	uint8_t  lim, night, vmax, vol;
	uint16_t day, used;                                  /* seconds heard today */
	uint32_t last;                                       /* key of the book of the player */
	struct { uint32_t key, sec; } at[HPLACES];           /* the newest first */
	uint32_t sum;
} hv;
static const uint8_t HLIM[] = {0, 30, 60, 90}, HVMAX[] = {7, 10, 13};     /* minutes, 0 is no limit. HVMAX: of 16 steps of the original software, how loud that is must be measured on the watch */

/* ---------- running state ---------- */
static int hbook = -1, hpiece, hon, hhold, hheld, hnew, hback, horder, hsave, herr, hshelf, hsleep, hwhy, hline;    /* hsleep: 0 off, 1 end of the chapter, 2 and 3 minutes, 4 the evening ends it */
static uint32_t hpos, hfrom, hseen, hleft, hwait, hrest, hunsaved, hpaused;       /* hpos: place in the piece, all in milliseconds */

static const HBook *hcur(void) { return &HBOOKS[hbook]; }
static uint32_t hlen(const HBook *b, int i) { return HPIECES[b->piece + (uint32_t)i]; }
static uint32_t hstart(const HBook *b, int i) { uint32_t s = 0; while (i > 0) s += hlen(b, --i); return s; }        /* i pieces from the beginning */
static uint32_t hnow(void) { return hstart(hcur(), hpiece) + hpos; }
static void hgo(uint32_t t)                              /* to a place in the book */
{
	const HBook *b = hcur(); int n = (int)b->pieces;
	for (hpiece = 0; hpiece < n - 1 && t >= hlen(b, hpiece); hpiece++) t -= hlen(b, hpiece);
	hpos = t < hlen(b, hpiece) ? t : hlen(b, hpiece) > 1000 ? hlen(b, hpiece) - 1000 : 0;
}
static int hchap(int piece) { const HBook *b = hcur(); int i = (int)b->chaps - 1; while (i > 0 && (int)HCHAPS[b->chap + (uint32_t)i].piece > piece) i--; return i; }
static int hchap_piece(int c) { const HBook *b = hcur(); return c < (int)b->chaps ? (int)HCHAPS[b->chap + (uint32_t)c].piece : (int)b->pieces; }

static uint32_t hplace(uint32_t key) { int i; for (i = 0; i < HPLACES; i++) if (hv.at[i].key == key) return hv.at[i].sec; return 0; }
static void hkeep(void)                                  /* keeps the place of this book, and asks the hardware layer to write it down */
{
	int i; uint32_t key, sec;
	if (hbook < 0) return;
	key = hcur()->key; sec = hnow() / 1000;
	for (i = 0; i < HPLACES - 1 && hv.at[i].key != key && hv.at[i].key; i++) ;
	for (; i > 0; i--) hv.at[i] = hv.at[i - 1];
	hv.at[0].key = key; hv.at[0].sec = sec; hv.last = key; hunsaved = 0; hsave = 1;
}
static void hfind(void)                                  /* the book that was heard last, after a start or with a new list */
{
	int i; hbook = -1; hon = hpiece = hnew = herr = hshelf = 0; hpos = 0;
	for (i = 0; i < hbooks(); i++) if (HBOOKS[i].key == hv.last && hv.last) { hbook = i; hshelf = i / 2; hgo(hplace(hv.last) * 1000); }
}
static void hear_init(void)
{
	uint8_t *p = (uint8_t *)&hv; int i;
	for (i = 0; i < (int)sizeof hv; i++) p[i] = 0;
	hv.magic = HMAGIC; hv.lim = 2; hv.night = 1; hv.vmax = 1; hv.vol = 1;
	hhold = hheld = hback = hsave = hsleep = hwhy = 0; hleft = hrest = hunsaved = 0; hline = -1; hfind();
}

/* ---------- may it play? ---------- */
enum { H_YES, H_DAY, H_NIGHT, H_SCHOOL, H_POWER };
static uint32_t hear_left(void) { uint32_t all = HLIM[hv.lim] * 60u; return !hv.lim ? 86400u : hv.used < all ? all - hv.used : 0; }
static int hear_why(void)                                /* 0: listening is allowed now, otherwise the reason why not */
{
	int r = rests();
	if (r == REST_POWER) return H_POWER;
	if (r == REST_SCHOOL || r == REST_FOKUS) return H_SCHOOL;      /* in the focus no page can say why */
	if (!hear_left()) return H_DAY;
	if (r && (!hv.night || (hh < 12 && !hon))) return H_NIGHT;       /* in the evening yes, after midnight only what still plays */
	return H_YES;
}
static int hear_holds(void) { return hheld || screen == RING || screen == SOS || call || voice || (screen == CAM && has_camera) || geraet_hold(); }

/* ---------- playing ---------- */
static void hset_sleep(int k) { hsleep = k; hleft = k == 4 ? 30000 : k > 1 ? (uint32_t)(k - 1) * 900000u : 0; }
static void hear_order(void)                             /* a new number tells the hardware layer to begin at a new place */
{
	hnew = 0; hfrom = !hback ? hpos : hpos > 5000 ? hpos - 5000 : 0; hback = 0; hseen = hfrom; horder = horder % 1000000 + 1;
}
static void hear_stop(void) { if (!hon) return; hon = 0; hpaused = ms; hkeep(); dirty = 1; }
static void hear_play(void)
{
	if (hbook < 0) return;
	if ((hwhy = hear_why()) != 0) { screen = HSTOP; return; }
	if (ms - hpaused > 1200000u) hsleep = 0;             /* the sleep timer of an earlier evening */
	if (asleep() && !hsleep) hset_sleep(3);              /* in the evening always with a sleep timer */
	hon = 1; hback = 1; hnew = 1; herr = 0; hwait = ms;
}
static void hear_open(int i)                             /* a book from the shelf: goes on where it was */
{
	if (i != hbook) {
		if (hon) { hon = 0; hkeep(); }
		hbook = i; hgo(hplace(HBOOKS[i].key) * 1000); hsleep = hsleep > 1 ? hsleep : 0; hv.last = HBOOKS[i].key; hsave = 1; herr = 0;
	}
	screen = PLAYER; if (!hon) hear_play();
}
static void hear_jump(uint32_t t) { hgo(t); hkeep(); hback = 0; hnew = 1; hwait = ms + 350; }       /* a moment later, so that five taps are only one jump */
static void hear_count(uint32_t d)                       /* so many milliseconds were really heard */
{
	hrest += d; for (; hrest >= 1000; hrest -= 1000) if (hv.used < 65000) hv.used++;
	if (hsleep > 1) hleft = hleft > d ? hleft - d : 0;
	hunsaved += d; if (hunsaved >= 10000) hkeep();
}
static int hear_width(int i, int w)                      /* how far book i is, as a part of w points */
{
	const HBook *b = &HBOOKS[i]; uint32_t all = hstart(b, (int)b->pieces) / 1000, s = i == hbook ? hnow() / 1000 : hplace(b->key);
	return s < 5 || !all ? 0 : s >= all ? w : (int)(s * (uint32_t)w / all) + 1;
}
#define HLINE 119                                        /* row of the line in the player */
static void hear_line(int i, int x, int y, int w)
{
	int k = hear_width(i, w); rect(x, y, w, 5, asleep() ? PANEL : MIST); if (k) rect(x, y, k > w ? w : k, 5, CORAL);
}
static void hear_tick(void)
{
	int h = hear_holds(), w;
	if (hv.day != sv.day) { hv.day = sv.day; hv.used = 0; hrest = 0; }
	if (h != hhold) { hhold = h; if (hon) { if (h) hkeep(); else { hback = 1; hnew = 1; hwait = ms; } } }
	if (!hon) return;
	w = hear_why();
	if (w == H_NIGHT) { if (hsleep != 4) hset_sleep(4); }                                 /* the evening begins without books: the last half minute gets softer */
	else if (w) { hwhy = w; hear_stop(); if (screen == PLAYER || screen == HSLEEP || screen == SHELF) screen = HSTOP; return; }
	else if (asleep() && !hsleep) hset_sleep(3);
	if (hsleep > 1 && !hleft) { hsleep = 0; hear_stop(); return; }
	if (hnew && !h && (int32_t)(ms - hwait) >= 0) hear_order();
}

/* ---------- the hardware layer ---------- */
int os_books(const void *list, uint32_t room)            /* 1 if the list is whole, otherwise the old one stays. 0, 0: no list */
{
	const uint8_t *d = list; const uint32_t *w = list; uint32_t a = 1, b = 0, i, k, n; static const uint8_t len[] = {32, 8, 4};
	if (!d || d == hb) {                                  /* the memory of the old list is needed, or has changed already: forget it first */
		if (hon && !d) hkeep();
		hb = 0; hfind(); if (screen >= SHELF && screen <= HSLEEP) screen = SHELF;
		dirty = 1; if (!d) return 0;
	}
	if (room < 44 || w[0] != 0x484C574Fu || w[1] < 44 || w[1] > room || w[1] & 3 || w[3] != 1) return 0;
	for (i = 12, n = w[1]; i < n; i++) { a = (a + d[i]) % 65521; b = (b + a) % 65521; }
	if ((b << 16 | a) != w[2] || d[n - 1] || w[4] > 24 || w[6] > 2400 || w[8] > 9600) return 0;
	for (i = 0; i < 3; i++) if (w[5 + 2 * i] & 3 || w[5 + 2 * i] > n || w[4 + 2 * i] * len[i] > n - w[5 + 2 * i]) return 0;
	for (i = 0; i < w[4]; i++) {
		const HBook *q = (const HBook *)(const void *)(d + w[5]) + i; const HChap *c = (const HChap *)(const void *)(d + w[7]) + q->chap; uint32_t was = 0;
		if (q->title >= n || q->dir >= n || !q->key || !q->chaps || !q->pieces || q->chap > w[6] || q->chaps > w[6] - q->chap || q->piece > w[8] || q->pieces > w[8] - q->piece || q->pieces > 400) return 0;
		if (q->pic && (q->pic & 3 || q->pic > n || n - q->pic < HPIC_BYTES)) return 0;
		for (k = 0; d[q->dir + k]; k++) if (k >= 8) return 0;
		for (k = 0; k < q->chaps; k++) { if (c[k].title >= n || c[k].piece >= q->pieces || (k ? c[k].piece <= was : c[k].piece != 0)) return 0; was = c[k].piece; }
		for (k = 0; k < q->pieces; k++) { uint32_t t = ((const uint32_t *)(const void *)(d + w[9]))[q->piece + k]; if (!t || t > 7200000u) return 0; }
	}
	if (hon) hkeep();
	hb = d; hfind(); if (screen >= SHELF && screen <= HSLEEP) screen = SHELF;
	dirty = 1; return 1;
}
int os_hear_want(void) { return hon && !hnew && !hear_holds() ? horder : 0; }
const char *os_hear_file(void)
{
	static char f[20]; char *p = f; int n = hpiece + 1;
	if (hbook < 0) return "";
	p = put(p, HT(hcur()->dir)); *p++ = '\\'; *p++ = (char)('0' + n / 100); *p++ = (char)('0' + n / 10 % 10); *p++ = (char)('0' + n % 10); put(p, ".MP3"); return f;
}
uint32_t os_hear_from(void) { return hfrom; }
int os_hear_volume(void)
{
	uint32_t v = (uint32_t)(HVMAX[hv.vmax] * (hv.vol + 2) / 4), l = hear_left() * 1000, f = 30000;      /* half, three quarters or all of what the parents allow */
	if (hbook < 0) return 0;
	if (hsleep > 1 && hleft < l) l = hleft;
	if (hsleep == 1 && hchap_piece(hchap(hpiece) + 1) == hpiece + 1) { uint32_t e = hlen(hcur(), hpiece) - hpos; if (e < 8000 && e * 30 / 8 < l) l = e * 30 / 8; }
	if (l < f) f = l;
	v = v * f / 30000; return v ? (int)v : 1;
}
void os_hear_at(int order, uint32_t t)
{
	uint32_t n;
	if (order != horder || !hon || hnew || hbook < 0) return;
	n = hlen(hcur(), hpiece); if (t > n) t = n;
	if (t > hseen) { n = t - hseen; hseen = hpos = t; hear_count(n < 60000 ? n : 60000); } else if (t + 2000 < hseen) hseen = hpos = t;
	if (screen == PLAYER && !dirty && hear_width(hbook, 228) != hline) { hline = hear_width(hbook, 228); hear_line(hbook, 6, HLINE, 228); changed(6, HLINE, 228, 5); dirty = asleep() ? 1 : 2; }
}
void os_hear_end(int order, int how)
{
	uint32_t n; int stop;
	if (order != horder || !hon || hnew || hbook < 0) return;
	n = hlen(hcur(), hpiece);
	if (!how || (n > 20000 && hseen < n - 20000)) { herr = 1; hear_stop(); return; }      /* an end in the middle is a damaged file: the place stays */
	hear_count(n - hseen); stop = hsleep == 1 && hchap(hpiece + 1) != hchap(hpiece);
	hpos = 0; if (++hpiece >= (int)hcur()->pieces) { hpiece = 0; stop = 1; }             /* to its end: the next time from the beginning */
	if (stop) { hsleep = 0; hear_stop(); } else { hback = 0; hear_order(); }
	if (screen == PLAYER) dirty = 1;
}
void os_hear_hold(int on) { if (on && !hheld && hon) hkeep(); hheld = on != 0; }
int os_hear_save_now(void) { int s = hsave; hsave = 0; return s; }
static uint32_t hsum(void) { const uint32_t *p = (const uint32_t *)(const void *)&hv; uint32_t s = HMAGIC, i; for (i = 0; i < sizeof hv / 4 - 1; i++) s = (s << 5 | s >> 27) + p[i]; return s; }
uint8_t *os_hear_save(void) { hv.count++; hv.sum = hsum(); return (uint8_t *)&hv; }
int os_hear_save_size(void) { return (int)sizeof hv; }
int os_hear_loaded(void)                                 /* the block was put to its place: 1 if it is good, otherwise everything starts new */
{
	int ok = hv.magic == HMAGIC && hv.sum == hsum() && hv.lim < 4 && hv.night < 2 && hv.vmax < 3 && hv.vol < 3;
	if (ok) hfind(); else hear_init();
	dirty = 1; return ok;
}

/* ---------- signs. The headphones are number 12 of sign() ---------- */
static void hear_tri(int cx, int cy, int w, int h, uint16_t col) { int i; P(-w, -h, -w, h, w, 0); }     /* w below 0: to the left */
static uint16_t hear_dim(uint16_t c) { return asleep() ? c >> 1 & 0x7BEF : c; }
static void hear_picture(const HBook *b, int x0, int y0)                  /* the picture, or a big letter */
{
	static const uint32_t C[] = {0xE5533D, 0x2C66D9, 0x1F8A5B, 0x6B4FC4}; int x, y;
	if (b->pic) {
		const uint16_t *pal = (const uint16_t *)(const void *)(hb + b->pic); const uint8_t *q = hb + b->pic + 32; uint16_t c[16];
		for (x = 0; x < 16; x++) c[x] = hear_dim(pal[x]);
		for (y = 0; y < HPIC; y++) { uint16_t *p = fb + (y0 + y) * W + x0; for (x = 0; x < HPIC; x += 2, q++) { *p++ = c[*q & 15]; *p++ = c[*q >> 4]; } }
	} else {
		char l[3]; const char *t = HT(b->title); int k = 0; l[k++] = t[0]; if ((uint8_t)t[0] >= 0xC0) l[k++] = t[1]; l[k] = 0;
		rect(x0, y0, HPIC, HPIC, hear_dim(RGB(C[b->key >> 4 & 3]))); text_big(x0 + HPIC / 2, y0 + HPIC / 2, l, &F26, 14, WHITE);
	}
}
static int hear_fits(const char *s, int w, const Font *f)                 /* does every word fit into w? */
{
	char b[48]; int k = 0;
	for (;; s++) { if (*s && *s != ' ') { if (k < 47) b[k++] = *s; } else { b[k] = 0; if (text_w(b, f) > w) return 0; k = 0; if (!*s) return 1; } }
}
static void hear_row(int i, int y)                                        /* picture, title and how far it is */
{
	const HBook *b = &HBOOKS[i]; const char *t = HT(b->title); const Font *f = &F18; int n = hear_fits(t, 122, f) ? wrap(-999, -999, 122, 0, t, f, 0) : 9;
	if (n > 3) { f = &F14; n = wrap(-999, -999, 122, 0, t, f, 0); }
	hear_picture(b, 8, y); wrap(173, y + 46 - (n - 1) * (f->cap + 9) / 2, 122, f->cap + 9, t, f, asleep() ? MIST : INK);
}

/* ---------- the pages, they use the whole glass: y from -22 to 261 ---------- */
#define HROW (-8)                                        /* the upper edge of the first picture */
static void draw_shelf(void)
{
	int i, n = hbooks(), pages = (n + 1) / 2, night = asleep(); uint16_t bg = night ? NIGHT : PAPER;
	whole = 1; rect(0, -TOP, W, GLASS_H, bg);
	if (!n) { sign(12, 120, 70, INK, bg); wrap(120, 120, 210, 26, "Hier ist noch kein Hörbuch. Die Eltern holen es vom Computer.", &F18, INK); return; }
	if (hshelf >= pages) hshelf = pages - 1;
	for (i = hshelf * 2; i < n && i < hshelf * 2 + 2; i++) {
		int y = HROW + i % 2 * 108; hear_row(i, y); hear_line(i, 114, y + 92, 116);
		if (hon && i == hbook) { disc(92, y + 84, 15, WHITE); disc(92, y + 84, 13, GREEN); hear_tri(93, y + 84, 5, 7, WHITE); }
	}
	rect(8, 95, W - 16, 1, night ? PANEL : MIST); rect(0, 207, W, H + TOP - 207, night ? PANEL : INK);
	if (pages < 2) return;
	{ int cx = 48, cy = 232; uint16_t col = gl_edge(-1) ? WHITE : SLATE; P(-13, 8, 13, 8, 0, -11); } { int cx = 192, cy = 232; uint16_t col = gl_edge(1) ? WHITE : SLATE; P(-13, -8, 13, -8, 0, 11); }
}
static void draw_player(void)
{
	int night = asleep(), i; uint16_t bg = night ? NIGHT : PAPER, fg = night ? MIST : INK, b = night ? PANEL : MIST; const char *t; char s[8];
	whole = 1; rect(0, -TOP, W, GLASS_H, bg); hear_row(hbook, HROW);
	t = herr ? "Das kann die Uhr nicht abspielen." : HT(HCHAPS[hcur()->chap + (uint32_t)hchap(hpiece)].title); text(120, 106, t, text_w(t, &F18) <= 232 ? &F18 : &F14, herr ? CORAL : fg, 1);
	hline = hear_width(hbook, 228); hear_line(hbook, 6, HLINE, 228);
	rrect(4, 132, 70, 50, 14, b); hear_tri(17, 157, -5, 8, fg); hear_tri(28, 157, -5, 8, fg); text(52, 157, "30", &F18, fg, 1);
	rrect(166, 132, 70, 50, 14, b); hear_tri(223, 157, 5, 8, fg); hear_tri(212, 157, 5, 8, fg); text(188, 157, "30", &F18, fg, 1);
	disc(120, 157, 27, GREEN); if (hon) { rect(109, 145, 8, 25, WHITE); rect(123, 145, 8, 25, WHITE); } else hear_tri(123, 157, 11, 15, WHITE);
	for (i = 0; i < 4; i++) rrect(4 + i * 59, 190, 55, 52, 12, i == 3 && hsleep ? YELLOW : b);
	hear_tri(35, 216, -8, 10, fg); rect(20, 206, 4, 21, fg);                                   /* chapter back and on */
	hear_tri(87, 216, 8, 10, fg); rect(98, 206, 4, 21, fg);
	rect(130, 211, 6, 10, fg); { int cx = 139, cy = 216; uint16_t col = fg; P(-5, -4, 3, -11, 3, 11, -5, 4); }      /* loudness: one to three bars */
	for (i = 0; i < 3; i++) { int h = 8 + i * 6; rrect(148 + i * 8, 216 - h / 2, 5, h, 2, i <= hv.vol ? fg : night ? SLATE : WHITE); }
	i = hsleep ? 196 : 208; disc(i, 216, 10, hsleep ? INK : fg); disc(i + 5, 212, 9, hsleep ? YELLOW : b);           /* moon */
	if (hsleep == 1) put(s, "Kap."); else num(s, (int)((hleft + 59999) / 60000));
	if (hsleep) text(221, 216, s, &F14, INK, 1);
}
static void draw_hsleep(void)
{
	static const char *const N[] = {"bis zum Ende vom Kapitel", "15 Minuten", "30 Minuten", "ohne Schlafuhr"}; int i, night = asleep();
	whole = 1; rect(0, -TOP, W, GLASS_H, night ? NIGHT : PAPER);
	for (i = 0; i < 4; i++) {
		int on = i == 3 ? !hsleep : hsleep == i + 1, y = -5 + i * 62;
		if (i == 3 && night) { wrap(120, y + 18, 220, 21, "Abends geht es immer mit der Schlafuhr aus.", &F14, SLATE); break; }
		rrect(6, y, 228, 56, 14, on ? GREEN : night ? PANEL : WHITE); text(120, y + 28, N[i], i ? &F18 : &F14, on || night ? WHITE : INK, 1);
	}
}
static void draw_hstop(void)
{
	static const char *const N[] = {"", "Genug gehört für heute. Morgen geht es weiter.", "Jetzt wird geschlafen. Morgen geht es weiter.", "Jetzt ist Schule. Danach geht es weiter.", "Der Akku ist fast leer. Lade die Uhr auf."};
	int night = asleep(); uint16_t bg = night ? NIGHT : SKY; rect(0, 0, W, H, bg);
	if (hwhy == H_POWER) { rrect(90, 34, 54, 30, 6, INK); rect(144, 42, 5, 14, INK); rrect(94, 38, 46, 22, 4, bg); rect(96, 40, 6, 18, CORAL); }
	else { disc(116, 48, 32, night ? MIST : WHITE); disc(130, 38, 28, bg); }
	wrap(120, 108, 214, 27, N[hwhy], &F18, night ? MIST : INK); rrect(50, 188, 140, 44, 22, night ? PANEL : INK); text(120, 210, "Gut", &F18, WHITE, 1);
}
static void hear_page(void) { if (screen == PLAYER && hbook < 0) screen = SHELF; if (screen == SHELF) draw_shelf(); else if (screen == PLAYER) draw_player(); else if (screen == HSLEEP) draw_hsleep(); else draw_hstop(); }
static void hear_sign(void)                              /* on the clock page, as long as a book plays */
{
	if (!hon) return;
	disc(25, 180, 21, asleep() ? NIGHT : WHITE); disc(25, 180, 19, asleep() ? PANEL : GREEN); sign(12, 25, 180, asleep() ? MIST : WHITE, asleep() ? PANEL : GREEN);
}
static int hear_night(void) { return hbooks() && asleep() && hv.night && hh >= 12; }
static void hear_night_open(void) { screen = hbook < 0 ? SHELF : PLAYER; }
static int hear_page_ok(void) { return !in_school() && screen >= SHELF && screen <= HSTOP && (hv.night || hon || screen == HSTOP); }      /* these pages stay open in the evening */
static int hear_up(int s) { return s == HSLEEP ? PLAYER : s == PLAYER ? SHELF : asleep() ? HOME : TOOLS; }

/* ---------- fingers ---------- */
static int hear_tap(int x, int y)                        /* 1 if the tap was for us */
{
	if (screen == HOME) { if (!hon || x >= 72 || y < 146 || y >= 208) return 0; screen = PLAYER; return 1; }
	if (screen < SHELF || screen > HSTOP) return 0;
	if (screen == HSTOP) { screen = asleep() ? HOME : TOOLS; return 1; }
	if (screen == SHELF) {
		int n = hbooks(), pages = (n + 1) / 2, i = hshelf * 2 + (y >= 96);
		if (y >= 204) { if (pages > 1) gl_go(x < 120 ? -1 : 1); } else if (i < n) hear_open(i);
		return 1;
	}
	if (hbook < 0) { screen = SHELF; return 1; }
	if (screen == HSLEEP) { int i = (y + 8) / 62; if (i > 3) i = 3; if (i < 3) hset_sleep(i + 1); else if (!asleep()) hsleep = 0; screen = PLAYER; return 1; }
	if (y >= 187) {
		int i = (x - 1) / 59, c = hchap(hpiece);
		if (i <= 0) { if (hnow() < hstart(hcur(), hchap_piece(c)) + 8000 && c) c--; hear_jump(hstart(hcur(), hchap_piece(c))); }        /* to the beginning of this chapter, at its beginning to the one before */
		else if (i == 1) { if (c + 1 < (int)hcur()->chaps) hear_jump(hstart(hcur(), hchap_piece(c + 1))); }
		else if (i == 2) { hv.vol = (uint8_t)((hv.vol + 1) % 3); hsave = 1; }
		else screen = HSLEEP;
	} else if (y >= 128) {
		uint32_t t = hnow(), all = hstart(hcur(), (int)hcur()->pieces);
		if (x < 82) hear_jump(t > 30000 ? t - 30000 : 0); else if (x >= 158) hear_jump(t + 35000 < all ? t + 30000 : all > 5000 ? all - 5000 : 0);
		else if (hon) hear_stop(); else hear_play();
	}
	return 1;
}

/* ---------- for the parents ---------- */
static void hear_setup(void)
{
	static const char *const L[] = {"leise", "mittel", "laut"}; char b[16];
	put(num(b, HLIM[hv.lim]), " min"); row(0, "Hören am Tag", hv.lim ? b : "frei"); row(1, "Abends im Bett", hv.night ? "ja" : "nein"); row(2, "Höchstens so laut", L[hv.vmax]);
	put(num(b, hv.used / 60), " min"); text(14, 212, "Heute gehört:", &F14, SLATE, 0); text(226, 212, b, &F14, MIST, 2);
}
static void hear_setup_tap(int i)
{
	if (i == 0) hv.lim = (uint8_t)((hv.lim + 1) % 4);
	if (i == 1) hv.night ^= 1;
	if (i == 2) hv.vmax = (uint8_t)((hv.vmax + 1) % 3);
	if (i < 3) hsave = 1;
}

#else                                                    /* without the player: the core and the hardware layer ask these and nothing happens */
static void hear_init(void) { }
static void hear_tick(void) { }
static void hear_page(void) { }
static void hear_sign(void) { }
static int hear_night(void) { return 0; }
static void hear_night_open(void) { }
static int hear_page_ok(void) { return 0; }
static int hear_up(int s) { (void)s; return HOME; }
static int hear_tap(int x, int y) { (void)x; (void)y; return 0; }
static void hear_setup(void) { }
static void hear_setup_tap(int i) { (void)i; }
int os_books(const void *list, uint32_t room) { (void)list; (void)room; return 0; }
int os_hear_want(void) { return 0; }
const char *os_hear_file(void) { return ""; }
uint32_t os_hear_from(void) { return 0; }
int os_hear_volume(void) { return 1; }
void os_hear_at(int order, uint32_t t) { (void)order; (void)t; }
void os_hear_end(int order, int how) { (void)order; (void)how; }
void os_hear_hold(int on) { (void)on; }
int os_hear_save_now(void) { return 0; }
uint8_t *os_hear_save(void) { static uint8_t none; return &none; }
int os_hear_save_size(void) { return 0; }
int os_hear_loaded(void) { return 0; }
#endif
