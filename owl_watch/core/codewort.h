/* Codewörter: the secret map for a game with word cards on the table. A tool, not a game of the watch. Included by spiele.h.
 * The map is only on the glass while a finger holds the button, and nothing on the other page tells anything about it */
#define K_BOMB 5
#define K_GONE 8                                         /* added to a card that lies open on the table */
#define K_BAR 216                                        /* the row with the buttons */
#define K_HOLD 150                                       /* the button to hold ends here */
typedef struct { uint8_t size, teams, bombs, run, first, card[36]; } Cards;       /* run: there is a map. first: this team begins. card: 0 neutral, 1 to 4 a team, K_BOMB */
static const uint8_t K_W[] = {4, 5, 5, 6}, K_H[] = {4, 4, 5, 6};
static const uint32_t K_COL[] = {0xE6EEF0, 0xDF6C4C, 0x0B71CE, 0xFFDA14, 0x04491F, 0x0E0F19};     /* found by calculation, see test_cards(): they differ by 20 and more for all eyes. Each has a sign too */
static const char *const K_NAME[] = {"", "Rot", "Blau", "Gelb", "Grün"};
static int card_page;                                    /* 0 the table, 1 really a new one, 2 the settings, 3 who begins */

static int card_all(const Cards *g) { return K_W[g->size] * K_H[g->size]; }
/* A team gets so many cards, the one that begins one more. Together about 17 of 24, as it is usual with two teams, the rest is neutral */
static int card_share(const Cards *g) { int t = 24 * g->teams; return (17 * (card_all(g) - g->bombs) - 24 + t / 2) / t; }
static void card_new(Cards *g)
{
	int i, k = 0, n = card_all(g), s = card_share(g), t; g->first = (uint8_t)(1 + rnd(g->teams));
	for (t = 1; t <= g->teams; t++) for (i = s + (t == g->first); i; i--) g->card[k++] = (uint8_t)t;
	for (i = g->bombs; i; i--) g->card[k++] = K_BOMB;
	while (k < 36) g->card[k++] = 0;
	for (i = n - 1; i > 0; i--) { k = (int)rnd((uint32_t)i + 1); t = g->card[i]; g->card[i] = g->card[k]; g->card[k] = (uint8_t)t; }
	g->run = 1;
}
static int card_left(const Cards *g, int what) { int i, n = 0; for (i = card_all(g) - 1; i >= 0; i--) n += g->card[i] == what; return n; }
static void card_reset(Cards *g) { int i; g->size = 2; g->teams = 2; g->bombs = 1; g->run = g->first = 0; for (i = 0; i < 36; i++) g->card[i] = 0; }
static int card_ok(const Cards *g)
{
	int i, n[8] = {0};
	if (g->size > 3 || g->teams < 2 || g->teams > 4 || g->bombs > 5 || g->run > 1) return 0;
	if (!g->run) return 1;
	for (i = 0; i < 36; i++) { if (g->card[i] > K_BOMB + K_GONE || (g->card[i] & 7) > K_BOMB || (i >= card_all(g) && g->card[i])) return 0; if (i < card_all(g)) n[g->card[i] & 7]++; }
	for (i = 1; i <= 4; i++) if (n[i] != (i > g->teams ? 0 : card_share(g) + (i == g->first))) return 0;
	return g->first >= 1 && g->first <= g->teams && n[K_BOMB] == g->bombs;
}

