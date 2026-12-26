/* Farbcode: find the hidden row of colours and the safe opens. One game is one learning round, however many tries it takes.
 * Everything here works on one small struct and draws or changes only that. Rounds, rest and report are in owl.c.
 * Needs owl.h, the colours, rnd() and changed() of owl.c. The pages fill the whole glass, y from -22 to 261.
 *
 *   try 1 to 10 on the normal ground, 11 to 15 on yellow, 16 to 20 on red. Then the police comes: seven seconds that a tap ends.
 *   The story is only a story: nothing is counted against the child, and the blue light swells and fades once a second, in a small place. */
#define C_LESS 4                                         /* places in a row: 4, 5 or 6 */
#define C_PINS 6
#define C_MIN 6                                          /* colours to choose from: 6 to 10 */
#define C_MAX 10
#define C_TRY 20
#define C_ROW 121                                        /* the row that is being laid, above it the list of the tries */
#define C_PAL 167                                        /* two rows of colours. When the row is full, the button to check it lies here */
#define C_PALH 42
#define C_FADE 800                                       /* ms, the ground changes its colour */
#define C_FILM 7000                                      /* ms, the police */
#define C_STEP 50                                        /* ms from one of its pictures to the next */
typedef struct {
	uint8_t pins, colours, doubles, seen;                /* the three settings, and if the explanation has been read */
	uint8_t run, n, at, first;                           /* run: 0 start page, 1 a game, 2 it is over. n tries so far. at: the place for the next colour, pins if all are filled. first: the try at the top of the list */
	uint8_t key[C_PINS], row[C_PINS], tries[C_TRY][C_PINS];        /* colours count from 1, 0 is empty. Places that are not used stay 0 */
	uint8_t max;                                         /* after so many tries the police comes. Chosen when the game starts */
} Code;
static int code_most = C_TRY;                            /* the setting of the parents for the next game, at most C_TRY */
static uint32_t rnd(uint32_t n);
static void changed(int x, int y, int w, int h);
static int whole;                                        /* the same variable as in owl.c: these pages draw the upper and lower edge themselves */
static int code_moves;                                   /* what moves: 0 nothing, 1 the ground changes its colour, 2 the police. Never kept: who leaves the page finds the end of it */

#if MIT_FARBCODE
static int code_step; static uint32_t code_since;

