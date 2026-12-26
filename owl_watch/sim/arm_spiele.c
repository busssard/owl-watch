/* Only for sim/test_spiele.py: the program for the watch with a few doors into the games */
#include "../core/owl.c"
void t_open(int game, int solo, int level) { Play *p = game ? &sv.games.four.play : &sv.games.mill.play; game_open(&sv.games, game); screen = MUEHLE + game; if (game < 2) { p->seen = 1; p->solo = (uint8_t)solo; p->level = (uint8_t)level; if (game) four_new(&sv.games.four); else mill_new(&sv.games.mill); game_page = G_RUN; } dirty = 1; }
int t_state(void) { const Play *p = screen == VIER ? &sv.games.four.play : &sv.games.mill.play; return p->run | (screen == VIER ? sv.games.four.turn : sv.games.mill.men.turn) << 4 | think << 5 | !!fall << 6; }
int t_child(void)                                        /* a random move of the child, as a place on the glass x << 16 | y */
{
	int x, y, i;
	if (screen == VIER) { do i = (int)rnd(7); while (four_high(&sv.games.four, i) == 6); return (F_X + i * F_COL + 17) << 16 | 100; }
	{ uint32_t t = mill_touch(&sv.games.mill.men); if (game_from < M_NONE) t = mill_goals(&sv.games.mill.men, game_from); do i = (int)rnd(24); while (!(t >> i & 1)); if (game_from == M_NONE && !sv.games.mill.men.take && !sv.games.mill.men.hand[0]) t = 0; mill_place(i, &x, &y); return (M_X + x * M_STEP) << 16 | (M_Y + y * M_STEP); }
}
int t_work(void) { return screen == VIER ? F_WORK - ft.work : M_WORK - mt.work; }
int t_depth(void) { return screen == VIER ? ft.depth - 1 : mt.depth - 1; }