/* ---------- pictures ---------- */
static int card_size(const Cards *g) { int a = 228 / K_W[g->size], b = 222 / K_H[g->size]; return a < b ? a : b; }
static int card_x(const Cards *g) { return (W - K_W[g->size] * card_size(g)) / 2; }
static int card_y(const Cards *g) { return -11 + (222 - K_H[g->size] * card_size(g)) / 2; }
static void card_sign(int what, int x, int y, int r, uint16_t c, uint16_t bg)
{
	switch (what) {
	case 0: rect(x - r / 2, y - 1, r / 2 * 2, 3, c); break;
	case 1: disc(x, y, r * 3 / 4, c); break;
	case 2: { int16_t p[6]; p[0] = (int16_t)x; p[1] = (int16_t)(y - r); p[2] = (int16_t)(x + r); p[3] = (int16_t)(y + r * 3 / 4); p[4] = (int16_t)(x - r); p[5] = p[3]; poly(p, 3, c); break; }
	case 3: rect(x - r * 3 / 4, y - r * 3 / 4, r * 3 / 4 * 2, r * 3 / 4 * 2, c); break;
	case 4: line(x - r * 2 / 3, y - r * 2 / 3, x + r * 2 / 3, y + r * 2 / 3, r / 2, c); line(x - r * 2 / 3, y + r * 2 / 3, x + r * 2 / 3, y - r * 2 / 3, r / 2, c); break;
	default: disc(x - r / 6, y + r / 5, r * 3 / 4, c); line(x + r / 4, y - r / 4, x + r * 3 / 4, y - r * 3 / 4, r / 4 + 1, c); disc(x + r * 3 / 4, y - r * 3 / 4, r / 5 + 1, YELLOW); disc(x - r / 3, y, r / 5, bg);
	}
}
static uint16_t card_ink(int what) { return what == 0 ? SLATE : what == 3 ? INK : WHITE; }
static void card_badge(int what, int n, int x, int y, int w, int h)      /* a team and a number */
{
	char b[4]; uint16_t bg = RGB(K_COL[what]); rrect(x, y, w, h, 8, bg); card_sign(what, x + 11, y + h / 2, 8, card_ink(what), bg); num(b, n); text(x + w - 5, y + h / 2, b, &F14, card_ink(what), 2);
}
static void card_table(const Cards *g, int open)         /* open: the secret. Otherwise all cards look alike, only those that are done have a tick */
{
	int i, n = card_all(g), w = K_W[g->size], s = card_size(g), x0 = card_x(g), y0 = card_y(g);
	for (i = 0; i < n; i++) {
		int x = x0 + i % w * s, y = y0 + i / w * s, what = g->card[i] & 7, gone = g->card[i] >= K_GONE; uint16_t c = open ? RGB(K_COL[what]) : WHITE;
		rrect(x + 1, y + 1, s - 2, s - 2, 7, gone ? SLATE : INK); rrect(x + 2, y + 2, s - 4, s - 4, 6, gone && !open ? MIST : c);
		if (gone && open) rrect(x + s / 4 - 1, y + s / 4 - 1, s - s / 4 * 2 + 2, s - s / 4 * 2 + 2, 6, MIST);
		if (gone) tick_mark(x + s / 2, y + s / 2, SLATE); else if (open) card_sign(what, x + s / 2, y + s / 2, s / 3, card_ink(what), c);
	}
}
static void card_draw(const Cards *g)
{
	int i, y, open = !card_page && tdown && tx < K_HOLD && ty >= K_BAR, n = card_share(g); char b[48], *p;
	whole = 1; rect(0, -TOP, W, GLASS_H, card_page ? PAPER : SKY);
	if (!card_page) {
		card_table(g, open);
		rrect(16, K_BAR, K_HOLD - 20, 42, 18, open ? SLATE : INK); ellipse(46, K_BAR + 21, 17, 10, WHITE); disc(46, K_BAR + 21, 6, open ? SLATE : INK); text(102, K_BAR + 21, "Halten", &F18, WHITE, 1);
		if (!open) { rrect(K_HOLD + 4, K_BAR, 68, 42, 18, WHITE); text(K_HOLD + 38, K_BAR + 21, "Neu", &F18, INK, 1); return; }
		for (i = 0; i < g->teams; i++) card_badge(i + 1, card_left(g, i + 1), K_HOLD + (g->teams > 2 ? i % 2 * 37 : 14), K_BAR - 1 + (g->teams > 2 ? i / 2 : i) * 22, g->teams > 2 ? 35 : 42, 20);       /* so many are left */
	} else if (card_page == 1) {
		text(120, 40, "Neue Karte?", &F26, INK, 1); wrap(120, 84, 200, 24, "Die alte ist dann weg.", &F18, INK);
		button(16, 140, 100, 60, "Nein", BLUE, WHITE); button(124, 140, 100, 60, "Ja", MIST, INK);
	} else if (card_page == 2) {
		static const char *const N[] = {"Karten", "Teams", "Bomben"};
		text(120, 0, "Codewörter", &F26, INK, 1);
		for (i = 0; i < 3; i++) {
			int v = i == 0 ? g->size : i == 1 ? g->teams : g->bombs, lo = i == 1 ? 2 : 0, hi = i == 0 ? 3 : i == 1 ? 4 : 5;
			y = 22 + i * 47; text(10, y + 22, N[i], &F18, INK, 0); button(88, y, 46, 43, "−", v > lo ? BLUE : MIST, WHITE); button(190, y, 46, 43, "+", v < hi ? BLUE : MIST, WHITE);
			if (i) num(b, v); else num(put(num(b, K_W[v]), " × "), K_H[v]);
			text(162, y + 22, b, &F18, INK, 1);
		}
		y = 120 - (g->teams + 1 + !!g->bombs) * 19;
		for (i = 0; i <= g->teams; i++) card_badge(i < g->teams ? i + 1 : 0, i < g->teams ? n + !i : card_all(g) - g->bombs - n * g->teams - 1, y + i * 38, 168, 36, 24);
		if (g->bombs) card_badge(K_BOMB, g->bombs, y + i * 38, 168, 36, 24);
		button(30, 201, 180, 50, "Karte legen", GREEN, WHITE);
	} else {
		disc(120, 44, 48, INK); disc(120, 44, 46, RGB(K_COL[g->first])); card_sign(g->first, 120, 44, 28, card_ink(g->first), 0);
		put(put(b, K_NAME[g->first]), " beginnt"); text(120, 118, b, &F26, INK, 1);
		p = put(num(put(b, "und hat "), n + 1), " Karten. "); put(num(put(p, g->teams > 2 ? "Die anderen haben je " : "Das andere Team hat "), n), "."); wrap(120, 148, 214, 22, b, &F18, INK);
		button(50, 203, 140, 48, "Weiter", INK, WHITE);
	}
}
static void card_tap(Cards *g, int x, int y)
{
	int i, up = x >= 170;
	if (!card_page) {
		int s = card_size(g), c = x - card_x(g), r = y - card_y(g), w = K_W[g->size];
		if (y >= K_BAR) { if (x >= K_HOLD) card_page = 1; return; }
		if (c >= 0 && r >= 0 && c < w * s && r < K_H[g->size] * s) g->card[r / s * w + c / s] ^= K_GONE;
	} else if (card_page == 1) { if (y >= 130 && y < 210) card_page = x < 120 ? 0 : 2; }
	else if (card_page == 2) {
		if (y >= 198) { card_new(g); card_page = 3; return; }
		i = (y - 20) / 47; if (y < 20 || i > 2 || x < 84 || (x > 138 && !up)) return;
		g->run = 0;                                      /* another size does not fit to the old map */
		if (i == 0 && (up ? g->size < 3 : g->size > 0)) g->size = (uint8_t)(g->size + (up ? 1 : -1));
		if (i == 1 && (up ? g->teams < 4 : g->teams > 2)) g->teams = (uint8_t)(g->teams + (up ? 1 : -1));
		if (i == 2 && (up ? g->bombs < 5 : g->bombs > 0)) g->bombs = (uint8_t)(g->bombs + (up ? 1 : -1));
	} else if (y >= 190) card_page = 0;
}
