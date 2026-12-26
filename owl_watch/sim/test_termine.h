/* ---------- kinds of days, entries, routines, school mode, setting the clock (core/termine.h) ---------- */
static int dn(int y, int m, int d) { return (int)daynum(y, m - 1, d); }
static void on(int day, int h, int m) { at(day - 9854, h, m); }
static void redraw(const char *n) { dirty = 1; go(0, 1); if (n) shot(n); }
static void parents(void) { while (screen != HOME) home(); hold(); pin1234(); CHECK(screen == ELTERN); }
static void open_day(int y, int m, int d) { while (screen != HOME) home(); home(); tapp(180, 180); tool(200, 150); CHECK(screen == CAL); for (int i = 0; i < 700 && (cy != y || cm != m - 1); i++) tapp(cy * 12 + cm > y * 12 + m - 1 ? 18 : 222, 18); int c = wday(dn(y, m, 1)) + d - 1; if (cd != d) tapp(18 + c % 7 * 34, 65 + c / 7 * 24); CHECK(cd == d && screen == CAL); tapp(18 + c % 7 * 34, 65 + c / 7 * 24); CHECK(screen == T_TAG && tday == dn(y, m, d)); }
static int terms(void) { int n = 0; for (int i = 0; i < NTERM; i++) n += sv.term[i].what > 0; return n; }
static void type(const char *s) { for (; *s; s++) { int c = (uint8_t)*s, k = 0; if (c == 0xC3) { c = ((uint8_t)*++s & 63) | 0xC0; } if (c >= 'a' && c != 0xDF) c -= 32; while (ABC[k] != c && k < 29) k++; CHECK(ABC[k] == c); tapp(k % 6 * 40 + 20, 60 + k / 6 * 40); } }
static uint32_t pkt[2][4096]; static size_t pktn[2];
static void load(int i) { static const char *const F[] = {"build/test_inhalt.bin", "build/test_alt.bin"}; FILE *f = fopen(F[i], "rb"); CHECK(f != 0); if (f) { pktn[i] = fread(pkt[i], 1, sizeof pkt[i], f); fclose(f); CHECK(os_content(pkt[i], (uint32_t)pktn[i])); } }
static int same_after_loading(void) { static uint8_t k[32768]; int n = os_save_size(), ok; memcpy(k, os_save(), (size_t)n); os_init(5); memcpy(os_save(), k, (size_t)n); ok = os_loaded(); return ok && !memcmp(k, os_save(), (size_t)n); }

static void test_kinds(void)
{
	/* the public holidays of Brandenburg as researched, against the calculation in the watch, and the school holidays */
	static const int F[][3] = {{2027,1,1},{2027,3,26},{2027,3,28},{2027,3,29},{2027,5,1},{2027,5,6},{2027,5,16},{2027,5,17},{2027,10,3},{2027,10,31},{2027,12,25},{2027,12,26}, {2028,1,1},{2028,4,14},{2028,4,16},{2028,4,17},{2028,5,1},{2028,5,25},{2028,6,4},{2028,6,5},{2028,10,3},{2028,10,31},{2028,12,25},{2028,12,26}};
	static const int R[][6] = {{2026,12,23,2027,1,2},{2027,2,1,2027,2,6},{2027,3,22,2027,4,3},{2027,5,7,2027,5,7},{2027,5,18,2027,5,18},{2027,7,1,2027,8,14},{2027,10,11,2027,10,23},{2027,12,23,2027,12,31},{2028,1,31,2028,2,5},{2028,4,10,2028,4,22},{2028,5,26,2028,5,26},{2028,6,29,2028,8,12},{2028,10,2,2028,10,14},{2028,10,30,2028,10,30},{2028,12,22,2029,1,2}};
	int n[4] = {0}, a = dn(2027, 1, 1), b = dn(2028, 12, 31); static int alarm[4], days[4];
	os_init(1);
	for (int d = a; d <= b; d++) {
		int fe = 0, fr = 0, want; for (int i = 0; i < COUNT(F); i++) fe |= dn(F[i][0], F[i][1], F[i][2]) == d;
		for (int i = 0; i < COUNT(R); i++) fr |= d >= dn(R[i][0], R[i][1], R[i][2]) && d <= dn(R[i][3], R[i][4], R[i][5]);
		want = fe ? FEIERTAG : fr ? FERIEN : wday(d) > 4 ? WOCHENENDE : SCHULE; if (kind_of(d) != want) { bad++; printf("FAIL kind of day %d: %d, not %d\n", d, kind_of(d), want); } n[want]++;
	}
	printf("2027 and 2028: %d school days, %d weekend, %d holidays, %d public holidays\n", n[0], n[1], n[2], n[3]); CHECK(n[3] == 24 && n[0] + n[1] + n[2] + n[3] == 731);
	CHECK(kind_of(dn(2026, 12, 31)) == FERIEN && kind_of(dn(2027, 1, 1)) == FEIERTAG && kind_of(dn(2027, 1, 2)) == FERIEN && kind_of(dn(2027, 1, 3)) == WOCHENENDE && kind_of(dn(2027, 1, 4)) == SCHULE);
	for (int y = 2026; y <= 2060; y++) { int g = y % 19, c = y / 100, h = (c - c / 4 - (8 * c + 13) / 25 + 19 * g + 15) % 30, i = h - h / 28 * (1 - 29 / (h + 1) * ((21 - g) / 11)), j = (y + y / 4 + i + 2 - c + c / 4) % 7, l = i - j, m = 3 + (l + 40) / 44, d = l + 28 - 31 * (m / 4), e = dn(y, m, d);
		CHECK(wday(e) == 6 && !strcmp(fest(y, m - 1, d), "Ostersonntag")); for (int k = -3; k < 60; k++) { int yy_, mm, dd_; datum((uint32_t)(e + k), &yy_, &mm, &dd_); fest(yy_, mm, dd_); if (k == -2 || k == 0 || k == 1 || k == 39 || k == 49 || k == 50) CHECK(fest_free); if (k == -3 || k == -1 || k == 2 || k == 48 || k == 51) CHECK(!fest_free || (dd_ == 1 && mm == 4)); } }
	/* the alarm "Schultage" over a whole year */
	sv.al[0].mode = 1; sv.al[0].h = 7; sv.al[0].m = 0;
	for (int d = a; d < a + 365; d++) { on(d, 6, 59); CHECK(!os_alarm()); on(d, 7, 0); days[kind_of(d)]++; alarm[kind_of(d)] += os_alarm() > 0; on(d, 7, 3); screen = HOME; }
	CHECK(alarm[0] == days[0] && !alarm[1] && !alarm[2] && !alarm[3]); printf("alarm \"Schultage\" in 2027: rings on %d of 365 days\n", alarm[0]);
	/* parents change today, tomorrow or a day of the calendar */
	on(dn(2027, 1, 11), 10, 0); CHECK(kind_of(today()) == SCHULE); parents(); cell("Schulfrei"); CHECK(screen == T_ART); shot("schulfrei"); tapp(170, 67); CHECK(kind_of(today()) == FERIEN); tapp(170, 117); CHECK(kind_of(today() + 1) == FERIEN); redraw("schulfrei_ja"); tapp(170, 117); CHECK(kind_of(today() + 1) == SCHULE); tapp(170, 180); CHECK(kind_of(today() + 1) == SCHULE);
	home(); CHECK(screen == ELTERN); on(dn(2027, 1, 12), 6, 59); on(dn(2027, 1, 12), 7, 0); CHECK(os_alarm()); on(dn(2027, 1, 12), 7, 5); screen = HOME; flip_day(today() + 1); on(dn(2027, 1, 13), 7, 0); CHECK(!os_alarm());
	on(dn(2027, 1, 13), 9, 0); open_day(2027, 3, 5); shot("tag_leer"); tapp(120, 30); CHECK(screen == PIN); tapp(40, 210); CHECK(screen == T_TAG); tapp(120, 30); pin1234(); CHECK(screen == T_ART && art_day(2) == dn(2027, 3, 5)); tapp(170, 167); redraw("schulfrei_tag"); CHECK(kind_of(dn(2027, 3, 5)) == FERIEN); home(); CHECK(screen == ELTERN); home(); CHECK(screen == HOME);
	for (int i = 0; i < 40; i++) flip_day(dn(2027, 4, 5) + i); CHECK(kind_of(dn(2027, 4, 5) + 39) != kind_plain(dn(2027, 4, 5) + 39)); flip_day(dn(2027, 1, 16)); CHECK(kind_of(dn(2027, 1, 16)) == SCHULE);
}

