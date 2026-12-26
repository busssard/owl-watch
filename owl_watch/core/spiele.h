/* The games: Mühle, Vier in einer Reihe, and Codewörter, a map for a game on the table. They are hidden until parents switch them on.
 * No points, no clock on the glass, no sound. Nobody is blamed for losing. The first two share a time per day, Codewörter does not count.
 * Everything works on the struct Games. owl.c has only the few calls that are listed at the end of this file. */
#ifndef TOP
#error "The games need the picture that fills the whole glass (TOP and GLASS_H in owl.h, whole in owl.c)"
#endif
/* what comes later in owl.c */
static uint32_t ms, rnd(uint32_t n);
static int dirty, whole, tx, ty, tdown;
static char *put(char *p, const char *s), *num(char *p, int v);
static void changed(int x, int y, int w, int h), button(int x, int y, int w, int h, const char *t, uint16_t bg, uint16_t fg), tick_mark(int cx, int cy, uint16_t c), row(int i, const char *k, const char *v);

enum { MUEHLE = 55, VIER, WORTE };                       /* three more pages, see the enum in owl.c */

typedef struct { uint8_t solo, level, run, seen, end, back; } Play;       /* solo: against the watch, level: how strong it is. run: 0 no game, 1 a game, 2 it is over. seen: the rules. back: a step back is possible */
static int game_page, game_help, game_from, think;       /* game_page: see below. game_from: the stone that was tapped. think: the watch looks for its move */
static uint32_t think_at, fall_at, page_at;
static int fall, fall_done, new_solo, new_level;         /* a stone falls: 1 and its column, and where it was drawn last. new_: the settings while they are chosen */
enum { G_WAITS, G_NEW, G_HELP, G_RUN };                  /* go on or a new one, the settings, the rules, the board */
/* so many positions for a move of the watch, and in one tick. Measured with the program for the watch, see sim/test_spiele.py */
#define M_WORK 2800
#define M_TICK 120
#define F_WORK 3500
#define F_TICK 200
/* which game is n? Without one of them the answer is known when this is built, and its code is left out */
#define VIER_(n)  (MIT_VIER && (!MIT_MUEHLE || (n)))
#define WORTE_(n) (MIT_CODEWORT && (!MIT_BRETT || (n) == 2))
#include "muehle.h"
#include "vier.h"
#include "codewort.h"
typedef struct { uint8_t limit; uint16_t used; Mill mill; Four four; Cards cards; } Games;     /* limit: a place in GAMEMIN. used: seconds of today */
static const uint8_t GAMEMIN[] = {0, 15, 30, 60};        /* 0 is no limit */
static const char *const GAMEN[] = {"Mühle", "Vier in einer Reihe", "Codewörter"};

static int game_left(const Games *g) { int l = GAMEMIN[g->limit] * 60 - g->used; return !g->limit ? 9999 : l > 0 ? l : 0; }
static void game_reset(Games *g)
{
	uint8_t *p = (uint8_t *)g; int i; for (i = 0; i < (int)sizeof *g; i++) p[i] = 0;
	g->limit = 2; if (MIT_MUEHLE) mill_new(&g->mill);
	if (MIT_VIER) four_new(&g->four);
	 g->mill.play.run = g->four.play.run = 0; if (MIT_CODEWORT) card_reset(&g->cards);
	 think = fall = 0;
}
static int play_fine(const Play *p) { return p->solo < 2 && p->level < 3 && p->run < 3 && p->seen < 2; }
static int mill_fine(const Games *g) { return !MIT_MUEHLE || (play_fine(&g->mill.play) && mill_ok(&g->mill)); }
static int four_fine(const Games *g) { return !MIT_VIER || (play_fine(&g->four.play) && four_ok(&g->four)); }
static int card_fine(const Games *g) { return !MIT_CODEWORT || card_ok(&g->cards); }
static void game_check(Games *g)                         /* after loading. A broken game is no reason to lose the others or the settings of the parents */
{
	Games z; int i; const uint8_t *a = (const uint8_t *)&z; uint8_t *b;
	if (g->limit < 4 && mill_fine(g) && four_fine(g) && card_fine(g)) return;
	game_reset(&z); if (g->limit < 4) { z.limit = g->limit; z.used = g->used; }
	if (mill_fine(g)) z.mill = g->mill;
	if (four_fine(g)) z.four = g->four;
	if (card_fine(g)) z.cards = g->cards;
	for (b = (uint8_t *)g, i = 0; i < (int)sizeof z; i++) b[i] = a[i];
}
static void game_open(Games *g, int n)
{
	Play *p = VIER_(n) ? &g->four.play : &g->mill.play; think = fall = 0; game_from = M_NONE; game_help = 0; page_at = ms;
	if (WORTE_(n)) { card_page = g->cards.run ? 0 : 2; return; }
	if (p->run == 2) p->run = 0;
	new_solo = p->solo; new_level = p->level;
	game_page = !p->seen ? G_HELP : p->run ? G_WAITS : G_NEW;
}

