/* Checks the games: the rules against a second, slow way to count them, whole games by chance, the saved state, the limit of the day, the secret
 * of the map. Writes pictures to build. Built like test.c, with sim/test_spiele.c instead.  test_spiele [GAMES]
 * Time in instructions: test_spiele.py . 2 3 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "../core/owl.c"
static uint32_t T, M = 1000; static int shotn, bad;
static uint16_t seen[W * GLASS_H];                       /* what the screen shows if only the parts that owl.c names are sent */
static void go(uint32_t ds, uint32_t dm)
{
	int x, y, w, h; T += ds; M += dm; os_tick(T, M); if (!os_dirty()) return;
	while (os_area(&x, &y, &w, &h)) for (int j = y + TOP; j < y + TOP + h; j++) memcpy(seen + j * W + x, glass + j * W + x, (size_t)w * 2);
	if (memcmp(seen, glass, sizeof glass) && bad++ < 20) printf("FAIL: a part of the picture was not sent, page %d\n", screen);
}
static void at(int d, int h, int m) { T = (uint32_t)((9854 + d) * 86400 + h * 3600 + m * 60); go(0, 10); }
#define CHECK(c) do { if (!(c)) { if (bad++ < 20) printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)
static void tapp(int x, int y) { int was = game_page * 64 + game_help * 8 + card_page; os_touch(x, y, 1); os_touch(x, y, 0); go(0, 10); if (was != game_page * 64 + game_help * 8 + card_page) { was = screen; if (was == WORTE) { int p = card_page; os_touch(x, y, 1); os_touch(x, y, 0); go(0, 10); CHECK(card_page == p); } go(0, 400); } }
static void press(void) { os_home(1); go(0, 50); os_home(0); go(0, 10); }
static void home(void) { if (screen == HOME && up_from(HOME) == MENU) tapp(120, 100); else press(); }      /* from the clock to the menu it is a tap, there the button switches the light off */
static void shot(const char *n) { char f[99]; sprintf(f, "build/sp%02d_%s.ppm", shotn++, n); FILE *o = fopen(f, "wb"); fprintf(o, "P6 240 %d 255\n", GLASS_H);
	for (int j = 0; j < W * GLASS_H; j++) { int c = glass[j], r = c >> 11, g = c >> 5 & 63, b = c & 31; fputc(r << 3 | r >> 2, o); fputc(g << 2 | g >> 4, o); fputc(b << 3 | b >> 2, o); } fclose(o); }
#define MG (&sv.games.mill)
#define FG (&sv.games.four)
#define KG (&sv.games.cards)
#ifndef SETPAGE
#define SETPAGE 10                                       /* the page of the parents with the time for the games */
#endif
static void page(int n) { while (screen != HOME) home(); home(); CHECK(screen == MENU); game_open(&sv.games, n); screen = MUEHLE + n; dirty = 1; go(0, 10); go(0, 400); }

/* ---------- the difference of two colours, CIEDE2000, for normal eyes (0) or without red, green or blue cones (Machado 2009). As in test.c for Farbcode ---------- */
static void lab_of(int c, int eye, double *o)
{
	static const double M[4][9] = {{1, 0, 0, 0, 1, 0, 0, 0, 1}, {.152286, 1.052583, -.204868, .114503, .786281, .099216, -.003882, -.048116, 1.051998}, {.367322, .860646, -.227968, .280085, .672501, .047413, -.011820, .042940, .968881}, {1.255528, -.076749, -.178779, -.078411, .930809, .147602, .004733, .691367, .303900}};
	static const double X[9] = {.4339, .3762, .1899, .2126729, .7151522, .0721750, .0177570, .1094744, .8727687}; double v[3] = {(c >> 11) / 31.0, (c >> 5 & 63) / 63.0, (c & 31) / 31.0}, l[3], f[3];
	for (int i = 0; i < 3; i++) v[i] = v[i] <= .04045 ? v[i] / 12.92 : pow((v[i] + .055) / 1.055, 2.4);
	for (int i = 0; i < 3; i++) { l[i] = M[eye][3 * i] * v[0] + M[eye][3 * i + 1] * v[1] + M[eye][3 * i + 2] * v[2]; l[i] = l[i] < 0 ? 0 : l[i] > 1 ? 1 : l[i]; }
	for (int i = 0; i < 3; i++) { double t = X[3 * i] * l[0] + X[3 * i + 1] * l[1] + X[3 * i + 2] * l[2]; f[i] = t > 216.0 / 24389 ? cbrt(t) : (24389.0 / 27 * t + 16) / 116; }
	o[0] = 116 * f[1] - 16; o[1] = 500 * (f[0] - f[1]); o[2] = 200 * (f[1] - f[2]);
}
static double colour_gap(int c1, int c2, int eye)
{
	const double R = 3.14159265358979 / 180; double p[3], q[3]; lab_of(c1, eye, p); lab_of(c2, eye, q);
	double cm = pow((hypot(p[1], p[2]) + hypot(q[1], q[2])) / 2, 7), g = 1.5 - .5 * sqrt(cm / (cm + 6103515625.0)), a = hypot(p[1] * g, p[2]), b = hypot(q[1] * g, q[2]), h1 = atan2(p[2], p[1] * g) / R, h2 = atan2(q[2], q[1] * g) / R;
	if (h1 < 0) h1 += 360;
	if (h2 < 0) h2 += 360;
	double dh = h2 - h1, hm = (h1 + h2) / 2; if (dh > 180) { dh -= 360; hm += 180; } else if (dh < -180) { dh += 360; hm += 180; }
	double L = (p[0] + q[0]) / 2 - 50, C = (a + b) / 2, H_ = 2 * sqrt(a * b) * sin(dh / 2 * R), t = 1 - .17 * cos((hm - 30) * R) + .24 * cos(2 * hm * R) + .32 * cos((3 * hm + 6) * R) - .2 * cos((4 * hm - 63) * R), c7 = pow(C, 7);
	double x = (q[0] - p[0]) / (1 + .015 * L * L / sqrt(20 + L * L)), y = (b - a) / (1 + .045 * C), z = H_ / (1 + .015 * C * t), rt = -2 * sqrt(c7 / (c7 + 6103515625.0)) * sin(60 * exp(-(hm - 275) / 25 * (hm - 275) / 25) * R);
	return sqrt(x * x + y * y + z * z + rt * y * z);
}

