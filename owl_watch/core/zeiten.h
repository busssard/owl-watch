/* How long was what used, today and in the last seven days. Pages of the parents' report. Part of owl.c, included there in front of seiten.h.
 *
 *   counted   every tool, game, learning area, painting, camera, "Mein Tag" and talking on the phone, each by itself. Only while the glass is on and the last touch is
 *             less than 20 seconds ago, a call, a film and a voice memo to their end. Books count as long as they can really be heard, also in the dark
 *   kept      seconds, one row for each of the last seven days. A row belongs to its date: at midnight the next one begins, and a clock that jumps leaves
 *             rows of other dates alone. While the clock is wrong (os_init to setting it) nothing is counted
 *   shown     longest first, without judging. What was not used is not there */

static int rpage;                                        /* page of the report: 0 right answers and limits, then today, then seven days */
#if MIT_ZEITEN
enum { U_PHONE = 32, U_CAM, U_PAINT, U_DAY, U_CODE, U_TASK };      /* below 32: the number of a tool in KACHEL */
#define U_HEAR 12
static const struct { const char *name; uint16_t col; } UN[] = {{"Telefon", GREEN}, {"Kamera", CORAL}, {"Malen", MIST}, {"Mein Tag", VIOLET}, {"Mastermind", SKY},
	{"Uhr", BLUE}, {"Rechnen", CORAL}, {"Wörter", YELLOW}, {"Wissen", VIOLET}, {"Knobeln", GREEN}};
static uint8_t ul[USES]; static int un;                  /* what is in the list, the longest first */
static uint32_t use_ms, use_rest, hear_rest;

