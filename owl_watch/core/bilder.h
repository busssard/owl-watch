/* Owl Watch: watch faces from the pictures that the maker of the watch has put on its storage chip. Included by owl.c.
 *
 * Nothing of these pictures is part of this program: the hardware layer reads the file of the watch itself when a face wants it, two of them stay
 * in memory as they are, packed, and are unpacked straight into the picture. A file that is missing or damaged only means: this face is not there.
 *
 * How the files are packed (found in the drawing code of the old software, linux/bilder has the same in Python): 8 bytes with the size, 12 bytes head, a table
 * of 16 bit colours, then runs: 8 bits (number - 1, bit 7: each point has its own colour), then the numbers of the colours. Number 0 is empty */
#define PICS 64
static uint8_t *pic_room; static uint32_t pic_each, pic_len[2], pic_there[2]; static int pic_n[2] = {-1, -1}, fdir = 1;     /* two places for files, and which picture lies there */

typedef uint16_t __attribute__((may_alias)) pic16;
#ifdef __arm__
#define QUICK __attribute__((optimize("O2")))            /* 68160 points at a time */
#else
#define QUICK
#endif
QUICK static int pic_unpack(const uint8_t *d, uint32_t size, uint16_t *to)       /* 1: the file is whole. to 0: only look. d at an even place */
{
	uint32_t full, bits, mask, acc = 0, have = 0, left = W * GLASS_H, n; const uint8_t *p, *end = d + size; const pic16 *tab = (const pic16 *)(const void *)(d + 20) - 1;
	if (size < 24 || d[0] != 0x34 || d[1] != 1 || (d[2] | (uint32_t)d[3] << 8 | (uint32_t)d[4] << 16) != size - 8) return 0;
	if (d[8] != (W & 255) || d[9] != ((GLASS_H & 15) << 4 | W >> 8) || d[10] != GLASS_H >> 4 || d[11] || d[12] || d[13] || d[14] || d[15] != 0x15 || d[18] || d[19]) return 0;    /* the size of the glass, no empty edges, 16 bit colours */
	full = d[16] | (uint32_t)d[17] << 8;
	if (!full || full > 4096 || 20 + full * 2 >= size) return 0;
	p = d + 20 + full * 2;
	for (bits = 1; full >> bits; bits++) ;
	mask = (1u << bits) - 1;
#define NEED(k) while (have < (k)) { if (p == end) return 0; acc |= (uint32_t)*p++ << have; have += 8; }
	while (left) {
		uint32_t v, c, own;
		NEED(8) own = acc & 128; n = (acc & 127) + 1; acc >>= 8; have -= 8; if (n > left) return 0;
		left -= n;
		if (own) do {
			NEED(bits) v = acc & mask; acc >>= bits; have -= bits; if (v > full) return 0;
			if (to) *to++ = v ? tab[v] : 0;
		} while (--n);
		else {
			NEED(bits) v = acc & mask; acc >>= bits; have -= bits; if (v > full) return 0;
			if (to) { c = v ? tab[v] : 0; do *to++ = (uint16_t)c; while (--n); }
		}
	}
	return end - p <= 3;
}