/* ---------- Mühle, the slow way: a board of 7 x 7 places and a list of what lies next to what ---------- */
typedef struct { int b[24], hand[2], turn, take; } Slow;
static int PX[24], PY[24], LINES[16][3], NEAR_[24][24];
static void slow_board(void)
{
	static const char *const MAP[] = {"0..1..2", ".8.9.a.", "..ghi..", "7fn.jb3", "..mlk..", ".e.d.c.", "6..5..4"}; int n = 0;
	for (int y = 0; y < 7; y++) for (int x = 0; x < 7; x++) { char c = MAP[y][x]; if (c == '.') continue; int p = c <= '9' ? c - '0' : c - 'a' + 10; PX[p] = x; PY[p] = y; }
	for (int i = 0; i < 24; i++) { int x, y; mill_place(i, &x, &y); CHECK(x == PX[i] && y == PY[i]); }
	/* a line: three points one behind the other in a row or a column, nothing between them but the drawn line. The middle row and column have two lines each */
	for (int k = 0; k < 2; k++) for (int r = 0; r < 7; r++) { int q[7], m = 0; for (int s = 0; s < 7; s++) for (int i = 0; i < 24; i++) if ((k ? PX[i] : PY[i]) == r && (k ? PY[i] : PX[i]) == s) q[m++] = i;
		CHECK(m == (r == 3 ? 6 : 3)); for (int j = 0; j < m; j += 3) { for (int i = 0; i < 3; i++) LINES[n][i] = q[j + i]; NEAR_[q[j]][q[j + 1]] = NEAR_[q[j + 1]][q[j]] = NEAR_[q[j + 1]][q[j + 2]] = NEAR_[q[j + 2]][q[j + 1]] = 1; n++; } }
	CHECK(n == 16);
}
static int slow_mill(const Slow *s, int p) { for (int i = 0; i < 16; i++) { int in = 0, same = 0; for (int k = 0; k < 3; k++) { in |= LINES[i][k] == p; same += s->b[LINES[i][k]] == s->b[p]; } if (in && same == 3 && s->b[p]) return 1; } return 0; }
static int slow_n(const Slow *s, int who) { int n = 0; for (int i = 0; i < 24; i++) n += s->b[i] == who + 1; return n; }
static int slow_may(const Slow *s, int from, int to)     /* one action, points or 24 */
{
	int me = s->turn + 1, n = slow_n(s, s->turn);
	if (s->take) { if (to != 24 || from > 23 || s->b[from] != 3 - me) return 0; if (!slow_mill(s, from)) return 1; for (int i = 0; i < 24; i++) if (s->b[i] == 3 - me && !slow_mill(s, i)) return 0; return 1; }
	if (to > 23 || s->b[to]) return 0;
	if (s->hand[s->turn]) return from == 24;
	return from < 24 && s->b[from] == me && (n == 3 || NEAR_[from][to]);
}
static void slow_do(Slow *s, int from, int to)
{
	int me = s->turn + 1; if (s->take) { s->b[from] = 0; s->take = 0; s->turn ^= 1; return; }
	if (from == 24) s->hand[s->turn]--; else s->b[from] = 0;
	s->b[to] = me; if (slow_mill(s, to)) s->take = 1; else s->turn ^= 1;
}
static int slow_same(const Slow *s, const Men *p) { for (int i = 0; i < 24; i++) if (s->b[i] != (p->s[0] >> i & 1 ? 1 : p->s[1] >> i & 1 ? 2 : 0)) return 0; return s->hand[0] == p->hand[0] && s->hand[1] == p->hand[1] && s->turn == p->turn && s->take == p->take && p->n[0] == slow_n(s, 0) && p->n[1] == slow_n(s, 1); }
static int why[5], ends[4];
static void mill_games(int games)
{
	static Slow past[3000]; static Mill g; long acts = 0, backs = 0; int longest = 0;
	for (int k = 0; k < games; k++) {
		Slow s; memset(&s, 0, sizeof s); s.hand[0] = s.hand[1] = 9; memset(&g, 0, sizeof g); mill_new(&g); int np = 1, calm = 0, end = 0, len = 0; past[0] = s; Slow old = s; int oldn = 1, oldcalm = 0; int smart = k % 4;
		while (!end) {
			int mv[600][2], n = 0; CHECK(mill_ok(&g) && g.play.run == 1);
			for (int f = 0; f <= 24; f++) for (int t = 0; t <= 24; t++) {      /* the list of all actions must be the same */
				int a = slow_may(&s, f, t), b = 0; const Men *p = &g.men;
				if (p->take) b = t == 24 && f < 24 && mill_prey(p) >> f & 1; else if (t < 24) b = p->hand[p->turn] ? f == 24 && mill_goals(p, 24) >> t & 1 : f < 24 && mill_able(p) >> f & 1 && mill_goals(p, f) >> t & 1;
				CHECK(a == b); if (a) { mv[n][0] = f; mv[n++][1] = t; } }
			{ Spot sp; int m = 0; sp.p = g.men; mill_spot(&sp, 0, 0, 0); while (mill_next(&sp)) { m++; CHECK(slow_may(&s, bit_no(sp.from), bit_no(sp.to))); } CHECK(m == n); }        /* and the watch looks at each of them once */
			CHECK(n > 0); if (!n) return;
			int c = (int)rnd((uint32_t)n);
			if (smart && !s.take) for (int i = 0; i < n; i++) { Slow z = s; slow_do(&z, mv[i][0], mv[i][1]); if (z.take && rnd(4) < (uint32_t)smart) { c = i; break; } }       /* chance alone closes few mills */
			if (!s.take) { old = s; oldn = np; oldcalm = calm; }
			int take = s.take, move = mv[c][0] < 24 && !take; mill_move(&g, mv[c][0], mv[c][1]); slow_do(&s, mv[c][0], mv[c][1]); acts++; len++;
			if (take) calm = 0; else if (move) calm++;
			CHECK(slow_same(&s, &g.men));
			if (!s.take) {
				int h = s.hand[s.turn], n2 = slow_n(&s, s.turn), can = 0, same = 1; for (int f = 0; f <= 24; f++) for (int t = 0; t < 24; t++) can |= slow_may(&s, f, t);
				for (int i = 0; i < np; i++) same += !memcmp(&past[i], &s, sizeof s); past[np++] = s;
				end = n2 + h < 3 ? 1 + !s.turn + 4 : !can ? 1 + !s.turn + 8 : calm >= 50 ? 15 : same >= 3 ? 19 : 0;
				CHECK(g.play.end == end);
			} else CHECK(!g.play.end);
			if (!end && !rnd(12) && g.play.back) { mill_back(&g); s = old; np = oldn; calm = oldcalm; backs++; CHECK(slow_same(&s, &g.men) && g.calm == calm && !g.play.back); }
		}
		CHECK(g.play.run == 2 && !g.play.back && mill_ok(&g)); why[end >> 2]++; ends[end & 3]++; if (len > longest) longest = len;
	}
	printf("Mühle: %d games, %ld actions, %ld steps back, the longest %d. White won %d, black %d, draws %d. Two stones %d, no move %d, long without a mill %d, repeated %d\n", games, acts, backs, longest, ends[1], ends[2], ends[3], why[1], why[2], why[3], why[4]);
	CHECK(why[1] && why[2] && why[3] && why[4]);
}
static void mill_watch(int games)                        /* the watch only makes moves that are allowed, in every strength, and knows the end of a game */
{
	static Mill g; int most = 0;
	for (int k = 0; k < games; k++) {
		Slow s; memset(&s, 0, sizeof s); s.hand[0] = s.hand[1] = 9; memset(&g, 0, sizeof g); mill_new(&g);
		while (g.play.run == 1) {
			int n = 0; mill_ponder(&g, g.men.turn ? k % 3 : (int)rnd(3)); while (!mill_think(M_TICK)) n++; if (n > most) most = n;
			int f = mt.mv[0] >> 5 & 31, t = mt.mv[0] & 31; CHECK(slow_may(&s, f, t)); if (!slow_may(&s, f, t)) return; mill_move(&g, f, t); slow_do(&s, f, t);
		}
	}
	printf("Mühle: %d games of the watch against itself, never more than %d ticks for a move\n", games, most + 1); CHECK(most <= M_WORK / M_TICK + 2);
}