static void test_school(void)
{
	int s = dn(2027, 1, 11); os_init(2); os_camera(1); load(0); on(s, 10, 0); parents(); cell("Schulmodus"); CHECK(screen == T_SCHULE && !sv.school); shot("schulmodus_aus"); tapp(120, 60); CHECK(sv.school && sv.s_from == 480 && sv.s_to == 780); redraw("schulmodus_an");
	for (int i = 0; i < 200; i++) tapp(200, 110); CHECK(sv.s_from == 765); for (int i = 0; i < 200; i++) tapp(90, 110); CHECK(!sv.s_from); for (int i = 0; i < 200; i++) tapp(90, 158); CHECK(sv.s_to == 15); for (int i = 0; i < 200; i++) tapp(200, 158); CHECK(sv.s_to == 1425); sv.s_from = 480; sv.s_to = 780; CHECK(os_loaded());
	home(); CHECK(screen == ELTERN); redraw("eltern_schule"); home(); CHECK(screen == HOME && in_school()); shot("schule_uhr"); tapp(120, 120); CHECK(screen == HOME); home(); CHECK(screen == HOME);
	for (int f = 1; f < 10; f += 3) { sv.face = (uint8_t)f; redraw(0); } sv.face = 9; redraw("schule_uhr_eule"); sv.face = 0;
	/* no sound: alarm, timer, calls. Parents and SOS work */
	sv.al[0].mode = 2; sv.al[0].h = 11; sv.al[0].m = 0; on(s, 11, 0); CHECK(screen == RING && !os_alarm()); on(s, 11, 1); tapp(120, 198); sv.al[0].h = 12; sv.al[0].m = 59; on(s, 12, 59); CHECK(screen == RING && !os_alarm()); on(s, 13, 0); CHECK(screen == RING && !os_alarm() && !in_school()); tapp(120, 198); CHECK(screen == HOME);
	sv.al[0].h = 7; on(s + 1, 7, 59); CHECK(os_alarm() == 2); go(60, 60000); CHECK(!os_alarm()); tapp(120, 198); sv.al[0].mode = 0;
	on(s + 1, 7, 50); sv.sleep = 0; home(); tapp(180, 180); tool(120, 30); CHECK(screen == TIMER); sv.timer_s = 900; tapp(120, 210); CHECK(timer_on); on(s + 1, 8, 0); go(1, 1000); CHECK(screen == HOME); go(900, 900000); CHECK(screen == RING && !os_alarm()); tapp(120, 198); sv.sleep = 1;
	os_phone(1); on(s + 1, 9, 0); home(); CHECK(screen == NLIGHT); shot("schule_eltern"); tapp(120, 200); CHECK(screen == PEOPLE); shot("schule_telefon"); kon(2); CHECK(!call); kon(0); CHECK(call == 1); tapp(120, 205); CHECK(!os_call_incoming("+491510000003") && os_call_incoming("+491510000001") && screen == CALL && !os_alarm()); tapp(60, 205); CHECK(!call);
	os_home(1); go(0, 50); go(2, 2100); go(3, 3000); os_home(0); CHECK(screen == SOS); go(5, 5000); CHECK(call == 1); os_call_event(1); tapp(60, 205); CHECK(!call && screen == HOME); on(s + 1, 13, 0); CHECK(os_call_incoming("+491510000003") && os_alarm()); tapp(60, 205); os_phone(0);
	/* one tap ends it for today, tomorrow it is there again */
	on(s + 2, 9, 0); CHECK(in_school()); parents(); cell("Schule"); CHECK(!in_school() && screen == ELTERN); redraw("eltern_beendet"); home(); tapp(120, 120); CHECK(screen == MENU); on(s + 3, 9, 0); CHECK(in_school()); parents(); cell("Schule"); cell("Schule"); CHECK(in_school()); cell("Schulmodus"); CHECK(screen == T_SCHULE); tapp(120, 210); CHECK(!in_school()); tapp(120, 210); CHECK(in_school());
	home(); cell("Schulfrei"); tapp(170, 67); CHECK(!in_school()); tapp(170, 67); CHECK(in_school()); home(); home();
	/* only on school days, whole year. And together with sleep mode: at any minute the watch is locked if one of both says so */
	for (int d = dn(2027, 1, 1); d < dn(2028, 1, 2); d++) { on(d, 10, 0); CHECK(in_school() == (kind_of(d) == SCHULE)); on(d, 13, 0); CHECK(!in_school()); }
	sv.from = 20; for (int to = 6; to <= 10; to += 2) { sv.to = (uint8_t)to; for (int m = 0; m < 1440; m += 5) { on(s + 7, m / 60, m % 60); int sl = m >= 1200 || m < to * 60, sc_ = m >= 480 && m < 780; CHECK(asleep() == sl && in_school() == sc_ && locked() == (sl || sc_)); while (screen != HOME) home(); tapp(120, 120); CHECK((screen == HOME) == (sl || sc_)); CHECK(os_light() == (sl ? 0 : 2) || screen != HOME); } } sv.to = 8;
	on(s + 7, 9, 0); sv.sleep = 2; sv.sleep_until = now + 1800; go(1, 1000); CHECK(asleep() && in_school()); go(1800, 1000); CHECK(!asleep() && sv.sleep == 1 && in_school());
	{ int k = 0; for (int i = 0; i < 20000; i++) { if (rnd(9) == 0) home(); tapp((int)rnd(240), (int)rnd(240)); if (screen != HOME) k++; T = (uint32_t)(s + 7) * 86400u + 36000; } CHECK(!k); }
}