/* ---------- the rules ---------- */
static int code_hits(const uint8_t *key, const uint8_t *row, int pins)     /* right place + 16 * right colour in another place. Every pin counts once */
{
	int i, k, right = 0, both = 0;
	for (i = 0; i < pins; i++) right += key[i] == row[i];
	for (k = 1; k <= C_MAX; k++) { int a = 0, b = 0; for (i = 0; i < pins; i++) { a += key[i] == k; b += row[i] == k; } both += a < b ? a : b; }
	return right + 16 * (both - right);
}
static int code_used(const Code *c, const uint8_t *row, int k) { int i, n = 0; for (i = 0; i < c->pins; i++) n += row[i] == k; return n; }
static int code_row_ok(const Code *c, const uint8_t *row, int holes)
{
	int i; for (i = 0; i < C_PINS; i++) if (row[i] > (i < c->pins ? c->colours : 0) || (i < c->pins && !row[i] && !holes) || (row[i] && !c->doubles && code_used(c, row, row[i]) > 1)) return 0;
	return 1;
}
static int code_won(const Code *c) { return c->n && code_hits(c->key, c->tries[c->n - 1], c->pins) == c->pins; }
static int code_stage(int n) { return n < 10 ? 0 : n < 15 ? 1 : 2; }     /* the ground for the try that comes after n others */
/* Which part of the list is on the page. Everything about paging is in here: gives the first try, d 0: on the newest page, -1: one page earlier than now, 1: one later */
static int code_page(const Code *c, int d)
{
	int see = c->pins == C_LESS ? 6 : 7, last = c->pins == C_LESS ? c->n > 12 ? ((c->n - 1) / 6 - 1) * 6 : 0 : c->n > 7 ? c->n - 7 : 0, f = d ? c->first + d * see : last;      /* four pins: two columns of six */
	return f < 0 ? 0 : f > last ? last : f;
}
static int code_ok(const Code *c)                        /* can this have come from a real game? */
{
	int i;
	if (c->pins < C_LESS || c->pins > C_PINS || c->colours < C_MIN || c->colours > C_MAX || c->doubles > 1 || c->seen > 1 || c->run > 2) return 0;
	if (!c->run) return 1;                               /* the rest is written new by the next game */
	if (!c->max || c->max > C_TRY || c->n > c->max || c->at > c->pins || c->first > code_page(c, 0) || (c->pins == C_LESS && c->first % 6) || !code_row_ok(c, c->key, 0) || !code_row_ok(c, c->row, 1)) return 0;
	for (i = 0; i < c->n; i++) if (!code_row_ok(c, c->tries[i], 0) || (i < c->n - 1 && code_hits(c->key, c->tries[i], c->pins) == c->pins)) return 0;
	if (c->at < c->pins ? c->row[c->at] : code_used(c, c->row, 0)) return 0;
	return (c->run == 2) == (code_won(c) || c->n == c->max);
}
static void code_reset(Code *c) { uint8_t *p = (uint8_t *)c; int i; for (i = 0; i < (int)sizeof *c; i++) p[i] = 0; c->pins = C_LESS; c->colours = C_MIN; code_moves = 0; }
static void code_new(Code *c)                            /* every row that the settings allow is equally likely */
{
	int i;
	for (i = 0; i < C_PINS; i++) c->key[i] = c->row[i] = 0;
	for (i = 0; i < C_TRY * C_PINS; i++) c->tries[i / C_PINS][i % C_PINS] = 0;
	for (i = 0; i < c->pins; i++) { int k; do k = 1 + (int)rnd(c->colours); while (!c->doubles && code_used(c, c->key, k)); c->key[i] = (uint8_t)k; }
	c->n = c->at = c->first = 0; c->max = (uint8_t)code_most; c->run = 1; code_moves = 0;
}
static int code_cols(const Code *c) { return (c->colours + 1) / 2; }

/* t: the time in ms. Returns 1 when a game starts, 2 when it ends, 3 when the child has seen the end */
static int code_tap(Code *c, int x, int y, uint32_t t)
{
	int i, k;
	if (!c->seen) { if (y >= 180) c->seen = 1; return 0; }
	if (c->run == 2) { if (code_moves == 2) { code_moves = 0; return 0; } if (y < 180) return 0; c->run = 0; return 3; }
	if (!c->run) {
		if (y < 40) { if (x >= 180) c->seen = 0; }
		else if (y < 88) { if (x >= 96) c->pins = (uint8_t)(x < 143 ? 4 : x < 189 ? 5 : 6); }
		else if (y < 136) { if (x >= 188) { if (c->colours < C_MAX) c->colours++; } else if (x >= 92 && x < 146 && c->colours > C_MIN) c->colours--; }
		else if (y >= 160 && y < 208) { if (x >= 92) c->doubles = x >= 166; }
		else if (y >= 210) { code_new(c); return 1; }
		return 0;
	}
	if (y < C_ROW) {                                     /* the list: the arrows, and everywhere else the signs are explained again */
		if (x < 196 || (!code_page(c, 0))) c->seen = 0; else c->first = (uint8_t)code_page(c, y < 60 ? -1 : 1);
		return 0;
	}
	if (y < C_PAL) { i = x * c->pins / W; c->row[i] = 0; c->at = (uint8_t)i; return 0; }
	if (c->at == c->pins) {
		for (i = 0; i < C_PINS; i++) { c->tries[c->n][i] = c->row[i]; c->row[i] = 0; }
		c->n++; c->at = 0; c->first = (uint8_t)code_page(c, 0);
		if (code_won(c)) { c->run = 2; code_moves = 0; return 2; }
		if (c->n == c->max) { c->run = 2; code_moves = 2; code_since = t; return 2; }
		if (code_stage(c->n) != code_stage(c->n - 1)) { code_moves = 1; code_since = t; code_step = 0; }
		return 0;
	}
	k = 1 + x * code_cols(c) / W + (y >= C_PAL + C_PALH ? code_cols(c) : 0);
	if (k > c->colours || (!c->doubles && code_used(c, c->row, k))) return 0;
	c->row[c->at] = (uint8_t)k;
	for (i = 1; i <= c->pins && c->row[(c->at + i) % c->pins]; i++) ;
	c->at = (uint8_t)(i > c->pins ? c->pins : (c->at + i) % c->pins);
	return 0;
}

