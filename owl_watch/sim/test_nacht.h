/* The night, the page Licht, the two sliders, and pictures as watch faces. Included by test.c, uses its helpers */
/* the night: how light is the lightest point, in thousandths of white (as the eye weighs red, green and blue)? How many percent of all points are black? */
static int lightest, black;
static void look(void)
{
	static int lin[256]; int n = 0, m = 0;
	if (!lin[255]) for (int i = 0; i < 256; i++) lin[i] = (int)(1e6 * (i <= 10 ? i / 255.0 / 12.92 : pow((i / 255.0 + 0.055) / 1.055, 2.4)));
	for (int i = 0; i < W * GLASS_H; i++) { int c = glass[i], r = c >> 11, g = c >> 5 & 63, b = c & 31, l = (lin[r << 3 | r >> 2] / 10 * 2126 + lin[g << 2 | g >> 4] / 10 * 7152 + lin[b << 3 | b >> 2] / 10 * 722) / 1000000; n += !c; if (l > m) m = l; }
	lightest = m; black = n * 100 / (W * GLASS_H);
}
#define NIGHT_MOST 90                                     /* clock, night light, telephone */
#define NIGHT_AWAKE 250                                   /* alarm, call, SOS, parents */
static void night_check(int line)
{
	int calm = screen == HOME || screen == NLIGHT || screen == PEOPLE || screen == ATMEN, dim = screen == HOME || screen == NLIGHT || screen == ATMEN, parents = !calm && screen != CALL && screen != SOS && screen != RING, ok;
	look(); ok = screen == PAINT || (lightest <= (calm ? NIGHT_MOST : NIGHT_AWAKE) && black >= (calm ? 75 : parents ? 15 : 80) && (parents || (!glass[0] && !glass[W * GLASS_H - 1] && !glass[W * (TOP + 3)])));
	if (!ok || (dim ? os_level() < 17 || os_level() > 990 || os_light() : os_level() != 2000)) { bad++; printf("FAIL line %d: page %d is too light at night: %d thousandths, %d%% black, light %d\n", line, screen, lightest, black, os_light()); }
}
/* the page Licht: two switches. Opened with the lamp on and a dark page */
static void test_light(void)
{
	TOOL(40, 210); CHECK(screen == LIGHT && os_torch() && os_shines() && os_level() == 6300 && glass[120] == INK && whole); shot("licht_lampe");
	tapp(60, 60); tapp(180, 100); CHECK(screen == LIGHT && os_torch() && os_level() == 6300);                      /* above the switches nothing happens */
	tapp(180, 210); CHECK(os_torch() && os_level() == 10000 && glass[0] == WHITE && glass[W * GLASS_H - 1] == WHITE); shot("licht_beide");
	tapp(60, 210); CHECK(!os_torch() && os_shines() && os_level() == 10000 && os_long_light()); shot("licht_bildschirm");
	tapp(180, 210); CHECK(screen == LIGHT && !os_torch() && !os_shines() && os_level() == 6300 && glass[0] == INK); shot("licht_aus");
	go(121, 121000); CHECK(screen == HOME); TOOL(40, 210); CHECK(os_torch() && os_level() == 6300);                 /* opened again: as at the first time */
	tapp(180, 210); tapp(60, 210); go(299, 299000); CHECK(os_shines() && os_level() == 10000); tapp(120, 100); go(299, 299000); CHECK(os_shines()); go(2, 2000); CHECK(screen == HOME && !os_shines() && os_level() == 6300);
	TOOL(40, 210); tapp(180, 210); home(); CHECK(screen == TOOLS && !os_torch() && !os_shines() && os_level() == 6300); while (screen != HOME) home();
	TOOL(40, 210); tapp(180, 210); os_dark(1); CHECK(!os_torch() && !os_shines()); os_dark(0); go(0, 10); CHECK(screen == HOME && os_level() == 6300);
	TOOL(40, 210); sv.al[2].mode = 2; sv.al[2].h = (uint8_t)hh; sv.al[2].m = (uint8_t)(mi + 1); go((uint32_t)(60 - now % 60), 1000); CHECK(screen == RING && !os_torch() && !os_shines()); sv.al[2].mode = 0; tapp(120, 200); while (screen != HOME) home();
	const int c[4][2] = {{INK, YELLOW}, {MIST, INK}, {INK, WHITE}, {INK, YELLOW}}; for (int i = 0; i < 4; i++) CHECK(contrast(c[i][0], c[i][1]) >= 4.5);
}
/* pictures as watch faces. Here they are made up, the real ones belong to the maker of the watch */
static uint32_t make_pic(uint8_t *to, int colours, int seed)
{
	uint32_t at = 20 + (uint32_t)colours * 2, acc = 0, have = 0, bits = 0, left = W * GLASS_H, k = 0; while (colours >> bits) bits++;
	#undef PUT
	#define PUT(v, n) do { acc |= (uint32_t)(v) << have; have += (uint32_t)(n); while (have >= 8) { to[at++] = (uint8_t)acc; acc >>= 8; have -= 8; } } while (0)
	for (int i = 0; i < colours; i++) { int c = (i * 977 + seed * 31) & 0xFFFF; to[20 + 2 * i] = (uint8_t)c; to[21 + 2 * i] = (uint8_t)(c >> 8); }
	while (left) { uint32_t own = k % 3 == 0, n = 1 + (k * 37 + (uint32_t)seed) % 128; if (n > left) n = left; PUT(own << 7 | (n - 1), 8); for (uint32_t i = 0; i < (own ? n : 1); i++) PUT((k * 7 + i) % (uint32_t)(colours + 1), bits); left -= n; k++; }
	if (have) to[at++] = (uint8_t)acc;
	const uint8_t h[20] = {0x34, 1, (uint8_t)(at - 8), (uint8_t)((at - 8) >> 8), (uint8_t)((at - 8) >> 16), 0x1C, 1, 15, 240, 0xC0, 0x11, 0, 0, 0, 0, 0x15, (uint8_t)colours, (uint8_t)(colours >> 8), 0, 0}; memcpy(to, h, 20); return at;
}
static int feed(int broken) { uint8_t *to; int n = os_picture_want(&to); if (n < 0) return -1; os_picture(n, to, broken ? 0 : make_pic(to, 1 + n * 40, n)); return n; }
static void test_pictures(void)
{
	gl_host = 0;
	static uint8_t room[2][72 * 1024], one[72 * 1024]; uint8_t *to; os_init(4); at(7, 10, 8); os_battery(70, 0);
	const char *N[] = {"analog\\analog1", "analog\\analog10", "analog\\analog2"}; char b[99];
	for (int i = 0; i < 3; i++) { sprintf(b, "JH_Y36T47\\WatchFace\\%s.ABM", N[i]); CHECK(!strcmp(b, os_picture_file(i))); }
	CHECK(!strcmp(os_picture_file(13), "JH_Y36T47\\WatchFace\\digit\\digit3.ABM") && !strcmp(os_picture_file(22), "JH_Y36T47\\WatchFace_T47A\\analog\\analog11.ABM") && !strcmp(os_picture_file(63), "JH_Y36T47\\WatchFace_T47A_UI2\\digit\\digit9.ABM"));
	for (int i = 0; i < 64; i++) { strcpy(b, os_picture_file(i)); for (int k = 0; k < i; k++) CHECK(strcmp(b, os_picture_file(k))); }
	/* a watch without them */
	#define FACES_PAGE() do { TOOL(200, 210); tapp(120, 160); CHECK(screen == FACE); } while (0)
	FACES_PAGE(); tapp(26, 218); CHECK(fview == 9 && feed(0) < 0); os_picture_room(room, sizeof room[0]); while (screen != HOME) home(); FACES_PAGE(); tapp(26, 218); CHECK(fview == 9); tapp(214, 218); CHECK(fview == 0); tapp(26, 218);
	/* all are there: looking at every one, the one at home stays in memory */
	os_picture_there(-1, 1); while (screen != HOME) home(); FACES_PAGE(); tapp(26, 218); CHECK(fview == FACES + 63 && os_picture_want(&to) == 63); 
	for (int i = 63; i >= 0; i--) { CHECK(fview == FACES + i && feed(0) == i); go(0, 40); CHECK(whole && glass[3 * W + 7] != 1 && feed(0) < 0); if (i % 9 == 0) { sprintf(b, "bild_%02d", i + 1); shot(b); } tapp(26, 240); }
	CHECK(fview == 9); tapp(214, 218); CHECK(fview == FACES && feed(0) < 0 && whole); tapp(120, 240); CHECK(screen == HOME && sv.face == FACES && whole && feed(0) < 0 && face_locked()); shot("bild_zuhause");
	FACES_PAGE(); CHECK(fview == FACES); for (int i = 1; i < 6; i++) { tapp(214, 240); CHECK(feed(0) == i); go(0, 40); CHECK(pic_place(0) >= 0 && pic_place(i) >= 0); } tapp(120, 240); CHECK(screen == FACE && sv.face == FACES); while (screen != HOME) home(); CHECK(feed(0) < 0 && whole);
	/* taking is only possible when it is there, once a day, and the parents can release it */
	sv.face_day = 0; FACES_PAGE(); tapp(214, 240); tapp(214, 240); tapp(120, 240); CHECK(screen == FACE && sv.face == FACES); while (feed(0) >= 0) ; go(0, 40); tapp(120, 240); CHECK(screen == HOME && sv.face == FACES + 2);
	/* the timer and the day */
	timer_on = 1; timer_end = ms + 60000; dirty = 1; go(0, 10); shot("bild_timer"); timer_on = 0; sv.face = FACES + 13; CHECK(feed(0) == 13); go(0, 10); shot("bild_ziffern");
	/* damaged: the next one in the same direction. At home: the classic one */
	sv.face_day = 0; FACES_PAGE(); tapp(214, 240); CHECK(fview == FACES + 14 && feed(1) == 14); go(0, 40); CHECK(fview == FACES + 15); tapp(26, 240); CHECK(fview == FACES + 13); while (feed(1) >= 0) go(0, 40); CHECK(face_there(fview)); while (screen != HOME) home();
	os_picture_there(-1, 1); sv.face = FACES + 20; dirty = 1; go(0, 10); static uint16_t classic[W * GLASS_H]; CHECK(feed(1) == 20); go(0, 10); memcpy(classic, glass, sizeof glass); CHECK(!whole); sv.face = 0; dirty = 1; go(0, 10); CHECK(!memcmp(classic, glass, sizeof glass));
	/* the storage goes away and comes back */
	sv.face = FACES + 30; CHECK(feed(0) == 30); go(0, 10); CHECK(whole); os_picture_there(-1, 0); go(0, 10); CHECK(!whole && !memcmp(classic, glass, sizeof glass) && feed(0) < 0); os_picture_there(-1, 1); go(0, 10); CHECK(whole && feed(0) < 0);
	FACES_PAGE(); CHECK(fview == FACES + 30); os_picture_there(-1, 0); go(0, 10); CHECK(screen == FACE && fview < FACES); while (screen != HOME) home(); os_picture_there(-1, 1);
	/* at night the clock needs none, and settings with a picture are valid */
	at(7, 21, 0); CHECK(asleep() && feed(0) < 0); { static uint16_t dark_[W * GLASS_H]; sv.face = 11; sv.face_shot.used = 1; dirty = 1; go(0, 10); memcpy(dark_, glass, sizeof glass); night_check(__LINE__); shot("bild_nachts");
	  for (int f = 0; f < 64; f++) { sv.face = (uint8_t)(FACES + f); dirty = 1; go(0, 10); CHECK(screen == HOME && !memcmp(dark_, glass, sizeof glass) && feed(0) < 0); } sv.face_shot.used = 0; }      /* as with a photo: black, only the large digits */
	at(8, 10, 0); { static uint8_t keep[32768]; int n = os_save_size(); for (int f = 74; f < 78; f++) { sv.face = (uint8_t)f; memcpy(keep, os_save(), (size_t)n); memcpy(os_save(), keep, (size_t)n); CHECK(os_loaded() == (f < 76)); } }
	/* somebody has painted over the picture */
	os_init(4); at(7, 10, 8); os_dirty(); memcpy(classic, glass, sizeof glass); memset(glass, 9, sizeof glass); os_again(); CHECK(!memcmp(classic, glass, sizeof glass) && !os_dirty());
	/* files that are cut or damaged: refused, or shown as they are, never more than the file and never more than the glass */
	{ int no = 0; for (int c = 1; c < 5000; c = c * 3 + 1) { uint32_t n = make_pic(one, c > 4096 ? 4096 : c, c); CHECK(n <= sizeof one && pic_unpack(one, n, 0) && pic_unpack(one, n, glass));
		for (uint32_t i = 0; i < 600; i++) { uint32_t m = i < 300 ? i : n - 4 - (i - 300); uint8_t *p = malloc(m ? m : 1); memcpy(p, one, m); CHECK(!pic_unpack(p, m, glass)); free(p); }
		for (int i = 0; i < 400; i++) { uint8_t *p = malloc(n); memcpy(p, one, n); for (int k = 0; k < 1 + i % 5; k++) p[rnd(i & 1 ? 40 : n)] ^= (uint8_t)(1 << rnd(8)); no += !pic_unpack(p, n, glass); free(p); } } printf("%d damaged pictures refused\n", no); }
	/* plates and large digits stop at the edge of the glass */
	for (int i = 0; i < 3000; i++) { haze((int)rnd(500) - 130, (int)rnd(500) - 130, (int)rnd(260), (int)rnd(120), (int)rnd(20), INK); text_big((int)rnd(400) - 80, (int)rnd(400) - 80, "20:08", &F44, 8 + (int)rnd(5), WHITE); }
	{ double least = 99; for (int bg = 0; bg < 65536; bg += 7) { double a = contrast(blend((uint32_t)bg, INK, 22), WHITE), c = contrast(blend((uint32_t)bg, WHITE, 22), INK); least = a < least ? a : c < least ? c : least; } printf("on a plate at least %.1f to 1\n", least); CHECK(least >= 3); }
	os_picture_room(0, 0); os_init(99);
}
static void test_night(void)
{
	/* every page that can be reached at night, by tapping and pressing at random. All of its points are looked at after every step */
	{ static int most[256], least[256], seen[256]; int n = 0; static uint32_t pk[4096]; FILE *f = fopen("build/test_inhalt.bin", "rb"); CHECK(f && os_content(pk, (uint32_t)(fread(pk, 1, sizeof pk, f)))); if (f) fclose(f); os_init(11); os_phone(1); os_battery(55, 0); sv.al[0].mode = 2; sv.al[0].h = 22; at(8, 21, 0); rnd_s = 5; CHECK(asleep() && screen == HOME);
	  for (int i = 0; i < 256; i++) least[i] = 100;
	  make_books(7, 11); os_books(hlist, hlist_n); sv.g.abends = 1; tool_save(0x1FFFFu); os_battery(-1, 0);
	  for (int i = 0; i < 12000; i++) {
		int k = (int)rnd(100);
		sv.sleep = 1; sv.from = 20; sv.to = 8; if (!asleep()) at(8, 21, 0);
		if (k < 55) tapp((int)rnd(240), (int)rnd(284) - 22); else if (k < 70) home(); else if (k < 80) { hold(); if (screen == PIN && !pin_wait() && rnd(4)) { for (int q = 0; q < 4; q++) tapp(sv.pin[q] ? (sv.pin[q] - 1) % 3 * 80 + 40 : 120, sv.pin[q] ? 68 + (sv.pin[q] - 1) / 3 * 49 : 215); } sv.pin_until = 0; sv.pin_bad = 0; }
		else if (k < 83) { os_home(1); go(5, 5100); os_home(0); go(0, 10); } else if (k < 86) os_call_incoming("+491510000001"); else if (k < 88) os_call_event(1 + (int)rnd(3)); else if (k < 90) { timer_on = 1; timer_end = ms + 500; } else if (k < 91 && screen == SETUP) { setpage = 6; tapp(120, rnd(2) ? 60 : 160); } else if (k < 91 && screen >= ELTERN && screen <= T_MEHR) { int f_ = (int)rnd(COUNT(FELD)); if (FELD[f_].to != ELTERN) { feld_open(&FELD[f_]); dirty = 1; } } else if (k < 92) os_battery((int)rnd(101), (int)rnd(2)); else go(1 + rnd(90), rnd(20000));
		go(0, 10); if (!asleep()) continue;
		night_check(__LINE__); n++; seen[screen]++; if (lightest > most[screen]) most[screen] = lightest; if (black < least[screen]) least[screen] = black;
	  }
	  { static const struct { int p; const char *n; } PG[] = {{HOME, "clock"}, {NLIGHT, "night light"}, {PEOPLE, "telephone"}, {CALL, "call"}, {SOS, "SOS"}, {RING, "alarm"}, {PIN, "PIN"}, {ELTERN, "menu of the parents"}, {T_MEHR, "more"}, {SETUP, "parents"}, {REPORT, "today"}, {SETTIME, "set the clock"}, {BRIGHT, "two sliders"}, {PAINT, "painting (keeps its colours)"}, {SHELF, "books"}, {PLAYER, "player"}, {ATMEN, "breathing"}, {T_SCHULE, "school mode"}, {T_ROUT, "routines"}, {WERK, "tools"}};
	    printf("%d looks at night. Page: how often, lightest point in thousandths of white, least part of the glass that is black\n", n);
	    for (int i = 0; i < COUNT(PG); i++) { int q = PG[i].p; printf("  %-30s %6d %4d %3d%%\n", PG[i].n, seen[q], most[q], least[q]); if (!seen[q]) printf("never seen: %s\n", PG[i].n); CHECK(seen[q]); } } os_books(0, 0); }
	/* the two sliders for the light. The light follows the finger at once, the one for the night shows the look of the night, by day too */
	{ static const int LN[] = {17, 28, 42, 67, 100, 150, 220, 330, 500}, LD[] = {1000, 1250, 1600, 2000, 2500, 3200, 4000, 5000, 6300, 8000, 10000}; os_init(13); at(8, 21, 0); CHECK(os_light() == 0 && os_level() == 100); go(6, 6000); tapp(120, 120); CHECK(screen == HOME && os_level() == 220); go(4, 4900); CHECK(os_level() == 220); go(1, 200); CHECK(os_level() == 100);
	  sv.bright_n = 8; tapp(120, 120); CHECK(os_level() == 990); sv.bright_n = 0; go(6, 6000); CHECK(os_level() == 17); hold(); CHECK(screen == PIN && os_level() == 2000); while (screen != HOME) home(); at(9, 11, 0); sv.bright = 0; go(6, 6000); CHECK(os_level() == 1000); hold(); CHECK(screen == PIN && os_level() == 2000);      /* the darkest places: the page for the PIN can be read all the same */
	  for (int d = 0; d < 2; d++) for (int k = 1; k < 3; k++) { at(20 + d, d ? 23 : 11, 0); while (screen != HOME) home(); go(300, 300000); os_home(k); go(2, k == 1 ? 2100 : 10); CHECK(screen == PIN && os_level() >= 2000); go(1, 1000); CHECK(screen == PIN); os_home(0); go(1, 1000); CHECK(screen == PIN); }      /* after a long rest too */
	  for (int d = 0; d < 2; d++) { at(9 + d, d ? 23 : 11, 0); while (screen != HOME) home(); sv.bright = 8; sv.bright_n = 4; if (d) { hold(); pin1234(); cell("Zifferblatt"); CHECK(screen == SETUP && setpage == 6); tapp(120, 160); } else { TOOL(200, 210); CHECK(screen == OPTS); tapp(120, 60); }
	    CHECK(screen == BRIGHT && os_level() == (d ? 2000 : 6300)); if (d) night_check(__LINE__); shot(d ? "helligkeit_nachts" : "helligkeit");
	    for (int k = 0; k < 2; k++) { int most = k ? 8 : 10, last = -1, small = 0; os_touch(120, k ? 190 : 90, 1); go(0, 10); CHECK(slide == k + 1); send(); if (k || d) { look(); CHECK(lightest <= NIGHT_MOST && black >= 60 && !glass[0]); }
	      for (int x = -5; x < 250; x++) { os_touch(x, k ? 150 : 140, 1); int v = k ? sv.bright_n : sv.bright, a = send(); go(0, 10); CHECK(v >= last || last < 0); CHECK(os_level() == (k ? LN[v] : LD[v])); CHECK(a <= 216 * 74); if (v != last) small++; last = v; if (x == 120 && !d) shot(k ? "helligkeit_nacht" : "helligkeit_tag"); CHECK(!memcmp(panel, glass, sizeof panel)); }
	      CHECK(last == most && small == most + 1); if (k || d) { look(); CHECK(lightest <= NIGHT_MOST); } os_touch(250, 90, 0); go(0, 10); CHECK(!slide && screen == BRIGHT && os_level() == (d ? 2000 : LD[10])); send();
	      dirty = 1; go(0, 0); static uint16_t was[W * GLASS_H]; memcpy(was, glass, sizeof was); tapp(k ? 100 : 60, k ? 190 : 90); CHECK((k ? sv.bright_n : sv.bright) < most); tapp(230, k ? 190 : 90); go(0, 10); CHECK((k ? sv.bright_n : sv.bright) == most && !memcmp(was, glass, sizeof was)); }
	    os_touch(120, 230, 1); os_touch(120, 190, 1); os_touch(120, 190, 0); CHECK(sv.bright_n == 8 && screen == BRIGHT); os_touch(120, 190, 1); go(0, 10); os_dark(1); go(0, 10); CHECK(screen == HOME && !slide); os_touch(130, 190, 1); os_touch(130, 190, 0); os_dark(0); go(0, 10); while (screen != HOME) home();
	  }
	  at(12, 11, 0); TOOL(200, 210); tapp(120, 60); CHECK(screen == BRIGHT); tapp(200, 20); CHECK(screen == OPTS); tapp(120, 60); home(); CHECK(screen == OPTS);
	  { static uint8_t kk[32768]; int nn = os_save_size(); sv.bright_n = 7; memcpy(kk, os_save(), (size_t)nn); os_init(3); CHECK(sv.bright_n == 4 && sv.bright == 8); memcpy(os_save(), kk, (size_t)nn); CHECK(os_loaded() && sv.bright_n == 7); sv.bright_n = 9; CHECK(!os_loaded() && sv.bright_n == 4); } }
	/* every face by day and at night: ground 0, lines dark, and the time stands out */
	{ os_init(14); os_battery(-1, 0); at(8, 10, 10); sv.face_shot.used = 1; sv.face_shot.seed = 7; screen = PAINT; dirty = 1; go(0, 1); for (int k = 0; k < 3; k++) { pcol = 2 + k * 2; pthick = k; os_touch(20, 30 + k * 60, 1); for (int i = 0; i < 200; i += 5) os_touch(20 + i, 60 + k * 70 + isin(i * (4 - k)) * 40 / 16384, 1); os_touch(220, 60, 0); } CHECK(sv.painted); screen = HOME;
	  for (int f = 0; f < FACES; f++) { char nm[40]; sv.face = (uint8_t)f; at(9, 10, 10); dirty = 1; go(0, 1); sprintf(nm, "gesicht_tag%d", f); shot(nm); at(9, 22, 10); dirty = 1; go(0, 1); sprintf(nm, "gesicht_nacht%d", f); shot(nm); night_check(__LINE__); printf("  face %2d %-10s at night: lightest point %d, %d%% black\n", f, FACEN[f], lightest, black); } }
	{ os_init(12); os_battery(62, 0); at(8, 21, 47); shot("nacht_uhr"); home(); shot("nacht_licht"); home(); os_battery(9, 0); os_phone(1); sv.al[0].mode = 2; home(); shot("nacht_licht_telefon"); tapp(120, 198); CHECK(screen == PEOPLE); shot("nacht_telefon"); tapp(130, 5); shot("nacht_freunde"); tapp(40, 5); tapp(120, 230); CHECK(screen == SOS); shot("nacht_sos"); tapp(120, 200);
	  { static uint32_t pk[4096]; FILE *f = fopen("build/test_inhalt.bin", "rb"); CHECK(f && os_content(pk, (uint32_t)(fread(pk, 1, sizeof pk, f)))); if (f) fclose(f); } go(1, 10); home(); tapp(120, 198); shot("nacht_telefon_namen"); os_call_incoming("+491510000001"); go(0, 10); CHECK(call == 3); shot("nacht_anruf"); tapp(60, 205); hold(); CHECK(screen == PIN); shot("nacht_pin"); pin1234(); CHECK(screen == ELTERN); shot("nacht_eltern1"); cell("Lernen"); shot("nacht_eltern2"); home(); cell("Bericht"); CHECK(screen == REPORT); shot("nacht_bericht"); while (screen != HOME) home();
	  hold(); pin1234(); tapp(120, 25); CHECK(screen == SETTIME); shot("nacht_uhr_stellen"); while (screen != HOME) home(); make_books(7, 11); os_books(hlist, hlist_n); sv.g.abends = 1; tool_save(0x1FFFFu); home(); shot("nacht_licht_alles"); tapp(120, 142); CHECK(screen == SHELF || screen == PLAYER); shot("nacht_buch"); hear_stop(); while (screen != HOME) home(); home(); tapp(120, 86); CHECK(screen == ATMEN); shot("nacht_atmen"); while (screen != HOME) home(); os_books(0, 0);
	  os_battery(40, 1); go(0, 10); shot("nacht_blitz"); night_check(__LINE__); home(); shot("nacht_licht_blitz"); night_check(__LINE__); home(); sv.al[0].h = 6; sv.al[0].m = 45; at(9, 6, 45); CHECK(screen == RING); shot("nacht_wecker"); os_phone(0); ct = (const uint8_t *)INHALT; }
}
