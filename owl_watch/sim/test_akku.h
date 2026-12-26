/* The battery: sign, saver, light. Included by test.c, uses its helpers */
static uint32_t nz = 77; static int noise(int n) { nz = nz * 1103515245u + 12345u; return (int)(nz >> 16) % (2 * n + 1) - n; }
static void drain(int s, int percent, int wild, int cable) { while (s--) { int p = percent + (wild ? noise(wild) : 0); os_battery(p < 0 ? 0 : p, cable); go(1, 1000); } }
static void fresh_day(int d, int h) { os_init(31); os_camera(1); os_voice(3); os_phone(0); CHECK(sv.akku_from == 20); sv.akku_from = 10; M += 100000; at(d, h, 0); }      /* 20 is the first setting, the tests below count with 10 */
static void save_now(void) { drain(400, 5, 2, 0); CHECK(saving()); if (screen == AKKUNOTE) tapp(120, 210); CHECK(screen == HOME); }
static int lit(void) { int n = 0; for (int i = 0; i < W * H; i++) n += fb[i] != 0; return n; }
static void akku_test(void)
{
	static uint32_t pk[4096]; int k = 0; uint32_t t; FILE *f = fopen("build/test_inhalt.bin", "rb"); size_t kn = f ? fread(pk, 1, sizeof pk, f) : 0; if (f) fclose(f);
	/* the sign: on four pages in the same place, on none without a measurement */
	fresh_day(20, 10); CHECK(battery == -1 && !sv.akku && sv.akku_from == 10); os_battery(63, 0); CHECK(battery == 63); go(0, 10); shot("akku_uhr");
	{ static uint16_t s[4][14 * 29]; (void)s; for (int p = 0; p < 4; p++) { int n = 0; if (p == 1 || p == 3) home(); if (p == 2) { tapp(60, 60); CHECK(screen == LEARN); } if (p == 3) { tapp(180, 180); CHECK(screen == TOOLS); } dirty = 1; go(0, 1); CHECK(has_sign(screen)); if (p == 0) CHECK(screen == HOME);
#ifdef TOP
	  for (int y = -18; y < -4; y++) for (int x = 106; x < 135; x++) s[p][n++] = fb[y * W + x];
#endif
	  (void)n; shot(p == 1 ? "akku_menu" : p == 2 ? "akku_lernen" : p == 3 ? "akku_werkzeug" : "akku_uhr2"); }
#ifdef TOP
	  for (int p = 1; p < 4; p++) CHECK(!memcmp(s[0], s[p], sizeof s[0]));
#endif
	  os_battery(63, 1); dirty = 1; go(0, 1); shot("akku_laedt"); os_battery(63, 0); }
	fresh_day(20, 10); sv.akku_from = 0; CHECK(contrast(WHITE, INK) > 3 && contrast(CORAL, INK) > 3 && contrast(YELLOW, INK) > 3); for (int p = 13; p < 17; p++) { int red = 0, white = 0; akku_n = 0; os_battery(p, 0); go(0, 1); for (int y = -20; y < 24; y++) for (int x = 200; x < 232; x++) { int xx = x; if (y < 0) xx -= 97; if (y * W + xx < 0 && sizeof fb == W * H * 2) continue; red += fb[y * W + xx] == CORAL; white += fb[y * W + xx] == WHITE; } CHECK(p < 15 ? red > 90 : !red && white > 90); }
	/* the limits: slowly down with noise, an hour at the limit, slowly up. It begins once and ends once */
	for (int lim = 10; lim <= 30; lim += 10) {
		int was = 0, turns = 0, on_at = -1, off_at = -1; fresh_day(20, 10); sv.akku_from = (uint8_t)lim;
		#define LOOK(p) do { if (sv.akku != was) { was = sv.akku; turns++; if (was) on_at = p; else off_at = p; } } while (0)
		for (int p = lim * 10 + 60; p >= lim * 10; p--) for (int s = 0; s < 20; s++) { drain(1, p / 10, 4, 0); LOOK(p); }
		for (int s = 0; s < 3600; s++) { drain(1, lim, 4, 0); LOOK(lim * 10); }
		CHECK(turns == 1 && saving() && on_at >= lim * 10 - 5 && on_at <= lim * 10 + 12);
		for (int s = 0; s < 3600; s++) { drain(1, lim + 2, 4, 0); LOOK(lim * 10 + 20); }
		CHECK(turns == 1); for (int p = lim * 10 + 20; p <= lim * 10 + 80; p++) for (int s = 0; s < 20; s++) { drain(1, p / 10, 4, 0); LOOK(p); }
		CHECK(turns == 2 && !saving() && off_at >= lim * 10 + 40); printf("saver at %d percent: begins at %d.%d, ends at %d.%d, %d changes with noise of 4 percent\n", lim, on_at / 10, on_at % 10, off_at / 10, off_at % 10, turns);
	}
	fresh_day(20, 10); sv.akku_from = 0; drain(3000, 1, 1, 0); CHECK(!sv.akku && battery <= 2);
	/* wrong measurements: the first one, single ones, ten seconds, none at all */
	fresh_day(20, 10); drain(1, 0, 0, 0); drain(300, 60, 2, 0); CHECK(!sv.akku && battery > 55); for (int i = 0; i < 50; i++) { drain(1, 0, 0, 0); drain(20, 60, 2, 0); CHECK(!sv.akku); } drain(10, 0, 0, 0); drain(100, 60, 0, 0); CHECK(!sv.akku);
	drain(20, -1, 0, 0); CHECK(battery >= 0); for (int i = 0; i < 40; i++) { os_battery(-1, 0); go(1, 1000); } CHECK(battery == -1 && !sv.akku); drain(1, 60, 0, 0); CHECK(battery == 60);
	/* the original software never says less than 10 */
	fresh_day(20, 10); drain(1500, 10, 0, 0); CHECK(saving());
	/* a call lowers the voltage: 18 percent looks like 3 */
	CHECK(kn && os_content(pk, (uint32_t)kn)); fresh_day(20, 10); os_phone(1); drain(300, 18, 2, 0); home(); tapp(120, 214); kon(0); CHECK(call == 1); os_call_event(1); drain(900, 3, 2, 0); CHECK(call == 2 && !sv.akku && battery >= 16); os_call_event(2); drain(20, 9, 2, 0); drain(600, 18, 2, 0); CHECK(!sv.akku && battery >= 16);
	/* it never begins in a call, but soon after it */
	home(); tapp(120, 214); kon(0); os_call_event(1); akku_avg = 5 * 1024; drain(300, 5, 1, 0); CHECK(call == 2 && screen == CALL && !sv.akku); os_call_event(2); drain(3, 5, 1, 0); CHECK(saving()); os_phone(0); ct = (const uint8_t *)INHALT;
	/* the notice, the black page, the button */
	fresh_day(20, 10); for (int i = 0; i < 200 && !saving(); i++) drain(1, 5, 2, 0); CHECK(!k && saving() && screen == AKKUNOTE); shot("akku_hinweis"); { int n = 0; for (int i = 0; i < 70; i++) { drain(1, 5, 2, 0); n += screen == AKKUNOTE; } CHECK(screen == HOME); } go(20, 20000); CHECK(os_light() == 0); shot("akku_sparen");
	CHECK(lit() < W * H / 8); { int n = 0; os_dirty(); for (int i = 0; i < 600; i++) { drain(1, 5, 4, 0); n += os_dirty(); } CHECK(n == 10); }
	tapp(120, 120); CHECK(screen == HOME && os_light() == 1); go(11, 11000); CHECK(!os_light()); home(); CHECK(screen == AKKU && os_light() == 2); shot("akku_taste_ohne_telefon"); tapp(120, 73); tapp(120, 143); CHECK(screen == AKKU && !call); go(21, 21000); CHECK(screen == HOME); home(); home(); CHECK(screen == HOME);
	os_battery(100, 0); hh = 23; mi = 58; sv.al[0].mode = 0; at(20, 20, 44); while (screen != HOME) home(); dirty = 1; go(0, 1); CHECK(fb[120 * W] == 0 && fb[120 * W + W - 1] == 0); at(20, 10, 13);      /* the widest time still fits */
	/* the cable: three seconds are not enough. Without it the saver comes back, after a minute */
	drain(3, 5, 1, 1); drain(5, 5, 1, 0); CHECK(saving()); drain(6, 6, 1, 1); CHECK(!sv.akku && charging); go(0, 1); shot("akku_uhr_laedt"); drain(40, 5, 1, 0); CHECK(!sv.akku); drain(60, 5, 1, 0); CHECK(saving() && screen == AKKUNOTE);
	for (int i = 0; i < 100; i++) drain(1, 5, 1, i & 1); CHECK(saving());                                          /* a loose cable */
	/* nothing is lost: a question, an explanation, dice, a drawing, a memo, a film */
	for (int m = 0; m < 2; m++) { int q[8]; fresh_day(20, 10); drain(200, 11, 0, 0); home(); tapp(60, 60); tapp(180, 60); CHECK(screen == TASK && app == NUMBERS); if (m) wrong(); q[0] = qa; q[1] = qb; q[2] = kind; q[3] = answer; q[4] = picked; q[5] = opt[0]; q[6] = sv.pos; q[7] = sv.tried[NUMBERS];
		for (int i = 0; i < 400 && !saving(); i++) { active_at = ms; drain(1, 5, 2, 0); } CHECK(saving() && screen == AKKUNOTE); tapp(9, 9); for (int i = 0; i < 40; i++) { tapp((int)rnd(240), (int)rnd(170)); if (i % 7 == 0) home(); drain(3, 5, 2, 0); }
		CHECK(saving()); drain(30, 6, 0, 1); if (screen != TASK) { home(); go(0, 10); } CHECK(!sv.akku && screen == TASK && app == NUMBERS && q[0] == qa && q[1] == qb && q[2] == kind && q[3] == answer && q[4] == picked && q[5] == opt[0] && q[6] == sv.pos && q[7] == sv.tried[NUMBERS]); if (m) { CHECK(explaining()); tapp(120, 206); CHECK(sv.pos == q[6] + 1); } else right(); }
	fresh_day(20, 10); drain(200, 11, 0, 0); TOOL(120, 210); throw_dice(); settle(); { int a = thrown[0]; CHECK(screen == DICE && has_throw == 2); for (int i = 0; i < 400 && !saving(); i++) { active_at = ms; drain(1, 5, 2, 0); } CHECK(saving()); drain(100, 5, 0, 0); drain(10, 6, 0, 1); CHECK(screen == DICE && has_throw == 2 && thrown[0] == a); }
	fresh_day(20, 10); drain(200, 11, 0, 0); TOOL(200, 90); CHECK(screen == NOTE); os_touch(20, 20, 1); { static uint8_t keep[sizeof sv.note]; for (int i = 0; i < 400; i++) { os_touch(20 + i % 200, 90 + isin(i * 3) * 60 / 16384, 1); drain(1, 5, 2, 0); } CHECK(!saving()); os_touch(200, 60, 0); go(0, 10); memcpy(keep, sv.note, sizeof keep); drain(3, 5, 2, 0); CHECK(saving()); drain(200, 5, 2, 0); drain(10, 6, 0, 1); CHECK(screen == NOTE && !memcmp(keep, sv.note, sizeof keep)); }
	fresh_day(20, 10); drain(200, 11, 0, 0); TOOL(40, 150); tapp(120, 60); CHECK(voice == 1); drain(28, 5, 0, 0); CHECK(voice == 1); akku_avg = 5 * 1024; akku_low = 70; drain(2, 5, 0, 0); CHECK(saving() && !voice && memos() == 1 && sv.memo[0].secs >= 28);
	fresh_day(20, 10); drain(200, 11, 0, 0); home(); tapp(60, 180); tapp(40, 208); tapp(120, 208); CHECK(filming); akku_avg = 5 * 1024; akku_low = 70; drain(3, 5, 0, 0); CHECK(!saving()); for (int i = 0; i < 14; i++) go(1, 1000); CHECK(saving() && !filming && shots() == 1); drain(100, 5, 0, 0); drain(10, 6, 0, 1); CHECK(screen == HOME);
	/* alarm and timer */
	fresh_day(21, 10); sv.al[1].mode = 2; sv.al[1].h = 11; sv.al[1].m = 0; sv.timer_s = 3600; TOOL(120, 30); tapp(120, 210); CHECK(timer_on); while (screen != HOME) home(); save_now(); at(21, 10, 59); CHECK(!os_alarm()); at(21, 11, 0); CHECK(screen == RING && os_alarm() == 2 && os_light() == 2 && saving()); go(5, 5000); shot("akku_wecker"); tapp(120, 198); CHECK(screen == HOME && !os_alarm() && saving()); sv.al[1].mode = 0;
	{ int n = 0; while (screen != RING && n < 4000) { drain(1, 5, 2, 0); n++; } CHECK(screen == RING && ring_kind == 1 && saving()); tapp(120, 198); go(0, 10); CHECK(screen == HOME && saving()); }
	/* calls and SOS */
	CHECK(os_content(pk, (uint32_t)kn)); fresh_day(21, 10); os_phone(1); save_now(); home(); CHECK(screen == AKKU); shot("akku_taste"); tapp(120, 73); CHECK(screen == PEOPLE); go(1, 1000); CHECK(screen == PEOPLE); kon(0); CHECK(call == 1 && os_call_want() == 1); os_call_event(1); drain(300, 2, 2, 0); CHECK(call == 2 && screen == CALL && os_light() == 2); os_call_event(2); go(0, 10); CHECK(screen == HOME && saving()); go(0, 10); CHECK(lit() < W * H / 8);
	CHECK(os_call_incoming("+491510000001") && screen == CALL && os_alarm()); go(1, 1000); CHECK(screen == CALL); tapp(180, 205); CHECK(os_call_want() == 2); tapp(120, 205); CHECK(screen == HOME && !call); CHECK(!os_call_incoming("+4915199999999"));
	home(); tapp(120, 143); CHECK(screen == SOS); go(2, 2000); CHECK(screen == SOS); go(4, 4000); CHECK(call == 1 && sos); { int n = 0; while (call && n < 20) { os_call_event(3); go(0, 10); n++; } CHECK(!call && screen == HOME && saving()); }
	os_home(1); go(0, 50); go(2, 2100); CHECK(screen == PIN); go(3, 3000); CHECK(screen == SOS); os_home(0); go(1, 1000); tapp(120, 200); CHECK(screen == HOME); home(); tapp(120, 73); home(); go(0, 10); CHECK(screen == HOME);
	/* at night: no notice, no night light, parents and SOS as always, the alarm rings */
	fresh_day(21, 21); os_phone(1); CHECK(asleep()); drain(400, 5, 2, 0); CHECK(saving() && screen == HOME && !os_light()); shot("akku_nacht"); home(); CHECK(screen == AKKU && os_light() == 1); go(1, 1000); CHECK(screen == AKKU); tapp(120, 73); CHECK(screen == PEOPLE); go(1, 1000); CHECK(screen == PEOPLE); kon(2); CHECK(!call); kon(0); CHECK(call == 1); tapp(120, 205); CHECK(screen == HOME);
	sv.al[0].mode = 2; at(22, 7, 0); CHECK(screen == RING && saving()); tapp(120, 198); sv.al[0].mode = 0; at(22, 8, 0); CHECK(!asleep() && saving() && screen == HOME); os_phone(0); ct = (const uint8_t *)INHALT;
	/* the page for the parents, and the saver switched off until the watch is charged */
	fresh_day(21, 10); save_now(); home(); tapp(120, 207); CHECK(screen == PIN); pin1234(); CHECK(screen == ELTERN); cell("Akku"); CHECK(screen == SETUP && setpage == 7); shot("akku_eltern"); tapp(120, 60); CHECK(sv.akku_from == 20 && saving()); tapp(120, 110); CHECK(sv.akku == 2); shot("akku_eltern_aus"); home(); CHECK(screen == ELTERN); home(); go(0, 10); CHECK(screen == HOME && !saving()); home(); CHECK(screen == MENU); drain(3600, 5, 4, 0); CHECK(sv.akku == 2);
	drain(3, 5, 0, 1); drain(5, 5, 0, 0); CHECK(sv.akku == 2); drain(8, 5, 0, 1); CHECK(!sv.akku); drain(100, 5, 0, 0); CHECK(saving()); hold(); pin1234(); cell("Akku"); tapp(120, 60); CHECK(sv.akku_from == 30); tapp(120, 60); CHECK(sv.akku_from == 0); drain(2, 5, 0, 0); CHECK(!sv.akku && screen == SETUP); tapp(120, 60); CHECK(sv.akku_from == 10); drain(100, 5, 0, 0); CHECK(!sv.akku && screen == SETUP); tapp(200, 20); CHECK(screen == ELTERN);
	/* painting is behind the PIN: the saver waits, and it does not open that page for the child afterwards */
	fresh_day(21, 10); screen = PAINT; ptools = 0; for (int i = 0; i < 400; i++) { active_at = ms; drain(1, 5, 2, 0); CHECK(screen == PAINT); } home(); home(); home(); go(1, 1000); go(1, 1000); CHECK(saving()); drain(10, 6, 0, 1); go(0, 10); CHECK(screen == HOME);
	{ const char *w[] = {"Uhr und Anrufe gehen weiter.", "Uhr und Wecker gehen weiter."}; for (int i = 0; i < 2; i++) CHECK(text_w(w[i], &F14) < 222); }
	/* light in the night */
	(void)k;                                             /* the light in the night: see test_nacht.h */
	/* switched off and on: the saver goes on without a second notice. Broken numbers do not cost the other settings */
	{ static uint8_t kk[32768]; int n = os_save_size(); fresh_day(21, 10); sv.grade = 5; sv.akku_from = 20; sv.bright_n = 1; save_now(); memcpy(kk, os_save(), (size_t)n); os_init(9); memcpy(os_save(), kk, (size_t)n); CHECK(os_loaded()); go(1, 1000); CHECK(saving() && screen == HOME && sv.akku_from == 20 && sv.bright_n == 1); drain(30, 90, 2, 0); CHECK(!sv.akku);
	  memcpy(os_save(), kk, (size_t)n); sv.akku_from = 77; CHECK(os_loaded() && sv.akku_from == 20 && !sv.akku && sv.grade == 5); }
	/* a child who taps at random for days, with a battery that runs empty and is charged */
	CHECK(os_content(pk, (uint32_t)kn)); fresh_day(23, 0); os_phone(1); sv.al[0].mode = 2; sv.timer_s = 3600; { int days = getenv("LONG") ? 4 : 1, level = 9000, cable = 0, begins = 0, notes = 0, on = 0, seen[256] = {0}, wrongs = 0, spoilt = 0; t = 0;
	  for (int s = 0; s < 86400 * days; s++) {
		if (s % 7200 == 0 && !sv.akku_from) sv.akku_from = 20;      /* whoever taps at random behind the PIN may have chosen "nie", then there is nothing to see here */
		int a = tried(), c = sv.cam_used, r = sv.rounds, scr = screen, sav = saving(), back = (screen == BRIGHT && for_parents(bright_from)) || (screen == CALL && ktest); t++;      /* back: parents came here from behind the PIN, so the way leads back there */
		if (level < 300 && nz % 900 == 0) cable = 1; if (level > 7000 && cable && nz % 50 == 0) cable = 0; level += cable ? 5 : -1; if (level < 0) level = 0; if (level > 10000) level = 10000;
		os_battery(level / 100 + noise(3) - (call ? 8 : 0), cable); if (s % 2003 == 0) os_call_incoming("+491510000001"); if (call == 1 && noise(5) == 0) os_call_event(1); if (call == 2 && noise(20) == 0) os_call_event(2);
		if (noise(6) == 0) { if (noise(9) == 0) hold(); else home(); } int pin = screen == PIN && noise(3) == 0; if (pin) pin1234(); tapp((int)rnd(240), (int)rnd(240)); go(1, 990);
		if (saving() && !sav) begins++; if (screen == AKKUNOTE && scr != AKKUNOTE) notes++;
		if (saving()) { on++; seen[screen] = 1; if (!akku_goes_on(screen)) wrongs++; if (sav && (tried() > a || sv.cam_used > c || sv.rounds > r)) spoilt++; if (os_level() > DAYS[sv.bright] && os_level() > READABLE) wrongs++; }
		if (os_light() < 0 || os_light() > 3 || sv.akku > 2) wrongs++; if (for_parents(screen) && screen != PIN && !pin && !back && !for_parents(scr)) spoilt++;
	  }
	  printf("random tapping for %d days: saver on %d times, %d notices, %d of %d s, %d wrong pages, %d tasks or camera seconds in it, pages seen in it:", days, begins, notes, on, (int)t, wrongs, spoilt); for (int i = 0; i < 256; i++) if (seen[i]) printf(" %d", i); puts(""); CHECK(begins > 0 && notes <= begins && !wrongs && !spoilt && (days < 4 || (seen[AKKU] && seen[PEOPLE] && seen[SOS] && seen[CALL] && seen[RING] && seen[SETUP]))); }
	os_phone(0); ct = (const uint8_t *)INHALT; os_init(5);
}
