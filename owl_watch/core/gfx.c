/* Small integer only drawing library with smooth edges. On the watch this file runs in the memory inside the chip. The picture lies in the
 * slow memory outside, so everything here writes as seldom as possible: whole words, blocks of words, and no pixel that stays as it is. */
#ifdef __arm__
#pragma GCC target ("arm")                               /* the memory inside the chip gives 32 bits at once, so the long instructions cost nothing more */
#define SLOW __attribute__((section(".text.slow")))       /* what is not worth the few bytes in there. Other linker scripts take it with .text* */
#define ONCE __attribute__((noinline))
#else
#define SLOW
#define ONCE
#endif
#include "owl.h"

uint16_t sheets[SHEETS][W * GLASS_H] __attribute__((aligned(4)));
#ifdef __arm__
uint16_t (*sheet)[W * GLASS_H] __attribute__((section(".bss.fast")));      /* asked for every pixel, so inside the chip. os_init() sets it */
#else
uint16_t (*sheet)[W * GLASS_H] = sheets;
#endif
typedef uint32_t __attribute__((may_alias)) word;
#ifdef __arm__
static uint32_t line_[W / 2] __attribute__((section(".bss.fast")));     /* one row of the picture, also inside the chip */
#else
static uint32_t line_[W / 2];
#endif

static ONCE uint32_t isqrt(uint32_t v)
{
	uint32_t r = 0, b = 1u << 30;
	while (b > v) b >>= 2;
	for (; b; b >>= 2) {
		if (v >= r + b) { v -= r + b; r = (r >> 1) + b; }
		else r >>= 1;
	}
	return r;
}

/* a runs from 0 (nothing) to 32 (solid) */
static ONCE void px(int x, int y, uint16_t c, int a)
{
	uint32_t bg, fg; uint16_t *p;
	if ((unsigned)x >= W || (unsigned)(y + TOP) >= GLASS_H || a <= 0) return;
	p = fb + y * W + x;
	if (a >= 32) { *p = c; return; }
	bg = *p; bg = (bg | bg << 16) & 0x07E0F81F;
	fg = (c | (uint32_t)c << 16) & 0x07E0F81F;
	bg = ((((fg - bg) * (uint32_t)a) >> 5) + bg) & 0x07E0F81F;
	*p = (uint16_t)(bg | bg >> 16);
}

static ONCE void fill(uint16_t *p, int n, uint16_t c)         /* n pixels in one colour */
{
	uint32_t v = c | (uint32_t)c << 16; word *q;
	if (n > 0 && (uintptr_t)p & 2) { *p++ = c; n--; }
	q = (word *)(void *)p;
#if defined(__arm__) && !defined(__thumb__)
	if (n >= 16) {
		register uint32_t a __asm__("r3") = v, b __asm__("r4") = v, d __asm__("r5") = v, e __asm__("r6") = v, f __asm__("r7") = v, g __asm__("r8") = v, h __asm__("r9") = v, i __asm__("r10") = v;
		do __asm__ volatile("stmia %0!, {r3-r10}" : "+r"(q) : "r"(a), "r"(b), "r"(d), "r"(e), "r"(f), "r"(g), "r"(h), "r"(i) : "memory"); while ((n -= 16) >= 16);
	}
#else
	for (; n >= 16; n -= 16, q += 8) q[0] = q[1] = q[2] = q[3] = q[4] = q[5] = q[6] = q[7] = v;
#endif
	for (; n >= 2; n -= 2) *q++ = v;
	if (n > 0) *(uint16_t *)(void *)q = c;
}
static ONCE void copy(word *d, const uint32_t *s, int n)
{
#if defined(__arm__) && !defined(__thumb__)
	for (; n >= 8; n -= 8) __asm__ volatile("ldmia %0!, {r3-r10}\n\tstmia %1!, {r3-r10}" : "+r"(s), "+r"(d) : : "r3", "r4", "r5", "r6", "r7", "r8", "r9", "r10", "memory");
#endif
	for (; n > 0; n--) *d++ = *s++;
}

static ONCE void span(int x, int x1, int y, uint16_t c)       /* from x to x1, both included */
{
	if (x < 0) x = 0;
	if (x1 >= W) x1 = W - 1;
	if (x <= x1 && (unsigned)(y + TOP) < GLASS_H) fill(fb + y * W + x, x1 - x + 1, c);
}