static int pcn(int day) { int n = 0; for (int i = 0; i < N_PCTERM; i++) n += pc_on(&PCTERM[i], day); return n; }
static void test_entries(void)
{
	int n; os_init(3); load(0); on(dn(2027, 1, 11), 15, 20);
	/* the usual case: four taps after the page of the day */
	home(); tapp(180, 180); tool(200, 150); CHECK(screen == CAL); shot("kalender"); tapp(120, 219); CHECK(screen == T_TAG && tday == today()); n = 0;
	tapp(120, 216); n++; CHECK(screen == T_WAS); shot("neu_was"); tapp(50, 90); n++; CHECK(screen == T_WANN && twas == 3 && th == 16 && !tm); shot("neu_wann"); tapp(180, 214); n++; CHECK(screen == T_WIE); shot("neu_wie"); tapp(120, 110); n++; CHECK(screen == T_TAG && n == 4 && terms() == 1 && sv.term[0].h == 16 && !sv.term[0].week); shot("tag_eins");
	CHECK(entries(today()) == 1 && !entries(today() + 7) && !entries(today() - 7));
	tapp(120, 216); tapp(130, 90); tapp(68, 62); tapp(172, 62); tapp(172, 159); tapp(172, 159); CHECK(th == 17 && tm == 55); tapp(68, 159); CHECK(th == 16); tapp(180, 214); tapp(120, 200); CHECK(terms() == 2 && entries(today() + 7) == 1 && entries(today() + 364) == 1 && !entries(today() - 7) && entries(today() + 1) == 0);
	tapp(120, 216); tapp(50, 30); tapp(60, 214); CHECK(tall && screen == T_WIE); shot("neu_wie_ganz"); tapp(120, 110); CHECK(terms() == 3); shot("tag_drei"); CHECK(zl[0] % 40000 == Z_OWN + 2 && zl[1] < zl[2]);
	/* own word: the first letter of a word is large, the key "what it could be instead" changes the last one */
	tapp(120, 216); tapp(50, 210); CHECK(screen == T_WORT); shot("neu_wort_leer"); tapp(216, 20); CHECK(screen == T_WORT); type(" "); CHECK(!tlen); type("zoo  mit"); CHECK(!strcmp(utf(tword), "Zoo Mit")); type(" oma "); redraw("neu_wort"); CHECK(!strcmp(utf(tword), "Zoo Mit Oma ")); type("ölig"); CHECK(tlen == 14); type("x"); CHECK(tlen == 14);
	for (int i = 0; i < 20; i++) tapp(170, 20); CHECK(!tlen); type("fus"); tapp(127, 20); CHECK(!strcmp(utf(tword), "Fuß")); tapp(127, 20); CHECK(!strcmp(utf(tword), "FuS")); tapp(127, 20); CHECK(!strcmp(utf(tword), "Fus")); tapp(127, 20); type("ball "); redraw("neu_wort_kurz"); tapp(216, 20); CHECK(screen == T_WANN && tlen == 7); redraw("neu_wort_wann"); tapp(60, 214); tapp(120, 200); CHECK(terms() == 4 && !strcmp(utf(sv.term[3].wort), "Fußball")); shot("tag_vier"); tapp(200, 216); shot("tag_vier_2"); tapp(200, 216);
	for (int k = 0; k < 40; k++) { screen = T_WORT; word_open(T_WORT, 0); for (int i = 0; i < 20; i++) { tapp((k % 2 ? 'W' - 'A' : (int)rnd(30)) % 6 * 40 + 20, 60 + (k % 2 ? 'W' - 'A' : (int)rnd(30)) / 6 * 40); if (k % 3 == 0) tapp(127, 20); } CHECK(word_len(tword, 14) == tlen && text_w(utf(tword), &F14) <= 140); } redraw("neu_wort_breit");
	/* deleting: one question, a double tap must not delete */
	open_day(2027, 1, 11); CHECK(screen == T_TAG); tapp(120, 70); CHECK(screen == T_INFO); shot("eintrag"); tapp(60, 212); CHECK(tsure); shot("eintrag_loeschen"); tapp(60, 212); CHECK(screen == T_TAG && terms() == 4); tapp(120, 70); tapp(180, 212); CHECK(screen == T_TAG && terms() == 4);
	tapp(120, 70); { int k = tsel % 10000; tapp(60, 212); tapp(180, 212); CHECK(terms() == 3 && !sv.term[k].what && screen == T_TAG); } n = terms();
	/* every kind of day, a leap day, weekly entries over the change of the year */
	{ static const int D[][3] = {{2027,1,18},{2027,1,17},{2027,2,3},{2027,3,29},{2028,2,29},{2026,12,31},{2027,12,25},{2027,1,1}}; for (int i = 0; i < COUNT(D); i++) { int d = dn(D[i][0], D[i][1], D[i][2]), was = entries(d); open_day(D[i][0], D[i][1], D[i][2]); { char nm[30]; sprintf(nm, "tag_art_%d", i); if (i < 4) shot(nm); } tapp(120, 216); tapp(200, 30); tapp(180, 214); tapp(120, i % 2 ? 200 : 110); CHECK(entries(d) == was + 1 && terms() == ++n); } }
	{ Termin *t = &sv.term[NTERM - 1]; t->what = 1; t->week = 1; t->h = 24; t->day = (uint16_t)dn(2028, 2, 29); int c = 0; for (int d = dn(2028, 1, 1); d <= dn(2030, 3, 1); d++) { int x = own_on(t, d); c += x; if (x) CHECK(wday(d) == wday(dn(2028, 2, 29)) && d >= dn(2028, 2, 29)); } CHECK(c == (dn(2030, 3, 1) - dn(2028, 2, 29)) / 7 + 1); CHECK(own_on(t, dn(2029, 1, 2)) && own_on(t, dn(2028, 12, 26))); t->week = 0; CHECK(own_on(t, dn(2028, 2, 29)) && !own_on(t, dn(2029, 3, 1)) && !own_on(t, dn(2028, 3, 1))); t->what = 0; t->h = 0; t->day = 0; }
	/* entries from the PC: every week, every year, once. They cannot be deleted on the watch */
	CHECK(N_PCTERM == 3 && pcn(dn(2027, 3, 9)) == 1 && pcn(dn(2028, 2, 29)) == 1 && pcn(dn(2032, 2, 29)) == 1 && pcn(dn(2027, 2, 28)) == 0 && pcn(dn(2027, 6, 2)) == 1 && !pcn(dn(2028, 3, 9))); open_day(2027, 3, 9); tapp(120, 70); CHECK(screen == T_INFO); shot("eintrag_pc"); tapp(60, 212); CHECK(screen == T_TAG && !tsure && entries(dn(2027, 3, 9)) == 1); open_day(2028, 2, 29); shot("tag_schalttag"); open_day(2027, 5, 6); home(); CHECK(screen == CAL); shot("kalender_mai"); tapp(120, 219); shot("tag_himmelfahrt"); open_day(2027, 12, 6); home(); redraw("kalender_dezember"); while (screen != HOME) home();
	/* order of time, all day first */
	for (int k = 0; k < 3000; k++) { for (int i = 0; i < NTERM; i++) { Termin *t = &sv.term[i]; memset(t, 0, sizeof *t); if (rnd(3)) { t->what = (uint8_t)(1 + rnd(9)); t->day = (uint16_t)(today() - rnd(30)); t->week = (uint8_t)rnd(2); t->h = (uint8_t)rnd(25); t->m = t->h < 24 ? (uint8_t)(rnd(12) * 5) : 0; } } int d = today() + (int)rnd(3); day_list(d, (int)rnd(2)); int own = 0; for (int i = 0; i < zn; i++) { Zeile z = zeile(zl[i]); own += z.src >= Z_OWN; if (i) CHECK(zl[i] > zl[i - 1] && z.min >= zeile(zl[i - 1]).min); } CHECK(own == entries(d) || zn == MAXL); CHECK(term_slot() >= 0 && !sv.term[term_slot()].what); }
	/* full: the oldest single entry that is over makes room, weekly ones and new ones never do */
	for (int i = 0; i < NTERM; i++) { Termin *t = &sv.term[i]; memset(t, 0, sizeof *t); t->what = 5; t->h = 9; t->day = (uint16_t)(today() - 100 + i); t->week = i < 10; } CHECK(term_slot() == 10); CHECK(same_after_loading()); load(0); on(dn(2027, 1, 11), 15, 20);
	open_day(2027, 1, 12); tapp(120, 216); tapp(200, 30); tapp(180, 214); tapp(120, 110); CHECK(terms() == NTERM && sv.term[10].what == 3 && sv.term[10].day == dn(2027, 1, 12) && term_slot() == 11); for (int i = 0; i < NTERM; i++) sv.term[i].week = 1; CHECK(term_slot() < 0); tapp(120, 216); redraw(0); CHECK(screen == T_TAG && terms() == NTERM); redraw("tag_voll");
	for (int i = 0; i < NTERM; i++) { sv.term[i].week = 0; sv.term[i].day = (uint16_t)(today() - 7 + i % 5); } CHECK(term_slot() < 0); { uint32_t t = T; T = 86400; go(0, 10); CHECK(clock_wrong() && term_slot() < 0); T = t; go(0, 10); }
	/* a block with a damaged entry is refused */
	{ static uint8_t k[32768]; int sz = os_save_size(); struct { int off, val; } B[] = {{2, 13}, {3, 25}, {4, 60}, {5, 2}, {6, 'A'}, {6, 3}}; memset(sv.term, 0, sizeof sv.term); sv.term[0].what = 3; sv.term[0].day = 9900; sv.term[1].what = 10; sv.term[1].day = 9900; sv.term[1].wort[0] = 'A'; memcpy(k, os_save(), (size_t)sz); CHECK(os_loaded());
	  for (int i = 0; i < COUNT(B); i++) { memcpy(os_save(), k, (size_t)sz); ((uint8_t *)&sv.term[0])[B[i].off] = (uint8_t)B[i].val; CHECK(!os_loaded()); CHECK(!terms()); } memcpy(os_save(), k, (size_t)sz); sv.term[1].wort[0] = 0; CHECK(!os_loaded()); memcpy(os_save(), k, (size_t)sz); sv.term[1].wort[3] = 'x'; CHECK(!os_loaded()); memcpy(os_save(), k, (size_t)sz); sv.name[2] = 'x'; CHECK(!os_loaded()); memcpy(os_save(), k, (size_t)sz); sv.rout[3].min = 1440; CHECK(!os_loaded()); memcpy(os_save(), k, (size_t)sz); sv.s_from = sv.s_to; CHECK(!os_loaded()); memcpy(os_save(), k, (size_t)sz); CHECK(os_loaded() && terms() == 2); }
}