static int use_now(void)                                 /* what is used at this moment, -1: nothing that counts */
{
	int s = screen, i;
	if (call == 2) return U_PHONE;
	if (!filming && voice != 1 && !geraet_plays() && (is_dark || ms - active_at >= 20000u)) return -1;
	if (s == CAM || s == GALLERY) return has_camera ? U_CAM : -1;
	if (s == PAINT) return U_PAINT;
	if (s == DAY) return U_DAY;
	if (s == CODE) return U_CODE;
	if (s == TASK) return U_TASK + app;
	if (s == FOKUS) return -1;                            /* who wants to rest is not counted */
	if (s >= T_TAG && s <= T_WIE) s = CAL; else if (s == ALARMSET) s = ALARMS; else if (s == FACE || (s == BRIGHT && bright_from == OPTS)) s = OPTS; else if (s > SHELF && s <= HSTOP) s = SHELF;
	for (i = 0; i < COUNT(KACHEL); i++) if (KACHEL[i].to == s) return KACHEL[i].nr;
	return -1;
}
static int use_row(void)                                 /* the row of today, a new one is empty */
{
	int d = today(), k = d % 7, i;
	if (sv.use_day[k] != d) { sv.use_day[k] = (uint16_t)d; for (i = 0; i < USES; i++) sv.use[k][i] = 0; sv.code_day[k][0] = sv.code_day[k][1] = 0; }
	return k;
}
static void use_add(int i, uint32_t *rest, uint32_t t) { for (*rest += t; *rest >= 1000; *rest -= 1000) { uint16_t *u = &sv.use[use_row()][i]; if (*u < 65000) ++*u; } }
static void use_tick(void)
{
	uint32_t t = ms - use_ms; int i, hear = os_hear_want() != 0; use_ms = ms;
	if (t > 2000 || clock_wrong()) return;               /* the first call, or the watch was not running */
	i = use_now(); if (i >= 0 && !(hear && i == U_HEAR)) use_add(i, &use_rest, t);
	if (hear) use_add(U_HEAR, &hear_rest, t);
}
static void use_game(int won) { uint8_t *c; if (clock_wrong()) return; c = sv.code_day[use_row()]; if (c[0] < 255) c[0]++; if (won && c[1] < 255) c[1]++; }      /* a game of Farbcode is over */
static int use_there(int k, int days) { int a = today() - sv.use_day[k]; return sv.use_day[k] && a >= 0 && a < days; }
static int use_sum(int i, int days) { int k, s = 0; for (k = 0; k < 7; k++) if (use_there(k, days)) s += sv.use[k][i]; return s; }
static const Kachel *use_tool(int i) { int k; for (k = 0; k < COUNT(KACHEL); k++) if (KACHEL[k].nr == i) return &KACHEL[k]; return 0; }
static int use_pages(int days)                           /* makes the list, and tells on how many pages it fits */
{
	int i, k, s; un = 0;
	for (i = 0; i < USES; i++) if ((s = use_sum(i, days)) > 0 && (i >= U_PHONE || use_tool(i))) { for (k = un++; k && use_sum(ul[k - 1], days) < s; k--) ul[k] = ul[k - 1]; ul[k] = (uint8_t)i; }
	return un ? (un + 4) / 5 : 1;
}
static int report_pages(void) { return 1 + use_pages(1) + use_pages(7); }
static void use_picture(int i, int x, int y)             /* the tile, small */
{
	const Kachel *t = i < U_PHONE ? use_tool(i) : 0; uint16_t c = t ? t->col : UN[i - U_PHONE].col, f = c == YELLOW || c == MIST || c == SKY ? INK : WHITE;
	rrect(x - 20, y - 18, 40, 37, 9, c);
	if (t) { sign(t->pic, x, y, f, c); return; }
	switch (i) {
	case U_PHONE: handset(x, y, f, c); break;
	case U_CAM: rrect(x - 15, y - 8, 30, 20, 4, f); rrect(x - 6, y - 13, 12, 8, 3, f); disc(x, y + 2, 7, c); disc(x, y + 2, 4, f); break;
	case U_PAINT: disc(x - 7, y - 6, 6, CORAL); disc(x + 7, y - 6, 6, YELLOW); disc(x, y + 7, 6, BLUE); break;
	case U_DAY: disc(x, y, 14, f); tick_mark(x, y, c); break;
	case U_CODE: rrect(x - 13, y - 13, 12, 12, 3, CORAL); rrect(x + 1, y - 13, 12, 12, 3, YELLOW); rrect(x - 13, y + 1, 12, 12, 3, BLUE); rrect(x + 1, y + 1, 12, 12, 3, GREEN); break;
	case U_TASK: clock_face(x, y, 16, 10, 10, 0); break;
	case U_TASK + 1: text(x, y, "1+2", &F18, f, 1); break;
	case U_TASK + 2: text(x, y, "Ab", &F26, f, 1); break;
	case U_TASK + 3: text(x, y, "?", &F26, f, 1); break;
	default: disc(x - 7, y, 7, f); rect(x + 3, y - 7, 13, 14, YELLOW);
	}
}
static void draw_times(void)
{
	int a = use_pages(1), days = rpage <= a ? 1 : 7, p = rpage - 1 - (days > 1 ? a : 0), i, k; char b[32], *q;
	use_pages(days); rect(0, 0, W, H, INK); header(days > 1 ? "Letzte 7 Tage" : "Zeiten heute", "Zurück");
	if (!un) { text(120, 120, days > 1 ? "Noch nichts" : "Heute noch nichts", &F18, WHITE, 1); return; }
	for (i = 0; i < 5 && p * 5 + i < un; i++) {
		int y = 44 + i * 39, n = ul[p * 5 + i], s = use_sum(n, days), w = 170 * s / use_sum(ul[0], days), games = 0, won = 0;
		use_picture(n, 24, y + 19);
		for (k = 0; k < 7; k++) if (n == U_CODE && use_there(k, days)) { games += sv.code_day[k][0]; won += sv.code_day[k][1]; }
		text(52, y + (games ? 6 : 11), n < U_PHONE ? use_tool(n)->name : UN[n - U_PHONE].name, &F14, WHITE, 0);
		if (s < 60) put(b, "unter 1 min"); else if (s < 3600) put(num(b, s / 60), " min"); else put(hm(b, s / 3600, s / 60 % 60), " h");
		text(222, y + (games ? 6 : 11), b, &F14, YELLOW, 2);
		rrect(52, y + (games ? 14 : 24), 170, 5, 2, PANEL); rrect(52, y + (games ? 14 : 24), w < 5 ? 5 : w, 5, 2, MIST);
		if (games) { q = num(b, games); q = put(q, games > 1 ? " Spiele, " : " Spiel, "); put(num(q, won), " geknackt"); text(52, y + 27, b, &F14, MIST, 0); }
	}
}
#else
static void use_tick(void) { }
static void use_game(int won) { (void)won; }
static int report_pages(void) { return 1; }
static void draw_times(void) { }
#endif