void rect(int x, int y, int w, int h, uint16_t c)
{
	int x1 = x + w, y1 = y + h;
	if (x < 0) x = 0;
	if (y < -TOP) y = -TOP;
	if (x1 > W) x1 = W;
	if (y1 > H + TOP) y1 = H + TOP;
	if (y >= y1) return;
	if (x == 0 && x1 == W) { fill(fb + y * W, (y1 - y) * W, c); return; }
	for (; y < y1; y++) fill(fb + y * W + x, x1 - x, c);
}

/* the pages are made for 240 x 240. Their first and last row fill the rest of the glass */
SLOW void bands(void)
{
	int i, k;
	for (k = 0; k < 2; k++) {
		const word *s = (const word *)(const void *)(fb + k * (H - 1) * W);
		for (i = 0; i < W / 2; i++) line_[i] = s[i];
		for (i = 0; i < TOP; i++) copy((word *)(void *)(k ? fb + (H + i) * W : glass + i * W), line_, W / 2);
	}
}

/* Drawings are kept as points of 2 x 2 pixels, w in a row, 2 or 4 bits each. The first row is at the upper edge of the glass */
void points(const uint8_t *q, int w, int bits, const uint32_t *pal, int x0, int y0, int x1, int y1)
{
	uint32_t c[8]; int i, x, y, per = bits == 2 ? 2 : 1, mask = bits == 2 ? 3 : 7;
	for (i = 0; i <= mask; i++) c[i] = RGB(pal[i]) * 0x10001u;
	for (y = y0; y < y1; y++) {
		const uint8_t *s = q + ((y * w + x0) >> per); int k = y * w + x0; uint32_t v = *s++; word *p = (word *)(void *)(glass + y * 2 * W + x0 * 2);
		for (x = x0; x < x1; x++) {
			line_[x] = c[per == 2 ? v >> (k & 3) * 2 & 3 : v >> (k & 1) * 4 & 7]; k++;
			if (!(k & ((1 << per) - 1)) && x + 1 < x1) v = *s++;
		}
		copy(p, line_ + x0, x1 - x0); copy(p + W / 2, line_ + x0, x1 - x0);
	}
}

/* coverage of a round edge: d and r in sixteenths */
static int cover(int d, int r) { int a = (r + 8 - d) * 2; return a < 0 ? 0 : a > 32 ? 32 : a; }

/* one row of a round shape, at y and mirrored at y2: dy below the centre, which reaches from xl to xr. least: 0 the centre is a point, 1 it has a width */
static void round_row(int xl, int xr, int y, int y2, int dy, int r, int least, uint16_t c)
{
	int i = r + 1, k = i * i + dy * dy, out = r * r + r, in = r ? r * r - r : -1;
	for (; i >= least && k > out; i--) k -= 2 * i - 1;
	for (; i >= least && k > in; i--) {
		int a = cover((int)isqrt((uint32_t)k << 8), r * 16);
		px(xl - i, y, c, a); if (xr + i != xl - i) px(xr + i, y, c, a);
		if (y2 != y) { px(xl - i, y2, c, a); if (xr + i != xl - i) px(xr + i, y2, c, a); }
		k -= 2 * i - 1;
	}
	if (i < 0) return;
	span(xl - i, xr + i, y, c); if (y2 != y) span(xl - i, xr + i, y2, c);
}
SLOW void disc(int cx, int cy, int r, uint16_t c) { int d; for (d = 0; d <= r + 1; d++) round_row(cx, cx, cy - d, cy + d, d, r, 0, c); }
SLOW void rrect(int x, int y, int w, int h, int r, uint16_t c)
{
	int j;
	for (j = 0; j < r; j++) round_row(x + r, x + w - r - 1, y + j, y + h - 1 - j, r - j, r, 1, c);
	rect(x, y + r, w, h - 2 * r, c);
}