static int find(const char *name, int after) { for (int i = after + 1; i < zn; i++) if (!strcmp(zeile(zl[i]).name, name)) return i; return -1; }
static void test_day(void)
{
	int a = dn(2027, 1, 11); os_init(4); load(0);
	/* "Mein Tag": plan, routines and entries in order, the present activity marked, tomorrow with one tap */
	#define PUT(i, w, dy, hr, mn, wk) do { sv.term[i].what = w + 1; sv.term[i].day = (uint16_t)(dy); sv.term[i].h = hr; sv.term[i].m = mn; sv.term[i].week = wk; } while (0)
	PUT(0, 3, a, 16, 0, 0); PUT(1, 0, a, 24, 0, 0); PUT(2, 5, a + 1, 15, 30, 0); PUT(3, 9, a, 14, 30, 1); memcpy(sv.term[3].wort, "Zoo Mit Oma \xD6l", 14);
	on(a, 14, 40); while (screen != HOME) home(); home(); tapp(180, 60); CHECK(screen == DAY && !dnext && dfirst == DJETZT); shot("mein_tag"); tapp(60, 220); shot("mein_tag_liste"); { int c = day_now(); CHECK(zl[c] % 40000 == Z_OWN + 3 && c >= dfirst && c < dfirst + 5); } int f = dfirst; tapp(204, 220); CHECK(dfirst > f); shot("mein_tag_abend"); for (int i = 0; i < 9; i++) tapp(204, 220); CHECK(dfirst == zn - 5); for (int i = 0; i < 9; i++) tapp(36, 220); CHECK(!dfirst && zeile(zl[0]).min < 0); redraw("mein_tag_anfang");
	tapp(120, 220); CHECK(!dnext && dfirst == DJETZT); tapp(180, 220); CHECK(dnext && !dfirst); shot("mein_tag_morgen"); day_list(a + 1, 1); CHECK(find("Besuch", -1) > 0 && find("Schwimmen", -1) < 0 && find("Schule", -1) > 0); tapp(120, 220); CHECK(!dnext); tapp(120, 80); CHECK(screen == DAY); home(); CHECK(screen == MENU);
	/* another page for every kind of day */
	{ static const int D[] = {0, 5, 6}; for (int i = 0; i < 3; i++) { on(a + D[i], 10, 30); screen = DAY; day_open(0); char nm[30]; sprintf(nm, "mein_tag_%s", i == 0 ? "schule" : i == 1 ? "samstag" : "sonntag"); redraw(nm); } on(dn(2027, 7, 5), 10, 30); day_open(0); screen = DAY; redraw("mein_tag_ferien"); on(dn(2027, 3, 29), 15, 0); screen = DAY; day_open(0); redraw("mein_tag_feiertag"); }
	/* before the first line it is still the last one of yesterday, but the page begins at the top */
	sv.sleep = 0; on(a, 5, 0); screen = DAY; day_open(0); { Jetzt j; jetzt(&j); CHECK(day_now() < 0 && !strcmp(j.name, "Schlafen") && j.from == 1200 - 1440 && !day_anchor()); } sv.sleep = 1;
	{ int k = 0; for (int m = 0; m < 1440; m++) { int c, w = -1; on(a, m / 60, m % 60); day_list(a, 1); c = day_act(m); for (int i = 0; i < zn; i++) { Zeile z = zeile(zl[i]); if (z.src != Z_ROUT && z.min >= 0 && z.min <= m) w = i; } CHECK(c == w); c = day_now(); if (c >= 0) { int f = day_anchor(); CHECK(c >= f && c < f + 5); k++; } } CHECK(k > 900); }
	/* the plan holds for its kind of day, "schule mo mi" only on these days */
	for (int d = a; d < a + 400; d++) { int k = kind_of(d); day_list(d, 1); CHECK((find("Schule", -1) >= 0) == (k == SCHULE)); CHECK((find("Zusammen feiern", -1) >= 0) == (k == FEIERTAG)); CHECK((find("Freunde treffen", -1) >= 0) == (k == FERIEN)); CHECK((find("Familienzeit", -1) >= 0) == (k == WOCHENENDE && wday(d) == 6)); CHECK(find("Abendessen", -1) >= 0); }
	/* routines: plain lines, by the calendar */
	{ int du[60], ha = 0, b = dn(2027, 12, 1); for (int i = 0; i < 60; i++) { day_list(b + i, 1); int z = find("Zähne putzen", -1); CHECK(z >= 0 && find("Zähne putzen", z) > z); du[i] = find("Duschen", -1) >= 0; int h = find("Haare waschen", -1) >= 0; ha += h; CHECK(h == (wday(b + i) == 6)); CHECK(find("Eigenes", -1) < 0); if (i) CHECK(du[i] != du[i - 1]); int bl_ = find("Blumen gießen", -1) >= 0; CHECK(bl_ == ((b + i) % 3 == 0)); } CHECK(ha == 8 || ha == 9); }
	/* the parents change them */
	on(a, 10, 0); parents(); cell("Routinen"); CHECK(screen == T_ROUT); shot("routinen"); tapp(200, 219); CHECK(rfirst == 4); shot("routinen_2"); tapp(200, 219); CHECK(rfirst == 4); tapp(40, 219); CHECK(!rfirst); tapp(120, 60 + 2 * 39); CHECK(screen == T_ROUTE && rsel == 2); tapp(60, 97); CHECK(rout(2).freq == 2 && rout_on(2, a) && !rout_on(2, a + 1) && rout_on(2, a + 2)); redraw("routine"); tapp(180, 170); CHECK(!rout_on(2, a) && rout_on(2, a + 1) && rout_on(2, a + 3)); tapp(60, 170); CHECK(rout_on(2, a));
	tapp(180, 97); for (int i = 0; i < 30; i++) CHECK(rout_on(2, a + i) == (i % 3 == 0)); tapp(180, 170); for (int i = 0; i < 30; i++) CHECK(rout_on(2, a + i) == (i % 3 == 1)); tapp(17, 134); tapp(119, 134); redraw("routine_woche"); for (int i = 0; i < 30; i++) CHECK(rout_on(2, a + i) == (wday(a + i) == 0 || wday(a + i) == 3)); tapp(17, 134); tapp(119, 134); CHECK(!rout(2).freq); tapp(180, 60); CHECK(rout(2).freq == 1); tapp(200, 215); CHECK(rout(2).min == 1115); tapp(40, 215); tapp(40, 215); CHECK(rout(2).min == 1105); for (int i = 0; i < 230; i++) tapp(40, 215); CHECK(rout(2).min == 1105 - 230 * 5 + 1440); tapp(200, 20); CHECK(screen == T_ROUT); tapp(60, 60); CHECK(screen == T_ROUTE && rsel == 0); tapp(60, 60); CHECK(!rout(0).freq && rout(1).freq == 1); home(); CHECK(screen == T_ROUT); home(); CHECK(screen == ELTERN); home();
	/* what was set stays after a restart, belongs to the words, and the clock may go back */
	{ int m = rout(2).min; CHECK(same_after_loading()); load(0); go(0, 1); CHECK(rout(2).min == m && !rout(0).freq && rout(1).freq == 1); on(a - 30, 9, 0); day_list(a - 30, 1); CHECK(find("Duschen", -1) >= 0); ct = (const uint8_t *)INHALT; for (int i = 0; i < N_ROUTI; i++) if (!strcmp(T(ROUTI[i].name), "Duschen")) CHECK(rout(i).min == m && rout(i).freq == 1); for (int k = 0; k < 60; k++) for (int i = 0; i < N_ROUTI; i++) { Rout r = rout(i); r.min = (uint16_t)(k * 5); rout_keep(r); CHECK(rout(i).min == k * 5); } int used = 0; for (int i = 0; i < NROUT; i++) used += sv.rout[i].id > 0; CHECK(used <= NROUT && used >= N_ROUTI); }
	/* packets from before this version */
	os_init(6); load(1); CHECK(N_PARTS == 7 && !N_FERI && !N_ROUTI && !N_PCTERM); CHECK(kind_of(dn(2027, 7, 5)) == SCHULE && kind_of(dn(2027, 5, 17)) == FEIERTAG && kind_of(dn(2027, 10, 9)) == WOCHENENDE); day_list(dn(2027, 5, 17), 1); CHECK(zn >= 5 && find("Schule", -1) < 0 && find("Abendessen", -1) >= 0); day_list(dn(2027, 7, 5), 1); CHECK(find("Schule", -1) >= 0); flip_day(dn(2027, 7, 5)); day_list(dn(2027, 7, 5), 1); CHECK(find("Schule", -1) < 0 && zn >= 5); on(dn(2027, 7, 5), 10, 0); parents(); cell("Routinen"); CHECK(screen == T_ROUT); shot("routinen_keine"); tapp(120, 60); CHECK(screen == T_ROUT);
	pkt[0][5] ^= 4; CHECK(!os_content(pkt[0], (uint32_t)pktn[0])); pkt[0][5] ^= 4; ct = (const uint8_t *)INHALT;
}