/* ---------- Vier in einer Reihe, the slow way ---------- */
static int slow_four(int b[6][7], int who) { static const int D[4][2] = {{0, 1}, {1, 0}, {1, 1}, {1, -1}}; for (int r = 0; r < 6; r++) for (int c = 0; c < 7; c++) for (int d = 0; d < 4; d++) { int n = 0; for (int k = 0; k < 4; k++) { int y = r + k * D[d][0], x = c + k * D[d][1]; n += y >= 0 && y < 6 && x >= 0 && x < 7 && b[y][x] == who; } if (n == 4) return 1; } return 0; }
static int slow_drop(int b[6][7], int c, int who) { int r = 0; while (r < 6 && b[r][c]) r++; if (r < 6) b[r][c] = who; return r; }
static int slow_wins(int b[6][7], int who) { int m = 0; for (int c = 0; c < 7; c++) { int r = slow_drop(b, c, who); if (r > 5) continue; if (slow_four(b, who)) m |= 1 << c; b[r][c] = 0; } return m; }
static void four_games(int games)
{
	static Four g; int e[4] = {0}, known = 0, saved = 0; long moves = 0, backs = 0;
	for (int k = 0; k < games; k++) {
		int b[6][7], old[6][7], n = 0, end = 0; memset(b, 0, sizeof b); memset(&g, 0, sizeof g); four_new(&g); g.play.level = 2;
		while (!end) {
			int who = n % 2 + 1, c; CHECK(four_ok(&g) && g.turn == n % 2 && g.play.run == 1);
			int win = slow_wins(b, who), stop = slow_wins(b, 3 - who);
			if ((win || stop) && !rnd(4)) {              /* the strong watch must see it, and it may not fall for luck */
				four_ponder(&g); while (!four_think(F_TICK)) ; c = F_ORDER[ft.mv[0]];
				if (win) { known++; CHECK(win >> c & 1); } else { saved++; CHECK(stop >> c & 1); }
			}
			{ uint64_t me = four_set(g.s[g.turn]), all = me | four_set(g.s[!g.turn]), w = four_gaps(me) & (all + F_ROWS) & F_ALL; for (c = 0; c < 7; c++) CHECK((w >> 7 * c & 63 ? 1 : 0) == (win >> c & 1)); }
			do c = (int)rnd(7); while (four_high(&g, c) == 6);
			if (rnd(3) && win) for (c = 0; !(win >> c & 1); c++) ; else if (rnd(3) && stop) for (c = 0; !(stop >> c & 1); c++) ;
			memcpy(old, b, sizeof b); int r = slow_drop(b, c, who); CHECK(r < 6); four_move(&g, c); n++; moves++;
			for (int y = 0; y < 6; y++) for (int x = 0; x < 7; x++) CHECK(four_at(&g, x, y) == b[y][x]);
			end = slow_four(b, who) ? who : n == 42 ? 3 : 0; CHECK(g.play.end == end);
			if (!end && !rnd(10)) { four_back(&g); memcpy(b, old, sizeof b); n--; backs++; for (int y = 0; y < 6; y++) for (int x = 0; x < 7; x++) CHECK(four_at(&g, x, y) == b[y][x]); CHECK(!g.play.back); }
		}
		CHECK(four_ok(&g) && g.play.run == 2); e[end]++;
		if (end < 3) { uint64_t l = four_lines(four_set(g.s[end - 1])); int m = 0; for (int y = 0; y < 6; y++) for (int x = 0; x < 7; x++) if (l >> (7 * x + y) & 1) { m++; CHECK(b[y][x] == end); } CHECK(m >= 4); }
	}
	printf("Vier: %d games, %ld stones, %ld steps back. Yellow won %d, red %d, draws %d. The strong watch had to win %d times and to stop %d times\n", games, moves, backs, e[1], e[2], e[3], known, saved); CHECK(e[1] && e[2] && e[3] && known > games / 10 && saved > games / 10);
}
static void four_watch(int games)                        /* whole games of the strong watch against a player who looks two moves ahead: no win missed, none let pass that could be stopped */
{
	static Four g; int e[4] = {0}, most = 0;
	for (int k = 0; k < games; k++) {
		int b[6][7]; memset(b, 0, sizeof b); memset(&g, 0, sizeof g); four_new(&g);
		while (g.play.run == 1) {
			int who = g.turn + 1, win = slow_wins(b, who), stop = slow_wins(b, 3 - who), strong = (who == 1) == (k & 1), c, n = 0;
			g.play.level = (uint8_t)(strong ? 2 : k % 3); four_ponder(&g); while (!four_think(F_TICK)) n++; c = F_ORDER[ft.mv[0]]; if (n > most) most = n; CHECK(four_high(&g, c) < 6);
			if (strong && win) CHECK(win >> c & 1); else if (strong && stop) CHECK(stop >> c & 1);
			slow_drop(b, c, who); four_move(&g, c);
		}
		e[g.play.end == 3 ? 3 : (g.play.end == 1) == (k & 1) ? 1 : 2]++;
	}
	printf("Vier: the strong watch in %d games: won %d, lost %d, draws %d, never more than %d ticks for a move\n", games, e[1], e[2], e[3], most + 1); CHECK(most <= F_WORK / F_TICK + 1);
}