void line16(int x0, int y0, int x1, int y1, int t, uint16_t c)
{
	int vx = x1 - x0, vy = y1 - y0, l2 = vx * vx + vy * vy, len = (int)isqrt((uint32_t)l2), r = t / 2, x, y;
	int ax = ((x0 < x1 ? x0 : x1) - r) / 16 - 1, bx = ((x0 > x1 ? x0 : x1) + r) / 16 + 1;
	int ay = ((y0 < y1 ? y0 : y1) - r) / 16 - 1, by = ((y0 > y1 ? y0 : y1) + r) / 16 + 1;
	int out = r + 8, in = r > 7 ? r - 7 : 0, out2 = out * out, in2 = in * in, outl = out * len, inl = in * len, far2 = (out + 16) * (out + 16), farl = (out + 16) * len;     /* out: nothing from here on, in: solid */
	for (y = ay; y <= by; y++) {
		int wy = y * 16 - y0, wx = ax * 16 - x0, dot = wx * vx + wy * vy, crs = wx * vy - wy * vx, from = 9999, seen = 0;
		for (x = ax; x <= bx; x++, wx += 16, dot += 16 * vx, crs += 16 * vy) {
			int d;
			if (dot > 0 && len && dot < l2) {
				d = crs < 0 ? -crs : crs;
				if (d >= outl) { if (seen && d >= farl) break; if (from != 9999) { span(from, x - 1, y, c); from = 9999; } continue; }
				if (d < inl) { if (from == 9999) from = x; seen = 1; continue; }
				d /= len;
			} else {
				int ex = dot <= 0 || !len ? wx : x * 16 - x1, ey = dot <= 0 || !len ? wy : y * 16 - y1;
				d = ex * ex + ey * ey;
				if (d >= out2) { if (seen && d >= far2) break; if (from != 9999) { span(from, x - 1, y, c); from = 9999; } continue; }
				if (d < in2) { if (from == 9999) from = x; seen = 1; continue; }
				d = (int)isqrt((uint32_t)d);
			}
			if (from != 9999) { span(from, x - 1, y, c); from = 9999; }
			seen = 1; px(x, y, c, cover(d, r));
		}
		if (from != 9999) span(from, x - 1, y, c);
	}
}

SLOW void line(int x0, int y0, int x1, int y1, int t, uint16_t c) { line16(x0 * 16, y0 * 16, x1 * 16, y1 * 16, t * 16, c); }

/* even odd fill, four sub rows per pixel row, points in whole pixels. The edges that cross this row are kept in e. Each moves on by the same step
 * from sub row to sub row, with the rest kept, so an edge needs two divisions only */
void poly(const int16_t *p, int n, uint16_t c)
{
	struct { int16_t end, x, q, rem, dq, dr, d, dir; } e[16], *f; uint8_t *cov = (uint8_t *)line_;
	int y0 = p[1], y1 = p[1], i, j, k, y, s, m = 0;
	for (i = 1; i < n; i++) { if (p[2 * i + 1] < y0) y0 = p[2 * i + 1]; if (p[2 * i + 1] > y1) y1 = p[2 * i + 1]; }
	if (y0 < -TOP) y0 = -TOP;
	if (y1 > H + TOP) y1 = H + TOP;
	for (y = y0; y < y1; y++) {
		int16_t hits[4][16]; int num[4], lo = W * 8, hi = -1, in0 = 0, in1 = W, plain = 1;      /* eighths. in0 to in1: covered by all four sub rows */
		for (i = 0; i < m; ) if (e[i].end <= y) e[i] = e[--m]; else i++;
		for (i = 0, j = n - 1; i < n; j = i++) {
			int ay = p[2 * i + 1], by = p[2 * j + 1], up = by < ay, from = up ? by : ay, to = up ? ay : by, dx, d, sign, q, dq, rem, dr;
			if ((from != y && !(from < y && y == y0)) || to <= y || m == 16) continue;
			dx = (p[2 * j] - p[2 * i]) * 8; sign = dx < 0 ? -1 : 1; dx *= sign; d = (to - from) * 8;
			k = dx * (up ? (ay - y) * 8 - 1 : (y - ay) * 8 + 1);          /* the first sub row */
			q = (int)((uint32_t)k / (uint32_t)d); dq = (int)((uint32_t)dx * 2 / (uint32_t)d); rem = k - q * d; dr = dx * 2 - dq * d;
			f = &e[m++]; f->end = (int16_t)to; f->x = (int16_t)(p[2 * i] * 8); f->d = (int16_t)d; f->q = (int16_t)(q * sign); f->rem = (int16_t)rem; f->dir = (int16_t)sign;
			f->dq = (int16_t)(up ? -dq * sign : dq * sign); f->dr = (int16_t)(up ? -dr : dr);
		}
		for (s = 0; s < 4; s++) {
			int16_t *t = hits[s]; int z = 0;
			for (f = e; f < e + m; f++) {
				int q = f->q, x = f->x + q, rem = f->rem + f->dr;
				q += f->dq; if (rem < 0) { rem += f->d; q -= f->dir; } else if (rem >= f->d) { rem -= f->d; q += f->dir; }
				f->q = (int16_t)q; f->rem = (int16_t)rem;
				for (k = z++; k && t[k - 1] > x; k--) t[k] = t[k - 1];
				t[k] = (int16_t)x;
			}
			num[s] = z & ~1; if (z != 2) plain = 0;
			if (z < 2) continue;
			if (t[0] < lo) lo = t[0];
			if (t[(z & ~1) - 1] > hi) hi = t[(z & ~1) - 1];
			if ((t[0] + 7) >> 3 > in0) in0 = (t[0] + 7) >> 3;
			if (t[1] >> 3 < in1) in1 = t[1] >> 3;
		}
		if (hi <= 0 || lo >= W * 8) continue;
		lo = lo < 0 ? 0 : lo >> 3; hi = hi >> 3 > W - 1 ? W - 1 : hi >> 3;
		if (!plain || in1 <= in0) in0 = in1 = hi + 1;
		for (j = lo; j <= hi; j++) cov[j] = 0;
		for (s = 0; s < 4; s++) for (i = 0; i < num[s]; i += 2) {
			int a = hits[s][i], b = hits[s][i + 1];
			for (j = a < 0 ? 0 : a >> 3; j <= hi && j * 8 < b; j++) {
				int l, r;
				if (j == in0) j = in1;
				if (j > hi || j * 8 >= b) break;
				l = a > j * 8 ? a : j * 8; r = b < j * 8 + 8 ? b : j * 8 + 8; cov[j] = (uint8_t)(cov[j] + r - l);
			}
		}
		for (j = lo; j < in0 && j <= hi; j++) if (cov[j]) px(j, y, c, cov[j]);
		if (in1 > in0) { span(in0, in1 - 1, y, c); for (j = in1; j <= hi; j++) if (cov[j]) px(j, y, c, cov[j]); }
	}
}