/* ---------- the colours ---------- */
/* Red, yellow, blue, green, black, light blue, pink, violet, brown, grey. Chosen by calculation (CIEDE2000 on the 16 bit colours of the
 * display): every pair differs by at least 25, and by at least 15 for people with red, green or blue weakness. The sign helps too */
static const uint32_t CODEC[C_MAX] = {0xE5533D, 0xEFDD5D, 0x2C66D9, 0x165842, 0x0E0F19, 0x8CC8F2, 0xFE9DB5, 0x5C1B8E, 0x531C09, 0x7A7B7D};
static const uint32_t CODEG[] = {0xFFF6E3, 0xFFCB52, 0xA8231C}, CODED[] = {0xD9DCEB, 0xEBB03A, 0x7E1914};     /* the three grounds: behind the list, and below it. sim/test.c measures them */
static uint32_t code_bg, code_desk; static uint16_t code_ink;      /* now. code_ink: edges and signs on the ground, dark on light and light on dark */
static uint32_t code_mix(uint32_t a, uint32_t b, int k)  /* k of 16 parts are b */
{
	uint32_t m = 0; int s; for (s = 0; s < 24; s += 8) m |= ((a >> s & 255) * (uint32_t)(16 - k) + (b >> s & 255) * (uint32_t)k) / 16 << s;
	return m;
}
static void code_ground(int from, int to, int k)
{
	code_bg = code_mix(CODEG[from], CODEG[to], k); code_desk = code_mix(CODED[from], CODED[to], k);
	code_ink = (code_bg >> 16 & 255) * 3 + (code_bg >> 8 & 255) * 6 + (code_bg & 255) > 1200 ? INK : WHITE;
}