/* ---------- pictures ---------- */
static void game_picture(int n, int x, int y, int z, uint16_t c, uint16_t bg)      /* for the tiles, about 34 pixels high like sign(), and z halves of that */
{
	int i; int16_t p[6];
	#define Z(v) ((v) * z / 2)
	switch (n) {
	case 0: for (i = 0; i < 2; i++) { int r = Z(i ? 7 : 16); rect(x - r, y - r, 2 * r, z, c); rect(x - r, y + r - z, 2 * r, z, c); rect(x - r, y - r, z, 2 * r, c); rect(x + r - z, y - r, z, 2 * r, c); }
		rect(x - z / 2, y - Z(16), z, Z(9), c); rect(x - z / 2, y + Z(7), z, Z(9), c); rect(x - Z(16), y - z / 2, Z(9), z, c); rect(x + Z(7), y - z / 2, Z(9), z, c); for (i = -1; i < 2; i++) disc(x + Z(i * 15), y - Z(15), Z(4), c); break;
	case 1: for (i = 0; i < 16; i++) { int a = x + Z(i % 4 * 9 - 14), b = y + Z(i / 4 * 9 - 14); disc(a, b, Z(4), c); if (i % 3 || i == 0 || i == 15) disc(a, b, Z(4) - 1, bg); } break;      /* four of them in a row */
	default: for (i = 0; i < 9; i++) rrect(x + Z(i % 3 * 12 - 17), y + Z(i / 3 * 12 - 17), Z(10), Z(10), Z(3), c);
		disc(x, y, Z(3), bg); rect(x - Z(15), y - Z(15), Z(6), Z(6), bg); p[0] = (int16_t)(x + Z(12)); p[1] = (int16_t)(y + Z(8)); p[2] = (int16_t)(x + Z(16)); p[3] = (int16_t)(y + Z(15)); p[4] = (int16_t)(x + Z(8)); p[5] = p[3]; poly(p, 3, bg);
	}
}
static void choice(int x, int y, int w, const char *s, int on) { button(x, y, w, 44, s, on ? INK : MIST, on ? WHITE : SLATE); }
static void game_front(int n)                            /* a game waits, or the settings for a new one */
{
	static const char *const L[] = {"leicht", "mittel", "stark"}; int i;
	text(14, 9, GAMEN[n], n ? &F18 : &F26, INK, 0); button(188, -11, 42, 42, "?", MIST, INK);
	if (game_page == G_WAITS) {
		text(120, 58, "Ein Spiel wartet.", &F18, INK, 1); button(20, 86, 200, 64, "Weiterspielen", GREEN, WHITE); button(20, 166, 200, 52, "Neues Spiel", MIST, INK); return;
	}
	choice(6, 44, 112, "zu zweit", !new_solo); choice(122, 44, 112, "mit der Uhr", new_solo);
	if (new_solo) { text(120, 112, "Wie spielt die Uhr?", &F14, SLATE, 1); for (i = 0; i < 3; i++) choice(6 + i * 77, 128, 74, L[i], i == new_level); }
	button(30, 194, 180, 56, "Start", GREEN, WHITE);
}