/* ---------- Codewörter ---------- */
static void cards_all(void)
{
	static Cards c; memset(&c, 0, sizeof c); int fewest = 99, spread = 0;
	for (int s = 0; s < 4; s++) for (int t = 2; t < 5; t++) for (int b = 0; b < 6; b++) {
		int n = K_W[s] * K_H[s], first[5] = {0}, where[36] = {0}, runs = 6000, k = 0; c.size = (uint8_t)s; c.teams = (uint8_t)t; c.bombs = (uint8_t)b; double chi = 0;
		for (int i = 0; i < runs; i++) {
			int m[6] = {0}; card_new(&c); CHECK(card_ok(&c)); for (int j = 0; j < 36; j++) { CHECK(c.card[j] <= K_BOMB && (j < n || !c.card[j])); if (j < n) m[c.card[j]]++; }
			CHECK(c.first >= 1 && c.first <= t && m[K_BOMB] == b); k = m[c.first] - 1; for (int j = 1; j < 5; j++) CHECK(m[j] == (j > t ? 0 : k + (j == c.first))); CHECK(k >= 1 && m[0] >= 1);
			if (m[0] < fewest) fewest = m[0]; first[c.first]++; for (int j = 0; j < n; j++) where[j] += c.card[j] == 1;
		}
		for (int j = 1; j <= t; j++) chi += pow(first[j] - runs / (double)t, 2) / (runs / (double)t); CHECK(chi < 20);
		{ double p = (k + 1.0 / t) / n, e = runs * p, z = 0; for (int j = 0; j < n; j++) z += pow(where[j] - e, 2) / (e * (1 - p)); z = (z - n) / sqrt(2.0 * n); if (z > spread) spread = (int)z; CHECK(z < 6); }       /* every place gets the first team equally often */
		if (b == 1) printf("%s%dx%d, %d teams: %d and %d, neutral %d", t == 2 ? "Codewörter " : "; ", K_W[s], K_H[s], t, k + 1, k, n - b - k * t - 1); if (b == 1 && t == 4) puts("");
	}
	for (int i = 0; i < 4; i++) { static const char *const E[] = {"normal eyes", "without red", "without green", "without blue"}; double least = 999; int x = 0, y = 0; for (int a = 0; a < 6; a++) for (int b = 0; b < a; b++) { double d = colour_gap(RGB(K_COL[a]), RGB(K_COL[b]), i); if (d < least) { least = d; x = b; y = a; } } printf("Codewörter colours, %s: smallest difference %.1f (%d and %d)\n", E[i], least, x, y); CHECK(least >= 20); }
	{ double least = 99; for (int i = 0; i < 6; i++) { uint16_t a = RGB(K_COL[i]), b = i == K_BOMB ? WHITE : card_ink(i); double l[2]; for (int k = 0; k < 2; k++) { double o[3]; lab_of(k ? b : a, 0, o); l[k] = o[0] > 8 ? pow((o[0] + 16) / 116, 3) : o[0] / 903.3; } double q = (l[0] > l[1] ? l[0] + .05 : l[1] + .05) / (l[0] > l[1] ? l[1] + .05 : l[0] + .05); if (q < least) least = q; } printf("Codewörter: signs on their colours at least %.1f to 1\n", least); CHECK(least >= 3); }
}
static uint16_t keep_[W * GLASS_H];
static void keep(void) { memcpy(keep_, glass, sizeof glass); }
static int same(void) { return !memcmp(keep_, glass, sizeof glass); }
static void cards_page(void)
{
	page(2); CHECK(screen == WORTE && card_page == 2); shot("codewort_einstellen"); tapp(200, 90); CHECK(KG->teams == 3); tapp(200, 135); tapp(200, 135); CHECK(KG->bombs == 3); shot("codewort_drei_teams"); tapp(100, 135); tapp(100, 135); tapp(100, 90); CHECK(KG->teams == 2 && KG->bombs == 1);
	tapp(120, 225); CHECK(KG->run && card_page == 3); shot("codewort_beginnt"); tapp(120, 225); CHECK(!card_page); shot("codewort_neutral"); keep();
	{ Cards a = *KG; for (int i = 0; i < 50; i++) { uint8_t z = KG->card[i % 25], q = KG->card[(i * 7 + 3) % 25]; KG->card[i % 25] = q; KG->card[(i * 7 + 3) % 25] = z; dirty = 1; go(0, 10); CHECK(same()); } *KG = a; }      /* nothing on the page for all tells anything about the map */
	os_touch(80, 235, 1); go(0, 10); CHECK(!same()); shot("codewort_geheim"); for (int i = 0; i < 100; i++) { os_touch(80, 235, 1); go(0, 30); CHECK(!same()); } os_touch(80, 235, 0); go(0, 10); CHECK(same());
	os_touch(80, 235, 1); go(0, 10); os_touch(80, 100, 1); go(0, 10); os_touch(80, 100, 0); go(0, 10); CHECK(same());                /* a finger that slides away */
	os_touch(80, 235, 1); go(0, 10); CHECK(!same()); os_home(1); go(0, 10); os_home(0); go(0, 10); CHECK(screen == TOOLS); os_touch(80, 235, 0); go(0, 10); page(2); CHECK(!card_page); CHECK(same());
	os_touch(200, 235, 1); go(0, 10); CHECK(same()); os_touch(200, 235, 0); go(0, 10); CHECK(card_page == 1); go(0, 400); shot("codewort_frage"); tapp(60, 170); CHECK(!card_page && same());
	{ Cards a = *KG; int n = 0; for (int i = 0; i < 25; i += 3) { int s = card_size(KG); tapp(card_x(KG) + i % 5 * s + s / 2, card_y(KG) + i / 5 * s + s / 2); n++; CHECK(KG->card[i] == a.card[i] + K_GONE); } CHECK(n == 9); shot("codewort_offen"); os_touch(80, 235, 1); go(0, 10); shot("codewort_offen_geheim"); os_touch(80, 235, 0); go(0, 10);
	  tapp(card_x(KG) + 5, card_y(KG) + 5); CHECK(KG->card[0] == a.card[0]); CHECK(card_ok(KG)); }
	for (int s = 0; s < 4; s++) for (int t = 2; t < 5; t++) { char nm[40]; KG->size = (uint8_t)s; KG->teams = (uint8_t)t; KG->bombs = (uint8_t)(t == 4 ? 5 : t - 1); card_new(KG); card_page = 0; os_touch(80, 235, 1); go(0, 10); sprintf(nm, "geheim_%dx%d_%d", K_W[s], K_H[s], t); if (t != 3) shot(nm); os_touch(80, 235, 0); go(0, 10); if (s == 3 && t == 4) shot("neutral_6x6");
		for (int i = 0; i < card_all(KG); i++) { int a = KG->card[i], z = card_size(KG); tapp(card_x(KG) + i % K_W[s] * z + z / 2, card_y(KG) + i / K_W[s] * z + z / 2); CHECK(KG->card[i] == a + K_GONE); } }
	{ int u = sv.games.used; go(3, 3000); go(1, 1000); CHECK(sv.games.used == u); }
}