/* ---------- the pictures ---------- */
static void code_sign(int k, int x, int y, int r, uint16_t c, uint16_t bg)
{
	int q = r * 3 / 4, t = r < 8 ? 3 : r / 3;
	switch (k) {
	case 1: disc(x, y, q, c); break;
	case 2: line(x - q, y - q, x + q, y + q, t, c); line(x - q, y + q, x + q, y - q, t, c); break;
	case 3: line(x - q, y, x + q, y, t, c); break;
	case 4: { int16_t p[6]; p[0] = (int16_t)x; p[1] = (int16_t)(y - r); p[2] = (int16_t)(x + r); p[3] = (int16_t)(y + q); p[4] = (int16_t)(x - r); p[5] = p[3]; poly(p, 3, c); break; }
	case 5: disc(x - 1, y, r, c); disc(x + r / 2, y - r / 4, q, bg); break;
	case 6: disc(x - r * 5 / 8, y, r * 2 / 5, c); disc(x + r * 5 / 8, y, r * 2 / 5, c); break;
	case 7: rect(x - q, y - q, 2 * q + 1, 2 * q + 1, c); rect(x - q + t - 1, y - q + t - 1, 2 * (q - t) + 3, 2 * (q - t) + 3, bg); break;
	case 8: line(x - q, y - q, x, y + q, t, c); line(x, y + q, x + q, y - q, t, c); break;
	case 9: line(x, y - q, x, y + q, t, c); break;
	default: line(x - q, y - r / 2, x + q, y - r / 2, t, c); line(x - q, y + r / 2, x + q, y + r / 2, t, c);
	}
}
static void code_pin(int k, int x, int y, int w, int h, int pale)     /* pale: this colour is not there now */
{
	uint32_t c = CODEC[k - 1]; int r = (w < h ? w : h) / 2 - 3, e = w < 30 ? 4 : 9; uint16_t f = k == 2 || k == 6 || k == 7 ? INK : WHITE, b;
	if (pale) { c = code_mix(c, code_desk, 13); f = RGB(code_desk); }
	b = RGB(c); if (r > 11) r = r > 20 ? 14 : 11;
	rrect(x, y, w, h, e, pale ? RGB(code_desk) : code_ink); rrect(x + 1, y + 1, w - 2, h - 2, e - 1, b); code_sign(k, x + w / 2, y + h / 2, r, f, b);
}
static void code_count(int x, int y, int n, int ring)    /* filled: so many are in the right place. Ring: so many belong to another place */
{
	uint16_t weak = RGB(code_mix(code_bg, code_ink == INK ? 0x6A6E8C : 0xFFFFFF, 5)), bg = RGB(code_bg); char b[2]; b[0] = (char)('0' + n); b[1] = 0;
	disc(x, y, 8, n ? code_ink : weak); if (ring) disc(x, y, 6, bg);
	text(x, y, b, &F14, n && !ring ? bg : code_ink, 1);
}
static void code_button(int x, int y, int w, int h, const char *s, const Font *f, uint16_t bg, uint16_t fg) { rrect(x, y, w, h, 14, bg); text(x + w / 2, y + h / 2, s, f, fg, 1); }
static void code_poly(const int8_t *q, int n, int x, int y, int r, uint16_t c) { int16_t p[8]; int i; for (i = 0; i < 2 * n; i++) p[i] = (int16_t)((i & 1 ? y : x) + q[i] * r / 40); poly(p, n, c); }
static void code_safe(int x, int y, int r, int open)     /* r: half as wide as the safe */
{
#define U(v) ((v) * r / 40)
	static const int8_t DOOR[] = {-31, -27, -58, -37, -58, 38, -31, 27}, EDGE[] = {-58, -37, -64, -35, -64, 36, -58, 38};
	int i, w = U(6) < 2 ? 2 : U(6); int16_t p[20];
	rect(x - U(30), y + U(32), U(14), U(10), INK); rect(x + U(16), y + U(32), U(14), U(10), INK);
	rrect(x - r, y - U(36), 2 * r, U(72), U(9), INK); rrect(x - U(36), y - U(32), U(72), U(64), U(6), SLATE);
	if (open) {
		rect(x - U(31), y - U(27), U(62), U(54), NIGHT); code_poly(DOOR, 4, x, y, r, MIST); code_poly(EDGE, 4, x, y, r, SLATE); disc(x - U(47), y, U(6), INK);
		for (i = 0; i < 5; i++) disc(x - U(20) + i * U(10), y + U(21), U(6), YELLOW);
		for (i = 0; i < 3; i++) disc(x - U(10) + i * U(10), y + U(14), U(6), RGB(0xFFD970));
		for (i = 0; i < 10; i++) { int q = i & 1 ? U(7) : U(16); p[2 * i] = (int16_t)(x + isin(i * 36) * q / 16384); p[2 * i + 1] = (int16_t)(y - U(8) - icos(i * 36) * q / 16384); }
		poly(p, 10, CORAL); return;
	}
	rrect(x - U(29), y - U(25), U(58), U(50), U(5), MIST); disc(x, y, U(15), INK); disc(x, y, U(10), MIST);
	for (i = 0; i < 360; i += 60) line16(x * 16, y * 16, x * 16 + isin(i) * U(19) / 1024, y * 16 - icos(i) * U(19) / 1024, w * 8, INK);
	disc(x, y, U(5), CORAL); rect(x - U(33), y - U(18), w, U(10), INK); rect(x - U(33), y + U(9), w, U(10), INK);
#undef U
}
static void code_car(int x, int y, int k, int wave, uint32_t behind)       /* y: where the wheels stand, 116 wide, 100 high with the light. k: the blue light, 0 to 16. wave: -4 to 4 */
{
	const uint16_t skin = RGB(0xF3C7A0), cap = RGB(0x1E3F8F);
	disc(x + 72, y - 75, 23, RGB(code_mix(behind, 0x6FA8FF, k * 5 / 8)));                  /* its shine */
	rrect(x + 64, y - 81, 17, 14, 6, RGB(code_mix(0x2C66D9, 0xC8E4FF, k))); rect(x + 61, y - 70, 23, 4, INK);
	rrect(x + 21, y - 66, 68, 40, 13, WHITE); rrect(x + 1, y - 42, 114, 32, 11, WHITE); disc(x + 109, y - 32, 5, YELLOW); rect(x + 1, y - 20, 5, 6, CORAL);
	rrect(x + 63, y - 60, 21, 19, 5, SKY); rrect(x + 26, y - 60, 33, 21, 5, INK);
	rect(x + 1, y - 33, 104, 15, BLUE); text(x + 55, y - 25, "POLIZEI", &F14, WHITE, 1);
	disc(x + 26, y - 11, 11, INK); disc(x + 26, y - 11, 5, MIST); disc(x + 90, y - 11, 11, INK); disc(x + 90, y - 11, 5, MIST);
	line(x + 27, y - 40, x + 13 + wave, y - 54, 7, cap); disc(x + 11 + wave * 2, y - 59, 6, skin);          /* he waves */
	disc(x + 43, y - 52, 13, skin); disc(x + 38, y - 54, 4, WHITE); disc(x + 48, y - 54, 4, WHITE); disc(x + 39, y - 54, 2, INK); disc(x + 49, y - 54, 2, INK);
	rrect(x + 33, y - 48, 20, 5, 2, RGB(0x6B3A1C)); line(x + 40, y - 42, x + 47, y - 42, 2, CORAL); disc(x + 44, y - 49, 3, RGB(0xE79A7C));
	rrect(x + 30, y - 70, 27, 12, 5, cap); rrect(x + 28, y - 61, 32, 4, 2, INK); disc(x + 43, y - 65, 3, YELLOW);
}
static void code_owl(int x, int y)                       /* caught in the act. The black mask fools nobody */
{
	const uint16_t c = RGB(0x8A5A34); int i;
	ellipse(x, y, 17, 20, c); ellipse(x, y + 6, 11, 12, RGB(0xE6C79A)); line(x - 13, y - 12, x - 14, y - 22, 5, c); line(x + 13, y - 12, x + 14, y - 22, 5, c);
	rrect(x - 18, y - 15, 36, 13, 6, INK); for (i = -1; i < 2; i += 2) { disc(x + i * 8, y - 9, 6, WHITE); disc(x + i * 8 - 2, y - 7, 3, INK); line(x + i * 15, y + 2, x + i * 24, y - 9, 6, c); }
	rrect(x - 3, y - 4, 6, 7, 3, YELLOW);
}
#define C_ROAD 168
#define C_SKY 0x34407F
static int code_car_x(int d)                             /* it comes, stops to look, and goes on */
{
	if (d < 600) return -140;
	if (d < 2400) { int u = 2400 - d; return 62 - u * u / 100 * 202 / 32400; }
	if (d < 4600) return 62;
	{ int u = d - 4600; return 62 + u * u / 100 * 214 / 40000; }
}
static int code_film_x;                                  /* where the car was drawn */
static void code_film(int d, int all)                    /* the police, d ms after its beginning. Only the place of the car is drawn again */
{
	int i, x, k, a = code_film_x - 8, w = 132;
	d -= d % C_STEP; x = code_car_x(d); k = d % 1000 < 500 ? d % 1000 / 31 : (1000 - d % 1000) / 31;
	if (all) {
		a = 0; w = W; rect(0, -TOP, W, C_ROAD + TOP, RGB(C_SKY)); disc(38, 34, 15, RGB(0xFFE9A8)); disc(45, 29, 13, RGB(C_SKY));
		for (i = 0; i < 9; i++) disc(18 + i * 53 % 214, -8 + i * 37 % 60, 1, MIST);
		text(120, 2, "Tatü tata!", &F26, YELLOW, 1); code_safe(176, 57, 27, 0); code_owl(124, 62); rect(0, 86, W, 6, SLATE);
	}
	rect(a, 92, w, C_ROAD - 92, RGB(C_SKY)); rect(a, C_ROAD, w, all ? H + TOP - C_ROAD : 40, PANEL);
	if (all) for (i = 0; i < 6; i++) rect(i * 44 - 4, 226, 26, 5, MIST);
	code_car(x, 200, k > 16 ? 16 : k, isin(d * 9 / 10) * 4 / 16384, C_SKY);
	if (!all) { changed(a, 98, w, 110); changed(x - 8, 98, 132, 110); }
	code_film_x = x;
}