/* ---------- what the hardware layer calls ---------- */
void os_picture_room(void *two, uint32_t each) { pic_room = two; pic_each = each; pic_n[0] = pic_n[1] = -1; pic_there[0] = pic_there[1] = 0; }
static int pic_is(int n) { return MIT_BILDER && pic_room && n >= 0 && n < PICS && pic_there[n >> 5] >> (n & 31) & 1; }
static int pic_place(int n) { return n < 0 ? -1 : pic_n[0] == n ? 0 : pic_n[1] == n ? 1 : -1; }
void os_picture_there(int n, int yes)                    /* n below 0: all */
{
	int i, was;
	for (i = n < 0 ? 0 : n; i < (n < 0 ? PICS : n + 1) && i < PICS; i++) {
		was = pic_is(i); if (yes) pic_there[i >> 5] |= 1u << (i & 31); else pic_there[i >> 5] &= ~(1u << (i & 31));
		if (was != pic_is(i) && ((screen == HOME && sv.face == FACES + i) || (screen == FACE && fview == FACES + i))) dirty = 1;
	}
}
int os_picture_want(uint8_t **to)                        /* the picture that is missing now, and its place. What lies at this place is forgotten. -1: none */
{
	if (!MIT_BILDER) return -1;
	int home = pic_is(sv.face - FACES) ? sv.face - FACES : -1, look = screen == FACE && pic_is(fview - FACES) ? fview - FACES : -1, n, k;
	if ((screen != HOME && screen != FACE) || asleep()) return -1;
	n = look >= 0 && pic_place(look) < 0 ? look : home >= 0 && pic_place(home) < 0 ? home : -1; if (n < 0) return -1;
	k = pic_place(n == look ? home : look); k = k >= 0 ? 1 - k : pic_n[0] < 0 ? 0 : 1;       /* the other one stays */
	pic_n[k] = -1; *to = pic_room + (uint32_t)k * pic_each; return n;
}
void os_picture(int n, const uint8_t *from, uint32_t size)      /* it lies at the place that os_picture_want() gave. size 0: it cannot be had */
{
	int k = from == pic_room ? 0 : 1;
	if (!MIT_BILDER || !pic_is(n) || !from) return;
	if (!size || size > pic_each || !pic_unpack(from, size, 0)) { os_picture_there(n, 0); return; }
	pic_n[k] = n; pic_len[k] = size;
	if ((screen == HOME && sv.face == FACES + n) || (screen == FACE && fview == FACES + n)) dirty = 1;
}
/* In the order of a list of files: analog1, analog10, analog2 and so on */
static int pic_hands(int n) { return n < 10 || (n >= 20 && n < 31) || (n >= 42 && n < 53); }
const char *os_picture_file(int n)                       /* its name on the storage, without the letter of the drive */
{
	if (!MIT_BILDER) return "";
	static const char *const DIR[] = {"WatchFace", "WatchFace_T47A", "WatchFace_T47A_UI2"};
	static char b[72]; char *p; int hands = pic_hands(n), d = n < 20 ? 0 : n < 42 ? 1 : 2, i = n - (n < 10 ? 0 : n < 20 ? 10 : n < 31 ? 20 : n < 42 ? 31 : n < 53 ? 42 : 53), many = d ? 11 : 10;
	i = !i ? 1 : i <= many - 9 ? 9 + i : i - (many - 10);           /* 1, 10, 11, 2 to 9, or 1, 10, 2 to 9 */
	p = put(put(put(b, "JH_Y36T47\\"), DIR[d]), hands ? "\\analog\\analog" : "\\digit\\digit"); put(num(p, i), ".ABM"); return b;
}

/* ---------- time on a picture ---------- */
static uint16_t blend(uint32_t bg, uint32_t c, int a)    /* a from 0 to 32 */
{
	bg = (bg | bg << 16) & 0x07E0F81F; c = (c | c << 16) & 0x07E0F81F;
	bg = ((((c - bg) * (uint32_t)a) >> 5) + bg) & 0x07E0F81F; return (uint16_t)(bg | bg >> 16);
}
static void haze(int x, int y, int w, int h, int r, uint16_t c)  /* a plate that lets the picture shine through. Always 3 to 1 for dark on white or white on dark */
{
	int i, j, k;
	for (j = 0; j < h; j++) {
		int e = j < r ? r - j : j >= h - r ? j - (h - r) + 1 : 0;
		for (k = 0; e && (r - k) * (r - k) + e * e > r * r + r; k++) ;
		if ((unsigned)(y + j + TOP) < GLASS_H) for (i = x + k < 0 ? 0 : x + k; i < x + w - k && i < W; i++) fb[(y + j) * W + i] = blend(fb[(y + j) * W + i], c, 22);
	}
}
static int big_w(const char *s, int q) { return text_w(s, &F44) * q / 8; }
/* Where a picture without painted numbers has room, looked up by eye. Middle of the time in rows of the glass, its size in eighths of the largest font,
 * middle of the day in rows of the glass, halved */
