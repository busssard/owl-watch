/* The focus (core/fokus.h): every length, starting only on purpose, all ways out, the end, PIN, restart, clock, calls, saver, sleep and school. Included by test.c, uses its helpers */
static const int FO_MIN[] = {10, 20, 30, 45, 60, 90, 120, 180};
static void secs(int n) { while (n-- > 0) go(1, 1000); }
static void fo_new(int d, int h, int m) { os_init(21); os_phone(0); os_battery(80, 0); at(d, h, m); }
static void fo_tool(void)                                /* the way of the child: menu, tools, second page, tile */
{
	int k = 0; while (screen != HOME) home(); home(); CHECK(screen == MENU); tapp(180, 180); CHECK(screen == TOOLS);
	while (k < 99 && (tool_at(k) < 0 || KACHEL[tool_at(k)].nr != FOKUS_NR)) k++; CHECK(k < 99); tpage = k / 9; dirty = 1; go(0, 1); tapp(k % 3 * 80 + 40, k % 9 / 3 * 92 + 20); CHECK(screen == FOKUS);
}
static void fo_tile(int i) { tapp(i % 2 * 120 + 60, 36 + i / 2 * 56 + 28); }
static void fokus_press(int x, int y, int t) { os_touch(x, y, 1); for (int i = 0; i < t; i += 20) go(0, 20); }      /* the finger stays there */
static void lift(int x, int y) { os_touch(x, y, 0); go(0, 10); }
static void fo_start(int i) { fo_tool(); fo_tile(i); CHECK(screen == FOKUS_JA && !focusing()); fokus_press(120, 205, 1600); CHECK(focusing() && screen == HOME); lift(120, 205); CHECK(focusing() && screen == HOME); }
static int fo_restart(void) { static uint8_t k[40000]; int n = os_save_size(), ok; memcpy(k, os_save(), (size_t)n); os_init(5); memcpy(os_save(), k, (size_t)n); ok = os_loaded(); os_battery(80, 0); return ok; }
/* seconds until it is over. Counts how long the sign is heard */
static int fo_bell; static int fo_rest(int most) { int n = 0; fo_bell = os_alarm() != 0; while (focusing() && n < most) { go(1, 1000); n++; } for (int i = 0; i < 100; i++) { int a = os_alarm(); CHECK(a < 2); fo_bell += a; go(0, 100); } return n; }
static int fo_page(void) { return screen == HOME || screen == NLIGHT || screen == PEOPLE || screen == CALL || screen == SOS || screen == RING || screen == PIN || screen == AKKU; }      /* what a child can see while it runs */
static void fo_menu_open(void) { while (screen != HOME) home(); hold(); CHECK(screen == PIN); pin1234(); CHECK(screen == ELTERN); go(0, 500); }