SLOW void ellipse(int cx, int cy, int rx, int ry, uint16_t c)
{
	int16_t p[72]; int i;
	for (i = 0; i < 36; i++) {
		int a = rx * icos(i * 10), b = ry * isin(i * 10);
		p[2 * i] = (int16_t)(cx + (a + (a < 0 ? -8192 : 8192)) / 16384);
		p[2 * i + 1] = (int16_t)(cy + (b + (b < 0 ? -8192 : 8192)) / 16384);
	}
	poly(p, 36, c);
}

SLOW int isin(int d)
{
	d %= 360; if (d < 0) d += 360;
	if (d > 180) return -isin(d - 180);
	return SIN90[d > 90 ? 180 - d : d];
}
SLOW int icos(int d) { return isin(d + 90); }

/* reads one UTF 8 character and returns its place in the glyph table */
SLOW static int next_glyph(const char **p)
{
	const uint8_t *s = (const uint8_t *)*p; int c = *s++;
	if (c >= 0xE0 && s[0] && s[1]) { c = (c & 15) << 12 | (s[0] & 63) << 6 | (s[1] & 63); s += 2; }
	else if (c >= 0xC0 && s[0]) { c = (c & 31) << 6 | (s[0] & 63); s++; }
	*p = (const char *)s;
	if (c == 0x2212) return 95;
	if (c == 0x201E) return 96;
	if (c == 0x201C) return 97;
	if (c >= 0xA0 && c <= 0xFF) return 98 + c - 0xA0;
	return c >= 32 && c < 127 ? c - 32 : 0;
}

#define NIBBLE(d, k) ((k) & 1 ? (d)[(k) >> 1] & 15 : (d)[(k) >> 1] >> 4)
int glyph_lost;                      /* how often a sign was asked for that this font does not have, see BIG in tools/make_font.py. Only counted in the tests */
#ifdef OWL_FREESTANDING
#define LOST(g)
#else
#define LOST(g) if (!(g)->adv) glyph_lost++
#endif
SLOW static int width_to(const char *s, const char *end, const Font *f) { int w = 0; while (*s && s != end) w += f->g[next_glyph(&s)].adv; return w; }
SLOW int text_w(const char *s, const Font *f) { return width_to(s, 0, f); }

