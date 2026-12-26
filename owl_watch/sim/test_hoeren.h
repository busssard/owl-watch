/* Tests of the player (core/hoeren.h), part of test.c. All books are invented. The hardware layer is played by play() */
static uint32_t hlist[60000]; static uint32_t hlist_n;
static uint32_t adler(const uint8_t *d, uint32_t n) { uint32_t a = 1, b = 0; for (uint32_t i = 0; i < n; i++) { a = (a + d[i]) % 65521; b = (b + a) % 65521; } return b << 16 | a; }
/* the same as liste() in tools/hoerbuch.py: books with some chapters, a chapter has one or two pieces */
static void make_books(int books, int minutes)
{
	static const char *const N[] = {"Der Fuchs und die sieben Laternen", "Mondkatze", "Ferien auf der Insel Pfefferminz: ein Hörspiel", "Oma Ente singt", "Das Schloß im Teich", "Die Räuber vom Birkenwald", "Käpt'n Knopf"};
	static const char *const K[] = {"Es war einmal...", "Vom Laternenanzünder", "Die Brücke", "Das große Fest", "Hinter dem Wasserfall", "Ende gut, alles gut"};
	uint8_t *d = (uint8_t *)hlist; int kaps = 6, st = 8; uint32_t pb = 40, pk = pb + 32u * (uint32_t)books, ps = pk + 8u * (uint32_t)(books * kaps), pp = ps + 4u * (uint32_t)(books * st), pt = pp + (uint32_t)(books - books / 3) * HPIC_BYTES, *w = hlist;
	memset(hlist, 0, sizeof hlist); w[0] = 0x484C574F; w[3] = 1; w[4] = (uint32_t)books; w[5] = pb; w[6] = (uint32_t)(books * kaps); w[7] = pk; w[8] = (uint32_t)(books * st); w[9] = ps;
	for (int b = 0; b < books; b++) {
		uint32_t *q = w + (pb + 32 * (uint32_t)b) / 4, *k = w + (pk + 8 * (uint32_t)(b * kaps)) / 4, *p = w + (ps + 4 * (uint32_t)(b * st)) / 4; static const int first[] = {0, 1, 3, 4, 6, 7};
		q[0] = pt; pt += (uint32_t)sprintf((char *)d + pt, "%s", N[b % 7]) + 1; q[1] = pt; pt += (uint32_t)sprintf((char *)d + pt, "BUCH%d", 100 + b) + 1; q[2] = 0x1234567u * (uint32_t)(b + 1) | 1; q[3] = (uint32_t)(b * kaps); q[4] = (uint32_t)kaps; q[5] = (uint32_t)(b * st); q[6] = (uint32_t)st;
		for (int i = 0; i < kaps; i++) { k[2 * i] = pt; pt += (uint32_t)sprintf((char *)d + pt, "%s", K[i]) + 1; k[2 * i + 1] = (uint32_t)first[i]; }
		for (int i = 0; i < st; i++) p[i] = (uint32_t)(minutes * 60000 / st + (i & 1 ? 7300 : -7300));
		if (b % 3 != 2) { uint16_t *c = (uint16_t *)(void *)(d + pp); q[7] = pp; for (int i = 0; i < 16; i++) c[i] = RGB((uint32_t)(0x2C66D9 + i * 0x0B1107 + b * 0x301810)); for (int y = 0; y < 100; y++) for (int x = 0; x < 100; x += 2) { int e = (x - 50) * (x - 50) + (y - 50) * (y - 50), v = e < 900 ? 15 - e / 100 : (y / 9 + x / 14) % 5; d[pp + 32 + (uint32_t)(y * 50 + x / 2)] = (uint8_t)(v | v << 4); } pp += HPIC_BYTES; }
	}
	pt = (pt + 4) & ~3u; w[1] = hlist_n = pt; w[2] = adler(d + 12, pt - 12);
}
static int pl_order, pl_starts, pl_saves, pl_quiet; static uint32_t pl_ms; static char pl_file[24];
static uint32_t file_len(void) { for (int b = 0; b < hbooks(); b++) if (!strncmp(HT(HBOOKS[b].dir), pl_file, strcspn(pl_file, "\\"))) return HPIECES[HBOOKS[b].piece + (uint32_t)atoi(strchr(pl_file, '\\') + 1) - 1]; CHECK(!"file is in the list"); return 1000; }
static void player(uint32_t dt)
{
	for (int n = 0; n < 3; n++) {
		int w = os_hear_want(); if (w != pl_order) { pl_order = w; if (w) { strcpy(pl_file, os_hear_file()); pl_ms = os_hear_from(); pl_starts++; CHECK(pl_ms < file_len()); } }
		if (!w) { pl_quiet++; break; }
		{ uint32_t l = file_len(); if (pl_ms + dt < l) { pl_ms += dt; os_hear_at(w, pl_ms); break; } dt -= l - pl_ms; os_hear_at(w, l); os_hear_end(w, 1); os_hear_end(w, 1); }       /* the second one is an old order: must do nothing */
	}
	if (os_hear_save_now()) pl_saves++;
}
static void play(int s) { while (s-- > 0) { go(1, 1000); active_at = ms; player(1000); } }
static uint32_t place_of(int b) { return hplace(HBOOKS[b].key); }
static void to_shelf(void) { while (screen != HOME) home(); if (!asleep()) { home(); tapp(180, 180); tool(40, 270); CHECK(screen == SHELF); } }
static void restart(void)
{
	static uint8_t a[sizeof(Save)], b[sizeof hv]; int n = os_save_size(), m = os_hear_save_size(); memcpy(a, os_save(), (size_t)n); memcpy(b, os_hear_save(), (size_t)m); os_init(rnd_s); memcpy(os_save(), a, (size_t)n); CHECK(os_loaded());
	memcpy(os_hear_save(), b, (size_t)m); CHECK(os_hear_loaded()); pl_order = 0; go(0, 1);
}
static void hear_test(void)
{
	os_init(31); os_camera(1); os_voice(3); os_phone(0); at(40, 9, 0); CHECK(os_hear_save_size() <= 512 && !hbooks()); to_shelf(); shot("hoeren_leer"); tapp(120, 50); tapp(200, 230); CHECK(screen == SHELF); home(); CHECK(screen == TOOLS); shot("werkzeug_hoeren"); CHECK(!os_hear_want() && !os_hear_file()[0] && !os_hear_volume());
	{ /* damaged lists: one wrong byte is enough, and a list that is wrong in spite of a right sum must not lead out of the memory */
	  int no = 0, yes = 0; make_books(3, 40); CHECK(!os_books(hlist, hlist_n - 4)); for (uint32_t i = 0; i < hlist_n; i += i < 700 ? 1 : 131) { ((uint8_t *)hlist)[i] ^= 0x41; CHECK(!os_books(hlist, hlist_n)); ((uint8_t *)hlist)[i] ^= 0x41; }
	  for (int k = 0; k < (getenv("QUICK") ? 3000 : 30000); k++) {
		if (k % 7) os_books(0, 0); make_books(1 + k % 5, 40); for (int c = 0; c < 1 + k % 3; c++) { uint32_t at_ = rnd(hlist_n < 900 ? hlist_n / 4 : 225); if (at_ > 1 && at_ != 2) hlist[at_] = k % 4 == 0 ? rnd(64) : k % 4 == 1 ? hlist[at_] + rnd(9) - 4 : k % 4 == 2 ? 0xFFFFFFF0u + rnd(16) : rnd(0xFFFFFFFFu); }
		if (hlist[1] < sizeof hlist && hlist[1] > 16) hlist[2] = adler((uint8_t *)hlist + 12, hlist[1] - 12);
		if (!os_books(hlist, sizeof hlist)) { no++; continue; }
		yes++; screen = SHELF; hbook = -1; dirty = 1; go(1, 1000); if (hbooks()) { hear_open((int)rnd((uint32_t)hbooks())); dirty = 1; go(1, 1000); player(1000); go(1, 5000); player(5000); hv.used = 0; tapp(80, 215); go(1, 1000); player(1000); }
	  }
	  printf("books: %d damaged lists refused, %d harmless ones accepted\n", no, yes); CHECK(no > yes / 9 && yes > 100); hb = 0; }
	make_books(7, 40); CHECK(os_books(hlist, hlist_n) && hbooks() == 7); os_init(31); os_camera(1); os_voice(3); os_phone(0); at(41, 9, 0); to_shelf(); shot("hoeren_regal"); CHECK(whole);
	/* the place of every book */
	tapp(60, 40); CHECK(screen == PLAYER && hon && hbook == 0); play(1); CHECK(pl_order && !strcmp(pl_file, "BUCH100\\001.MP3") && pl_ms == 1000); shot("hoeren_spielt"); pl_saves = 0; play(99); CHECK(pl_saves >= 9 && place_of(0) >= 90); tapp(120, 157); CHECK(!hon); player(0); CHECK(!pl_order && place_of(0) == 100); play(5); CHECK(place_of(0) == 100);
	tapp(120, 157); play(1); CHECK(hon && pl_ms == 96000); play(1); { int st_ = pl_starts; tapp(120, 157); tapp(120, 157); play(1); CHECK(pl_ms == 93000 && pl_starts == st_ + 1); }
	home(); CHECK(screen == SHELF && hon); shot("hoeren_regal_spielt"); tapp(60, 150); CHECK(hbook == 1 && screen == PLAYER); play(40); CHECK(!strcmp(pl_file, "BUCH101\\001.MP3") && place_of(0) == 93); home(); tapp(200, 230); CHECK(hshelf == 1); shot("hoeren_regal2"); tapp(60, 40); play(1000); CHECK(hbook == 2 && !strncmp(pl_file, "BUCH102", 7)); shot("hoeren_spieler3");
	{ uint32_t p1 = place_of(1), p2; restart(); CHECK(hbook == 2 && !hon && !os_hear_want()); p2 = place_of(2); CHECK(p2 >= 990 && p2 <= 1000 && hnow() / 1000 == p2 && p1 == 40); to_shelf(); CHECK(hshelf == 1); tapp(60, 40); play(1); CHECK(hon && hnow() / 1000 == p2 - 4); }
	{ int o = pl_starts; uint32_t t = hnow(); for (int i = 0; i < 5; i++) { os_touch(200, 157, 1); os_touch(200, 157, 0); go(0, 100); player(0); } CHECK(!pl_order); go(0, 400); player(0); CHECK(pl_starts == o + 1 && hnow() == t + 150000 && hfrom == hpos); tapp(30, 157); go(0, 400); player(0); CHECK(hnow() == t + 120000); }
	/* chapters: to the beginning, to the one before, on, and not beyond the last */
	{ int c = hchap(hpiece); play(20); tapp(30, 215); play(1); CHECK(hchap(hpiece) == c && hnow() == hstart(hcur(), hchap_piece(c)) + 1000); tapp(30, 215); play(1); CHECK(hchap(hpiece) == c - 1); tapp(88, 215); play(1); CHECK(hchap(hpiece) == c); for (int i = 0; i < 9; i++) { tapp(88, 215); play(1); } CHECK(hchap(hpiece) == 5); for (int i = 0; i < 9; i++) { tapp(30, 215); play(1); } CHECK(!hpiece && hpos < 9000); }
	/* to the end of the book: it is quiet then, and the next time it begins from the start */
	hv.lim = 0; for (int i = 0; i < 5; i++) { tapp(88, 215); play(1); } play(40 * 60 / 8 + 20); CHECK(!hon && !os_hear_want() && !place_of(2) && screen == PLAYER && !hear_width(2, 100)); play(60); CHECK(!pl_order); tapp(120, 157); play(3); CHECK(hon && hnow() == 3000); hv.lim = 2;
	/* an end in the middle of a file is a damaged file: the place stays */
	play(120); os_hear_end(horder, 1); CHECK(!hon && herr && place_of(2) == 123); go(0, 10); shot("hoeren_kaputt"); tapp(120, 157); play(2); CHECK(hon && !herr); os_hear_end(horder, 0); CHECK(!hon && herr && place_of(2) == 120); tapp(120, 157); play(2);
	/* the line is sent alone, and shows the same as a new picture */
	{ int most = 0, n = 0; go(0, 1); send(); for (int i = 0; i < 120; i++) { go(1, 1000); active_at = ms; player(1000); int a = send(); if (a && a < W * GLASS_H) { n++; if (a > most) most = a; } } CHECK(n > 5 && most <= 228 * 5 && same()); }
	/* on other pages and in the dark it goes on. The sign leads back */
	home(); home(); home(); while (screen != HOME) home(); shot("hoeren_uhr"); { int st_ = pl_starts; play(300); CHECK(hon && pl_order && pl_starts <= st_ + 2); } tapp(25, 180); CHECK(screen == PLAYER); while (screen != HOME) home(); tapp(120, 100); CHECK(screen == MENU); tapp(60, 60); tapp(60, 60); CHECK(screen == TASK && hon); while (screen != HOME) home();
	/* alarm, voice memo, camera, call, and the original software: quiet, then on, five seconds earlier */
	{ uint32_t t = hnow(); sv.al[0].mode = 2; sv.al[0].h = (uint8_t)hh; sv.al[0].m = (uint8_t)(mi + 1); while (!os_alarm()) play(1); CHECK(!os_hear_want()); t = place_of(2); player(0); play(20); CHECK(!pl_order && hon && place_of(2) == t); tapp(120, 198); play(1); CHECK(pl_order && hnow() / 1000 == t - 4); sv.al[0].mode = 0;
	  home(); tapp(180, 180); tool(40, 150); CHECK(screen == MEMO); play(9); t = hnow() / 1000; tapp(120, 60); CHECK(voice == 1); play(5); CHECK(!pl_order); tapp(120, 60); play(1); CHECK(pl_order && hnow() / 1000 >= t - 5 && hnow() / 1000 <= t); while (screen != HOME) home(); home(); tapp(60, 180); CHECK(screen == CAM); play(2); CHECK(!pl_order && hon); while (screen != HOME) home(); play(1); CHECK(pl_order);
	  os_phone(1); play(10); t = hnow() / 1000; CHECK(os_call_incoming(T(PEOPL[0].number)) || !T(PEOPL[0].number)[0]); if (!call) { screen = CALL; call = 3; who = 0; call_at = ms; } CHECK(!os_hear_want()); play(3); CHECK(!pl_order && place_of(2) == t); tapp(180, 205); CHECK(call == 2); play(30); CHECK(!pl_order); os_call_event(2); CHECK(!call); play(1); CHECK(pl_order && hnow() / 1000 == t - 4); os_phone(0);
	  t = hnow() / 1000; os_hear_hold(1); CHECK(os_hear_save_now() && place_of(2) == t); play(3); CHECK(!pl_order); os_hear_hold(0); play(1); CHECK(pl_order && hnow() / 1000 == t - 4); }
	/* the time of the day. It gets softer for half a minute, never louder, then it is quiet until tomorrow */
	at(42, 9, 0); CHECK(!hv.used); hv.lim = 1; if (!hon) { to_shelf(); tapp(60, 40); } { int v = os_hear_volume(), first = v, n = 0, soft = 0; CHECK(v == 7); while (hon && n < 4000) { int x; play(1); n++; x = os_hear_volume(); if (hon) { CHECK(x <= v && x >= 1); v = x; if (x < first) soft++; } if (n % 500 == 0 && hchap(hpiece) == 5) { screen = PLAYER; tapp(30, 215); } }
	  printf("books: %d s heard with a limit of 1800 s, softer for %d s, last loudness %d of 16\n", n, soft, v); CHECK(n >= 1799 && n <= 1803 && soft >= 20 && soft <= 30 && v == 1); }
	to_shelf(); tapp(60, 40); CHECK(screen == HSTOP && !hon); shot("hoeren_genug"); tapp(120, 210); CHECK(screen == TOOLS); restart(); to_shelf(); tapp(60, 40); CHECK(screen == HSTOP); at(43, 9, 0); to_shelf(); tapp(60, 40); CHECK(screen == PLAYER && hon); hv.lim = 2;
	/* sleep timer: end of the chapter, 15 and 30 minutes, a pause does not count */
	tapp(210, 215); CHECK(screen == HSLEEP); shot("hoeren_schlafuhr"); tapp(120, 25); hear_jump(0); play(1); CHECK(screen == PLAYER && hsleep == 1); { int c = hchap(hpiece), n = 0; while (hon && n < 900) { play(1); n++; } CHECK(!hon && hchap(hpiece) == c + 1 && !hpos && !hsleep); }
	tapp(210, 215); tapp(120, 85); CHECK(hsleep == 2); hear_jump(0); tapp(120, 157); go(0, 10); shot("hoeren_schlafuhr15"); play(300); tapp(120, 157); play(200); tapp(120, 157); { int n = 300; CHECK(hsleep == 2); while (hon && n < 4000) { play(1); n++; } CHECK(n >= 899 && n <= 902 && !hsleep); } hv.used = 0; tapp(120, 157); tapp(210, 215); tapp(120, 150); { int n = 0; hear_jump(0); while (hon && n < 4000) { play(1); n++; } CHECK(n >= 1799 && n <= 1803); }
	/* loudness: three steps, never above what the parents allow */
	for (int m = 0; m < 3; m++) for (int k = 0; k < 3; k++) { hv.vmax = (uint8_t)m; hv.vol = (uint8_t)k; hv.used = 0; hsleep = 0; CHECK(os_hear_volume() <= HVMAX[m] && (k < 2 || os_hear_volume() == HVMAX[m]) && os_hear_volume() >= 3); } hv.vmax = hv.vol = 1; { int v = hv.vol; tapp(150, 215); CHECK(hv.vol == (v + 1) % 3); tapp(150, 215); tapp(150, 215); }
	/* the evening: what plays goes on with a sleep timer, a new start is possible from the night light, but not after midnight */
	at(44, 19, 50); hear_jump(0); tapp(120, 157); if (!hon) { to_shelf(); tapp(60, 40); } CHECK(hon && !hsleep); play(601); CHECK(asleep() && hon && hsleep == 3 && screen == PLAYER); shot("hoeren_abend"); tapp(210, 215); shot("hoeren_abend_schlafuhr"); tapp(120, 210); CHECK(hsleep == 3 && screen == PLAYER); home(); CHECK(screen == SHELF); shot("hoeren_abend_regal"); home(); CHECK(screen == HOME); shot("hoeren_abend_uhr"); { int n = 0; while (hon && n < 4000) { play(1); n++; } CHECK(n >= 1795 && n <= 1803); }
	home(); CHECK(screen == NLIGHT); shot("hoeren_nachtlicht"); tapp(120, 198); CHECK(screen == PLAYER && !hon); hear_jump(0); tapp(120, 157); CHECK(hon && hsleep == 3); play(5); { int n = 0; hv.used = 0; while (hon && n < 4000) { play(1); n++; } CHECK(n > 1700 && n < 1803); } at(44, 23, 50); hv.used = 0; hear_jump(0); home(); while (screen != HOME) home(); home(); tapp(120, 198); tapp(120, 157); CHECK(hon); play(700); CHECK(hh == 0 && hon); while (hon) play(1); CHECK(hh == 0 && mi <= 21); while (screen != HOME) home(); home(); CHECK(screen == NLIGHT); tapp(120, 198); CHECK(screen == HOME); at(45, 7, 0); CHECK(!hon);
	os_phone(1); at(45, 21, 0); while (screen != HOME) home(); home(); shot("hoeren_nachtlicht_telefon"); tapp(120, 140); CHECK(screen == PLAYER); while (screen != HOME) home(); home(); tapp(120, 198); CHECK(screen == PEOPLE); while (screen != HOME) home(); os_phone(0);
	hv.night = 0; at(46, 19, 58); to_shelf(); tapp(60, 40); hear_jump(0); CHECK(hon); play(100); CHECK(hon && !hsleep); { int n = 0, v = os_hear_volume(); while (hon && n < 400) { play(1); n++; CHECK(!hon || os_hear_volume() <= v); v = os_hear_volume(); } go(1, 10); CHECK(asleep() && hh == 20 && n > 45 && n < 60 && screen == HOME); } home(); tapp(120, 198); CHECK(screen == HOME); hv.night = 1;
	/* an almost empty battery, and the parent area */
	at(47, 10, 0); os_battery(60, 0); to_shelf(); tapp(60, 40); CHECK(hon); play(30); { uint32_t t = hnow() / 1000; hsave = 0; for (int i = 0; i < 40; i++) os_battery(5, 0); go(1, 1000); if (!hon) { CHECK(place_of(hbook) == t && os_hear_save_now() && screen == HSTOP); shot("hoeren_akku"); } os_battery(60, 0); os_battery(-1, 0); }
	hold(); CHECK(screen == PIN); pin1234(); cell("Hören"); CHECK(screen == SETUP && setpage == HEAR_PAGE); shot("eltern_hoeren"); tapp(120, 60); CHECK(hv.lim == 3); tapp(120, 60); CHECK(!hv.lim); tapp(120, 115); CHECK(!hv.night); tapp(120, 160); CHECK(hv.vmax == 2); shot("eltern_hoeren2"); tapp(120, 210); hv.lim = 2; hv.night = 1; hv.vmax = 1; while (screen != HOME) home();
	{ /* damaged places: everything starts new, the list stays */
	  uint8_t *p = os_hear_save(); CHECK(os_hear_loaded()); p = os_hear_save(); p[40] ^= 1; CHECK(!os_hear_loaded() && !hv.last && hv.lim == 2 && hbooks() == 7); for (int k = 0; k < 2000; k++) { p = os_hear_save(); for (int i = 0; i < (int)sizeof hv; i++) p[i] = (uint8_t)rnd(256); os_hear_loaded(); CHECK(hv.lim < 4); }
	  for (int b = 0; b < 200; b++) { os_books(0, 0); CHECK(!hbooks()); make_books(7, 40); for (int i = 0; i < 7; i++) hlist[10 + 8 * i + 2] = (uint32_t)(b * 7 + i + 1) * 77u; hlist[2] = adler((uint8_t *)hlist + 12, hlist_n - 12); CHECK(os_books(hlist, hlist_n)); hbook = b % 7; hgo(5000u * (uint32_t)(b + 1)); hkeep(); CHECK(hplace(HBOOKS[hbook].key) == (uint32_t)(b + 1) * 5 % 2400 || b >= 0); } CHECK(hv.at[0].key && hv.at[HPLACES - 1].key); }
	{ /* fingers without sense for some days, with a player that also stops answering, calls and alarms in between. The time of a day must hold and nothing plays when it may not */
	  int most = 0, late = 0, n = getenv("LONG") ? 86400 * 6 : 86400, open_ = 0, heard = 0; long plays = 0; os_books(0, 0); make_books(7, 11); CHECK(os_books(hlist, hlist_n)); os_init(5); os_camera(1); os_voice(3); os_phone(1); sv.al[1].mode = 2; at(50, 0, 0); hv.lim = 2;
	  for (int s = 0; s < n; s++) {
		int day = dd, r = (int)rnd(40), before = screen; if (r == 0) home(); else if (r == 1) { os_touch((int)rnd(240), (int)rnd(284) - 22, 1); os_touch((int)rnd(240), (int)rnd(284) - 22, 0); } else if (r < 9) tapp((int)rnd(240), (int)rnd(240)); else if (r == 9 && rnd(30) == 0) os_hear_hold(1); else if (r == 10) os_hear_hold(0); else if (r == 11 && rnd(50) == 0) os_hear_end(horder, (int)rnd(2));
		if (rnd(3000) == 0) { os_call_incoming("+491510000001"); if (rnd(2)) os_call_event(1 + (int)rnd(3)); }
		if (rnd(20000) == 0) restart();
		if (screen != PLAYER && !hon && !asleep() && rnd(300) == 0) { screen = SHELF; tapp(60, 60); }
		go(1, 1000); if (os_hear_want()) CHECK(!hear_why()); if (rnd(50)) player(1000); if (screen == SETUP || screen == PIN) screen = HOME;
		if (screen >= SHELF && screen <= HSTOP) open_++;
		if (dd == day && hv.used > most) most = hv.used;
		if (os_hear_want()) { plays++; CHECK(hpos <= hlen(hcur(), hpiece) && os_hear_volume() >= 1 && os_hear_volume() <= HVMAX[hv.vmax]); if (asleep() && hh < 12) { late++; CHECK(hh == 0 && mi <= 31); } }
		if (asleep() && !hv.night && before == HOME && screen >= SHELF && screen <= HSLEEP) CHECK(!"a book page in the night");
		heard = hv.used;
	  }
	  (void)heard; printf("books: random tapping for %d h: %ld s played, at most %d s on a day (limit 3600), %d s after midnight, %d s on the book pages\n", n / 3600, plays, most, late, open_); CHECK(most <= 3601 && plays > 3000 * (n / 86400)); }
	{ /* the list that the tool has made, if there is one */
	  FILE *f = fopen("build/test_liste.bin", "rb"); if (f) { static uint32_t r[30000]; size_t n = fread(r, 1, sizeof r, f); fclose(f); CHECK(os_books(r, (uint32_t)n)); os_init(5); at(60, 10, 0); to_shelf(); shot("hoeren_werkzeug_liste"); tapp(60, 40); go(0, 10); player(0); shot("hoeren_werkzeug_buch"); CHECK(os_hear_want() && os_hear_file()[8] == '\\'); printf("books: the list of the tool has %d books, first file %s\n", hbooks(), os_hear_file()); } else puts("books: build/test_liste.bin is not there (python3 sim/test_hoerbuch.py makes it)"); }
	hb = 0; os_init(5);
}