static void fokus_start_test(void)
{
	/* every length lasts as long as it says, to the full minute that was named */
	for (int i = 0; i < 8; i++) for (int s = 0; s < 60; s += 29) {
		char b[24], c[24]; int n, l = FO_MIN[i] * 60; fo_new(20 + i, 12, 7); secs(s); fo_start(i); CHECK(sv.fokus == ((i + 1) | FOKUS_RUNS)); n = (int)(fo_end - now); CHECK(n > l - 60 && n <= l && fo_end % 60 == 0 && os_fokus());
		CHECK(FOKUS_MIN[i] == FO_MIN[i]); fokus_time(b, fo_end); put(hm(c, (12 * 60 + 7 + FO_MIN[i]) / 60, (12 * 60 + 7 + FO_MIN[i]) % 60), ""); CHECK(!strcmp(b, c));
		n = fo_rest(20000); CHECK(n > l - 63 && n <= l && !focusing() && !os_fokus() && screen == HOME && !rests() && T % 60 < 20); CHECK(fo_bell > 0 && fo_bell < 20);
		fo_tool(); { int k = (36 + TOP + i / 2 * 56 + 6) * W + i % 2 * 120 + 60; CHECK(glass[k] == YELLOW); } home(); }      /* the last choice is remembered */
	/* the pages */
	fo_new(20, 16, 10); home(); tapp(180, 180); tpage = 1; dirty = 1; go(0, 1); shot("fokus_werkzeug"); fo_tool(); shot("fokus_wahl"); { int n = 0; for (int i = 0; i < 8; i++) n += glass[(36 + TOP + i / 2 * 56 + 6) * W + i % 2 * 120 + 60] == YELLOW; CHECK(n == 1 && sv.fokus == 3); }
	fo_tile(2); CHECK(screen == FOKUS_JA); shot("fokus_start"); fokus_press(120, 205, 800); CHECK(!focusing() && screen == FOKUS_JA); shot("fokus_halten"); lift(120, 205); CHECK(screen == FOKUS_JA && !focusing()); go(0, 10);
	{ static uint16_t was[W * GLASS_H]; memcpy(was, glass, sizeof was); tapp(120, 205); CHECK(!memcmp(was, glass, sizeof was) && !focusing()); }       /* it is empty again */
	for (int i = 0; i < 8; i++) { char nm[30]; home(); CHECK(screen == FOKUS); fo_tile(i); sprintf(nm, "fokus_start_%d", FO_MIN[i]); shot(nm); }
	tapp(194, 22); CHECK(screen == FOKUS); home(); CHECK(screen == TOOLS); fo_tool(); fo_tile(3); at(20, 23, 40); /* sleep */ CHECK(screen == HOME && !focusing());
	/* only on purpose: taps, double taps, a short press, a finger that slides away or comes from elsewhere, nobody there, the glass goes dark */
	fo_new(21, 10, 0); fo_tool(); fo_tile(7); for (int i = 0; i < 500; i++) { tapp(120, 205); go(0, rnd(60)); CHECK(!focusing()); } for (int t = 0; t < 1400; t += 100) { fokus_press(120, 205, t); lift(120, 205); CHECK(!focusing()); }
	fokus_press(120, 205, 1000); os_touch(120, 100, 1); go(0, 20); os_touch(120, 205, 1); fokus_press(120, 205, 1000); CHECK(!focusing()); lift(120, 205); fokus_press(120, 100, 200); os_touch(120, 205, 1); fokus_press(120, 205, 3000); CHECK(!focusing()); lift(120, 205);
	fokus_press(120, 205, 1000); os_dark(1); go(1, 1000); os_dark(0); go(1, 1000); CHECK(!focusing() && screen == HOME); lift(120, 205); fo_tool(); fo_tile(7); go(121, 121000); CHECK(screen == HOME && !focusing());
	fo_tool(); fo_tile(0); fokus_press(100, 200, 700); for (int i = 0; i < 50; i++) { os_touch(100 + i % 13, 200 + i % 7, 1); go(0, 20); } CHECK(focusing() && screen == HOME); lift(100, 200);      /* a finger never lies quite still */
	/* a child who taps at random for a day: never by taps alone, all pages of the watch */
	fo_new(22, 9, 0); { int seen_ = 0; for (int i = 0; i < 40000; i++) { if (rnd(400) == 0 || screen == HOME) { if (asleep()) at(22 + i % 3, 9, 0); while (screen != HOME) home(); if (rnd(2)) fo_tool(); } tapp((int)rnd(240), (int)rnd(284) - TOP); go(0, rnd(300)); seen_ += screen == FOKUS_JA; CHECK(!focusing()); if (focusing()) break; } CHECK(seen_ > 500); }
	/* the parts that are sent while the button fills are enough */
	fo_new(20, 16, 10); fo_tool(); fo_tile(2); dirty = 1; go(0, 0); send(); os_touch(120, 205, 1); for (int i = 0; i < 60; i++) { go(0, 20); send(); CHECK(!memcmp(panel, glass, sizeof glass)); } CHECK(same()); lift(120, 205); CHECK(!focusing()); send(); CHECK(!memcmp(panel, glass, sizeof glass));
}
static void fokus_out_test(void)
{
	static uint32_t pk[4096]; FILE *f = fopen("build/test_inhalt.bin", "rb"); CHECK(f && os_content(pk, (uint32_t)(fread(pk, 1, sizeof pk, f)))); if (f) fclose(f);
	/* touch, swipes, the button, the dark glass: only the clock, with its light */
	fo_new(20, 16, 10); fo_start(2); shot("fokus_uhr"); CHECK(rests() == REST_FOKUS && locked() && !in_school() && !sound_ok() && !play_ok()); secs(6); CHECK(os_level() == 100 && !os_light()); look(); CHECK(lightest <= NIGHT_MOST && black > 75);
	tapp(120, 100); CHECK(screen == HOME && os_level() == 2000); secs(6); CHECK(os_level() == 100); for (int y = -TOP; y < H + TOP; y += 6) for (int x = 0; x < W; x += 6) { tapp(x, y); CHECK(screen == HOME); }
	for (int k = 0; k < 40; k++) { int x = 120, y = 120, dx = isin(k * 9) / 2000, dy = icos(k * 9) / 2000; os_touch(x, y, 1); for (int i = 0; i < 14; i++) { x += dx; y += dy; os_touch(x, y, 1); go(0, 15); { int r; CHECK(!os_shift(&r)); } } lift(x, y); CHECK(screen == HOME); }
	home(); CHECK(screen == NLIGHT && os_level() == 2000 && night_way(0) == 0); shot("fokus_knopf"); tapp(120, 140); CHECK(screen == HOME); home(); home(); CHECK(screen == HOME); home(); secs(61); CHECK(screen == HOME);
	secs(6); os_dark(1); secs(5); CHECK(screen == HOME); os_dark(0); go(0, 10); CHECK(screen == HOME && os_level() == 2000); CHECK(focusing()); hold(); CHECK(screen == PIN && os_level() == 6300); shot("fokus_pin"); home(); CHECK(screen == HOME && focusing());
	for (int v = 0; v < 12; v++) { char nm[30]; sv.face = (uint8_t)v; sv.face_shot.used = 1; if (v == 10) { sv.painted = 1; memset(sv.paint, 0x33, 900); } dirty = 1; go(0, 1); look(); CHECK(lightest <= NIGHT_MOST && black > 75); if (v == 4 || v == 9 || v == 11) { sprintf(nm, "fokus_gesicht%d", v); shot(nm); } } sv.face = 0; sv.face_shot.used = 0;
	/* hours of tapping at random, with telephone and without, with books and breathing allowed at night. It ends in time, and until then only these pages. LONG=1 does it for six days */
	for (int k = 0; k < 6; k++) {
		if (!getenv("LONG") && k != 1 && k != 4) continue;
		int seen_[256] = {0}, n = 0, end; fo_new(23 + k, k == 4 ? 18 : 9 + k, 3 * k); os_phone(k & 1); os_camera(1); os_voice(3); make_books(7, 11); os_books(hlist, hlist_n); sv.g.abends = 1; tool_save(0xFFFFFFFFu); for (int i = 0; i < 4; i++) sv.pin[i] = (uint8_t)(i + 5); sv.al[1].mode = 0;
		fo_start(7); end = (int)(fo_end - now); rnd_s = 77 + (uint32_t)k; { uint32_t t1 = T, m1 = M;
		while (n < end - 8) {
			int q = (int)rnd(100), x = (int)rnd(240), y = (int)rnd(284) - TOP; uint32_t t0 = T;
			if (q < 50) tapp(x, y); else if (q < 60) home(); else if (q < 65) { hold(); } else if (q < 68) { os_home(1); go(0, 50); for (int i = 0; i < 6; i++) go(1, 1000); os_home(0); go(0, 10); }
			else if (q < 80) { os_touch(x, y, 1); for (int i = 0; i < 9; i++) { y += (int)rnd(41) - 20; x += (int)rnd(21) - 10; os_touch(x, y, 1); go(0, 30); } os_touch(x, y, 0); go(0, 10); }
			else if (q < 84) { os_dark(1); go(1, 1000); os_dark(0); } else if (q < 88) { os_shake(); os_motion(2000, 0, 1000, M); os_motion(-2000, 0, 1000, M += 30); } else if (q < 90 && (k & 1)) os_call_incoming("+491510000001"); else if (q < 93) os_call_event(1 + (int)rnd(3)); else if (q < 94) os_home(2); else go(1, 1000);
			os_home(0); go(0, 10); if (!focusing()) break;
			CHECK(fo_page() && (k & 1 || (screen != PEOPLE && screen != CALL && screen != SOS))); CHECK(!os_torch() && !os_shines() && !os_hear_want() && !os_note() && !os_wants_shake() && os_fokus()); seen_[screen]++; { int r; CHECK(!os_shift(&r)); } CHECK(!tried() && !filming && !shots());
			if (T - t1 < (M - m1) / 1000) { T = t1 + (M - m1) / 1000; go(0, 0); }      /* both clocks go on together */
			n += (int)(T - t0); if (!fo_page()) break;
		} }
		CHECK(focusing() && n >= end - 8); if (call || screen == SOS) hang_up(); while (screen != HOME) home(); secs(12); CHECK(!focusing() && seen_[HOME] && seen_[NLIGHT] && seen_[PIN] && sv.pin_bad); if (k & 1) CHECK(seen_[PEOPLE] && seen_[CALL] && seen_[SOS]); CHECK(asleep() == (k == 4));
	}
	os_books(0, 0); ct = (const uint8_t *)INHALT;
	/* a book stops, and the tile can be hidden by the parents */
	fo_new(20, 10, 0); make_books(7, 11); os_books(hlist, hlist_n); hear_open(0); go(1, 1000); CHECK(os_hear_want()); while (screen != HOME) home(); CHECK(hon); fo_start(0); go(1, 1000); CHECK(!os_hear_want() && !hon); fo_rest(700); CHECK(!os_hear_want()); os_books(0, 0);
	tool_save(sv.tools & ~(1u << FOKUS_NR)); for (int i = 0; i < 40; i++) CHECK(tool_at(i) < 0 || KACHEL[tool_at(i)].to != FOKUS);
	/* nothing of it in the report */
	#if MIT_ZEITEN
	fo_new(20, 10, 0); fo_tool(); for (int i = 0; i < 30; i++) { tapp(120, 0); go(1, 1000); } fo_start(0); fo_rest(700); CHECK(use_pages(1) == 1 && !un);
	#endif
}
static void fokus_parents_test(void)
{
	/* the menu alone does not end it, whatever the parents open there. The clock on the left half can still be set */
	fo_new(20, 16, 10); fo_start(2); fo_menu_open(); shot("fokus_eltern"); CHECK(focusing()); home(); CHECK(screen == HOME && focusing()); fo_menu_open(); sv.school = 0;
	for (int i = 0; i < COUNT(FELD); i++) if (FELD[i].to != T_MEHR && FELD[i].to != ELTERN) { cell(FELD[i].name); go(2, 2000); CHECK(screen == FELD[i].to && focusing()); while (screen != ELTERN) home(); }
	go(0, 500); tapp(60, 25); CHECK(screen == SETTIME && focusing()); home(); CHECK(screen == ELTERN); tapp(118, 25); CHECK(screen == SETTIME); home(); while (screen != HOME) home(); CHECK(focusing());
	/* a finger that touches twice at the last number of the PIN does not end it, one that means it does */
	hold(); pin1234(); CHECK(screen == ELTERN); tapp(200, 48); CHECK(screen == ELTERN && focusing()); go(0, 500); tapp(200, 25); CHECK(!focusing() && screen == HOME && !rests() && !os_alarm()); shot("fokus_beendet"); secs(3); tapp(120, 100); CHECK(screen == MENU);
	fo_menu_open(); tapp(200, 25); CHECK(screen == SETTIME); while (screen != HOME) home();      /* without a focus the whole field sets the clock again */
	/* wrong PIN: three tries, then the wait of always. It goes on */
	fo_new(20, 9, 0); fo_start(7); hold(); for (int q = 0; q < 12; q++) tapp(200, 160); CHECK(screen == PIN && pin_wait() == 60 && focusing()); pin1234(); CHECK(screen == PIN && focusing()); CHECK(fo_restart()); go(1, 10); CHECK(focusing() && pin_wait() > 50); hold(); pin1234(); CHECK(screen == PIN); secs(61);
	while (screen != HOME) home(); fo_menu_open(); tapp(180, 25); CHECK(!focusing());
	/* ends by itself while the parents are in their menu, or while the PIN is asked */
	for (int k = 0; k < 2; k++) { fo_new(20, 9, 0); fo_start(0); secs((int)(fo_end - now) - 40); hold(); if (k) { pin1234(); CHECK(screen == ELTERN); } secs(45); CHECK(!focusing() && screen == (k ? ELTERN : PIN)); while (screen != HOME) home(); }
}
static void fokus_time_test(void)
{
	/* a restart in the middle: the same end. After the end: over, without a sign */
	for (int i = 0; i < 8; i++) for (int k = 1; k < 10; k++) { uint32_t e; int l; fo_new(20, 22 - i, 13); sv.sleep = 0; secs(17); fo_start(i); e = fo_end; l = (int)(e - now); secs(l * k / 10); CHECK(fo_restart()); CHECK(sv.fokus == ((i + 1) | 128)); T += (uint32_t)k; go(0, 10); CHECK(focusing() && fo_end == e && screen == HOME); tapp(120, 100); CHECK(screen == HOME); fo_rest(20000); CHECK(T >= e && T < e + 12); }
	fo_new(20, 9, 0); fo_start(2); { uint32_t e = fo_end; secs(100); CHECK(fo_restart()); T = e; go(0, 10); CHECK(!focusing() && !os_alarm() && screen == HOME); }
	for (int k = 0; k < 6; k++) { static const int32_t S[] = {-86400, -7200, 3600, 86400, 40000000, -400000000}; fo_new(20, 9, 0); fo_start(4); secs(100); CHECK(fo_restart()); T += (uint32_t)S[k]; go(0, 10); CHECK(!focusing()); }        /* the clock was lost meanwhile */
	/* the clock is set: it lasts as long as was chosen, the end moves with the clock */
	for (int k = 0; k < 14; k++) { static const int32_t S[] = {31, -31, 60, -60, 600, -600, 3600, -3600, 86400, -86400, 31536000, -31536000, 700000000, -800000000}; uint32_t m0, e; int l; fo_new(20, 12, 0); sv.sleep = 0; fo_start(4); m0 = M; l = (int)(fo_end - now); secs(900); T += (uint32_t)S[k]; go(0, 10); CHECK(focusing()); e = fo_end;
		CHECK((int)(e - T) == l - 900); CHECK((sv.fokus_to[0] | sv.fokus_to[1] << 8 | sv.fokus_to[2] << 16) == (int)(e / 60 & 0xFFFFFF)); while (focusing() && M - m0 < 9000000) go(1, 1000); CHECK((M - m0) / 1000 <= (uint32_t)l + 2 && (M - m0) / 1000 + 62 > (uint32_t)l); }
	{ uint32_t m0; fo_new(20, 12, 0); sv.sleep = 0; fo_start(7); m0 = M; while (focusing() && M - m0 < 20000000) { go(1, 1000); if (rnd(20) == 0) { T = rnd(3) ? T + rnd(200000) - 100000 : 800000000u + rnd(400000000); } } CHECK((M - m0) / 1000 <= 10802 && (M - m0) / 1000 > 10700); }        /* set again and again */
	fo_new(20, 12, 0); fo_start(7); CHECK(focusing()); T = 5000; go(0, 10); CHECK(clock_wrong() && focusing()); tapp(120, 100); CHECK(screen == SETTIME && st_free); home(); CHECK(screen == HOME && focusing());                    /* a clock that has stopped may be set by everybody, as always */
	{ int l; fo_new(20, 15, 0); fo_start(3); l = (int)(fo_end - now); fo_menu_open(); tapp(60, 25); CHECK(screen == SETTIME); for (int i = 0; i < 3; i++) tapp(180, 205); tapp(200, 20); { uint32_t t = os_new_time(); CHECK(t); T = t; go(0, 10); } CHECK(focusing()); while (screen != HOME) home(); shot("fokus_uhr_gestellt"); CHECK(hh == 18 && fo_rest(20000) <= l); }      /* by the parents, on the watch */
	/* the chip sleeps and its milliseconds stand still: the clock counts */
	{ uint32_t e; fo_new(20, 12, 0); fo_start(4); e = fo_end; while (focusing() && T < e + 100) go(5, 40); CHECK(T >= e && T < e + 6); fo_new(20, 12, 0); fo_start(4); e = fo_end; { uint32_t m0 = M; while (focusing() && M - m0 < 9000000) go(0, 1000); CHECK(M - m0 <= 3602000); } }      /* and if the clock stands still, the milliseconds */
	/* the original was in front for hours: over, and no sign so late */
	fo_new(20, 9, 0); fo_start(0); go(7200, 7200000); CHECK(!focusing() && !os_alarm()); fo_new(20, 9, 0); fo_start(0); go(fo_end - now + 5, (fo_end - now + 5) * 1000); CHECK(!focusing() && os_alarm() == 1);
	/* midnight, the change of the year, the last day of February */
	{ static const int D[] = {20, 7, 66, 1527}; for (int k = 0; k < 4; k++) { uint32_t e; char b[16]; fo_new(D[k], 23, 5); if (sv.sleep) sv.sleep = 0; go(0, 10); if (k == 1) CHECK(dd == 31 && mo == 11); if (k == 2) CHECK(dd == 28 && mo == 1); fo_start(5); e = fo_end; fokus_time(b, e); CHECK(!strcmp(b, "0:35")); secs(3700); CHECK(focusing() && hh == 0 && fo_end == e); if (k == 1) { CHECK(yy == 2027 && mo == 0 && dd == 1); shot("fokus_neujahr"); }
		CHECK(fo_restart()); go(0, 10); CHECK(focusing() && fo_end == e); fo_rest(9000); CHECK(T >= e && T < e + 12); } }
	{ uint32_t m = 1u << 24; os_init(5); T = m * 60u - 1200; go(0, 10); sv.sleep = 0; while (screen != HOME) home(); fo_start(4); CHECK(fo_restart()); go(0, 10); CHECK(focusing() && (int)(fo_end - now) > 3500 && (int)(fo_end - now) <= 3600); }      /* 2031: the 24 bits begin again */
}
static void fokus_block_test(void)
{
	static uint8_t k[40000]; int n; Save *o = (Save *)(void *)k;
	/* settings from before there was a focus: all are kept, and the tile is there */
	fo_new(20, 9, 0); sv.pin[0] = 7; sv.grade = 5; sv.bright_n = 2; tool_save(0x15); n = os_save_size(); memcpy(k, os_save(), (size_t)n); o->fokus = 0; memset(o->fokus_to, 0, 3); os_init(5); memcpy(os_save(), k, (size_t)n); CHECK(os_loaded() && sv.pin[0] == 7 && sv.grade == 5 && sv.bright_n == 2 && sv.tools == (0x15 | 1u << FOKUS_NR) && sv.fokus == 3 && !focusing());
	tool_save(0x15); memcpy(k, os_save(), (size_t)n); os_init(5); memcpy(os_save(), k, (size_t)n); CHECK(os_loaded() && sv.tools == 0x15);      /* hidden by the parents: stays hidden */
	#ifndef __arm__
	CHECK(offsetof(Save, fokus_to) == offsetof(Save, bright_n) + 1 && offsetof(Save, fokus) == offsetof(Save, akku) + 2 && offsetof(Save, face_shot) == offsetof(Save, akku) + 4);
	#endif
	for (int i = 0; i < 256; i++) { fo_new(20, 9, 0); sv.grade = 4; sv.fokus = (uint8_t)i; for (int j = 0; j < 3; j++) sv.fokus_to[j] = (uint8_t)rnd(256); memcpy(k, os_save(), (size_t)n); os_init(5); memcpy(os_save(), k, (size_t)n); CHECK(os_loaded() && sv.grade == 4); go(0, 10); CHECK(!focusing() && (sv.fokus & 127) >= 1 && (sv.fokus & 127) <= 8); }        /* damaged */
	os_init(5); CHECK(sv.tools >> FOKUS_NR & 1 && sv.fokus == 3);
}
static void fokus_others_test(void)
{
	static uint32_t pk[4096]; FILE *f = fopen("build/test_inhalt.bin", "rb"); int school = -1; CHECK(f && os_content(pk, (uint32_t)(fread(pk, 1, sizeof pk, f)))); if (f) fclose(f);
	/* alarm and timer ring as always, afterwards it goes on. The timer was started before */
	for (int loud = 0; loud < 2; loud++) { fo_new(20, 9, 0); sv.loud = (uint8_t)loud; sv.al[0].mode = 2; sv.al[0].h = 9; sv.al[0].m = 10; TOOL(120, 30); CHECK(screen == TIMER); sv.timer_s = 300; tapp(120, 210); CHECK(timer_on); fo_start(2); secs(299); CHECK(screen == RING && ring_kind == 1 && os_alarm() == 1 + loud && focusing()); if (loud) shot("fokus_timer"); CHECK(os_level() >= 2000); tapp(120, 198); CHECK(screen == HOME && focusing());
		at(20, 9, 9); secs(61); CHECK(screen == RING && !ring_kind && os_alarm() == 1 + loud); secs(5); tapp(120, 198); CHECK(screen == HOME && focusing()); tapp(120, 100); CHECK(screen == HOME); fo_rest(3000); CHECK(fo_bell > 0); }
	{ fo_new(20, 9, 0); fo_start(0); sv.al[0].mode = 2; sv.al[0].h = (uint8_t)(fo_end / 3600 % 24); sv.al[0].m = (uint8_t)(fo_end / 60 % 60); secs((int)(fo_end - now)); CHECK(!focusing() && screen == RING && os_alarm() == 2); tapp(120, 198); }      /* both at the same minute: the alarm */
	/* parents and SOS as at night: from the clock with the button, and by holding it. Friends and the others have to wait */
	fo_new(20, 9, 0); os_phone(1); fo_start(7); home(); CHECK(screen == NLIGHT); shot("fokus_knopf_telefon"); CHECK(night_way(0) == PEOPLE && !night_way(1)); tapp(120, 198); CHECK(screen == PEOPLE); shot("fokus_telefon"); kon(2); CHECK(!call); kon(0); CHECK(call == 1 && screen == CALL && os_call_want() == 1); os_call_event(1); secs(200); CHECK(call == 2 && focusing()); tapp(120, 205); CHECK(screen == HOME && focusing());
	tapp(120, 100); home(); tapp(120, 198); if (friends_on()) { tapp(130, 5); shot("fokus_freunde"); } while (screen != HOME) home(); CHECK(!os_call_incoming("+491510000004") && !os_call_incoming("+4915199999999")); CHECK(os_call_incoming("+491510000001") && screen == CALL && os_alarm() == 2); tapp(180, 205); CHECK(os_call_want() == 2); tapp(120, 205); CHECK(screen == HOME && focusing());
	os_home(1); go(0, 50); go(2, 2100); CHECK(screen == PIN); go(3, 3000); CHECK(screen == SOS); os_home(0); go(5, 5000); CHECK(call == 1 && !strcmp(os_call_number(), "+491510000001")); os_call_event(3); CHECK(!strcmp(os_call_number(), "+491510000002")); hang_up(); CHECK(focusing() && screen == HOME); home(); tapp(120, 198); tapp(120, 230); CHECK(screen == SOS); tapp(120, 200); CHECK(screen == HOME && focusing());
	fo_new(20, 9, 0); os_phone(1); fo_start(0); os_call_incoming("+491510000001"); tapp(180, 205); CHECK(call == 2); fo_bell = 0; while (focusing()) { go(1, 1000); CHECK(!os_alarm()); } secs(5); CHECK(call == 2 && screen == CALL && !os_alarm()); tapp(120, 205); CHECK(!rests() && screen == HOME);      /* it ends during a call: the call goes on, no sign */
	/* a call of a friend that has begun ends with it, only the family that is always there talks on */
	fo_new(20, 9, 0); os_phone(1); home(); tapp(120, 214); kon(2); os_call_event(1); CHECK(call == 2); sv.fokus |= 128; fokus_go(now + 600); go(1, 1000); CHECK(focusing()); hang_up();
	/* battery saver: before and after the start. Its black clock with the end, the button leads to parents and SOS, the PIN too */
	fo_new(20, 9, 0); os_phone(1); fo_start(7); drain(400, 5, 2, 0); CHECK(saving() && screen == HOME && focusing() && rests() == REST_POWER && !os_alarm()); shot("fokus_sparen"); tapp(120, 100); CHECK(screen == HOME); home(); CHECK(screen == AKKU); shot("fokus_sparen_knopf"); tapp(120, 73); CHECK(screen == PEOPLE); kon(0); CHECK(call == 1); hang_up(); home(); tapp(120, 207); CHECK(screen == PIN); pin1234(); CHECK(screen == ELTERN); go(0, 500); tapp(180, 25); CHECK(!focusing() && saving() && screen == HOME);
	fo_new(20, 9, 0); fo_start(0); drain(200, 5, 2, 0); CHECK(saving() && focusing()); { int n = 0, a = 0; while (focusing() && n++ < 900) { drain(1, 5, 0, 0); a += os_alarm(); } secs(3); CHECK(!focusing() && saving() && !a && !os_alarm() && screen == HOME); } drain(20, 60, 0, 1); CHECK(!saving() && screen == HOME && !rests());
	/* sleep mode begins meanwhile: the same clock, without the line when it is over, and no sound at night. And the morning comes meanwhile */
	fo_new(20, 19, 30); fo_start(4); secs(1700); CHECK(focusing() && fokus_day()); secs(200); CHECK(focusing() && sleep_time() && !fokus_day()); secs(6); CHECK(os_level() == 100); tapp(120, 100); CHECK(os_level() == 220 && screen == HOME); secs(6); shot("fokus_abends"); fo_rest(4000); CHECK(!focusing() && asleep() && !fo_bell && screen == HOME && rests() == REST_NIGHT); shot("fokus_abends_vorbei");
	home(); CHECK(screen == NLIGHT); home(); fo_new(20, 19, 0); fo_start(7); at(20, 23, 0); CHECK(focusing()); at(21, 7, 30); sv.sleep_until = now + 600; sv.sleep = 2; go(1, 1000); CHECK(rests() == REST_FOKUS); secs(700); CHECK(focusing() && !sleep_time()); fo_rest(12000); CHECK(!rests() && sv.sleep == 1);
	/* school begins meanwhile and ends before it */
	fo_new(20, 7, 0); for (int d = 30; d < 60 && school < 0; d++) { at(d, 9, 0); if (kind_of(today()) == SCHULE) school = d; } sv.sleep = 0; sv.school = 1; sv.s_from = 480; sv.s_to = 540; at(school, 7, 30); fo_start(6); secs(1900); CHECK(in_school() && focusing() && rests() == REST_SCHOOL && screen == HOME); shot("fokus_schule"); home(); tapp(120, 198); CHECK(screen == HOME); secs(3600); CHECK(!in_school() && rests() == REST_FOKUS); fo_rest(4000); CHECK(!rests() && fo_bell);
	at(school, 7, 30); fo_start(3); { int a = 0; while (focusing()) { go(1, 1000); a += os_alarm(); } secs(3); CHECK(in_school() && !a && !os_alarm()); }        /* it ends at school: no sound */
	/* a question and a game that were open are still there afterwards */
	fo_new(20, 10, 0); goal(60, 60); CHECK(screen == TASK); { int a = qa, b = qb; os_dark(1); os_dark(0); go(0, 10); CHECK(screen == HOME && kept == TASK); fo_start(0); fo_rest(700); goal(60, 60); CHECK(screen == TASK && qa == a && qb == b); }
	ct = (const uint8_t *)INHALT; os_init(5);
}
static void test_fokus(void) { fokus_start_test(); fokus_out_test(); fokus_parents_test(); fokus_time_test(); fokus_block_test(); fokus_others_test(); }