/* ---------- Mühle on the glass ---------- */
static void mill_place(int i, int *x, int *y)            /* in steps, from 0 to 6 */
{
	static const int8_t D[] = {-1, 0, 1, 1, 1, 0, -1, -1}; int r = 3 - (i >> 3); i &= 7; *x = 3 + D[i] * r; *y = 3 + D[(i + 6) & 7] * r;
}
static void mill_stone(int x, int y, int r, int black) { disc(x, y, r, INK); disc(x, y, r - 2, black ? RGB(0x3A3950) : WHITE); disc(x, y, r * 5 / 8, black ? INK : MIST); disc(x, y, r * 5 / 8 - 2, black ? RGB(0x3A3950) : WHITE); }
static void mill_board(const Men *p, int x0, int y0, int step, int r, uint32_t rings, uint32_t dots, uint16_t c)     /* rings: around these stones, dots: on these points */
{
	int i, x, y;
	for (i = 0; i < 3; i++) { int a = i * step, b = (6 - i) * step, t = step / 11, h = t / 2; uint16_t l = RGB(0xA98B62);
		rect(x0 + a - h, y0 + a - h, b - a + t, t, l); rect(x0 + a - h, y0 + b - h, b - a + t, t, l); rect(x0 + a - h, y0 + a - h, t, b - a + t, l); rect(x0 + b - h, y0 + a - h, t, b - a + t, l);
		if (!i) for (x = 0; x < 2; x++) { rect(x0 + 3 * step - h, y0 + x * 4 * step, t, 2 * step, l); rect(x0 + x * 4 * step, y0 + 3 * step - h, 2 * step, t, l); } }
	for (i = 0; i < 24; i++) {
		int s = p->s[0] >> i & 1 ? 1 : p->s[1] >> i & 1 ? 2 : 0; mill_place(i, &x, &y); x = x0 + x * step; y = y0 + y * step;
		if (rings >> i & 1) disc(x, y, r + 3, c);
		if (s) mill_stone(x, y, r, s == 2); else disc(x, y, dots >> i & 1 ? r / 2 : step / 9, dots >> i & 1 ? c : RGB(0xA98B62));
	}
}
static uint32_t mill_touch(const Men *p)                 /* the points that can be tapped now */
{
	return p->take ? mill_prey(p) : p->hand[p->turn] ? mill_free(p) : mill_able(p) | (game_from < M_NONE ? mill_goals(p, game_from) : 0);
}
static void game_bar(const Play *p, int y)               /* the step back */
{
	if (!p->back) return;
	rrect(62, y, 116, 29, 14, MIST); line(76, y + 14, 88, y + 14, 3, INK); line(76, y + 14, 82, y + 8, 3, INK); line(76, y + 14, 82, y + 20, 3, INK); text(133, y + 14, "Zug zurück", &F14, INK, 1);
}
static void game_over(const Play *p, const char *a, const char *b)         /* a and b: the names of the two */
{
	char t[48]; int w = p->end & 3; put(put(t, w == 3 ? "Unentschieden" : p->solo ? w == 1 ? "Du gewinnst" : "Die Uhr gewinnt" : w == 1 ? a : b), w == 3 || p->solo ? ". Gut gespielt!" : " gewinnt. Gut gespielt!");
	text(120, -9, t, &F14, INK, 1);
}
static void mill_draw(const Mill *g)
{
	static const char *const WHY[] = {"", "nur zwei Steine", "kein Zug mehr", "lange keine Mühle", "dreimal dasselbe"};
	const Men *p = &g->men; int x, y, mine = !(g->play.solo && p->turn), hand = p->hand[p->turn], over = g->play.run == 2; uint32_t t = over || !mine ? 0 : mill_touch(p); char b[4];
	mill_board(p, M_X, M_Y, M_STEP, 14, p->take ? t : game_from < M_NONE ? 1u << game_from : hand ? 0 : t, p->take ? 0 : game_from < M_NONE || hand ? t : 0, p->take ? RGB(0xF2A08E) : RGB(0xF0C04A));
	if (g->to < M_NONE && (p->s[0] | p->s[1]) >> g->to & 1) { mill_place(g->to, &x, &y); disc(M_X + x * M_STEP, M_Y + y * M_STEP, 4, CORAL); }      /* what happened last: a dot, a pale trace, a small cross */
	if (g->from < M_NONE && !((p->s[0] | p->s[1] | t) >> g->from & 1)) { mill_place(g->from, &x, &y); disc(M_X + x * M_STEP, M_Y + y * M_STEP, 6, RGB(0xF2A08E)); }
	if (g->gone < M_NONE && !((p->s[0] | p->s[1]) >> g->gone & 1)) { mill_place(g->gone, &x, &y); x = M_X + x * M_STEP; y = M_Y + y * M_STEP; line(x - 5, y - 5, x + 5, y + 5, 3, CORAL); line(x - 5, y + 5, x + 5, y - 5, 3, CORAL); }
	if (over) {
		game_over(&g->play, "Weiß", "Schwarz"); text(82, M_BAR + 14, WHY[g->play.end >> 2], &F14, SLATE, 1); rrect(150, M_BAR, 68, 29, 14, INK); text(184, M_BAR + 14, "Fertig", &F14, WHITE, 1); return;
	}
	{ const char *s = !mine ? "Die Uhr überlegt." : p->take ? "Nimm einen Stein weg." : hand ? "Setze einen Stein." : game_from < M_NONE ? "Wohin?" : mill_jumps(p) ? "Springe mit einem Stein." : "Ziehe einen Stein."; x = 112 - text_w(s, &F14) / 2; mill_stone(x, -10, 8, p->turn); text(x + 14, -9, s, &F14, INK, 0); }      /* the small stone tells whose turn it is */
	if (hand) { x = 120; y = M_Y + 3 * M_STEP; rrect(x - 18, y - 18, 36, 36, 9, RGB(0xF3E2BF)); disc(x, y, 14, INK); if (!p->turn) disc(x, y, 12, WHITE); num(b, hand); text(x, y, b, &F18, p->turn ? WHITE : INK, 1); }      /* in the middle: so many are still to be set */
	game_bar(&g->play, M_BAR);
}
static void mill_tap(Mill *g, int x, int y)
{
	const Men *p = &g->men; uint32_t t; int i, a, b, d, near = 24 * 24 + 1, hit = M_NONE;
	if (g->play.run == 2) { if (y >= M_BAR - 6) { game_page = G_NEW; g->play.run = 0; } return; }
	t = g->play.solo && p->turn ? 0 : mill_touch(p);
	for (i = 0; i < 24; i++) { mill_place(i, &a, &b); a = M_X + a * M_STEP - x; b = M_Y + b * M_STEP - y; d = a * a + b * b; if (t >> i & 1 && d < near) { near = d; hit = i; } }
	if (y > M_BAR + 6 || (y >= M_BAR - 3 && hit == M_NONE)) { if (g->play.back && x > 50 && x < 190) { mill_back(g); game_from = M_NONE; think = 0; } return; }      /* a little too low is still the lowest row */
	if (hit == M_NONE) { if (t) game_from = M_NONE; return; }
	if (p->take) mill_move(g, hit, M_NONE);
	else if (p->hand[p->turn]) mill_move(g, M_NONE, hit);
	else if (p->s[p->turn] >> hit & 1) { game_from = game_from == hit ? M_NONE : hit; return; }
	else mill_move(g, game_from, hit);
	game_from = M_NONE;
}