static void test_clock(void)
{
	/* a clock that is wrong at the start: the first tap sets it, without the PIN, and nothing else is open */
	os_init(9); T = 60; go(0, 10); CHECK(clock_wrong() && screen == HOME); shot("uhr_falsch"); tapp(120, 100); CHECK(screen == SETTIME && st_free); shot("uhr_stellen_frei"); home(); CHECK(screen == HOME); tapp(120, 100); go(130, 130000); CHECK(screen == HOME); tapp(120, 100);
	tapp(200, 146); CHECK(st_sel == 4); tapp(180, 205); CHECK(st[4] == 2027); tapp(110, 146); tapp(180, 205); CHECK(st_sel == 3 && st[3] == 2); tapp(200, 20); { uint32_t n = os_new_time(); CHECK(screen == HOME && n == (uint32_t)dn(2027, 2, 1) * 86400u + 43200); T = n; go(0, 10); } CHECK(!clock_wrong()); tapp(120, 100); CHECK(screen == MENU); home(); home(); home(); while (screen != HOME) home();
	/* after an empty battery it starts with the last day it knew. When the time comes from outside, the open page closes */
	on(dn(2027, 6, 9), 12, 0); CHECK(same_after_loading()); T = 100; go(0, 10); tapp(120, 100); CHECK(screen == SETTIME && st[2] == 9 && st[3] == 6 && st[4] == 2027); on(dn(2027, 6, 10), 12, 0); CHECK(screen == HOME); tapp(120, 120); CHECK(screen == MENU); while (screen != HOME) home(); hold(); CHECK(screen == PIN); home();
	T = 86400u * 400; go(0, 10); for (int i = 0; i < 30000; i++) { if (rnd(5) == 0) home(); tapp((int)rnd(240), (int)rnd(240)); if (rnd(50) == 0) screen = HOME; os_new_time(); CHECK(screen != ELTERN && screen != SETUP && screen != T_ART && screen != T_ROUT && screen != T_SCHULE); }
	/* only days that exist, all limits */
	os_init(9); on(dn(2027, 1, 31), 23, 59); parents(); tapp(120, 25); CHECK(screen == SETTIME && !st_free && st[0] == 23 && st[1] == 59); tapp(180, 205); CHECK(st[0] == 0); tapp(60, 205); tapp(60, 205); CHECK(st[0] == 22); tapp(180, 70); tapp(180, 205); CHECK(st_sel == 1 && !st[1]); tapp(60, 205); CHECK(st[1] == 59);
	tapp(110, 146); tapp(180, 205); CHECK(st[2] == 28 && st[3] == 2); tapp(30, 146); tapp(180, 205); CHECK(st[2] == 1); tapp(60, 205); CHECK(st[2] == 28); tapp(200, 146); tapp(180, 205); CHECK(st[4] == 2028); tapp(30, 146); tapp(180, 205); CHECK(st[2] == 29); redraw("uhr_stellen_schalttag"); tapp(200, 146); tapp(180, 205); CHECK(st[4] == 2029 && st[2] == 28); for (int i = 0; i < 50; i++) { tapp(180, 205); CHECK(st[4] >= YEAR0 && st[4] <= 2060); }
	for (int i = 0; i < 20000; i++) { tapp((int)rnd(240), 42 + (int)rnd(198)); CHECK(screen == SETTIME && st[0] >= 0 && st[0] < 24 && st[1] >= 0 && st[1] < 60 && st[3] >= 1 && st[3] <= 12 && st[2] >= 1 && st[2] <= mdays(st[4], st[3] - 1) && st[4] >= YEAR0 && st[4] <= 2060); }
	/* a held button counts, first slowly, then faster. Letting go does not count again */
	sv.sleep = 0; go(0, 10);                             /* at night the whole page is drawn each time, see night_rest() */
	st[0] = 0; tapp(60, 70); CHECK(st_sel == 0); tapp(180, 70); st[1] = 0; os_dirty(); os_touch(180, 205, 1); go(0, 300); CHECK(!st[1]); go(0, 400); CHECK(st[1] == 1); { int x, y, w, h; CHECK(os_dirty()); os_area(&x, &y, &w, &h); CHECK(h < 140); } for (int i = 0; i < 13; i++) go(0, 100); int slow = st[1]; for (int i = 0; i < 20; i++) go(0, 100); CHECK(slow >= 6 && slow <= 9 && st[1] - slow >= 18 && st[1] < 40); { int k = st[1]; os_touch(180, 205, 0); go(0, 10); CHECK(st[1] == k); go(0, 1000); CHECK(st[1] == k); tapp(180, 205); CHECK(st[1] == k + 1); os_touch(180, 205, 1); go(0, 700); CHECK(st[1] == k + 2); os_touch(180, 120, 1); go(0, 2000); go(0, 2000); CHECK(st[1] == k + 2); os_touch(180, 120, 0); go(0, 10); CHECK(st[1] == k + 2); }
	sv.sleep = 1;
	home(); CHECK(screen == ELTERN && !os_new_time()); home();
}

