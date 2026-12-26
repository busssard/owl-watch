/* Farbcode. Included by test.c, uses its helpers */
/* ---------- Farbcode ---------- */
/* the same count in another way than farbcode.h: cross off the pins that sit right, then look for a partner for each of the others */
static int hits_by_hand(const int *key, const int *row, int p) { int a[6], b[6], right = 0, near = 0; for (int i = 0; i < p; i++) { a[i] = key[i]; b[i] = row[i]; if (a[i] == b[i]) { right++; a[i] = -1; b[i] = -2; } } for (int i = 0; i < p; i++) for (int j = 0; j < p; j++) if (b[i] == a[j]) { near++; a[j] = -1; b[i] = -2; } return right + 16 * near; }
/* and a third way: of all ways to pair the pins the best one gives the number of right colours */
static int best_pairs(const int *key, const int *row, int p, int i, int used) { int most = 0; if (i == p) return 0; for (int j = 0; j < p; j++) if (!(used >> j & 1)) { int n = (key[i] == row[j]) + best_pairs(key, row, p, i + 1, used | 1 << j); if (n > most) most = n; } return most; }
static int hits_by_pairs(const int *key, const int *row, int p) { int right = 0; for (int i = 0; i < p; i++) right += key[i] == row[i]; return right + 16 * (best_pairs(key, row, p, 0, 0) - right); }
/* CIEDE2000 between two colours as the display shows them, seen with normal eyes (0) or without red, green or blue cones (Machado 2009) */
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
static void code_page_open(void) { while (screen != HOME) home(); home(); CHECK(screen == MENU); tapp(60, 60); if (screen == LEARN) tapp(180, 210); go(0, 500); }
static int code_blind;                                   /* touches whose picture nobody looks at are not drawn, that saves minutes */
static void ctap(int x, int y) { os_touch(x, y, 1); os_touch(x, y, 0); if (code_blind) dirty = 0; go(0, 10); }
static void code_place(int i) { ctap((2 * i + 1) * 120 / sv.code.pins, C_ROW + 23); }
static void code_lay(int k) { int cols = (sv.code.colours + 1) / 2, i = k - 1; ctap(i % cols * 240 / cols + 120 / cols, C_PAL + C_PALH / 2 + i / cols * C_PALH); }
static void code_check(void) { go(0, 500); ctap(120, 210); }
/* a wrong but allowed row, so that a game can be played to its end without finding the hidden one */
static void code_guess(int right)
{
	uint8_t g[6]; int p = sv.code.pins, ok; do { ok = 1; for (int i = 0; i < p; i++) { g[i] = right ? sv.code.key[i] : (uint8_t)(1 + rnd(sv.code.colours)); for (int j = 0; j < i; j++) if (!sv.code.doubles && g[i] == g[j]) ok = 0; } } while (!ok || (!right && !memcmp(g, sv.code.key, (size_t)p)));
	go(0, 500); for (int i = 0; i < p; i++) code_lay(g[i]);
	CHECK(!memcmp(sv.code.row, g, (size_t)p) && sv.code.at == p); int n = sv.code.n; code_lay(g[p - 1]); CHECK(sv.code.n == n && sv.code.at == p); if (rnd(2)) code_check(); else { code_place(0); CHECK(!sv.code.at); code_lay(g[0]); code_check(); } CHECK(sv.code.n == n + 1 && !memcmp(sv.code.tries[n], g, (size_t)p));      /* touched twice: the button that comes up there is not pressed. Touched somewhere else: that counts at once */
}
static void code_settings(int pins, int colours, int doubles)
{
	CHECK(screen == CODE && !sv.code.run && sv.code.seen); tapp(120 + (pins - 4) * 47, 64); while (sv.code.colours > colours) tapp(118, 112); while (sv.code.colours < colours) tapp(212, 112); tapp(doubles ? 200 : 128, 184);
	CHECK(sv.code.pins == pins && sv.code.colours == colours && sv.code.doubles == doubles);
}
static void code_restart(void) { static uint8_t k[sizeof(Save)]; int n = os_save_size(), s = screen; memcpy(k, os_save(), (size_t)n); os_init(rnd_s); memcpy(os_save(), k, (size_t)n); CHECK(os_loaded() && !memcmp(k, os_save(), (size_t)n)); screen = s; }
/* is the list on the glass the list of the game? The colour of each stone is read left of its sign */
static void code_list_right(void)
{
	const Code *c = &sv.code; int four = c->pins == 4, see = four ? 12 : 7, wrongs = 0; dirty = 1; go(0, 0);
	for (int k = 0; k < see && c->first + k < C_TRY; k++) { int j = c->first + k; for (int i = 0; i < c->pins; i++) { int x = four ? 4 + k / 6 * 109 + i * 17 : 26 + i * (c->pins == 5 ? 27 : 23), y = four ? -1 + k % 6 * 20 : -16 + k * 19; int seen = fb[(y + 9) * W + x + 1] == RGB(CODEC[c->tries[j][i] ? c->tries[j][i] - 1 : 0]); if (j < c->n ? !seen : fb[(y + 9) * W + x + 1] != fb[60 * W + 1]) wrongs++; } }
	CHECK(!wrongs);
}
static int ground(void) { return fb[60 * W + 1]; }
/* how many different rows the settings allow, counted one by one */
static int id_unique(int p, int k, int d) { int n = 0, all = 1; for (int i = 0; i < p; i++) all *= k; for (int i = 0; i < all; i++) { int m = 0, ok = 1; for (int j = 0, q = i; j < p; j++, q /= k) { if (!d && m >> q % k & 1) ok = 0; m |= 1 << q % k; } n += ok; } return n; }
static void code_lose(int day) { at(day, 9, 0); sv.sleep = 0; code_page_open(); if (sv.code.run) { tapp(120, 215); go(0, 500); } tapp(120, 230); CHECK(sv.code.run == 1); code_blind = 1; for (int i = 0; i < C_TRY; i++) { if (i == C_TRY - 1) code_blind = 0; code_guess(0); } CHECK(sv.code.run == 2 && code_moves == 2 && resting()); }
static void test_code_police(void)
{
	/* the police: smooth pictures of a small part, a soft light, a short siren, and it can always be left */
	int drawn = 0, most = 0, turns = 0, up = 0, notes = 0, wrong = 0, big = 0, last = -1, before = 0; double old = -1; long sound = 0; char nm[40]; static uint16_t prev[W * GLASS_H]; code_lose(90); send();
	for (int t = 0; t < C_FILM + 200; t += 25) {
		int n, h; go(0, 25); if (code_moves == 2) { if (os_dirty()) { n = areas(); drawn++; if (n > most) most = n; } }
		h = os_note(); if (h) sound += 25; if (h != last && h) { notes++; if (h == before) wrong++; before = h; } if (h && h != 750 && h != 1000) wrong++; last = h;
		if (code_moves == 2 && t > 2600 && t < 4500) { double l = lum(fb[(200 - 74) * W + 62 + 72]); if (old >= 0 && l != old) { int u = l > old; if (u != up) { turns++; up = u; } } old = l; }      /* the car stands: the light of its lamp */
		int flash = 0; if (t % 100 == 0) { if (t) for (int i = 0; i < W * GLASS_H; i++) { double a = lum(prev[i]), b = lum(glass[i]); flash += fabs(a - b) >= .1; } memcpy(prev, glass, sizeof glass); } if (flash > big && code_moves == 2) big = flash;
		if (t % 700 == 0 && code_moves == 2) { sprintf(nm, "farbcode_film_%d", t / 700); shot(nm); } }
	CHECK(!code_moves && screen == CODE && !os_note()); shot("farbcode_nach_dem_film"); printf("Farbcode police: %d pictures in %d ms, at most %d of %d points sent, lamp %d changes in 1.9 s, at most %d%% of the glass changes its light within 100 ms, siren %ld ms in %d notes\n", drawn, C_FILM, most, W * GLASS_H, turns, big * 100 / (W * GLASS_H), sound, notes);
	CHECK(drawn > 100 && most < W * GLASS_H / 3 && turns <= 4 && turns >= 2 && big * 10 < W * GLASS_H && !wrong && sound >= 3900 && sound <= 4100 && notes == 8);
	for (int k = 0; k < 9; k++) { /* what was sent in parts is the whole picture, at any moment */
		code_lose(91 + k); send(); for (int i = 0; i < 20 + k * 30; i++) { go(0, 21 + (int)rnd(40)); if (i % 7) send(); else CHECK(same()); if (!code_moves) break; } CHECK(same()); }
	for (int k = 0; k < 40; k++) { /* leaving in every phase: by the button, an alarm, sleep, a tap, a restart, the parents. The end is there afterwards, and quiet */
		int phase = k / 5 * 1000 - (k > 4 ? 400 : 0), how = k % 5; code_lose(101 + k); for (int t = 0; t < phase; t += 50) go(0, 50); if (phase < 200) go(0, 500); CHECK((phase < C_FILM) == (code_moves == 2) && (phase < 700 || phase > 4500 || os_note()));
		if (how == 0) home(); else if (how == 1) { sv.al[2].mode = 2; sv.al[2].h = (uint8_t)(hh + (mi == 59)); sv.al[2].m = (uint8_t)((mi + 1) % 60); go(60, 60000); CHECK(screen == RING && os_alarm() && !os_note()); tapp(120, 198); sv.al[2].mode = 0; } else if (how == 2) { sv.sleep = 2; sv.sleep_until = now + 3600; go(1, 10); CHECK(screen == HOME && !os_note()); sv.sleep = 0; } else if (how == 3) { code_restart(); screen = HOME; } else { hold(); CHECK(screen == PIN && !os_note()); home(); }
		CHECK(!os_note() && sv.code.run == 2); go(1, 1000); CHECK(!code_moves && screen == HOME); for (int q = 0; q < 2; q++) { home(); tapp(60, 60); if (screen == LEARN) tapp(180, 210); CHECK(screen == CODE && sv.code.run == 2 && !os_note() && !code_moves); go(0, 500); if (!q) { home(); code_restart(); go(0, 500); } } tapp(120, 215); CHECK(screen == WAIT && sv.rounds == 1 && sv.tried[PUZZLE] == 1 && !sv.right[PUZZLE]); }
	{ /* the clock strikes twelve during the film */ code_lose(145); T += 86400 * 1 - T % 86400 - 2; code_since = M; go(1, 1000); CHECK(screen == CODE); go(3, 1000); CHECK(!sv.code.run && !code_moves && !os_note() && !sv.rounds); }
}
static void test_code(void)
{
	const char *only = getenv("FARBCODE");
	{ /* the ten colours: every pair must look different, also for children who see red, green or blue weakly */
	  static const char *const E[] = {"normal", "without red", "without green", "without blue"}; for (int e = 0; e < 4; e++) { double least = 999; int a = 0, b = 0; for (int i = 0; i < C_MAX; i++) for (int j = 0; j < i; j++) { double d = colour_gap(RGB(CODEC[i]), RGB(CODEC[j]), e); if (d < least) { least = d; a = j + 1; b = i + 1; } } printf("Farbcode colours, eyes %s: smallest difference %.1f (colours %d and %d)\n", E[e], least, a, b); CHECK(least >= (e ? 15 : 25)); }
	  for (int i = 0; i < C_MAX; i++) CHECK(contrast(RGB(CODEC[i]), i == 1 || i == 5 || i == 6 ? INK : WHITE) >= 3);
	  /* every ground, also while it changes: the edge of the stones and the signs on it stand out, 3 to 1 is the usual limit for signs, 4.5 for small writing */
	  double edge = 99, below = 99, weak = 99; for (int s = 0; s < 3; s++) for (int k = 0; k <= 16; k++) { code_ground(s ? s - 1 : 0, s, k); double a = contrast(code_ink, RGB(code_bg)), b = contrast(code_ink, RGB(code_desk)), w = contrast(code_ink, RGB(code_mix(code_bg, code_ink == INK ? 0x6A6E8C : 0xFFFFFF, 5))); if (a < edge) edge = a; if (b < below) below = b; if (k == 16 && w < weak) weak = w; if (k == 16) printf("Farbcode ground %d: edges and numbers %.1f to 1, below %.1f, number on a pale sign %.1f\n", s, a, b, w); }
	  printf("Farbcode, also while the ground changes: at least %.1f and %.1f to 1\n", edge, below); CHECK(edge >= 4 && below >= 3 && weak >= 3); }
	{ /* the count for pairs of rows. Four stones: all of them, ten colours with doubles contain all the smaller games. Five and six: all rows of few colours, and many others */
	  int wrong = 0, all = only ? 10000 : getenv("QUICK") ? 1296 : 4096, m = 0; long pairs = 0; static int r[16000][6]; static uint8_t b[16000][6];
	  for (int hi = 6; hi <= 10; hi++) for (int i = 0; i < 10000; i++) { int d[4] = {i / 1000, i / 100 % 10, i / 10 % 10, i % 10}, top = 0; for (int j = 0; j < 4; j++) if (d[j] > top) top = d[j]; if (hi == 6 ? top < 6 : top == hi - 1) { for (int j = 0; j < 4; j++) { r[m][j] = d[j] + 1; b[m][j] = (uint8_t)(d[j] + 1); } m++; } } CHECK(m == 10000);
	  for (int i = 0; i < all; i++) for (int j = 0; j < all; j++, pairs++) { int h = code_hits(b[i], b[j], 4); wrong += h != hits_by_hand(r[i], r[j], 4); if (i < 200 && j < 1296) wrong += h != hits_by_pairs(r[i], r[j], 4); }
	  for (int p = 5; p <= 6; p++) { int few = p == 5 ? 5 : 4, n = p == 5 ? 3125 : 4096, step = only ? 1 : 3; for (int i = 0; i < n; i++) for (int j = 0, q = i; j < p; j++, q /= few) b[i][j] = (uint8_t)(r[i][j] = q % few + 1); for (int i = 0; i < n; i += step) for (int j = 0; j < n; j++, pairs++) wrong += code_hits(b[i], b[j], p) != hits_by_hand(r[i], r[j], p);
	    for (int i = 0; i < 2000000; i++, pairs++) { int x[6], y[6]; uint8_t u[6] = {0}, v[6] = {0}; for (int j = 0; j < p; j++) { u[j] = (uint8_t)(x[j] = 1 + (int)rnd(10)); v[j] = (uint8_t)(y[j] = rnd(3) ? 1 + (int)rnd(10) : x[rnd((uint32_t)j + 1)]); } int h = code_hits(u, v, p); wrong += h != hits_by_hand(x, y, p) || (i < 20000 && h != hits_by_pairs(x, y, p)); } }
	  printf("Farbcode: %ld pairs of rows counted, %d wrong\n", pairs, wrong); CHECK(!wrong); }
	{ double worst = 0; int least = 1; for (int p = 4; p <= 6; p++) for (int k = 6; k <= 10; k++) for (int d = 0; d < 2; d++) { /* hidden rows: only allowed ones, all of them, equally often */
		static int cnt[10000], one[6][10], two[15][100]; Code c; memset(&c, 0, sizeof c); memset(cnt, 0, sizeof cnt); memset(one, 0, sizeof one); memset(two, 0, sizeof two); c.pins = (uint8_t)p; c.colours = (uint8_t)k; c.doubles = (uint8_t)d; int kinds = 0, want = 1; for (int i = 0; i < p; i++) want *= d ? k : k - i;
		int n = want <= 10000 ? want * 40 : 100000; for (int i = 0; i < n; i++) { code_new(&c); const uint8_t *q = c.key; int id = 0; for (int j = 0, t = 0; j < p; j++) { CHECK(q[j] >= 1 && q[j] <= k); id = id * k + q[j] - 1; one[j][q[j] - 1]++; for (int l = 0; l < j; l++, t++) { if (!d) CHECK(q[l] != q[j]); two[t][(q[l] - 1) * 10 + q[j] - 1]++; } } for (int j = p; j < 6; j++) CHECK(!q[j]); if (want <= 10000) { static int last = -1; (void)last; cnt[id % 10007 % 10000]++; } }
		double z = 0, chi, e = (double)n / k; for (int j = 0; j < p; j++) { chi = 0; for (int a = 0; a < k; a++) chi += (one[j][a] - e) * (one[j][a] - e) / e; z = (chi - (k - 1)) / sqrt(2.0 * (k - 1)); if (z > worst) worst = z; }
		int cells = d ? k * k : k * (k - 1); e = (double)n / cells; for (int t = 0; t < p * (p - 1) / 2; t++) { chi = 0; for (int a = 0; a < k; a++) for (int g = 0; g < k; g++) if (d || a != g) chi += (two[t][a * 10 + g] - e) * (two[t][a * 10 + g] - e) / e; z = (chi - (cells - 1)) / sqrt(2.0 * (cells - 1)); if (z > worst) worst = z; }
		if (want <= 1296) { for (int i = 0; i < 10000; i++) kinds += cnt[i] > 0; if (id_unique(p, k, d) != kinds) least = 0; } }
	  printf("Farbcode: hidden rows of all 30 settings follow the rules, every colour and every pair of colours equally often in every place: worst %.1f (limit 8)\n", worst); CHECK(worst < 8 && least); }
	/* the first time: explanation, start page, game. Start values 4, 6 and no */
	os_init(77); at(20, 9, 0); code_page_open(); CHECK(screen == CODE && !sv.code.seen && !sv.rounds); shot("farbcode_erklaerung"); tapp(120, 100); CHECK(!sv.code.seen); tapp(120, 215); CHECK(sv.code.seen && !sv.code.run && sv.code.pins == 4 && sv.code.colours == 6 && !sv.code.doubles); tapp(120, 230); CHECK(!sv.code.run); shot("farbcode_start");      /* touched twice: nothing starts */
	go(0, 500); tapp(118, 112); CHECK(sv.code.colours == 6); for (int i = 0; i < 6; i++) tapp(212, 112); CHECK(sv.code.colours == 10); tapp(200, 184); CHECK(sv.code.doubles); tapp(213, 64); CHECK(sv.code.pins == 6); shot("farbcode_start_voll"); tapp(212, 10); CHECK(!sv.code.seen); go(0, 500); tapp(120, 215); go(0, 500); home(); CHECK(screen == HOME && !sv.rounds); code_restart(); code_page_open(); CHECK(screen == CODE && sv.code.colours == 10 && sv.code.doubles && sv.code.pins == 6);
	for (int g = 0; g < 60; g++) { /* all thirty settings, found (after 1 to 20 tries) and not found, played with the finger */
		static const uint8_t WHEN[] = {1, 8, 12, 17, 20, 13}; int p = 4 + g / 20, k = 6 + g % 20 / 4, d = g >> 1 & 1, find = g & 1, tries = find ? WHEN[g / 2 % 6] : C_TRY, show = g % 20 == 2 || g % 20 == 12 || g % 20 == 18; uint8_t key[6]; char nm[60];
		at(21 + g, 9, 0); sv.sleep = 0; code_page_open(); CHECK(!code_moves); code_settings(p, k, d); CHECK(!sv.rounds && !sv.right[PUZZLE] && !sv.tried[PUZZLE]); tapp(120, 230); CHECK(sv.code.run == 1 && sv.rounds == 1 && !sv.code.n && ground() == RGB(CODEG[0])); memcpy(key, sv.code.key, 6); go(0, 500);
		if (g % 20 == 2) { sprintf(nm, "farbcode_%d_neu", p); shot(nm); }
		code_lay(1); CHECK(sv.code.row[0] == 1 && sv.code.at == 1); code_lay(1); CHECK(sv.code.row[1] == (d ? 1 : 0)); code_place(1); CHECK(!sv.code.row[1] && sv.code.at == 1); code_place(p - 1); CHECK(sv.code.at == p - 1); code_lay(k); CHECK(sv.code.row[p - 1] == k && sv.code.at == 1); if (k & 1) { tapp(230, C_PAL + C_PALH + 20); CHECK(!sv.code.row[1]); }
		for (int i = 2; i < p; i++) code_lay(i); CHECK(sv.code.at == p && !sv.code.n); if (g % 20 == 2) { sprintf(nm, "farbcode_%d_voll", p); shot(nm); } go(0, 500); code_place(0); CHECK(!sv.code.row[0] && !sv.code.at); go(0, 500); for (int i = p - 1; i >= 0; i--) code_place(i); for (int i = 0; i < p; i++) CHECK(!sv.code.row[i]); CHECK(!sv.code.at);
		for (int t = 1; t <= tries; t++) {
			int was = ground(), n = 0, steps = 0; code_blind = t % 5 != 4 && t < tries; code_guess(find && t == tries); code_blind = 0;
			if (t < tries) {
				CHECK(sv.code.run == 1 && sv.code.n == t && !sv.code.at && !memcmp(key, sv.code.key, 6) && sv.code.first == code_page(&sv.code, 0) && !os_note());
				if (code_stage(t) != code_stage(t - 1)) { dirty = 1; go(0, 1); for (n = 0; n < 40; n++) { int b = ground(); go(0, 25); steps += ground() != b; } CHECK(steps >= 1 && steps <= 6); (void)was; }      /* the ground changes in small steps */
				code_moves = 0; dirty = 1; go(0, 10); CHECK(ground() == RGB(CODEG[t < 10 ? 0 : t < 15 ? 1 : 2])); if (t % 3 == 0 || t > 16 || t == 13) code_list_right();
			}
			if (t == 3 && t < tries) { go(0, 500); code_lay(2); home(); CHECK(screen == HOME); code_restart(); go(61, 61000); code_page_open(); CHECK(screen == CODE && sv.code.run == 1 && sv.code.n == 3 && sv.code.row[0] == 2 && sv.rounds == 1 && sv.code.pins == p && sv.code.colours == k && sv.code.doubles == d); code_place(0); tapp(60, 60); CHECK(!sv.code.seen); if (g == 0) shot("farbcode_erklaerung_im_spiel"); go(0, 500); tapp(120, 215); go(0, 500); CHECK(sv.code.seen && sv.code.n == 3); }
			if (show && (t == 9 || t == 14 || t == 19) && t < tries) { code_lay(3); code_lay(5); sprintf(nm, "farbcode_%d_%d_%d", p, k, t); shot(nm); code_place(0); code_place(1); code_place(0); }
			if (t == tries - 1 && t > 7) { /* back through the list, every try is there, and the next one shows the newest page again */
				int seen = 0, f = sv.code.first; for (int i = f; i < f + (p == 4 ? 12 : 7) && i < t; i++) seen |= 1 << i; for (int q = 0; q < 5 && code_page(&sv.code, 0); q++) { tapp(228, 30); code_list_right(); CHECK(sv.code.seen); for (int i = sv.code.first; i < sv.code.first + (p == 4 ? 12 : 7) && i < t; i++) seen |= 1 << i; } go(0, 500); CHECK(seen == (1 << t) - 1 && !sv.code.first); if (show && t == 19) { sprintf(nm, "farbcode_%d_zurueck", p); shot(nm); } if (f) { code_restart(); CHECK(!sv.code.first); tapp(228, 90); CHECK(sv.code.first > 0); tapp(228, 30); } } }
		CHECK(sv.code.run == 2 && sv.right[PUZZLE] == find && sv.tried[PUZZLE] == 1 && sv.rounds == 1 && resting() && sv.code.n == tries);
		if (!find) { CHECK(code_moves == 2 && screen == CODE); if (g % 4 == 0) { go(0, 500); tapp(120, 230); CHECK(!code_moves && sv.code.run == 2 && screen == CODE); tapp(120, 215); CHECK(sv.code.run == 2); } else for (int i = 0; i < 80; i++) go(0, 100); }
		CHECK(!code_moves && !os_note()); for (int i = 0; i < p; i++) CHECK(fb[130 * W + 120 - p * (236 / p) / 2 + i * (236 / p) + 12] == RGB(CODEC[key[i] - 1])); CHECK(ground() != RGB(CODEG[2]));      /* the hidden row is on the glass, without another touch */
		go(0, 500); if (g % 20 > 17) { sprintf(nm, find ? "farbcode_offen_%d" : "farbcode_polizei_%d", p); shot(nm); }
		tapp(120, 100); CHECK(screen == CODE); if (g % 3) { tapp(120, 215); CHECK(screen == WAIT && !sv.code.run); home(); home(); tapp(60, 60); CHECK(screen == WAIT); home(); code_restart(); go(31 * 60, 10); code_page_open(); }
		else { home(); code_restart(); home(); tapp(60, 60); CHECK(screen == CODE && sv.code.run == 2); go(0, 500); code_restart(); go(31 * 60, 10); code_page_open(); CHECK(screen == CODE && sv.code.run == 2); tapp(120, 215); CHECK(screen == CODE && !sv.code.run); }      /* gone too soon: the end is still there, also when the rest is over */
		CHECK(screen == CODE && !sv.code.run && sv.code.pins == p && sv.code.colours == k && sv.code.doubles == d && sv.rounds == 1); }
	sv.tried[NUMBERS] = 8; sv.right[NUMBERS] = 6; sv.tried[PUZZLE] = 2; sv.right[PUZZLE] = 1; screen = REPORT; dirty = 1; go(0, 1); shot("farbcode_bericht"); screen = HOME;
	test_code_police();
	{ /* one game is one round: nothing may be gained by changing between game and tasks */
	  at(150, 9, 0); sv.sleep = 0; sv.rounds_i = 1; sv.tasks_i = 1; code_page_open(); tapp(120, 230); go(0, 500); code_guess(0); goal(180, 60); for (int i = 0; i < 8; i++) right(); CHECK(sv.rounds == 2 && screen == DONE); home(); code_page_open(); CHECK(screen == WAIT); go(31 * 60, 10); CHECK(!closed());
	  while (screen != HOME) home(); home(); tapp(60, 60); CHECK(screen == CODE && sv.code.n == 1); go(0, 500); code_guess(1); CHECK(sv.rounds == 2); go(0, 500); tapp(120, 215); CHECK(screen == WAIT && day_full()); go(31 * 60, 10); code_page_open(); CHECK(screen == WAIT);
	  /* tasks begun in the last round: they are finished first, the game waits until tomorrow */
	  at(151, 9, 0); goal(180, 60); right(); home(); code_page_open(); CHECK(screen == CODE); home(); goal(180, 60); for (int i = 0; i < 7; i++) right(); CHECK(sv.rounds == 1); go(31 * 60, 10); goal(180, 60); right(); CHECK(sv.pos == 1); home(); code_page_open(); CHECK(screen == LEARN && !sv.code.run); shot("farbcode_lernen_morgen");
	  sv.rounds = 1; screen = CODE; go(0, 500); tapp(120, 230); CHECK(screen == HOME && !sv.code.run);        /* the start page was still open */
	  at(152, 9, 0); code_page_open(); CHECK(screen == CODE); home(); home(); tapp(60, 60); CHECK(screen == LEARN); shot("farbcode_lernen");
	  /* a new day ends an open game */
	  code_page_open(); tapp(120, 230); go(0, 500); code_guess(0); at(153, 0, 1); CHECK(!sv.code.run && !sv.rounds); }
	{ /* a damaged game is thrown away, the settings of the parents stay */
	  int kept = 0, ends = 0; os_init(5); at(60, 9, 0); sv.pin[0] = 7; for (int i = 0; i < 200000; i++) { uint8_t *p = (uint8_t *)&sv.code; if (i % 50 == 0) { code_reset(&sv.code); sv.code.pins = (uint8_t)(4 + rnd(3)); sv.code.colours = (uint8_t)(6 + rnd(5)); sv.code.doubles = (uint8_t)rnd(2); code_new(&sv.code); sv.code.seen = 1; for (int j = (int)rnd(400); j > 0 && sv.code.run == 1; j--) code_tap(&sv.code, (int)rnd(240), rnd(9) ? C_PAL + (int)rnd(240 - C_PAL) : (int)rnd(240), ms), sv.code.seen = 1; }
	    p[rnd(sizeof(Code))] = (uint8_t)(rnd(2) ? rnd(12) : rnd(256)); CHECK(os_loaded() && sv.pin[0] == 7 && code_ok(&sv.code)); ends += sv.code.run == 2; if (sv.code.run) { kept++; for (int j = 0; j < 6; j++) CHECK(j < sv.code.pins ? sv.code.key[j] >= 1 && sv.code.key[j] <= 10 : !sv.code.key[j]); } code_tap(&sv.code, (int)rnd(240), (int)rnd(240), ms); CHECK(code_ok(&sv.code)); if (i % 500 == 0) code_draw(&sv.code, ms); } CHECK(kept > 1000 && ends > 100);
	  /* a save from before this game: all zero */ memset(&sv.code, 0, sizeof sv.code); CHECK(os_loaded() && sv.code.colours == 6 && sv.code.pins == 4 && sv.pin[0] == 7); }
	{ static const struct { const char *s; const Font *f; int w; } X[] = {{"richtiger Platz", &F18, 160}, {"anderer Platz", &F18, 160}, {"Mastermind", &F18, 136}, {"Knack den Tresor!", &F14, 136}, {"Steine", &F18, 86}, {"Farben", &F18, 86}, {"Doppelte", &F18, 86}, {"nein", &F18, 60}, {"Mastermind", &F18, 112}, {"Knobeln", &F18, 112}, {"morgen wieder", &F14, 112}, {"Weiter", &F18, 130}, {"Start", &F26, 160}, {"Tatü tata!", &F26, 170}, {"Der Tresor ist offen!", &F18, 232}, {"Die Polizei war schneller!", &F18, 232}, {"Prüfen", &F26, 124}, {"POLIZEI", &F14, 84}};
	  for (int i = 0; i < COUNT(X); i++) if (text_w(X[i].s, X[i].f) > X[i].w) { CHECK(0); printf("zu breit: %s %d\n", X[i].s, text_w(X[i].s, X[i].f)); } CHECK(wrap(120, 6, 230, 22, "Finde die versteckten Farben.", &F18, INK) <= 2); }
}
static void test_code_days(void)
{
	/* a child who tries everything for many days */
	long taps = 0, games = 0, ended = 0, found = 0, police = 0; os_init(4711); sv.sleep = 0; const int days = getenv("LONG") ? 120 : 24; for (int day = 0; day < days; day++) {
		at(200 + day, 6, 0); sv.rounds_i = (uint8_t)(day % 4); sv.tasks_i = (uint8_t)(day / 4 % 3); sv.rest_i = (uint8_t)(day / 12 % 3); int N = TASKS[sv.tasks_i], R = ROUNDS[sv.rounds_i], started = 0, over = 0, chosen = 0, today = sv.day; uint32_t end = T + 64000;
		while (T < end) { int run = sv.code.run, n = sv.code.n, rounds = sv.rounds, pos = sv.pos, tr = sv.tried[PUZZLE], was = tr + tried(), rest = resting(), scr = screen, x = (int)rnd(240), y = (int)rnd(240); uint8_t key[6], set[3] = {sv.code.pins, sv.code.colours, sv.code.doubles}; memcpy(key, sv.code.key, 6);
			if (scr == CODE && run == 1 && sv.code.seen && rnd(400) == 0) { go(0, 500); for (int i = sv.code.pins - 1; i >= 0; i--) code_place(i); code_guess(1); }      /* sometimes the child knows */
			else if (rnd(40) == 0) { os_home(1); go(0, 50); os_home(0); } else { if (screen == HOME || screen == MENU) { x = 60; y = 60; if (screen == HOME) { os_home(1); go(0, 50); os_home(0); } } else if (screen == LEARN && rnd(2)) { x = 180; y = 210; } else if (screen == CODE && run != 1 && rnd(3) == 0) { x = 120; y = 225; } if (screen == CODE && run == 1 && y < C_PAL && rnd(9)) y = C_PAL + y % (239 - C_PAL); os_touch(x, y, 1); os_touch(x, y, 0); taps++; }
			if (taps % 50) dirty = 0;
			go(rnd(20) ? 2 : rnd(900), 200 + rnd(900)); CHECK(code_ok(&sv.code)); if (sv.day != today) break;
			if (sv.code.run == 1 && run != 1) { started++; CHECK(!rest && !run && scr == CODE && sv.rounds == rounds + 1); } if (sv.code.run == 2 && run == 1) { over++; ended++; found += code_won(&sv.code); police += !code_won(&sv.code); CHECK(resting() && sv.tried[PUZZLE] == tr + 1 && (code_won(&sv.code) || sv.code.n == C_TRY)); } else chosen += sv.tried[PUZZLE] + tried() - was;
			if (run == 1 && sv.code.run) CHECK(!memcmp(key, sv.code.key, 6) && set[0] == sv.code.pins && set[1] == sv.code.colours && set[2] == sv.code.doubles && sv.code.n >= n && sv.code.n <= n + 1); if (rest) CHECK((sv.code.run == run || (run == 2 && !sv.code.run)) && (sv.code.run != 1 || sv.code.n == n) && was == sv.tried[PUZZLE] + tried());
			CHECK(!os_note() || (screen == CODE && sv.code.run == 2 && !code_won(&sv.code)));
			CHECK(sv.rounds * N + sv.pos <= R * N && sv.rounds >= rounds && (sv.rounds > rounds || sv.pos >= pos)); CHECK(chosen + started * N <= R * N); if (screen != HOME && screen != MENU && screen != LEARN && screen != CODE && screen != TASK && screen != DONE && screen != WAIT) screen = HOME;
			if (taps % 97 == 0 && screen != TASK) code_restart(); }
		games += started; CHECK(over <= started && started <= R); }
	printf("Farbcode: %ld random touches in %d days, %ld games begun, %ld ended, %ld found, %ld times the police. Never more than the rounds of the day\n", taps, days, games, ended, found, police); CHECK(games > days / 3 && ended > days / 4 && police > 2 && found > 2);
}