/* ---------- through the glass, like a child ---------- */
static void restart(void) { static uint8_t k[sizeof(Save)]; int n = os_save_size(); memcpy(k, os_save(), (size_t)n); os_init(rnd_s); memcpy(os_save(), k, (size_t)n); CHECK(os_loaded() && !memcmp(k, os_save(), (size_t)n)); }
static void mill_tapp(int p) { int x, y; mill_place(p, &x, &y); tapp(M_X + x * M_STEP + (int)rnd(17) - 8, M_Y + y * M_STEP + (int)rnd(17) - 8); }
static void mill_child(void)                             /* one action, by chance */
{
	const Men *p = &MG->men; uint32_t t; int i, k;
	if (!p->take && !p->hand[p->turn]) { do i = (int)rnd(24); while (!(mill_able(p) >> i & 1)); mill_tapp(i); CHECK(game_from == i); t = mill_goals(p, i); } else t = mill_touch(p);
	do k = (int)rnd(24); while (!(t >> k & 1));
	mill_tapp(k);
}
static void wait_watch(void) { int n = 0; while (sv.games.mill.play.run == 1 && screen == MUEHLE && MG->play.solo && MG->men.turn && n++ < 200) go(0, 40); while (screen == VIER && FG->play.run == 1 && ((FG->play.solo && FG->turn) || fall) && n++ < 200) go(0, 40); while (fall && n++ < 200) go(0, 40); CHECK(n < 60); }
static void start(int solo, int level) { if (game_page == G_WAITS) tapp(120, 190); CHECK(game_page == G_NEW); tapp(solo ? 180 : 60, 60); if (solo) tapp(40 + level * 80, 150); tapp(120, 220); CHECK(game_page == G_RUN); }
static void pages(void)
{
	page(0); CHECK(screen == MUEHLE && game_page == G_HELP); for (int i = 0; i < COUNT(MILL_HELP); i++) { char n[20]; sprintf(n, "muehle_regel%d", i + 1); shot(n); tapp(120, 225); } CHECK(game_page == G_NEW && MG->play.seen); shot("muehle_start"); tapp(180, 60); shot("muehle_start_uhr");
	tapp(200, 0); CHECK(game_page == G_HELP); for (int i = 0; i < COUNT(MILL_HELP); i++) tapp(120, 225); start(0, 0); shot("muehle_leer");
	{ static const int S[] = {9, 7, 1, 15, 17}; for (int i = 0; i < 4; i++) mill_tapp(S[i]); shot("muehle_setzen"); mill_tapp(S[4]); CHECK(MG->men.take); shot("muehle_nehmen"); tapp(120, 240); CHECK(!MG->men.take && !(MG->men.s[0] >> 17 & 1) && !MG->play.back); mill_tapp(17); mill_tapp(15); CHECK(MG->gone == 15); shot("muehle_genommen"); }
	home(); CHECK(screen == TOOLS); restart(); page(0); CHECK(game_page == G_WAITS); shot("muehle_wartet"); tapp(120, 118); CHECK(game_page == G_RUN && MG->gone == 15);
	while (MG->men.hand[0] || MG->men.hand[1] || MG->men.take) { mill_child(); if (MG->play.run != 1) { MG->play.run = 0; game_page = G_NEW; start(0, 0); } } shot("muehle_ziehen"); { int i; for (i = 0; !(mill_able(&MG->men) >> i & 1); i++) ; mill_tapp(i); shot("muehle_wohin"); mill_tapp(i); CHECK(game_from == M_NONE); }
	{ Men j = {{0x000085, 0x120A20}, {0, 0}, {3, 5}, 0, 0}; MG->men = MG->men0 = j; MG->calm = MG->calm0 = 0; dirty = 1; go(0, 10); shot("muehle_springen"); mill_tapp(0); shot("muehle_springen2"); mill_tapp(0); }
	for (int k = 0; k < 6; k++) {                        /* whole games by tapping, against the watch in all strengths, leaving the page now and then */
		int solo = k < 3; if (screen != MUEHLE || game_page != G_NEW) { page(0); } start(solo, k % 3); int n = 0;
		while (MG->play.run == 1 && n++ < 2000) { if (MG->play.solo && MG->men.turn) { if (n < 30 && k == 1) { tapp(120, 118); } if (k == 2 && n > 9 && n < 12) shot("muehle_uhr_denkt"); if (!rnd(6)) { go(0, 20); go(0, 20); home(); restart(); page(0); tapp(120, 118); CHECK(game_page == G_RUN); } wait_watch(); } else mill_child(); if (!rnd(9) && MG->play.back && MG->play.run == 1) { int m = MG->men.turn; tapp(120, 240); CHECK(!MG->play.back && (!MG->play.solo || !MG->men.turn)); (void)m; } }
		CHECK(MG->play.run == 2); { char nm[40]; sprintf(nm, "muehle_ende_%d_%d", MG->play.end & 3, MG->play.end >> 2); shot(nm); } restart(); if (k & 1) { page(0); CHECK(game_page == G_NEW); } else { screen = MUEHLE; game_page = G_RUN; tapp(183, 240); CHECK(game_page == G_NEW && !MG->play.run); }
	}
	for (int e = 0; e < 3; e++) { MG->play.run = 2; MG->play.solo = (uint8_t)(e < 2); MG->play.end = "\012\011\023"[e]; game_page = G_RUN; dirty = 1; go(0, 10); shot("muehle_ende"); } MG->play.run = 0; MG->play.end = 0; MG->play.solo = 1;

	page(1); CHECK(screen == VIER && game_page == G_HELP); shot("vier_regel"); tapp(120, 225); CHECK(game_page == G_NEW); shot("vier_start"); start(1, 1); shot("vier_leer");
	tapp(3 * 34 + 17, 60); CHECK(fall == 4); for (int i = 0; i < 9; i++) { go(0, 25); if (i == 3 || i == 6) shot("vier_faellt"); } go(0, 700); wait_watch(); shot("vier_uhr"); CHECK(FG->play.back == 2); tapp(120, 240); CHECK(!FG->play.back && !four_set(FG->s[0]) && !four_set(FG->s[1]) && !FG->turn);
	for (int k = 0; k < 24; k++) {
		int solo = k % 4 != 3; if (screen != VIER || game_page != G_NEW) page(1); start(solo, k % 3); int n = 0;
		while (FG->play.run == 1 && n++ < 400) {
			int c; if (FG->play.solo && FG->turn) { if (!rnd(6)) { go(0, 20); go(0, 20); home(); restart(); page(1); tapp(120, 118); CHECK(game_page == G_RUN && !fall); } wait_watch(); continue; }
			do c = (int)rnd(7); while (four_high(FG, c) == 6); int h = four_high(FG, c); tapp(c * 34 + 2 + (int)rnd(31), (int)rnd(238) - 20); CHECK(four_high(FG, c) == h + 1 && fall == c + 1);
			for (int i = 0; fall && i < 40; i++) go(0, 10 + rnd(60)); CHECK(!fall); if (FG->play.solo) { think = 0; } keep(); dirty = 1; draw(); dirty = 0; CHECK(same());        /* the parts that were drawn while it fell give the same picture as a new one */
			if (n == 5 && k == 3) shot("vier_zu_zweit"); if (!rnd(9) && FG->play.back && FG->play.run == 1) { tapp(120, 240); CHECK(!FG->play.back); }
		}
		CHECK(FG->play.run == 2); wait_watch(); if (k < 8) { char nm[40]; sprintf(nm, "vier_ende%d", FG->play.end); shot(nm); } if (k & 1) { restart(); page(1); CHECK(game_page == G_NEW); } else { tapp(120, 240); CHECK(game_page == G_NEW); }
	}
	{ static const uint8_t F[2][7] = {{0x2B, 0x14, 0x33, 0x0C, 0x15, 0x33, 0x2A}, {0x14, 0x2B, 0x0C, 0x33, 0x2A, 0x0C, 0x15}}; memcpy(FG->s, F, sizeof F); FG->play.end = 3; FG->play.run = 2; FG->turn = 0; FG->last[0] = 6; game_page = G_RUN; dirty = 1; go(0, 10); shot("vier_unentschieden"); FG->play.run = 0; }
}
static void limits(void)
{
	os_init(4); at(20, 9, 0); page(0); CHECK(sv.games.limit == 2); MG->play.seen = 1; page(0); start(0, 0); mill_child(); int s = 0; for (; s < 4000 && game_left(&sv.games); s++) { if (s % 60 == 0) mill_child(); go(1, 1000); if (screen == HOME) break; } printf("Games: the limit of 30 minutes came after %d s\n", s); CHECK(s >= 1795 && s <= 1805); go(0, 10); shot("genug");
	{ Mill a = *MG; tapp(120, 100); CHECK(screen == MUEHLE); tapp(120, 220); CHECK(screen == TOOLS); page(1); shot("genug_vier"); tapp(120, 100); CHECK(screen == VIER && !FG->play.run); page(2); CHECK(card_page == 2); tapp(120, 225); CHECK(card_page == 3); at(21, 9, 0); CHECK(!sv.games.used); page(0); CHECK(game_page == G_WAITS); tapp(120, 118); CHECK(game_page == G_RUN && !memcmp(&a, MG, sizeof a)); }
	for (int l = 0; l < 4; l++) { sv.games.limit = (uint8_t)l; sv.games.used = 0; page(l & 1); for (s = 0; s < 5000 && game_left(&sv.games); s++) { go(1, 1000); active_at = ms; } CHECK(l ? abs(s - GAMEMIN[l] * 60) < 6 : s == 5000); }
	sv.games.limit = 2; sv.games.used = 0; home(); for (int i = 0; i < 200; i++) go(1, 1000); CHECK(!sv.games.used);          /* only the pages of the two games count */
	screen = SETUP; setpage = SETPAGE; dirty = 1; go(0, 10); shot("eltern_spiele"); for (int i = 0; i < 4; i++) { tapp(120, 44 + (SETPAGE > 9 ? 2 : 0) * 39 + 20); CHECK(sv.games.limit == ((3 + i) & 3)); } screen = HOME;
	page(0); tapp(120, 118); at(21, 20, 5); CHECK(screen == HOME); screen = HOME;
}
static void broken(int n)                                /* a saved block with wrong bytes: nothing may crash, and the rest is kept */
{
	int kept = 0, whole_ = 0; os_init(9); at(8, 10, 0);
	for (int i = 0; i < n; i++) {
		at(8, 10, 0); game_reset(&sv.games); MG->play.seen = FG->play.seen = 1; page(0); start(1, 0); for (int k = 0; k < 40 && MG->play.run == 1; k++) { if (MG->men.turn) wait_watch(); else mill_child(); } screen = VIER; game_page = G_NEW; start(1, 0); for (int k = 0; k < 8 && FG->play.run == 1; k++) { if (FG->turn || fall) wait_watch(); else tapp((int)rnd(7) * 34 + 17, 100); } card_new(KG); screen = HOME;
		Games a = sv.games; int part = (int)rnd(3); uint8_t *p = part == 0 ? (uint8_t *)MG : part == 1 ? (uint8_t *)FG : (uint8_t *)KG; int len = part == 0 ? sizeof *MG : part == 1 ? sizeof *FG : sizeof *KG; for (int k = 1 + (int)rnd(3); k; k--) p[rnd((uint32_t)len)] = (uint8_t)(rnd(2) ? rnd(256) : rnd(9));
		CHECK(os_loaded()); if (part != 0) CHECK(!memcmp(&a.mill, MG, sizeof *MG)); if (part != 1) CHECK(!memcmp(&a.four, FG, sizeof *FG)); if (part != 2) CHECK(!memcmp(&a.cards, KG, sizeof *KG)); kept++; whole_ += !memcmp(&a, &sv.games, sizeof a);
		for (int g = 0; g < 3; g++) { page(g); if (game_page == G_WAITS && g < 2) tapp(120, 118); for (int k = 0; k < 25; k++) { tapp((int)rnd(240), (int)rnd(284) - 22); go(0, 400); } if (screen == PIN || screen == SETUP) screen = HOME; }
	}
	{ Games z; for (int i = 0; i < n * 20; i++) { uint8_t *p = (uint8_t *)&z; for (int k = 0; k < (int)sizeof z; k++) p[k] = (uint8_t)(rnd(3) ? rnd(3) : rnd(256)); game_check(&z); CHECK(z.limit < 4 && mill_ok(&z.mill) && four_ok(&z.four) && card_ok(&z.cards)); } }
	printf("Saved state: %d times wrong bytes in one game, the others stayed as they were\n", kept); (void)whole_;
}
int main(int argc, char **argv)
{
	int n = argc > 1 ? atoi(argv[1]) : 4000; os_init(4711); at(7, 10, 0); rnd_s = 20261225;
	slow_board(); mill_games(n); mill_watch(n / 40); four_games(n * 3); four_watch(n / 10); cards_all();
	os_init(5); at(7, 10, 0); sv.games.limit = 0; cards_page(); pages(); limits(); broken(n / 40);
	{ rect(0, -TOP, W, GLASS_H, INK); static const uint32_t C[] = {0x1F8A5B, 0x2C66D9, 0x6B4FC4}; for (int i = 0; i < 3; i++) { rect(i * 80, 30, 79, 90, RGB(C[i])); game_picture(i, i * 80 + 40, 65, 3, WHITE, RGB(C[i])); rect(i * 80, 130, 79, 60, RGB(C[i])); sign(20 + i, i * 80 + 40, 153, WHITE, RGB(C[i])); text(i * 80 + 40, 180, i == 1 ? "Vier" : i ? "Codewort" : GAMEN[i], &F14, WHITE, 1); text(i * 80 + 40, 110, i == 1 ? "Vier" : i ? "Codewort" : GAMEN[i], &F14, WHITE, 1); } shot("kacheln"); }
	printf("the block to be saved: %d bytes, %d of them for the games\n", os_save_size(), (int)sizeof(Games));
	printf(bad ? "%d checks FAILED\n" : "all checks passed\n", bad); return !!bad;
}