static void test_parents(void)
{
	/* every setting that there was is still there */
	Save o; os_init(10); os_camera(1); on(dn(2027, 1, 11), 10, 0); parents(); shot("eltern_menu"); o = sv;
	cell("Lernen"); tapp(120, 60); CHECK(sv.tasks_i != o.tasks_i); tapp(120, 100); CHECK(sv.rounds_i != o.rounds_i); tapp(120, 140); CHECK(sv.rest_i != o.rest_i); tapp(120, 180); CHECK(sv.max_i != o.max_i); tapp(120, 219); CHECK(sv.times != o.times); tapp(120, 239); CHECK(sv.times == o.times); tapp(200, 20); CHECK(screen == ELTERN);
	cell("Grenzen"); tapp(120, 60); CHECK(sv.sleep == 2); tapp(120, 60); CHECK(!sv.sleep); tapp(120, 110); CHECK(sv.from != o.from); tapp(120, 160); CHECK(sv.to != o.to); tapp(120, 210); CHECK(sv.cam_i != o.cam_i); home(); CHECK(screen == ELTERN);
	cell("Tasche"); CHECK(screen == A_TASCHE); home(); cell("Telefon"); tapp(120, 102); CHECK(sv.call_i != o.call_i); home(); cell("Zifferblatt"); sv.face_day = 5; tapp(120, 110); CHECK(!sv.face_day); tapp(120, 60); CHECK(screen == PAINT); home(); CHECK(screen == SETUP && setpage == 6); home();
	cell("Extras"); tapp(120, 60); CHECK(sv.steps_on != o.steps_on); tapp(120, 100); CHECK(sv.memo_on != o.memo_on); tapp(120, 140); CHECK(sv.grade != o.grade); tapp(120, 219); CHECK(sv.grade != o.grade && screen == SETUP);
	/* the name */
	tapp(120, 180); CHECK(screen == T_NAME && !tlen); shot("name_leer"); type("mia"); redraw("name"); tapp(216, 20); CHECK(screen == SETUP && !strcmp(os_name(), "Mia")); redraw("eltern_extras_name"); tapp(120, 180); CHECK(tlen == 3); home(); CHECK(screen == SETUP); home(); CHECK(screen == T_MEHR); redraw("eltern_mehr"); home(); CHECK(screen == ELTERN); cell("PIN ändern"); CHECK(pinmode); tapp(40, 210); CHECK(screen == ELTERN); cell("Bericht"); CHECK(screen == REPORT); home(); CHECK(screen == ELTERN); home(); CHECK(screen == HOME);
	sv.al[0].mode = 2; sv.al[0].h = 8; sv.al[0].m = 30; on(dn(2027, 1, 12), 8, 30); CHECK(screen == RING); shot("klingelt_name"); tapp(120, 198); memcpy(sv.name, "WWWWWWWWWWWW", 12); on(dn(2027, 1, 13), 8, 29); on(dn(2027, 1, 13), 8, 30); CHECK(screen == RING); shot("klingelt_name_breit"); tapp(120, 198); home(); tapp(180, 180); tool(200, 210); CHECK(screen == OPTS); shot("optionen_name_breit"); memcpy(sv.name, "\xDCmit\0\0\0\0\0\0\0\0", 12); redraw("optionen_name"); CHECK(same_after_loading() && !strcmp(os_name(), "Ümit"));
	parents(); cell("Extras"); redraw(0); tapp(120, 180); for (int i = 0; i < 20; i++) { tapp(170, 20); type("w"); tapp(127, 20); type("w"); } CHECK(tlen <= 12); redraw("name_breit"); while (tlen) tapp(170, 20); tapp(216, 20); CHECK(screen == SETUP && !os_name()[0]);
}

