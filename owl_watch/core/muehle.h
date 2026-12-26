/* Mühle for two children or against the watch. Included by spiele.h.
 * The points count round the three squares, clockwise from the upper left corner: 0 to 7 the outer one, 8 to 15, 16 to 23 the inner one. Odd
 * numbers are the middles, where the squares are joined. So a set of points is a number with 24 bits, and a few shifts find every mill */
#define M_ALL 0xFFFFFFu
#define M_NONE 24                                        /* instead of a point: from the hand, or off the board */
#define M_LONG 50                                        /* so many moves in a row without a mill end in a draw */
#define M_WAY 64                                         /* the moves are kept for the repetition. More than M_LONG + 2, so that a step back finds them all */
#define M_X 18                                           /* the board on the glass: the first point, and the way to the next one */
#define M_Y 13
#define M_STEP 34
#define M_BAR 231                                        /* below it the button for the step back */
typedef struct { uint32_t s[2]; uint8_t hand[2], n[2], turn, take; } Men; /* the stones, how many each one still has to set, and has on the board. turn: 0 white, 1 black. take: a mill was closed, now a stone of the other one goes */
typedef struct {
	Play play;
	uint8_t calm, head, calm0, head0, from, to, gone;    /* calm: moves without a mill, head: the place in way[] for the next one. from, to, gone: what happened last */
	Men men, men0;                                       /* now, and before the last turn (of the child, if the watch plays) */
	uint16_t way[M_WAY];
} Mill;

/* ---------- the rules ---------- */
static uint32_t mill_turn1(uint32_t x) { return (x << 1 & 0xFEFEFE) | (x >> 7 & 0x010101); }       /* one point on, in all three squares */
static uint32_t mill_turn7(uint32_t x) { return (x >> 1 & 0x7F7F7F) | (x & 0x010101) << 7; }       /* one point back */
static uint32_t mill_close(uint32_t x)                   /* the points that have both partners of some line in x. So x & mill_close(x) are the stones in mills */
{
	uint32_t a = mill_turn1(x), b = mill_turn7(x), e = x << 8 | x >> 16, f = x << 16 | x >> 8;
	return (((a & mill_turn1(a)) | (b & mill_turn7(b))) & 0x555555) | (((a & b) | (e & f)) & 0xAAAAAA);
}
static uint32_t mill_near(uint32_t x) { return mill_turn1(x) | mill_turn7(x) | ((x << 8 | x >> 8) & 0xAAAAAA); }      /* one step away */
static int mill_count(uint32_t x) { x -= x >> 1 & 0x555555; x = (x & 0x333333) + (x >> 2 & 0x333333); return (int)(((x + (x >> 4)) & 0x0F0F0F) * 0x010101 >> 16 & 31); }
static uint32_t mill_free(const Men *p) { return ~(p->s[0] | p->s[1]) & M_ALL; }
static uint32_t mill_prey(const Men *p) { uint32_t o = p->s[!p->turn], f = o & ~mill_close(o); return f ? f : o; }    /* stones in a mill are safe as long as there are others */
static int mill_jumps(const Men *p) { return !p->hand[p->turn] && p->n[p->turn] == 3; }
static uint32_t mill_goals(const Men *p, int from) { uint32_t f = mill_free(p); return p->hand[p->turn] || mill_jumps(p) ? f : mill_near(1u << from) & f; }
static uint32_t mill_able(const Men *p) { uint32_t s = p->s[p->turn]; return p->hand[p->turn] || p->take ? 0 : p->n[p->turn] == 3 ? s : s & mill_near(mill_free(p)); }      /* the stones that can move */
static int mill_lost(const Men *p)                       /* for the one whose turn it is. 1: only two stones left, 2: no move possible */
{
	int h = p->hand[p->turn], n = p->n[p->turn];
	return p->take ? 0 : n + h < 3 ? 1 : !h && n > 3 && !mill_able(p) ? 2 : 0;
}
static void mill_do(Men *p, uint32_t from, uint32_t to)  /* the points as bits. from 0: out of the hand */
{
	int t = p->turn;
	if (p->take) { p->s[!t] ^= from; p->n[!t]--; p->take = 0; p->turn = (uint8_t)!t; return; }
	if (from) p->s[t] ^= from; else { p->hand[t]--; p->n[t]++; }
	p->s[t] |= to;
	if (mill_close(p->s[t]) & to) p->take = 1; else p->turn = (uint8_t)!t;
}
static uint32_t bit_of(int i) { return i < M_NONE ? 1u << i : 0; }
static int mill_again(const Mill *g, const Men *p)       /* how often the position p was there since the last mill, with this one. The moves are taken back one by one */
{
	uint32_t s[2]; int i, w, n = 0, t = g->men.turn; s[0] = g->men.s[0]; s[1] = g->men.s[1];
	for (i = 0; ; i++) {
		n += t == p->turn && s[0] == p->s[0] && s[1] == p->s[1]; if (i == g->calm) return n;
		w = g->way[(g->head - 1 - i) & (M_WAY - 1)]; t ^= 1; s[t] = (s[t] & ~(1u << (w & 31))) | 1u << (w >> 5);
	}
}
static void mill_move(Mill *g, int from, int to)         /* one action: a stone comes, goes a way, or is taken. end: 1 white and 2 black has won, 3 a draw, and 4 times why */
{
	Men *p = &g->men; int t = p->turn, l;
	if (!p->take && (!g->play.solo || !t)) { g->men0 = *p; g->calm0 = g->calm; g->head0 = g->head; g->play.back = 1; }
	if (p->take) { g->gone = (uint8_t)from; g->calm = 0; } else { g->from = (uint8_t)from; g->to = (uint8_t)to; g->gone = M_NONE; }
	if (!p->take && from < M_NONE) { g->way[g->head] = (uint16_t)(from << 5 | to); g->head = (g->head + 1) & (M_WAY - 1); g->calm++; }
	mill_do(p, bit_of(from), bit_of(to));
	if (p->take) return;
	if ((l = mill_lost(p)) != 0) g->play.end = (uint8_t)(1 + !p->turn + 4 * l);
	else if (g->calm >= M_LONG) g->play.end = 3 + 4 * 3;
	else if (g->calm && mill_again(g, p) >= 3) g->play.end = 3 + 4 * 4;
	if (g->play.end) { g->play.run = 2; g->play.back = 0; }
}
static void mill_back(Mill *g) { g->men = g->men0; g->calm = g->calm0; g->head = g->head0; g->play.back = 0; g->from = g->to = g->gone = M_NONE; }
static void mill_new(Mill *g)
{
	Men *p = &g->men; p->s[0] = p->s[1] = 0; p->hand[0] = p->hand[1] = 9; p->n[0] = p->n[1] = 0; p->turn = p->take = 0;
	g->men0 = *p; g->calm = g->calm0 = g->head = g->head0 = g->play.back = g->play.end = 0; g->from = g->to = g->gone = M_NONE; g->play.run = 1;
}
static int mill_men_ok(const Men *p)
{
	int a = p->hand[0], b = p->hand[1];
	return !((p->s[0] | p->s[1]) & ~M_ALL) && !(p->s[0] & p->s[1]) && a <= 9 && b <= 9 && p->turn < 2 && p->take < 2 && p->n[0] == mill_count(p->s[0]) && p->n[1] == mill_count(p->s[1]) && p->n[0] + a <= 9 && p->n[1] + b <= 9
	       && (!p->take || p->s[!p->turn]) && ((!a && !b) || b - a == (p->turn ^ p->take));
}
static int mill_ok(const Mill *g)                        /* can this have come from a real game? */
{
	int i;
	if (g->play.run != 1 && g->play.run != 2) return 1;  /* the rest is written new by the next game */
	for (i = 0; i < M_WAY; i++) if (g->way[i] >= M_NONE << 5 || (g->way[i] & 31) >= M_NONE) return 0;
	return mill_men_ok(&g->men) && mill_men_ok(&g->men0) && g->calm <= M_LONG && g->calm0 <= M_LONG && g->head < M_WAY && g->head0 < M_WAY && g->from <= M_NONE && g->to <= M_NONE && g->gone <= M_NONE
	       && (g->play.run == 1 ? !g->play.end && !mill_lost(&g->men) : g->play.end >= 5 && g->play.end <= 19 && g->play.end & 3);
}