static int draw_to(int x, int cy, const char *s, const char *end, const Font *f, uint16_t c)
{
	int base = cy + f->cap / 2, x0 = x;
	while (*s && s != end) {
		const Glyph *g = &f->g[next_glyph(&s)];
		const uint8_t *d = f->data + g->off;
		int w = g->w, h = g->h, gx = x + g->x, gy = base + g->y, k = 0, i = 0, j = 0;
		while (i < w) {                             /* a point, or a run of empty or full ones, from the top to the bottom */
			int a = NIBBLE(d, k), n = 1; k++;
			if (!a || a == 15) { n += NIBBLE(d, k); k++; }
			if (!a) { for (j += n; j >= h; j -= h) i++; continue; }
			for (; n--; ) { px(gx + i, gy + j, c, a == 15 ? 32 : a * 2 + 1); if (++j == h) { j = 0; i++; } }
		}
		x += g->adv; LOST(g);
	}
	return x - x0;
}

SLOW int text(int x, int cy, const char *s, const Font *f, uint16_t c, int align)
{
	int w = align ? text_w(s, f) : 0;
	return draw_to(align == 1 ? x - w / 2 : align == 2 ? x - w : x, cy, s, 0, f, c);
}

/* one line, centred, q eighths as large as the font, smooth. For the few large digits of the clock */
SLOW void text_big(int x, int cy, const char *s, const Font *f, int q, uint16_t c)
{
	static uint8_t p[1000]; int base = cy + f->cap * q / 16, step = 32768 / q, i, j, k;      /* step: points of the font for one of ours, 4096 is one */
	for (x -= text_w(s, f) * q / 16; *s; ) {
		const Glyph *g = &f->g[next_glyph(&s)]; const uint8_t *d = f->data + g->off; int gw = g->w, gh = g->h, x0 = x + g->x * q / 8, y0 = base + g->y * q / 8, w = (gw * q + 7) / 8, h = (gh * q + 7) / 8;
		if (gw * gh > (int)sizeof p) return;             /* no digit and no letter of F26 is so large */
		for (i = k = 0; i < gw * gh; ) { int a = NIBBLE(d, k), n = 1; k++; if (a == 0 || a == 15) { n += NIBBLE(d, k); k++; } while (n--) p[i++] = (uint8_t)a; }
#define COV(a, b) ((unsigned)(a) < (unsigned)gw && (unsigned)(b) < (unsigned)gh ? p[(a) * gh + (b)] : 0)
		for (j = 0; j < h; j++) {
			int v = (step / 2 + j * step - 2048) >> 8, b = v >> 4, u8 = step / 2 - 2048, was = -99, l = 0, r = 0;
			v &= 15;
			for (i = 0; i < w; i++, u8 += step) {
				int u = u8 >> 8, a = u >> 4; u &= 15;
				if (a != was) { l = a == was + 1 ? r : COV(a, b) * (16 - v) + COV(a, b + 1) * v; r = COV(a + 1, b) * (16 - v) + COV(a + 1, b + 1) * v; was = a; }      /* two points of the font, mixed from two rows */
				a = (l * (16 - u) + r * u) * 547 >> 16; if (a) px(x0 + i, y0 + j, c, a);        /* 0 to 32 */
			}
		}
		x += g->adv * q / 8; LOST(g);
	}
}

/* centred text that breaks at spaces */
SLOW int wrap(int x, int y, int w, int lh, const char *s, const Font *f, uint16_t c)
{
	int n = 0;
	while (*s) {
		const char *e = s, *best = 0;
		for (;;) {
			while (*e && *e != ' ') e++;
			if (best && width_to(s, e, f) > w) break;
			best = e;
			if (!*e) break;
			e++;
		}
		draw_to(x - width_to(s, best, f) / 2, y + n * lh, s, best, f, c);
		n++; s = *best ? best + 1 : best;
	}
	return n;
}

#ifdef OWL_FREESTANDING
SLOW void *memset(void *d, int v, __SIZE_TYPE__ n) { volatile uint8_t *p = d; while (n--) *p++ = (uint8_t)v; return d; }
SLOW void *memcpy(void *d, const void *s, __SIZE_TYPE__ n) { volatile uint8_t *p = d; const uint8_t *q = s; while (n--) *p++ = *q++; return d; }
#endif
