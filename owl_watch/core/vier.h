/* Vier in einer Reihe for two children or against the watch. Included by spiele.h.
 * Seven columns with six places. A stone falls to the lowest free place of its column. In a set of places (64 bits) every column has seven
 * bits, the lowest place first, the seventh is always 0. So a shift by 1 goes up, by 7 to the right, by 6 and 8 along the diagonals */
#define F_COL 34                                         /* a column on the glass is so wide, a place so high */
#define F_X 1
#define F_Y 14
#define F_R 14
#define F_BAR 220                                        /* below it the button for the step back */
#define F_ROWS 0x40810204081ull                           /* the lowest place of each column */
#define F_ALL (F_ROWS * 63)
typedef struct {
	Play play;
	uint8_t turn, last[2], s[2][7];                      /* turn: 0 yellow, 1 red. last: the columns of the last stone and of the one before, 7 is none. s: the stones in each column */
} Four;

/* ---------- the rules ---------- */
static uint64_t four_set(const uint8_t *s) { uint64_t x = 0; int i; for (i = 6; i >= 0; i--) x = x << 7 | s[i]; return x; }
static uint64_t four_lines(uint64_t x)                   /* the places of all fours in x */
{
	static const uint8_t D[] = {1, 6, 7, 8}; uint64_t r = 0; int i;
	for (i = 0; i < 4; i++) { int d = D[i]; uint64_t m = x & x >> d; m &= m >> 2 * d; m |= m << d; r |= m | m << 2 * d; }
	return r;
}
static int four_high(const Four *g, int c) { int s = g->s[0][c] | g->s[1][c], n = 0; while (s >> n & 1) n++; return n; }
static void four_move(Four *g, int c)                    /* end: 1 yellow and 2 red has won, 3 the board is full */
{
	int t = g->turn, i, full = 1;
	g->s[t][c] |= (uint8_t)(1 << four_high(g, c)); g->last[1] = g->last[0]; g->last[0] = (uint8_t)c; if (g->play.back < 2) g->play.back++;
	for (i = 0; i < 7; i++) full &= four_high(g, i) == 6;
	if (four_lines(four_set(g->s[t]))) g->play.end = (uint8_t)(1 + t); else if (full) g->play.end = 3;
	g->turn ^= 1; if (g->play.end) { g->play.run = 2; g->play.back = 0; }
}
static void four_back(Four *g)                           /* one step: against the watch its stone and that of the child */
{
	int n = g->play.solo && !g->turn ? 2 : 1, c;
	if (g->play.back < n) return;
	while (n--) { c = g->last[0]; g->turn ^= 1; g->s[g->turn][c] ^= (uint8_t)(1 << (four_high(g, c) - 1)); g->last[0] = g->last[1]; g->last[1] = 7; }
	g->last[0] = 7; g->play.back = 0;
}
static void four_new(Four *g) { int i; for (i = 0; i < 7; i++) g->s[0][i] = g->s[1][i] = 0; g->turn = g->play.end = g->play.back = 0; g->last[0] = g->last[1] = 7; g->play.run = 1; }
static int four_ok(const Four *g)                        /* can this have come from a real game? */
{
	int i, k, n[2] = {0, 0}, won[2];
	if (g->play.run != 1 && g->play.run != 2) return 1;
	for (i = 0; i < 7; i++) {
		int a = g->s[0][i], b = g->s[1][i]; if (a & b || (a | b) > 63 || (a | b) & ((a | b) + 1)) return 0;
		for (k = 0; k < 6; k++) { n[0] += a >> k & 1; n[1] += b >> k & 1; }
	}
	for (k = 0; k < 2; k++) won[k] = four_lines(four_set(g->s[k])) != 0;
	if (g->turn > 1 || n[0] != n[1] + g->turn || g->last[0] > 7 || g->last[1] > 7 || g->play.back > 2) return 0;
	for (i = 0; i < g->play.back; i++) if (g->last[i] > 6 || four_high(g, g->last[i]) < 1 + (i && g->last[1] == g->last[0])) return 0;
	if (g->play.run == 1) return !g->play.end && !won[0] && !won[1] && n[0] + n[1] < 42;
	return !g->play.back && (g->play.end == 3 ? !won[0] && !won[1] && n[0] + n[1] == 42 : g->play.end == 2 - g->turn && won[!g->turn] && !won[g->turn]);
}

/* ---------- the watch as a player ---------- */
/* Looks ahead, first one move, then two and so on, until its small number of positions is used up. All steps lie in ft, so that it can stop
 * after a few positions and go on in the next tick. A win in one move is always seen, and so is one of the other player that must be stopped */