static void test_random(void)
{
	/* everybody taps and holds at random on every page, day after day */
	static int seen[256]; int n = 0, steps = getenv("QUICK") ? 30000 : 150000; os_init(11); load(0); os_camera(1); T = (uint32_t)dn(2026, 12, 20) * 86400u;
	for (int i = 0; i < steps; i++) {
		int x = (int)rnd(240), y = (int)rnd(240); if (rnd(400) == 0) { screen = rnd(3) ? ELTERN : CAL; if (screen == CAL) { cy = yy; cm = mo; cd = dd; } dirty = 1; go(0, 1); } if (rnd(60) == 0) home();
		os_touch(x, y, 1); if (rnd(20) == 0) for (int k = 0; k < 9; k++) go(0, 330); os_touch(x + (int)rnd(9), y, 0); go(rnd(900), 20); seen[screen]++; { uint32_t t = os_new_time(); if (t && rnd(4) == 0) T = t; if (T > (uint32_t)dn(2059, 1, 1) * 86400u) T = (uint32_t)dn(2027, 1, 1) * 86400u; if (rnd(3000) == 0) T += 86400u * rnd(200); if (rnd(20000) == 0) load((int)rnd(2)); }
		if (i % 64 == 0) { static Save k; k = sv; if (!os_loaded()) { bad++; printf("FAIL random tapping %d: the saved block is not valid\n", i); break; } CHECK(!memcmp(&k, &sv, sizeof sv)); }
	}
	for (int i = ELTERN; i <= T_WIE; i++) { n += seen[i] > 0; if (!seen[i]) printf("page %d never seen\n", i); } CHECK(n == T_WIE - ELTERN + 1 && seen[DAY] && seen[CAL] && seen[SETTIME]); ct = (const uint8_t *)INHALT; printf("random tapping: %d taps, %d entries, saved block always valid. Size of the saved block: %d bytes\n", steps, terms(), os_save_size());
}
static void test_termine(void) { test_kinds(); test_school(); test_entries(); test_day(); test_clock(); test_parents(); test_random(); }