#define PALE   1                                         /* white digits, else dark ones */
#define PLATE  2                                         /* a plate behind the time */
#define PLATED 4                                         /* and behind the day */
#define OTHER  8                                         /* the day has the other colour than the time */
static const struct { uint8_t x, y, size, dx, dy2, how; } SPOT[32] = {
	{113, 50, 10, 120, 135, 0}, {120, 72, 10, 120, 134, OTHER}, {120, 135, 12, 120, 92, PALE}, {116, 178, 9, 116, 111, 0}, {120, 88, 12, 120, 136, PALE}, {124, 84, 10, 120, 136, PALE}, {120, 118, 12, 120, 80, PALE}, {112, 100, 10, 112, 30, PALE},
	{120, 72, 10, 120, 135, 0}, {120, 229, 12, 120, 136, PALE}, {112, 100, 12, 112, 71, PALE}, {120, 92, 12, 95, 68, 0}, {120, 76, 12, 113, 15, 0}, {120, 76, 12, 113, 15, 0}, {120, 84, 12, 113, 17, 0}, {120, 84, 12, 113, 17, 0},
	{114, 66, 10, 113, 12, 0}, {120, 114, 12, 113, 13, 0}, {132, 108, 12, 170, 133, PALE}, {121, 174, 9, 121, 104, PALE}, {120, 116, 12, 130, 78, PALE}, {113, 44, 10, 120, 125, 0}, {118, 140, 11, 120, 98, PALE}, {92, 24, 8, 120, 131, PLATE},
	{113, 60, 10, 113, 12, 0}, {106, 27, 10, 192, 56, PALE}, {120, 90, 12, 140, 67, 0}, {120, 190, 11, 120, 111, 0}, {120, 76, 12, 113, 15, 0}, {113, 56, 10, 113, 11, 0}, {113, 52, 10, 113, 136, 0}, {120, 226, 12, 120, 133, 0}};

static char *day_line(char *b)                           /* the day, or how long the timer still runs */
{
	char *p;
	if (timer_on) { p = num(put(b, "Timer "), (int)((timer_end - ms + 59999) / 60000)); return put(p, " min"); }
	p = put(b, DAYN[wd]); p = put(p, " "); p = num(p, dd); p = put(p, ". "); return put(p, MON[mo]);
}
static int draw_pic(int n)                               /* 0: it is not here */
{
	if (!MIT_BILDER) return 0;
	int k = pic_is(n) ? pic_place(n) : -1, i, w; char b[24]; uint16_t c, back;
	if (k < 0) return 0;
	pic_unpack(pic_room + (uint32_t)k * pic_each, pic_len[k], glass); whole = 1;      /* it was whole when it came */
	if (pic_hands(n)) {
		if (screen != FACE) {                            /* there the line with the arrows lies in this place */
			day_line(b); w = text_w(b, &F14) + 14; if (w > 100) w = 100;
			haze(5, 225, w, 26, 9, INK); text(5 + w / 2, 238, b, &F14, WHITE, 1);
			hm(b, hh, mi); w = text_w(b, &F18) + 14; haze(235 - w, 225, w, 26, 9, INK); text(235 - w / 2, 238, b, &F18, WHITE, 1);
		}
		hands(120, GLASS_H / 2 - TOP, 112, SAFE_H, SAFE_M, INK, 1); return 1;
	}
	i = n < 20 ? n - 10 : n < 42 ? n - 21 : n - 32;
	c = SPOT[i].how & PALE ? WHITE : INK; back = SPOT[i].how & PALE ? INK : WHITE;
	hm(b, hh, mi); w = big_w(b, SPOT[i].size) + 20; k = 31 * SPOT[i].size / 8 + 18;
	if (SPOT[i].how & PLATE) haze(SPOT[i].x - w / 2, SPOT[i].y - TOP - k / 2, w, k, 14, back);
	text_big(SPOT[i].x, SPOT[i].y - TOP, b, &F44, SPOT[i].size, c);
	if (SPOT[i].how & OTHER) { back = c; c = c == INK ? WHITE : INK; }
	if (screen == FACE && SPOT[i].dy2 > 122) return 1;
	day_line(b); w = text_w(b, &F18) + 16; if (SPOT[i].how & PLATED) haze(SPOT[i].dx - w / 2, SPOT[i].dy2 * 2 - TOP - 13, w, 26, 10, back);
	text(SPOT[i].dx, SPOT[i].dy2 * 2 - TOP, b, &F18, c, 1); return 1;
}