/* ---------- Vier in einer Reihe on the glass ---------- */
#define F_BLUE RGB(0x2C66D9)
static void four_stone(int x, int y, int r, int k)       /* yellow with a dot, red with a ring */
{
	disc(x, y, r, k == 1 ? RGB(0xFFD23A) : RGB(0xD8432E));
	if (k == 1) disc(x, y, r * 2 / 7, INK); else { disc(x, y, r * 4 / 7, WHITE); disc(x, y, r * 4 / 7 - 3, RGB(0xD8432E)); }
}
static int four_at(const Four *g, int c, int r) { return g->s[0][c] >> r & 1 ? 1 : g->s[1][c] >> r & 1 ? 2 : 0; }
static void four_column(const Four *g, int c, uint64_t won)       /* one column with all its stones, without the one that falls */
{
	int r, x = F_X + c * F_COL + F_COL / 2, h = four_high(g, c) - 1; rect(F_X + c * F_COL, F_Y, F_COL, 6 * F_COL, F_BLUE);
	for (r = 0; r < 6; r++) {
		int y = F_Y + (5 - r) * F_COL + F_COL / 2, k = fall && fall - 1 == c && r == h ? 0 : four_at(g, c, r);
		if (won >> (7 * c + r) & 1) disc(x, y, F_R + 3, WHITE); else if (k && c == g->last[0] && r == h) disc(x, y, F_R + 2, SKY);     /* the four, or the last stone */
		if (k) four_stone(x, y, F_R, k); else disc(x, y, F_R, PAPER);
	}
}
static void four_draw(const Four *g)
{
	int i, over = g->play.run == 2 && !fall, turn = g->turn ^ (g->play.run == 2); uint64_t won = 0;
	if (over && g->play.end < 3) won = four_lines(four_set(g->s[g->play.end - 1]));
	rect(0, F_Y - 1, W, 6 * F_COL + 2, F_BLUE); for (i = 0; i < 7; i++) four_column(g, i, won);
	if (over) { game_over(&g->play, "Gelb", "Rot"); button(60, F_BAR + 2, 120, 36, "Fertig", INK, WHITE); return; }
	{ const char *s = g->play.solo ? turn ? "Die Uhr überlegt" : "Du bist dran" : turn ? "Rot ist dran" : "Gelb ist dran"; int w = text_w(s, &F18); four_stone(120 - w / 2 - 6, -4, 11, 1 + turn); text(120 - w / 2 + 12, -4, s, &F18, INK, 0); }
	if (!fall) game_bar(&g->play, F_BAR + 7);
}
static int half(int r, int d) { int w = r; if (d < 0) d = -d; if (d > r) return -1; while (w * w + d * d > r * r + r) w--; return w; }      /* of the row of a disc, d away from its centre */
static void four_fall(const Four *g)                     /* the stone is seen through the holes, so only these are drawn, row by row */
{
	int c = fall - 1, r = four_high(g, c) - 1, x = F_X + c * F_COL + F_COL / 2, end = F_Y + (5 - r) * F_COL + F_COL / 2, t = (int)(ms - fall_at), y, i, d, h, k = four_at(g, c, r), from = fall_done;
	y = t > 400 ? end : F_Y - F_COL / 2 + t * t / 534; if (y > end) y = end;
	if (dirty != 1 && y != from) {
		for (i = from - F_R; i <= y + F_R; i++) {
			d = i - F_Y; if (d < 0 || d >= 6 * F_COL) continue;
			d = d % F_COL - F_COL / 2; h = half(F_R - 1, d); if (h < 0 || i > end + F_R) continue;
			rect(x - h, i, 2 * h + 1, 1, PAPER);
			#define ROW(q, c) { int w = half(q, i - y); if (w > h) w = h; if (w >= 0) rect(x - w, i, 2 * w + 1, 1, c); }
			ROW(F_R - 1, k == 1 ? RGB(0xFFD23A) : RGB(0xD8432E)) if (k == 1) ROW(4, INK) else { ROW(8, WHITE) ROW(5, RGB(0xD8432E)) }
		}
		changed(F_X + c * F_COL, from - F_R, F_COL, y - from + 2 * F_R + 1); dirty = 2; fall_done = y;
	}
	if (y < end) return;
	fall = 0; if (g->play.run == 2 || dirty == 1) { dirty = 1; return; }
	four_column(g, c, 0); game_bar(&g->play, F_BAR + 7); changed(F_X + c * F_COL, F_Y, F_COL, 6 * F_COL); changed(62, F_BAR + 7, 116, 29); dirty = 2;
}
static void four_let(Four *g, int c) { four_move(g, c); fall = c + 1; fall_at = ms; fall_done = F_Y - F_COL / 2; dirty = 1; }
static void four_tap(Four *g, int x, int y)
{
	int c = (x - F_X) / F_COL; if (c > 6) c = 6;
	if (fall) return;
	if (g->play.run == 2) { if (y >= F_BAR - 4) { game_page = G_NEW; g->play.run = 0; } return; }
	if (y >= F_BAR + 6) { if (g->play.back && x > 50 && x < 190) { four_back(g); think = 0; } return; }
	if ((g->play.solo && g->turn) || four_high(g, c) == 6) return;
	four_let(g, c);
}