/* ---------- the watch as a player ---------- */
/* Looks ahead, first one move, then two and so on, until its small number of positions is used up. All steps of this lie in mt, so that it can
 * stop after a few positions and go on in the next tick. Taking a stone is a place of its own with the same player */
#define M_OLD 0x8000                                     /* this move leads to a position that was there already. It is worth nothing, so the watch does not walk in circles when it is ahead */
#define M_FAR 12                                         /* never more moves ahead */
#define M_DEEP (2 * M_FAR + 2)                           /* every one may be followed by a stone that is taken */
typedef struct { Men p; uint32_t rest, goal, close, from, to; int16_t a, b, best; int8_t left, pass; } Spot;      /* rest: stones not looked at yet, goal: places not looked at yet for the stone from. from and to are the move */
static struct { Spot k[M_DEEP]; Men root; int top, depth, last, i, n, best, pick, done, work; uint16_t mv[64]; uint8_t luck[64]; } mt;
static int mill_worth(const Men *p)                      /* how good it looks for the one whose turn it is */
{
	int t = p->turn; uint32_t a = p->s[t], b = p->s[!t], f = ~(a | b), ca = mill_close(a) & f;
	return 100 * (p->n[t] + p->hand[t] - p->n[!t] - p->hand[!t]) + 14 * (mill_count(ca) - mill_count(mill_close(b) & f)) + 4 * (mill_count(mill_near(a) & f) - mill_count(mill_near(b) & f)) + (p->hand[t] && ca ? 60 : 0);
}
static void mill_spot(Spot *k, int left, int a, int b)
{
	const Men *p = &k->p; k->left = (int8_t)left; k->a = (int16_t)a; k->b = (int16_t)b; k->best = -32000; k->pass = 0; k->goal = k->from = k->to = 0;
	if (p->take) k->rest = mill_prey(p); else { k->rest = mill_able(p); k->close = mill_close(p->s[p->turn]); }
}
static int mill_next(Spot *k)                            /* the next move, 0: there is none. First those that close a mill, on setting then those that stop one */
{
	const Men *p = &k->p; uint32_t z, c;
	if (p->take) { k->from = k->rest & -k->rest; k->rest ^= k->from; return k->from != 0; }
	while (!k->goal) {
		z = mill_free(p); c = k->close;
		if (p->hand[p->turn]) {
			if (k->pass > 2) return 0;
			if (k->pass) { z &= ~c; c = mill_close(p->s[!p->turn]); if (k->pass == 2) c = ~c; }
			k->pass++; k->goal = z & c;
		} else {
			if (!k->rest) { if (k->pass++) return 0; k->rest = mill_able(p); }
			k->from = k->rest & -k->rest; k->rest ^= k->from; if (p->n[p->turn] > 3) z &= mill_near(k->from);
			if (z & c) c = mill_close(p->s[p->turn] ^ k->from);       /* without this stone */
			k->goal = z & (k->pass ? ~c : c);
		}
	}
	k->to = k->goal & -k->goal; k->goal ^= k->to; return 1;
}
static int bit_no(uint32_t x) { return x ? __builtin_ctz(x) : M_NONE; }
static void mill_ponder(const Mill *g, int level)        /* gets ready to think */
{
	static const uint8_t DEPTH[] = {1, 3, M_FAR}, LUCK[] = {130, 24, 5}, BLIND[] = {40, 8, 0}; Spot *k = &mt.k[0]; int m;
	mt.root = k->p = g->men; mt.n = 0; mt.top = -1; mt.depth = 1; mt.last = DEPTH[level]; mt.i = 0; mt.best = -32000; mt.pick = mt.done = 0; mt.work = k->p.take ? M_WORK / 4 : M_WORK;
	mill_spot(k, 0, 0, 0);
	while (mt.n < 64 && mill_next(k)) {
		Men c = k->p; mill_do(&c, k->from, k->to); m = bit_no(k->from) << 5 | bit_no(k->to);
		mt.mv[mt.n] = (uint16_t)(g->calm && mill_again(g, &c) ? m | M_OLD : m); mt.luck[mt.n++] = (uint8_t)rnd(LUCK[level]);      /* a little luck, so that games differ. Much of it makes the watch weak */
	}
	if (rnd(100) < BLIND[level]) { mt.mv[0] = mt.mv[rnd((uint32_t)mt.n)]; mt.done = 1; }        /* so many of 100 moves are made without a look, so a child can win */
}
static void mill_front(void) { int i, m = mt.mv[mt.pick], l = mt.luck[mt.pick]; for (i = mt.pick; i; i--) { mt.mv[i] = mt.mv[i - 1]; mt.luck[i] = mt.luck[i - 1]; } mt.mv[0] = (uint16_t)m; mt.luck[0] = (uint8_t)l; mt.pick = 0; }
static int mill_think(int work)                          /* looks at so many positions. 1 when it knows its move, that is mv[0] as from << 5 | to */
{
	while (!mt.done && work > 0) {
		Spot *k = mt.top < 0 ? 0 : &mt.k[mt.top], *c = &mt.k[mt.top + 1]; const Men *f = k ? &k->p : &mt.root; int m, v, turn;
		if (!k && (mt.i == mt.n || mt.work <= 0)) {      /* a round is over, or the time */
			if (mt.i) mill_front();                      /* the best move of the last round is the first one of this one, so half a round is good too */
			if (mt.i < mt.n || mt.depth == mt.last || mt.n == 1 || mt.best > 9000 || mt.best < -9000) mt.done = 1;
			mt.depth++; mt.i = 0; mt.best = -32000; continue;
		}
		if (k && mt.work <= 0) { mt.top = -1; continue; }
		turn = f->turn; m = k ? 0 : mt.mv[mt.i];
		if (m & M_OLD) v = 0;
		else if (!k || (k->a < k->b && mill_next(k))) {
			c->p = *f; if (k) mill_do(&c->p, k->from, k->to); else mill_do(&c->p, bit_of(m >> 5), bit_of(m & 31));
			work--; mt.work--; v = (k ? k->left : mt.depth) - !f->take;
			if (mill_lost(&c->p)) v = -10000 - v; else if (c->p.take || v > 0) {
				int a = k ? k->a : mt.best - mt.luck[mt.i], b = k ? k->b : 32000, same = c->p.turn == turn;
				mill_spot(c, v, same ? a : -b, same ? b : -a); mt.top++; continue;
			} else v = mill_worth(&c->p);
			if (c->p.turn != turn) v = -v;
		} else { v = k->best; mt.top--; k = mt.top < 0 ? 0 : k - 1; if ((k ? k->p.turn : mt.root.turn) != turn) v = -v; }
		if (k) { if (v > k->best) k->best = (int16_t)v; if (v > k->a) k->a = (int16_t)v; }
		else { v += mt.luck[mt.i]; if (v > mt.best) { mt.best = v; mt.pick = mt.i; } mt.i++; }
	}
	return mt.done;
}