/* ---------- the pages ---------- */
static void code_help(void)                              /* four pins hidden, four laid. The lines show what is counted */
{
	static const uint8_t K[] = {3, 4, 1, 2}, R[] = {3, 1, 6, 2}; int i;
	wrap(120, 6, 230, 22, "Finde die versteckten Farben.", &F18, INK);
	line(28, 72, 28, 106, 3, INK); line(148, 72, 148, 106, 3, INK); line(108, 74, 68, 104, 3, INK);
	for (i = 0; i < 4; i++) { code_pin(K[i], 12 + i * 40, 46, 32, 28, 0); code_pin(R[i], 12 + i * 40, 104, 32, 28, 0); }
	disc(28, 89, 7, INK); disc(148, 89, 7, INK); disc(88, 89, 7, INK); disc(88, 89, 5, PAPER);
	code_count(194, 118, 2, 0); code_count(211, 118, 1, 1);
	code_count(48, 149, 2, 0); text(64, 149, "richtiger Platz", &F18, INK, 0); code_count(48, 172, 1, 1); text(64, 172, "anderer Platz", &F18, INK, 0);
	code_button(50, 192, 140, 50, "Weiter", &F18, INK, WHITE);
}
static void code_start(const Code *c)
{
	char b[4]; int i;
	code_safe(27, 13, 19, 0); text(52, 5, "Mastermind", &F18, INK, 0); text(53, 27, "Knack den Tresor!", &F14, SLATE, 0); code_button(192, -6, 44, 42, "?", &F26, MIST, INK);
	text(8, 64, "Steine", &F18, INK, 0); b[1] = 0;
	for (i = C_LESS; i <= C_PINS; i++) { b[0] = (char)('0' + i); code_button(98 + (i - 4) * 47, 42, 44, 44, b, &F26, i == c->pins ? INK : MIST, i == c->pins ? WHITE : SLATE); }
	text(8, 112, "Farben", &F18, INK, 0);
	code_button(98, 90, 44, 44, "−", &F26, c->colours > C_MIN ? BLUE : MIST, WHITE); code_button(192, 90, 44, 44, "+", &F26, c->colours < C_MAX ? BLUE : MIST, WHITE);
	b[0] = (char)(c->colours > 9 ? '1' : '0' + c->colours); b[1] = '0'; b[c->colours > 9 ? 2 : 1] = 0; text(167, 112, b, &F26, INK, 1);
	for (i = 1; i <= C_MAX; i++) if (i <= c->colours) code_pin(i, i * 23 - 17, 138, 20, 19, 0); else rrect(i * 23 - 10, 145, 6, 6, 3, MIST);
	text(8, 184, "Doppelte", &F18, INK, 0);
	code_button(98, 162, 67, 44, "nein", &F18, c->doubles ? MIST : INK, c->doubles ? SLATE : WHITE); code_button(169, 162, 67, 44, "ja", &F18, c->doubles ? INK : MIST, c->doubles ? WHITE : SLATE);
	code_button(34, 211, 172, 43, "Start", &F26, GREEN, WHITE);
}
static void code_arrow(int y, int d) { int16_t p[6]; p[0] = 219; p[1] = p[3] = (int16_t)(y - d * 6); p[2] = 237; p[4] = 228; p[5] = (int16_t)(y + d * 7); poly(p, 3, code_ink); }
static void code_list(const Code *c)
{
	int i, j, four = c->pins == C_LESS, lines = four ? 6 : 7, pitch = four ? 17 : c->pins == 5 ? 27 : 23; uint16_t dot = RGB(code_mix(code_bg, code_ink == INK ? 0x6A6E8C : 0xFFFFFF, 4));
	if (four) rect(109, -1, 1, 118, dot);
	for (j = c->first; j < c->first + (four ? 12 : 7) && j < c->max; j++) {
		int k = j - c->first, x = four ? 4 + k / lines * 109 : 26, y = four ? -1 + k % lines * 20 : -16 + k * 19, h = j < c->n ? code_hits(c->key, c->tries[j], c->pins) : 0;
		for (i = 0; i < c->pins; i++) if (j < c->n) code_pin(c->tries[j][i], x + i * pitch, y, pitch - 1, 18, 0); else rrect(x + i * pitch + pitch / 2 - 3, y + 6, 6, 6, 3, dot);
		if (j < c->n) { x = four ? x + 77 : 177; code_count(x, y + 9, h & 15, 0); code_count(x + 17, y + 9, h >> 4, 1); }
	}
	if (code_page(c, -1) < c->first) code_arrow(28, -1);
	if (code_page(c, 1) > c->first) code_arrow(90, 1);
}
static void code_board(const Code *c)
{
	int i, cols = code_cols(c), w = W / cols, p = W / c->pins, full = c->at == c->pins;
	rect(0, -TOP, W, GLASS_H, RGB(code_bg)); code_list(c); rect(0, C_ROW - 1, W, GLASS_H, RGB(code_desk));
	for (i = 0; i < c->pins; i++) {
		int x = i * p + 1, on = i == c->at, e = on ? 4 : 1;
		if (c->row[i]) { code_pin(c->row[i], x, C_ROW + 1, p - 2, 44, 0); continue; }
		rrect(x, C_ROW + 1, p - 2, 44, 9, on || code_ink != INK ? INK : SLATE); rrect(x + e, C_ROW + 1 + e, p - 2 - 2 * e, 44 - 2 * e, on ? 6 : 8, WHITE);
	}
	if (full) {                                          /* no more colours are needed, so there is room for a big button */
		rrect(8, C_PAL + 6, 224, 70, 18, code_ink == INK ? GREEN : WHITE); rrect(10, C_PAL + 8, 220, 66, 16, GREEN);
		line(44, C_PAL + 42, 56, C_PAL + 55, 9, WHITE); line(56, C_PAL + 55, 80, C_PAL + 27, 9, WHITE); text(98, C_PAL + 42, "Prüfen", &F26, WHITE, 0); return;
	}
	for (i = 0; i < c->colours; i++) code_pin(i + 1, i % cols * w + 2, C_PAL + 1 + i / cols * C_PALH, w - 4, C_PALH - 2, !c->doubles && code_used(c, c->row, i + 1));
}
static void code_end(const Code *c)
{
	int i, p = 236 / c->pins, won = code_won(c);
	if (won) { code_safe(134, 34, 46, 1); for (i = -30; i <= 60; i += 30) if (i) line16(2144 + isin(i) * 62 / 1024, 640 - icos(i) * 52 / 1024, 2144 + isin(i) * 74 / 1024, 640 - icos(i) * 62 / 1024, 64, YELLOW); }
	else { rrect(14, -14, 212, 102, 16, RGB(C_SKY)); rect(14, 60, 212, 12, PANEL); rrect(14, 60, 212, 28, 16, PANEL); code_car(34, 82, 8, 2, C_SKY); code_owl(188, 58); }
	text(120, 104, won ? "Der Tresor ist offen!" : "Die Polizei war schneller!", &F18, INK, 1);
	for (i = 0; i < c->pins; i++) code_pin(c->key[i], 120 - c->pins * p / 2 + i * p + 1, 124, p - 3, 50, 0);
	code_button(50, 192, 140, 50, "Weiter", &F18, INK, WHITE);
}
static void code_draw(const Code *c, uint32_t t)
{
	int s = code_stage(c->n), k = code_moves == 1 && t - code_since < C_FADE ? (int)(t - code_since) * 16 / C_FADE : 16; whole = 1; code_ground(0, 0, 0);
	if (c->seen && c->run == 1) { code_ground(k < 16 && s ? s - 1 : s, s, k); code_board(c); return; }
	if (c->seen && c->run == 2 && code_moves == 2) { code_film((int)(t - code_since), 1); return; }
	rect(0, -TOP, W, GLASS_H, PAPER); if (!c->seen) code_help(); else if (!c->run) code_start(c); else code_end(c);
}
static int code_tick(const Code *c, uint32_t t)          /* 0 nothing has changed, 1 draw the page again, 2 a part of it is drawn already */
{
	int d = (int)(t - code_since);
	if (!code_moves) return 0;
	if (d < 0 || c->run != code_moves || d >= (code_moves == 1 ? C_FADE : C_FILM)) { code_moves = 0; return 1; }
	if (code_moves == 1) { if (d / 160 == code_step) return 0; code_step = d / 160; return 1; }
	if (d / C_STEP == code_step) return 0;
	code_step = d / C_STEP; code_film(d, 0); return 2;
}
static int code_note(uint32_t t)                         /* the siren in Hz, 0 quiet. A fourth, half a second each, only until the car goes on */
{
	int d = (int)(t - code_since) - 600; return code_moves != 2 || d < 0 || d >= 4000 ? 0 : d / 500 & 1 ? 1000 : 750;
}
static void code_tile(int x, int y, int w, int h, const char *no)     /* the field on the learning page. no: a text if it cannot be opened now */
{
	int i; rect(x, y, w, h, no ? SLATE : SKY); code_ground(0, 0, 0);
	if (no) { text(x + w / 2, y + h / 2, no, &F14, WHITE, 1); return; }
	for (i = 0; i < 4; i++) code_pin("\1\2\3\4"[i], x + w / 2 - 41 + i * 21, y + 7, 19, 19, 0);
	text(x + w / 2, y + 40, "Mastermind", &F18, INK, 1);
}

#else                                                    /* without the game: the core asks these and nothing happens */
static int code_ok(const Code *c) { (void)c; return 1; }
static void code_reset(Code *c) { c->run = 0; }
static int code_won(const Code *c) { (void)c; return 0; }
static int code_tap(Code *c, int x, int y, uint32_t t) { (void)c; (void)x; (void)y; (void)t; return 0; }
static void code_draw(const Code *c, uint32_t t) { (void)c; (void)t; }
static int code_tick(const Code *c, uint32_t t) { (void)c; (void)t; return 0; }
static int code_note(uint32_t t) { (void)t; return 0; }
static void code_tile(int x, int y, int w, int h, const char *no) { (void)x; (void)y; (void)w; (void)h; (void)no; }
#endif