#define F_DEEP 44
typedef struct { uint64_t me, all, go; int16_t a, b, best, mid; int8_t left, at; uint8_t turn; } Drop;       /* the stones of the one whose turn it is, all stones, the moves to look at. mid: stones near the middle are worth a little */
static struct { Drop k[F_DEEP]; int top, depth, last, i, n, best, pick, done, work; uint8_t mv[7], luck[7]; } ft;
static const uint8_t F_ORDER[] = {3, 2, 4, 1, 5, 0, 6}, F_MID[] = {4, 2, 2, 1, 1, 0, 0};       /* the middle first */
#define F_BITS(c) (63ull << 7 * (c))
static const uint64_t F_WHERE[] = {F_BITS(3), F_BITS(2), F_BITS(4), F_BITS(1), F_BITS(5), F_BITS(0), F_BITS(6)};
static uint64_t four_gaps(uint64_t x)                    /* the places that would make four with the stones x. Also such as are taken already */
{
	uint64_t r = x << 1 & x << 2 & x << 3, u, v, p;
	#define GAP(d) u = x << d; v = x >> d; p = u & u << d; r |= p & (p << d | v); p = v & v >> d; r |= p & (u | p >> d);
	GAP(6) GAP(7) GAP(8)
	return r;
}
static int four_sum(uint64_t x, uint64_t good) { int n = 0; for (; x; x &= x - 1) n += x & -x & good ? 14 : 6; return n; }
/* Looks at a place: gives 1 and its worth in *v if that is known, otherwise the moves that make sense stay in k->go */
static int four_spot(Drop *k, int left, int a, int b, int *v)
{
	uint64_t open = ~k->all & F_ALL, next = (k->all + F_ROWS) & F_ALL, w = four_gaps(k->me) & open, l, f;
	k->left = (int8_t)left; k->a = (int16_t)a; k->b = (int16_t)b; k->best = -32000; k->at = 0;
	if (!next) { *v = 0; return 1; }
	if (w & next) { *v = 10000 + left; k->go = w & next; return 1; }
	l = four_gaps(k->me ^ k->all) & open; f = l & next;
	if (f & (f - 1)) { *v = -9999 - left; k->go = f; return 1; }                /* two places to stop, but only one stone */
	k->go = f ? f : next; f = k->go & ~(l >> 1);         /* a stone right below a place that the other one needs would give it away */
	if (!f) { *v = -9999 - left; return 1; }
	k->go = f; if (left > 0) return 0;
	f = F_ROWS * (k->turn ? 0x2A : 0x15);                /* near the end the one who began gets the first, third and fifth row, the other one the rest */
	*v = four_sum(w, f) - four_sum(l, ~f) + k->mid; return 1;
}
static void four_ponder(const Four *g)                   /* gets ready to think */
{
	static const uint8_t DEPTH[] = {1, 4, 42}, LUCK[] = {40, 12, 4}, BLIND[] = {40, 8, 0}; Drop *k = &ft.k[0]; int i, v, l = g->play.level, known;
	k->me = four_set(g->s[g->turn]); k->all = k->me | four_set(g->s[!g->turn]); k->turn = g->turn;
	for (k->mid = 0, i = 0; i < 7; i++) for (v = 0; v < 6; v++) k->mid = (int16_t)(k->mid + F_MID[i] * ((g->s[g->turn][F_ORDER[i]] >> v & 1) - (g->s[!g->turn][F_ORDER[i]] >> v & 1)));
	known = four_spot(k, 1, 0, 0, &v); if (rnd(100) < BLIND[l]) { known = 1; k->go = (k->all + F_ROWS) & F_ALL; }      /* so many of 100 stones fall without a look, so a child can win */
	for (i = ft.n = 0; i < 7; i++) if (k->go & F_WHERE[i]) { ft.mv[ft.n] = (uint8_t)i; ft.luck[ft.n++] = (uint8_t)rnd(LUCK[l]); }
	if (known) { v = (int)rnd((uint32_t)ft.n); ft.mv[0] = ft.mv[v]; }
	ft.top = 0; ft.depth = 1; ft.last = DEPTH[l]; ft.i = ft.pick = 0; ft.best = -32000; ft.done = known || ft.n == 1; ft.work = F_WORK;
}
static int four_think(int work)                          /* looks at so many places. 1 when it knows its move, that is the column F_ORDER[mv[0]] */
{
	while (!ft.done && work > 0) {
		Drop *k = &ft.k[ft.top], *c = k + 1; int m, v, l;
		if (!ft.top && (ft.i == ft.n || ft.work <= 0)) { /* a round is over, or the time */
			if (ft.i) { m = ft.mv[ft.pick]; l = ft.luck[ft.pick]; for (v = ft.pick; v; v--) { ft.mv[v] = ft.mv[v - 1]; ft.luck[v] = ft.luck[v - 1]; } ft.mv[0] = (uint8_t)m; ft.luck[0] = (uint8_t)l; }
			if (ft.i < ft.n || ft.depth >= ft.last || ft.best > 9000 || ft.best < -9000) ft.done = 1;
			ft.depth++; ft.i = ft.pick = 0; ft.best = -32000; continue;
		}
		if (ft.work <= 0) { ft.top = 0; continue; }
		if (!ft.top) m = ft.mv[ft.i];
		else for (m = k->a < k->b ? k->at : 7; m < 7 && !(k->go & F_WHERE[m]); m++) ;
		if (m < 7) {
			int a = ft.top ? k->a : ft.best - ft.luck[ft.i], b = ft.top ? k->b : 32000;
			k->at = (int8_t)(m + 1); c->me = k->me ^ k->all; c->all = k->all | (k->go & F_WHERE[m]); c->mid = (int16_t)(-k->mid - F_MID[m]); c->turn = k->turn ^ 1; work--; ft.work--;
			l = ft.top ? k->left : ft.depth; if (!ft.top || k->go & (k->go - 1)) l--;      /* a move that must be made costs no depth */
			if (!four_spot(c, l, -b, -a, &v)) { ft.top++; continue; }
		} else { v = k->best; ft.top--; k--; }
		v = -v;
		if (ft.top) { if (v > k->best) k->best = (int16_t)v; if (v > k->a) k->a = (int16_t)v; }
		else { v += ft.luck[ft.i]; if (v > ft.best) { ft.best = v; ft.pick = ft.i; } ft.i++; }
	}
	return ft.done;
}