/* ---------- the rules, for reading ---------- */
static const char *const MILL_HELP[] = {"Setzt abwechselnd eure neun Steine.", "Drei in einer Linie sind eine Mühle. Nimm dem anderen einen Stein weg.", "Dann zieht ihr. Immer einen Punkt weiter.",
	"Mit nur drei Steinen darfst du springen.", "Das Spiel ist aus, wenn jemand nur zwei Steine hat oder nicht ziehen kann."};
static void game_rules(int n)
{
	static const Men D[] = {{{0x000082, 0x000200}, {0}, {0}, 0, 0}, {{0x000007, 0x020200}, {0}, {0}, 0, 0}, {{0x000082, 0x000200}, {0}, {0}, 0, 0}, {{0x000085, 0x020220}, {0}, {0}, 0, 0}, {{0x0000AA, 0x120000}, {0}, {0}, 0, 0}};
	int i, last = VIER_(n) || game_help == COUNT(MILL_HELP) - 1;
	if (VIER_(n)) {
		rrect(52, -8, 136, 110, 14, F_BLUE); for (i = 0; i < 12; i++) { int x = 70 + i % 4 * 33, y = 11 + i / 4 * 34, k = i == 3 || i == 5 || i == 9 || i == 11 ? 1 : i > 5 ? 2 : 0; if (k) four_stone(x, y, 13, k); else disc(x, y, 13, PAPER); }
		wrap(120, 124, 222, 22, "Lasst abwechselnd einen Stein fallen. Vier in einer Reihe gewinnen, auch schräg.", &F18, INK);
	} else if (MIT_MUEHLE) {
		static const uint32_t RINGS[] = {0, 0x000007, 0x000080, 0x000080, 0}, DOTS[] = {0xFFFD7D, 0, 0x000041, 0x000412, 0};
		mill_board(&D[game_help], 66, -8, 18, 8, RINGS[game_help], DOTS[game_help], RGB(0xF0C04A)); wrap(120, 122, 224, 22, MILL_HELP[game_help], &F18, INK);
	}
	button(50, 204, 140, 46, last ? "Alles klar" : "Weiter", INK, WHITE);
}

