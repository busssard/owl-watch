/* The parts together: sleep mode, school mode and battery saver at the same time, and the menu of the parents. Included by test.c */
static void zusammen_test(void)
{
	static uint32_t pk[4096]; FILE *f = fopen("build/test_inhalt.bin", "rb"); size_t kn = f ? fread(pk, 1, sizeof pk, f) : 0; if (f) fclose(f);
	int school = -1; CHECK(kn && os_content(pk, (uint32_t)kn)); fresh_day(30, 9); os_phone(1); for (int d = 30; d < 60 && school < 0; d++) { at(d, 9, 0); if (kind_of(today()) == SCHULE) school = d; } CHECK(school > 0);
	/* the saver begins during school: no bright page, no sound, the button leads to the parents and SOS, the parents get in */
	sv.school = 1; sv.s_from = 480; sv.s_to = 780; at(school, 9, 0); go(0, 10); CHECK(in_school() && rests() == REST_SCHOOL && !sound_ok() && !play_ok()); drain(400, 5, 2, 0); CHECK(saving() && screen == HOME && !os_light() && !os_alarm());
	home(); CHECK(screen == AKKU); tapp(120, 73); CHECK(screen == PEOPLE); kon(0); CHECK(call == 1); hang_up(); home(); tapp(120, 143); CHECK(screen == SOS); tapp(120, 200); CHECK(screen == HOME); home(); tapp(120, 207); pin1234(); CHECK(screen == ELTERN);
	for (int i = 0; i < COUNT(FELD); i++) if (FELD[i].to != T_MEHR && FELD[i].to != ELTERN) { cell(FELD[i].name); go(2, 2000); CHECK(screen == FELD[i].to && for_parents(screen)); while (screen != ELTERN) { int s = screen; home(); CHECK(screen != s && for_parents(screen)); } }
	home(); CHECK(screen == HOME); sv.al[1].mode = 2; sv.al[1].h = 9; sv.al[1].m = 40; at(school, 9, 40); CHECK(screen == RING && !os_alarm() && saving()); tapp(120, 198); sv.al[1].mode = 0;
	/* charged during school, the child gets nothing but the clock. After school the page is not opened either, it is long gone */
	drain(10, 6, 0, 1); CHECK(!saving() && screen == HOME && in_school()); drain(10, 60, 0, 0); at(school, 13, 0); CHECK(!rests() && sound_ok() && screen == HOME);
	at(school, 21, 0); CHECK(rests() == REST_NIGHT && !play_ok()); at(school + 1, 10, 0); sv.school = 0; CHECK(play_ok()); sv.rounds = 5; CHECK(!play_ok() && sound_ok());
	/* every field of the menu is on the page, none covers another, every name fits */
	for (int m = 0; m < 2; m++) for (int s = 0; s < 2; s++) {
		static uint8_t used[W * H]; memset(used, 0, sizeof used); sv.school = (uint8_t)s; sv.s_to = 1439; sv.s_off = 0; at(school, 8, 0); screen = m ? T_MEHR : ELTERN; CHECK(school_today() == s);
		for (int i = 0; i < COUNT(FELD); i++) { int x, y, w; if (!feld_box(i, &x, &y, &w)) continue; int h = m ? 49 : 46; CHECK(x >= 0 && x + w <= W && y >= 44 && y + h <= H && text_w(FELD[i].name, &F14) <= w - 4); for (int b = y; b < y + h; b++) for (int a = x; a < x + w; a++) CHECK(!used[b * W + a]++); }
	}
	os_phone(0); ct = (const uint8_t *)INHALT; os_init(5);
}
/* the settings that are still open for the owner: each one works in both directions */
static void offen_test(void)
{
	static uint32_t pk[4096]; FILE *f = fopen("build/test_inhalt.bin", "rb"); size_t kn = f ? fread(pk, 1, sizeof pk, f) : 0; if (f) fclose(f);
	os_init(5); CHECK(sv.siren == 1 && !sv.school_ring && !sv.code_free && TRIES[sv.code_try] == 20 && !sv.school && sv.s_from == 480 && sv.s_to == 780 && sv.akku_from == 20);
	at(60, 9, 0); hold(); pin1234(); cell("Töne"); shot("eltern_toene"); tapp(120, 60); CHECK(!sv.siren); tapp(120, 115); CHECK(sv.school_ring); home(); cell("Spiele"); shot("eltern_spiele"); tapp(120, 60); CHECK(sv.code_free); tapp(120, 115); CHECK(TRIES[sv.code_try] == 10); home(); CHECK(screen == T_MEHR); while (screen != HOME) home();
	/* ten tries, no round is counted, no siren. With all rounds gone the game is still there, but nothing else */
	code_page_open(); CHECK(screen == CODE); if (!sv.code.seen) { tapp(120, 215); go(0, 500); } tapp(120, 230); go(0, 500); CHECK(sv.code.run == 1 && sv.code.max == 10 && !sv.rounds); { int n = 0, notes = 0; while (sv.code.run == 1 && n < 30) { code_guess(0); n++; go(0, 500); } CHECK(n == 10 && sv.code.run == 2 && !code_won(&sv.code) && code_moves == 2); for (int i = 0; i < 100; i++) { go(0, 50); notes += os_note() > 0; } CHECK(!notes); }
	go(31 * 60, 10); sv.rounds = ROUNDS[sv.rounds_i]; CHECK(!closed() && rounds_gone()); sv.code.run = 0; code_page_open(); CHECK(screen == CODE && !sv.code.run); go(0, 500); tapp(120, 230); CHECK(sv.code.run == 1 && sv.rounds == ROUNDS[sv.rounds_i]); open_app(NUMBERS); CHECK(screen == CODE);
	/* a parent calls during school: silent or soft */
	CHECK(kn && os_content(pk, (uint32_t)kn)); os_init(5); os_phone(1); int d = 60; do at(d++, 9, 0); while (kind_of(today()) != SCHULE); sv.school = 1; go(1, 1000); CHECK(in_school()); for (int k = 0; k < 2; k++) { sv.school_ring = (uint8_t)k; CHECK(os_call_incoming("+491510000001") && os_alarm() == k && screen == CALL); hang_up(); } os_phone(0); ct = (const uint8_t *)INHALT; os_init(5);
}
/* no page number twice, every tool leads to its page and back */
static void tabellen_test(void)
{
	static const int S_[] = {BRIGHT, FOKUS, FOKUS_JA, WERK, CODE, AKKU, AKKUNOTE, ELTERN, T_MEHR, T_ART, T_SCHULE, T_NAME, T_ROUT, T_ROUTE, T_TAG, T_INFO, T_WAS, T_WORT, T_WANN, T_WIE, K_LISTE, K_KONTAKT, K_NUM, K_KNAME, K_CODE, K_NEU};
	for (int i = 0; i < COUNT(S_); i++) for (int j = 0; j < i; j++) CHECK(S_[i] != S_[j]);
	os_init(5); at(20, 10, 0); for (int i = 0; i < COUNT(KACHEL); i++) { { int q_ = 0; while (q_ < COUNT(PLACES) && PLACES[q_] != KACHEL[i].nr) q_++; if (q_ == COUNT(PLACES)) continue; TOOL(q_ % 3 * 80 + 40, q_ / 3 * 60 + 30); } CHECK(screen == KACHEL[i].to); home(); CHECK(screen == TOOLS); for (int j = 0; j < i; j++) CHECK(KACHEL[i].nr != KACHEL[j].nr); }
	for (int i = 0; i < COUNT(FELD); i++) for (int j = 0; j < i; j++) CHECK(FELD[i].to != FELD[j].to || FELD[i].nr != FELD[j].nr);
	while (screen != HOME) home();
}
/* the glass goes dark on the new pages: the clock comes, and an entry that is half typed is still there */
static void dunkel_test(void)
{
	#define GLASS_OFF() do { os_dark(1); CHECK(screen == HOME); go(1, 1000); CHECK(screen == HOME); os_dark(0); go(0, 10); CHECK(screen == HOME); } while (0)
	static const uint8_t P_[] = {FOKUS, FOKUS_JA, CODE, AKKU, AKKUNOTE, SHELF, PLAYER, HSLEEP, HSTOP, ELTERN, T_MEHR, T_ART, T_SCHULE, T_NAME, T_ROUT, T_ROUTE, T_TAG, T_WAS, T_WORT, T_WANN, T_WIE, REPORT, SETTIME};
	os_init(5); at(30, 10, 0); cy = yy; cm = mo; cd = dd; tday = today(); for (int i = 0; i < COUNT(P_); i++) { screen = P_[i]; dirty = 1; go(0, 1); if (screen != HOME) GLASS_OFF(); }
	kept = 0; TOOL(200, 150); CHECK(screen == CAL); tapp(120, 219); CHECK(screen == T_TAG); tapp(120, 216); CHECK(screen == T_WAS); GLASS_OFF(); TOOL(200, 150); CHECK(screen == T_WAS && !kept); tapp(48, 210); CHECK(screen == T_WORT);
	type("zoo"); CHECK(tlen == 3); GLASS_OFF(); home(); home(); TOOL(200, 150); CHECK(screen == T_WORT && tlen == 3 && !strcmp(utf(tword), "Zoo")); tapp(216, 20); CHECK(screen == T_WANN); tapp(68, 62); { int h = th; go(121, 121000); CHECK(screen == HOME); TOOL(200, 150); CHECK(screen == T_WANN && th == h); }
	tapp(180, 210); CHECK(screen == T_WIE); GLASS_OFF(); TOOL(120, 150); CHECK(screen == CALC); GLASS_OFF(); TOOL(120, 150); CHECK(screen == CALC); home(); home(); home();
	/* the parents type a name meanwhile: the word of the child is gone, not mixed up */
	TOOL(200, 150); CHECK(screen == CAL); tapp(120, 219); tapp(120, 216); tapp(48, 210); type("ab"); GLASS_OFF(); hold(); pin1234(); cell("Extras"); tapp(120, 180); CHECK(screen == T_NAME); type("mia"); GLASS_OFF(); TOOL(200, 150); CHECK(screen == CAL && !kept); while (screen != HOME) home();
	/* a game goes on, it asked for a long light. The parents' pages want the PIN again */
	code_page_open(); if (!sv.code.seen) { tapp(120, 215); go(0, 500); } tapp(120, 230); go(0, 500); code_guess(0); CHECK(sv.code.n == 1 && os_long_light()); GLASS_OFF(); code_page_open(); CHECK(screen == CODE && sv.code.n == 1 && sv.code.run == 1); while (screen != HOME) home();
	hold(); pin1234(); cell("Töne"); GLASS_OFF(); hold(); CHECK(screen == PIN); while (screen != HOME) home();
	/* a book plays on, the clock shows the headphones */
	make_books(7, 11); CHECK(os_books(hlist, hlist_n)); hbook = -1; at(31, 10, 0); TOOL(40, 270); CHECK(screen == SHELF); tapp(60, 40); go(1, 1000); CHECK(screen == PLAYER && hon && os_hear_want()); GLASS_OFF(); CHECK(hon && os_hear_want()); shot("dunkel_buch"); tapp(25, 180); CHECK(screen == PLAYER && hon); hear_stop(); os_books(0, 0); os_init(5);
}
/* the timer: minutes and seconds, minus and plus also held, from 5 seconds to an hour */
static void timer_test(void)
{
	os_init(5); at(20, 10, 0); TOOL(120, 30); CHECK(sv.timer_s == 300 && !tm_sel); tapp(154, 88); CHECK(tm_sel == 1 && sv.timer_s == 300); shot("timer_sekunden"); tapp(206, 210); CHECK(sv.timer_s == 305); tapp(34, 210); tapp(34, 210); CHECK(sv.timer_s == 295); CHECK(same());
	/* held: slowly at first, then faster, down to five seconds and not below. What the glass shows is the whole truth */
	os_touch(34, 210, 1); { int a = sv.timer_s, b; for (int i = 0; i < 60; i++) go(0, 17); b = sv.timer_s; CHECK(a > b && a - b <= 20); for (int i = 0; i < 700; i++) go(0, 17); CHECK(sv.timer_s == 5); } os_touch(34, 210, 0); go(0, 10); CHECK(sv.timer_s == 5 && same()); shot("timer_5");
	tapp(86, 88); CHECK(!tm_sel); tapp(34, 210); CHECK(sv.timer_s == 5); tapp(206, 210); CHECK(sv.timer_s == 65); os_touch(206, 210, 1); for (int i = 0; i < 900; i++) go(0, 17); os_touch(206, 210, 0); go(0, 10); CHECK(sv.timer_s == 3600 && same()); shot("timer_60"); tapp(154, 88); tapp(206, 210); CHECK(sv.timer_s == 3600); tapp(34, 210); CHECK(sv.timer_s == 3595);
	/* it rings after the seconds that were set, and nothing changes while it runs */
	sv.timer_s = 10; tapp(120, 210); CHECK(timer_on); shot("timer_10"); tapp(206, 120); tapp(154, 88); CHECK(timer_on && sv.timer_s == 10); for (int i = 0; i < 9; i++) { go(1, 1000); CHECK(screen == TIMER); } go(2, 2000); CHECK(screen == RING && ring_kind == 1); tapp(120, 198);
	{ static uint8_t k[32768]; int s = os_save_size(); sv.timer_s = 35; memcpy(k, os_save(), (size_t)s); os_init(3); memcpy(os_save(), k, (size_t)s); CHECK(os_loaded() && sv.timer_s == 35); sv.timer_s = 4; CHECK(!os_loaded()); } os_init(5);
}
/* the battery sign with its bolt: on every page that has the sign, at once with the cable and gone at once without it, and clear on all grounds */
static void blitz_test(void)
{
	static const uint32_t G_[] = {0x1B1A3A, 0x35365E, 0x1F8A5B, 0}; for (int i = 0; i < 4; i++) CHECK(contrast(WHITE, RGB(G_[i])) >= 3);      /* the bolt against the empty part, the page of the parents, the filling, the black page */
	static const uint8_t P_[] = {HOME, MENU, LEARN, TOOLS, DAY, CAL, ALARMS, TIMER, STOPW, STEPS, PACK, CALC, OPTS, NLIGHT, RING, ELTERN, T_MEHR, SETUP, WERK, PEOPLE, REPORT, PIN, T_SCHULE, T_ROUT}; static uint16_t off[W * GLASS_H];
	for (int f = 0; f < FACES + COUNT(P_) - 1; f++) { int p = f < FACES ? HOME : P_[f - FACES + 1]; char s[24]; os_init(5); os_camera(1); os_phone(1); M += 100000; at(30, p == NLIGHT ? 21 : 10, 0); sv.painted = 1; for (int i = 0; i < FP * FPH / 2; i++) sv.paint[i] = (uint8_t)((i / 5 % 8) | (i / 160 % 8) << 4); sv.shot[0].used = sv.face_shot.used = 1; sv.face = (uint8_t)(f < FACES ? f : 0);
		os_battery(60, 0); screen = p; setpage = p == SETUP ? 7 : 0; ring_at = active_at = ms; tpage = rpage = 0; cy = yy; cm = mo; cd = dd; dirty = 1; go(0, 10); CHECK(screen == p); send(); memcpy(off, glass, sizeof off); if (f < FACES || p == MENU || p == ELTERN) { sprintf(s, "blitz_ohne_%02d", f); shot(s); }
		os_battery(60, 1); go(0, 1); send(); { int white = 0, diff = 0; for (int y = 0; y < 22; y++) for (int x = 100; x < 142; x++) { white += glass[y * W + x] == WHITE; diff += glass[y * W + x] != off[y * W + x]; } CHECK((diff > 60 && (asleep() || white > 40)) || (whole && !has_sign(p))); }      /* the page of the telephone fills the whole glass, it has no sign */ CHECK(!memcmp(panel, glass, sizeof glass)); sprintf(s, "blitz_mit_%02d", f); shot(s);
		os_battery(60, 0); go(0, 1); send(); CHECK(!memcmp(glass, off, sizeof off) && !memcmp(panel, off, sizeof off)); }
	/* full and still at the cable, the night, the black page of the saver */
	os_init(5); M += 100000; at(30, 10, 0); os_battery(100, 1); go(0, 10); shot("blitz_voll"); at(30, 21, 0); go(20, 20000); shot("blitz_nacht"); os_init(5); at(30, 10, 0); sv.akku_from = 20; akku_n = 0; os_battery(12, 0); sv.akku = 1; go(1, 1000); CHECK(saving() && screen == HOME); dirty = 1; go(0, 1); memcpy(off, glass, sizeof off); shot("blitz_sparen_ohne"); os_battery(12, 1); go(0, 1); CHECK(saving() && memcmp(off, glass, sizeof off)); shot("blitz_sparen"); os_battery(12, 0); go(0, 1); CHECK(!memcmp(off, glass, sizeof off));
	os_init(5); go(0, 10); os_battery(-1, 1); go(0, 1); shot("blitz_unbekannt"); os_battery(-1, 0); go(0, 1); os_phone(0); os_init(5);
}
/* every page of the parents' settings shows its own lines, no two are the same. Once a page was lost and showed those of another one */
static void einzeln_test(void)
{
	static uint16_t pic[COUNT(FELD)][W * GLASS_H]; int n = 0, p[COUNT(FELD)]; os_init(5); os_phone(1); at(30, 10, 0);
	for (int i = 0; i < COUNT(FELD); i++) if (FELD[i].to == SETUP) { screen = SETUP; setpage = FELD[i].nr; dirty = 1; go(0, 10); memcpy(pic[n], glass, sizeof glass); for (int k = 0; k < n; k++) if (!memcmp(pic[k] + W * (TOP + 46), glass + W * (TOP + 46), W * 190 * 2)) { CHECK(0); printf("pages %d and %d look the same\n", p[k], setpage); } p[n++] = setpage; }
	CHECK(n > 8); os_phone(0); os_init(5);
}