/* ---------- what owl.c calls ---------- */
static void game_draw(Games *g, int n)
{
	const Play *p = VIER_(n) ? &g->four.play : &g->mill.play;
	if (WORTE_(n)) { card_draw(&g->cards); return; }
	whole = 1; rect(0, -TOP, W, GLASS_H, PAPER);
	if (!game_left(g)) {
		game_picture(n, 120, 36, 3, SLATE, PAPER); wrap(120, 90, 210, 25, "Für heute ist genug gespielt.", &F18, INK); if (p->run == 1) wrap(120, 148, 210, 25, "Das Spiel bleibt so stehen.", &F18, SLATE);
		button(50, 194, 140, 48, "Gut", INK, WHITE); return;
	}
	if (game_page == G_HELP) game_rules(n); else if (game_page != G_RUN) game_front(n); else if (VIER_(n)) four_draw(&g->four); else if (MIT_MUEHLE) mill_draw(&g->mill);
}
static int game_pressed(Games *g, int n, int x, int y)
{
	Play *p = VIER_(n) ? &g->four.play : &g->mill.play;
	if (WORTE_(n)) { card_tap(&g->cards, x, y); return 0; }
	if (!game_left(g)) return y >= 180;
	if (game_page == G_RUN) { if (VIER_(n)) four_tap(&g->four, x, y); else if (MIT_MUEHLE) mill_tap(&g->mill, x, y); return 0; }
	if (game_page == G_HELP) {
		if (y < 190) return 0;
		if (MIT_MUEHLE && !n && game_help < COUNT(MILL_HELP) - 1) { game_help++; return 0; }
		p->seen = 1; game_page = p->run ? G_WAITS : G_NEW; return 0;
	}
	if (y < 36) { if (x >= 170) { game_page = G_HELP; game_help = 0; } return 0; }
	if (game_page == G_WAITS) { if (y >= 80 && y < 156) game_page = G_RUN; else if (y >= 162 && y < 224) game_page = G_NEW; return 0; }
	if (y >= 40 && y < 92) new_solo = x >= 120;
	else if (y >= 122 && y < 176) { if (new_solo) new_level = x / 80 > 2 ? 2 : x / 80; }
	else if (y >= 188) { p->solo = (uint8_t)new_solo; p->level = (uint8_t)new_level; if (VIER_(n)) four_new(&g->four); else if (MIT_MUEHLE) mill_new(&g->mill); game_page = G_RUN; game_from = M_NONE; think = fall = 0; }
	return 0;
}
static int game_tap(Games *g, int n, int x, int y)       /* 1: this page is left. A finger that touches twice does not press the button of the next page */
{
	int was = game_page * 64 + game_help * 8 + card_page, r;
	if (ms - page_at < 350) return 0;
	r = game_pressed(g, n, x, y); if (was != game_page * 64 + game_help * 8 + card_page) page_at = ms;
	return r;
}
static void game_tick(Games *g, int n, int sec)          /* sec: seconds since the last call. The watch thinks in small parts */
{
	int go; if (WORTE_(n) || !MIT_BRETT) return;
	if (game_left(g) && g->used < 60000) { g->used = (uint16_t)(g->used + sec); if (!game_left(g)) { think = fall = 0; dirty = 1; } }
	if (!game_left(g) || game_page != G_RUN) return;
	if (MIT_VIER && fall) four_fall(&g->four);
	go = VIER_(n) ? g->four.play.run == 1 && g->four.play.solo && g->four.turn : g->mill.play.run == 1 && g->mill.play.solo && g->mill.men.turn;
	if (!go) return;
	if (!think) { think = 1; think_at = ms; if (VIER_(n)) four_ponder(&g->four); else if (MIT_MUEHLE) mill_ponder(&g->mill, g->mill.play.level); return; }
	if (!(VIER_(n) ? four_think(F_TICK) : MIT_MUEHLE ? mill_think(M_TICK) : 0) || ms - think_at < 700 || fall) return;      /* a move of the watch must be seen, so it is not too fast */
	think = 0; if (VIER_(n)) four_let(&g->four, F_ORDER[ft.mv[0]]); else if (MIT_MUEHLE) mill_move(&g->mill, mt.mv[0] >> 5 & 31, mt.mv[0] & 31);
	dirty = 1;
}
static void game_setup(const Games *g, int r)            /* for the parents: two rows, the first one is row r of the page */
{
	char b[16]; put(num(b, GAMEMIN[g->limit]), " min"); row(r, "Spielzeit am Tag", g->limit ? b : "ohne Grenze"); put(num(b, (g->used + 59) / 60), " min"); row(r + 1, "Heute gespielt", b);
	if (!r) wrap(120, 164, 214, 21, "Mühle und Vier in einer Reihe teilen sich diese Zeit. Codewörter zählt nicht.", &F14, MIST);
}
static void game_setup_tap(Games *g, int i) { if (i == 0) g->limit = (g->limit + 1) & 3; }        /* i: counted from that row */
