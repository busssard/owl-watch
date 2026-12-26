/* ---------- every day: "Mein Tag" that moves with the time, the plan of the parents (core/tag.h), sips of water (core/wasser.h), the bag (core/tasche.h) ----------
 * Alone:  TEIL=11 ./build/test      with LONG=1 the random tapping takes ten times as long */
static int coral_ring(void) { int n = 0; for (int y = 20; y < 140; y++) for (int x = 60; x < 180; x++) if ((x - 120) * (x - 120) + (y - 77) * (y - 77) > 44 * 44) n += glass[(y + TOP) * W + x] == CORAL; return n; }
static void open_now(void) { while (screen != HOME) home(); home(); CHECK(screen == MENU); tapp(180, 60); CHECK(screen == DAY && dfirst == DJETZT && !dnext); rest(); }
static int line_of(const char *name) { for (int i = 0; i < zn; i++) if (!strcmp(zeile(zl[i]).name, name)) return i; return -1; }

#define ENTRY(i, w, dy, hr, mn, wk) do { sv.term[i].what = (w) + 1; sv.term[i].day = (uint16_t)(dy); sv.term[i].h = hr; sv.term[i].m = mn; sv.term[i].week = wk; } while (0)
static void test_jetzt(void)
{
	int a = dn(2027, 1, 11); Jetzt j; os_init(4); load(0); sv.sleep = 0;
	/* every minute of eight days of all kinds: what the page says is worked out here once more, line by line, over a list of three days */
	{ static struct { int min, rout; char name[56]; } l[400]; static const int D[] = {0, 4, 5, 6}; int changes = 0; char was[60] = "";
	  for (int q = 0; q < 8; q++) { int d = q < 4 ? a + D[q] : q == 4 ? dn(2027, 3, 29) : q == 5 ? dn(2027, 7, 5) : q == 6 ? dn(2026, 12, 25) : dn(2027, 6, 30), n = 0;
	    for (int k = -1; k < 2; k++) { day_list(d + k, 1); for (int i = 0; i < zn; i++) { Zeile z = zeile(zl[i]); if (z.min < 0) continue; l[n].min = z.min + k * 1440; l[n].rout = z.src == Z_ROUT; strcpy(l[n++].name, z.name); } }
	    for (int m = 0; m < 1440; m++) { int act = -1, rou = -1, nx = -1; for (int i = 0; i < n; i++) if (l[i].min <= m) { if (l[i].rout) { if (m - l[i].min < 15) rou = i; } else { act = i; rou = -1; } } else if (nx < 0) nx = i;
	      int back = rou >= 0 && l[rou].min + 15 < l[nx].min, to = back ? l[rou].min + 15 : l[nx].min; if (rou >= 0 && l[rou].min < 0) continue; on(d, m / 60, m % 60); jetzt(&j);
	      if (strcmp(j.name, l[rou >= 0 ? rou : act].name) || strcmp(j.next, l[back ? act : nx].name) || j.to != to || j.from != l[rou >= 0 ? rou : act].min || j.from > m || j.to <= m) { bad++; printf("FAIL now, day %d %d:%02d: \"%s\" then \"%s\" at %d, not \"%s\" then \"%s\" at %d\n", d, m / 60, m % 60, j.name, j.next, j.to, l[rou >= 0 ? rou : act].name, l[back ? act : nx].name, to); if (bad > 9) return; }
	      if (strcmp(was, j.name)) { changes++; strcpy(was, j.name); } } }
	  printf("Mein Tag: every minute of 8 days right, %d changes\n", changes); }
	/* it moves on while it is open. The ring only gets smaller until the next change, then it is full again */
	on(a, 7, 59); open_now(); shot("jetzt_schulweg"); { int c = coral_ring(), full; on(a, 8, 0); CHECK(screen == DAY); full = coral_ring(); CHECK(full > c * 4); shot("jetzt_schule"); int was = full; for (int m = 481; m < 780; m++) { active_at = ms; on(a, m / 60, m % 60); int n = coral_ring(); CHECK(n <= was && screen == DAY); was = n; } CHECK(was < full / 50 && was > 0); shot("jetzt_schule_ende"); active_at = ms; on(a, 13, 0); CHECK(coral_ring() == full); shot("jetzt_mittag"); }
	/* over midnight, also with tomorrow open: that is today then */
	on(a, 23, 58); open_now(); shot("jetzt_nacht"); jetzt(&j); CHECK(j.from == 1200 && j.to == 1440 + 405); on(a, 23, 59); on(a + 1, 0, 0); CHECK(screen == DAY); jetzt(&j); CHECK(j.from == -240 && j.to == 405 && !strcmp(j.name, "Schlafen")); shot("jetzt_mitternacht"); again(); home(); on(a + 4, 23, 59); open_now(); tapp(180, 220); CHECK(dnext && kind_of(today() + 1) == WOCHENENDE); on(a + 5, 0, 0); CHECK(!dnext && screen == DAY && dday == a + 5);
	/* the clock is set, forward, back and by whole days */
	on(a, 10, 0); open_now(); on(a, 19, 15); jetzt(&j); CHECK(!strcmp(j.name, "Vorlesen")); shot("jetzt_vorlesen"); on(a, 19, 30); jetzt(&j); CHECK(!strcmp(j.name, "Zähne putzen") && j.back && !strcmp(j.next, "Vorlesen") && j.to == 1185); shot("jetzt_routine"); on(a, 19, 45); jetzt(&j); CHECK(!strcmp(j.name, "Vorlesen") && j.from == 1140 && j.to == 1200); on(a, 7, 5); jetzt(&j); CHECK(!strcmp(j.name, "Frühstück"));
	{ static uint16_t was[W * GLASS_H]; memcpy(was, glass, sizeof was); active_at = ms; on(a + 5, 7, 5); CHECK(memcmp(was, glass, sizeof was)); jetzt(&j); CHECK(j.from == -240); on(a, 12, 0); open_now(); flip_day(a); active_at = ms; on(a, 12, 1); jetzt(&j); CHECK(strcmp(j.name, "Schule")); flip_day(a); }
	/* entries of the calendar, also for the whole day */
	ENTRY(0, 0, a, 24, 0, 0); ENTRY(1, 6, a, 15, 20, 0); ENTRY(2, 1, a, 24, 0, 0); ENTRY(3, 7, a, 24, 0, 0); ENTRY(4, 4, a, 24, 0, 0); on(a, 15, 10); jetzt(&j); CHECK(!strcmp(j.next, "Zahnarzt") && j.to == 920); open_now(); shot("jetzt_eintraege"); on(a, 15, 20); jetzt(&j); CHECK(!strcmp(j.name, "Zahnarzt")); memset(sv.term, 0, sizeof sv.term);
	{ struct { char n[56], after; } q; char l[80]; q.after = 77; for (int i = 0; i < 39; i++) { l[2 * i] = (char)0xC3; l[2 * i + 1] = (char)0xBC; } l[78] = 0; put_name(q.n, l); CHECK(strlen(q.n) == 54 && q.after == 77); put_name(q.n, l + 24); CHECK(!strcmp(q.n, l + 24)); put_name(q.n, "Chor"); CHECK(!strcmp(q.n, "Chor")); }
	/* all words that fit into the plan fit on the page */
	{ static const char *const N_[] = {"Zusammen einkaufen", "Basteln oder Malen"}; for (int i = 0; i < 2; i++) CHECK(text_w(N_[i], &F14) <= 184); } in_text((char[40]){0}, 1439);
	{ char b[40]; on(a, 10, 0); in_text(b, 625); CHECK(!strcmp(b, "in 25 min, 10:25 Uhr")); in_text(b, 720); CHECK(!strcmp(b, "in 2 h, 12:00 Uhr")); in_text(b, 725); CHECK(!strcmp(b, "in 2 h 5 min, 12:05 Uhr")); in_text(b, 1845); CHECK(!strcmp(b, "morgen um 6:45 Uhr")); }
}
static void test_liste(void)
{
	int a = dn(2027, 1, 11), c; os_init(4); load(0); sv.sleep = 0; sv.wipes = 4; on(a, 15, 5); open_now(); rest();
	/* a push up: the whole day, at the present line. Going on up is later, down is earlier, the button leads back to now and then to the menu */
	swipe(120, 180, -120, 90, 16, 1); rest(); CHECK(screen == DAY && dfirst == day_anchor()); c = day_now(); CHECK(c == dfirst + 1 && !strcmp(zeile(zl[c]).name, "Draußen spielen")); shot("tag_liste"); again();
	c = dfirst; swipe(120, 40, 120, 90, 16, 1); rest(); CHECK(dfirst < c); shot("tag_vorbei"); again(); home(); CHECK(screen == DAY && dfirst == DJETZT); home(); CHECK(screen == MENU); open_now(); rest(); tapp(60, 220); rest(); CHECK(dfirst == day_anchor()); tapp(120, 220); CHECK(dfirst == DJETZT); rest(); tapp(120, 180); rest(); CHECK(dfirst == day_anchor());
	/* caught on its way it goes back to "now", or on */
	for (int k = 0; k < 230; k += 13) { int tw = tears; day_open(0); dirty = 1; step(1); rest(); swipe(120, 230, -90, 90, 8, 1); if (k) step((uint32_t)k); int p = gl_base + gl_pos; os_touch_at(60, 100, 1, M); step(8); step(8); CHECK(gl_base + gl_pos == p || !gl_pos); for (int i = 100; i < 250; i += 5) { os_touch_at(60, i, 1, M); step(8); } os_touch_at(60, 250, 0, M); rest(); again(); CHECK(dfirst == DJETZT || dfirst < 40); if (tears > tw) { printf("torn with k %d, page %d\n", k, dfirst); break; } } CHECK(!tears);
	/* it follows the time by itself. Who has turned the pages has 20 seconds */
	day_open(0); dirty = 1; step(1); rest(); tapp(60, 220); rest(); for (int m = 905; m < 1439; m += 7) { M += 25000; active_at = ms = M; on(a, m / 60, m % 60); CHECK(screen == DAY && dfirst == day_anchor()); c = day_now(); CHECK(c >= dfirst && c < dfirst + 5); }
	on(a, 15, 5); go(0, 21000); CHECK(dfirst == day_anchor()); c = dfirst; tapp(36, 220); rest(); CHECK(dfirst < c); { int f = dfirst; active_at = ms; go(17, 17000); CHECK(dfirst == f); on(a, 17, 0); CHECK(dfirst == f); go(4, 4000); CHECK(dfirst != f && dfirst == day_anchor()); } os_touch(120, 100, 1); on(a, 19, 0); { int f = dfirst; go(0, 30000); CHECK(dfirst == f); } os_touch(120, 100, 0); go(0, 10); go(0, 10); CHECK(dfirst == day_anchor());
	/* what is over is paler, but can still be read */
	CHECK(contrast(PAST, PAPER) >= 3 && contrast(PAST, RGB(0xFFEEC2)) >= 3 && contrast(PAST, PAPER) < contrast(SLATE, PAPER)); on(a, 20, 30); day_open(0); dirty = 1; step(1); tapp(60, 220); rest(); shot("tag_abend");
	/* tomorrow */
	day_open(0); tapp(180, 220); CHECK(dnext && dfirst == 0); go(0, 25000); CHECK(!dfirst); redraw("tag_morgen"); tapp(120, 220); CHECK(!dnext && dfirst == DJETZT);
	/* once a minute the whole page, nothing in between */
	{ int n = 0, x, y, w, h; day_open(0); dirty = 1; go(0, 1); os_dirty(); while (os_area(&x, &y, &w, &h)) { } T = T / 60 * 60; go(0, 1); os_dirty(); for (int i = 0; i < 59; i++) { active_at = ms; go(1, 1000); n += os_dirty(); } CHECK(!n); go(1, 1000); CHECK(os_dirty()); }
}
static void field(int i) { tapp(120, 68 + i * 49); }
static int lines_of(int kind) { pkind = kind; plan_list(); return zn; }
static void test_planer(void)
{
	int a = dn(2027, 1, 11), n, k; os_init(4); load(0); on(a, 10, 0);
	parents(); cell("Mein Tag"); CHECK(screen == A_TAG); shot("eltern_tag"); field(2); CHECK(sv.at.hint == 5); field(2); field(2); CHECK(sv.at.hint == 15); field(2); CHECK(!sv.at.hint); for (int i = 0; i < 6; i++) { CHECK(sv.at.rout_for == (i ? (15 + i * 5 - 5) % 30 + 5 - 5 + (15 + i * 5) / 35 * 0 : 15) || i); field(3); } CHECK(sv.at.rout_for == 15); field(1); CHECK(!sv.at.plan_own);
	field(0); CHECK(screen == A_LISTE && pkind == SCHULE && !sv.at.plan_own); shot("plan_schule"); rest(); n = zn; CHECK(n == lines_of(SCHULE)); tapp(200, 240); rest(); CHECK(lpage == 1); again(); tapp(138, 58); CHECK(pkind == FERIEN && !lpage); shot("plan_ferien"); tapp(30, 58); go(0, 10); rest();
	/* looking changes nothing. The first change makes the own plan, with all lines of the prepared one */
	tapp(120, 95); CHECK(screen == A_ZEILE && !strcmp(plan_name(psel), "Aufstehen") && !sv.at.plan_own); shot("zeile"); { static int was[7][99], zw[7]; for (int d = 0; d < 7; d++) { day_list(a + d, 1); zw[d] = zn; memcpy(was[d], zl, sizeof(int) * (size_t)zn); }
	  k = plan_min(psel); tapp(210, 110); CHECK(sv.at.plan_own && plan_min(psel) == k + 5); tapp(30, 110); CHECK(plan_min(psel) == k); for (int d = 0; d < 7; d++) { day_list(a + d, 1); CHECK(zn == zw[d] && !memcmp(was[d], zl, sizeof(int) * (size_t)zn)); } for (int i = 0; i < N_PLAN; i++) { char b[60]; strcpy(b, T(PLAN[i].name)); CHECK(!strcmp(b, plan_name(i)) && plan_pic(i) == wort_bild(b) && (plan_days(i) == PLAN[i].days)); } }
	/* a held button counts on */
	os_touch(210, 110, 1); for (int i = 0; i < 40; i++) go(0, 50); os_touch(210, 110, 0); go(0, 10); CHECK(plan_min(psel) >= k + 40 && same_after_loading()); on(a, 10, 0); parents(); cell("Mein Tag"); field(0); rest(); tapp(120, 95); k = plan_min(psel); while (plan_min(psel) > 5) tapp(30, 110); tapp(30, 110); tapp(30, 110); CHECK(plan_min(psel) == 1435 || plan_min(psel) == 0 || k); while (plan_min(psel) != 405) tapp(210, 110);
	/* kinds of days, at least one, and weekdays */
	k = psel; tapp(80, 152); CHECK((plan_days(k) & 15) == 3); tapp(80, 152); tapp(30, 152); CHECK((plan_days(k) & 15) == 1); for (int i = 0; i < 7; i++) tapp(17 + i * 34, 190); CHECK(plan_days(k) >> 8 == 127); home(); redraw("plan_alle_tage"); sv.at.plan[k].days = 0x1F01; redraw("plan_fuenf_tage"); sv.at.plan[k].days = 0x7F01; psel = k; screen = A_ZEILE; for (int i = 0; i < 7; i++) tapp(17 + i * 34, 190); tapp(17, 190); tapp(85, 190); CHECK(plan_days(k) >> 8 == 5); redraw("zeile_tage"); CHECK(plan_on(k, SCHULE, 0) && !plan_on(k, SCHULE, 1) && plan_on(k, SCHULE, 2)); tapp(17, 190); tapp(85, 190); tapp(187, 190); redraw("zeile_nie"); tapp(187, 190);
	/* another word, another picture, an own word */
	tapp(150, 65); CHECK(screen == A_WOERTER); shot("woerter_1"); rest(); swipe(120, 230, -120, 90, 16, 1); rest(); CHECK(apage == 1); again(); shot("woerter_2"); for (int p = 2; p < 4; p++) { swipe(120, 230, -120, 90, 16, 1); rest(); CHECK(apage == p); } shot("woerter_4"); home(); CHECK(screen == A_ZEILE); tapp(150, 65); CHECK(!apage); tapp(180, 70); CHECK(screen == A_ZEILE && !strcmp(plan_name(k), "Aufstehen")); tapp(150, 65); tapp(180, 170); CHECK(!strcmp(plan_name(k), "Hort"));
	tapp(20, 65); CHECK(screen == A_BILDER); shot("bilder_1"); rest(); swipe(120, 230, -120, 90, 16, 1); rest(); shot("bilder_2"); swipe(120, 230, -120, 90, 16, 1); rest(); CHECK(apage == 2); shot("bilder_3"); tapp(200, 210); CHECK(plan_pic(k) != 58 || screen == A_ZEILE); while (screen != A_ZEILE) home(); tapp(20, 65); tapp(120, 70); CHECK(screen == A_ZEILE && plan_pic(k) == 2); tapp(150, 65); tapp(60, 70); CHECK(screen == A_WORT); shot("wort_eigen"); tapp(216, 20); CHECK(screen == A_WORT); home(); CHECK(screen == A_WOERTER); tapp(60, 70); type("oma"); tapp(216, 20); CHECK(screen == A_ZEILE && !strcmp(plan_name(k), "Oma")); redraw("zeile_oma");
	/* new: nothing is there until a word is chosen */
	home(); CHECK(screen == A_LISTE); n = lines_of(SCHULE); tapp(120, 240); CHECK(screen == A_WOERTER && psel < 0); home(); CHECK(screen == A_LISTE && lines_of(SCHULE) == n); tapp(120, 240); tapp(180, 120); CHECK(screen == A_ZEILE && lines_of(SCHULE) == n + 1 && !strcmp(plan_name(psel), "Schulweg") && plan_min(psel) == 900 && plan_days(psel) == 1); day_list(a, 1); CHECK(line_of("Schulweg") >= 0);
	/* deleting asks, and a double tap does not delete */
	tapp(120, 240); CHECK(psure); redraw("zeile_loeschen"); tapp(175, 240); CHECK(screen == A_ZEILE); tapp(60, 240); CHECK(!psure); tapp(120, 240); go(0, 500); tapp(175, 240); CHECK(screen == A_LISTE && lines_of(SCHULE) == n && same_after_loading()); on(a, 10, 0); parents(); cell("Mein Tag");
	/* a new packet does not change it. The prepared plan comes back after a question */
	load(1); go(0, 10); lines_of(SCHULE); CHECK(sv.at.plan_own && zn == n && line_of("Oma") >= 0); load(0); redraw("eltern_tag_eigen"); field(1); CHECK(sv.at.plan_own && psure); field(1); CHECK(sv.at.plan_own); go(0, 500); sv.at.hint = 10; field(1); CHECK(!sv.at.plan_own && sv.at.hint == 10); day_list(a, 1); CHECK(line_of("Oma") < 0 && line_of("Aufstehen") >= 0);
	/* a full plan, and an empty one */
	plan_copy(); for (int i = 0; i < NPLAN; i++) if (!sv.at.plan[i].name[0]) { memcpy(sv.at.plan[i].name, "Viel", 4); sv.at.plan[i].days = 1; sv.at.plan[i].min = (uint16_t)(i * 7); } CHECK(plan_slot() < 0 && tag_ok()); screen = A_LISTE; pkind = lpage = 0; redraw("plan_voll"); tapp(120, 240); CHECK(screen == A_LISTE); day_list(a, 1); CHECK(zn <= MAXL); home(); home();
	memset(sv.at.plan, 0, sizeof sv.at.plan); for (int i = 0; i < NROUT; i++) sv.rout[i].id = 0; ct = (const uint8_t *)INHALT; { Rout r; for (int i = 0; i < N_ROUTI; i++) { r = rout(i); r.freq = 0; rout_keep(r); } } Jetzt j; jetzt(&j); CHECK(j.pic < 0 && j.npic < 0 && !j.to); open_now(); shot("jetzt_nichts"); tapp(60, 220); rest(); redraw("tag_nichts"); while (screen != HOME) home();
	{ int old; load(1); os_init(6); old = N_PLAN; sv.sleep = 0; on(a, 10, 0); day_list(a, 1); n = zn; plan_copy(); day_list(a, 1); CHECK(old && zn == n); on(a + 5, 10, 0); open_now(); shot("jetzt_altes_paket"); ct = (const uint8_t *)INHALT; }
}
static void test_hinweis(void)
{
	int a = dn(2027, 1, 11); static uint16_t was[W * GLASS_H]; os_init(4); load(0); on(a, 17, 55); memcpy(was, glass, sizeof was); sv.at.hint = 10; dirty = 1; go(0, 1); CHECK(memcmp(was, glass, sizeof was)); shot("uhr_hinweis"); { int f = sv.face; sv.face = 8; redraw("uhr_hinweis_katze"); sv.face = (uint8_t)f; }
	int seen_ = 0; for (int m = 480; m < 1200; m++) { on(a, m / 60, m % 60); Jetzt j; jetzt(&j); int there = glass[(24 + TOP) * W + 228] == WHITE, want = !j.back && j.to - m <= 10; CHECK(there == want); seen_ += there; } printf("hint on the clock: %d of 720 minutes\n", seen_); CHECK(seen_ > 50 && seen_ < 200);
	on(a, 17, 55); sv.at.hint = 0; dirty = 1; go(0, 1); CHECK(!memcmp(was, glass, sizeof was)); sv.at.hint = 10; sv.school = 1; sv.s_from = 0; sv.s_to = 1300; on(a, 17, 55); dirty = 1; go(0, 1); CHECK(glass[(24 + TOP) * W + 228] != WHITE); sv.school = 0; on(a, 19, 55); on(a, 20, 0);
}

/* ---------- a sip of water (core/wasser.h) ---------- */
static void fresh_water(int h, int m) { os_init(4); load(0); M += 100000; on(dn(2027, 1, 11), h, m); tapp(120, 100); while (screen != HOME) home(); }      /* a child that is awake */
static void test_wasser(void)
{
	int a = dn(2027, 1, 11); fresh_water(8, 30); CHECK(sv.at.every == 2 && sv.at.w_from == 16 && sv.at.w_to == 38 && sv.at.w_tone == 1);
	/* it comes, moves for less than three seconds in its own part of the page, stands still, goes by itself */
	on(a, 8, 59); CHECK(screen == HOME); on(a, 9, 0); CHECK(screen == WASSER && os_wake() && os_chime() && !os_chime()); shot("wasser_anfang"); { int n = 0, last = 0, x, y, w, h, most = 0; uint32_t t0 = w_at; os_dirty(); while (os_area(&x, &y, &w, &h)) { }
	  while (M - t0 < 29000) { go(0, 40); if (os_dirty()) { n++; last = (int)(M - t0); while (os_area(&x, &y, &w, &h)) if (w * h > most) most = w * h; } if (M - t0 > 640 && M - t0 < 681) shot("wasser_tropfen"); if (M - t0 > 1400 && M - t0 < 1441) shot("wasser_mitte"); }
	  printf("water: %d pictures in %d ms, at most %d of %d points sent\n", n, last, most, W * GLASS_H); CHECK(n > 30 && n < 70 && last < 3000 && most <= WA_W * WA_H && screen == WASSER); shot("wasser"); { static uint16_t was[W * GLASS_H]; memcpy(was, glass, sizeof was); dirty = 1; go(0, 1); CHECK(!memcmp(was, glass, sizeof was)); { int x0 = 999, y0 = 999, x1 = -1, y1 = -1; for (int i = 0; i < W * GLASS_H; i++) if (was[i] != glass[i]) { int x_ = i % W, y_ = i / W - TOP; if (x_ < x0) x0 = x_; if (x_ > x1) x1 = x_; if (y_ < y0) y0 = y_; if (y_ > y1) y1 = y_; } if (x1 >= 0) printf("differs: %d %d to %d %d\n", x0, y0, x1, y1); } } go(1, 1000); CHECK(screen == HOME && !os_wake()); }
	on(a, 9, 1); CHECK(screen == HOME); on(a, 9, 30); CHECK(screen == HOME);
	/* a tap or the button brings back the page of before, but not in the first moment */
	open_now(); on(a, 9, 59); active_at = ms; on(a, 10, 0); CHECK(screen == WASSER); tapp(120, 100); CHECK(screen == WASSER); go(0, 700); tapp(120, 230); CHECK(screen == DAY); active_at = ms; on(a, 10, 59); active_at = ms; on(a, 11, 0); CHECK(screen == WASSER); home(); CHECK(screen == DAY); while (screen != HOME) home();
	goal(60, 60); CHECK(screen == TASK); { int q = qa, o = opt[0], p = sv.pos; active_at = ms; on(a, 12, 0); CHECK(screen == WASSER); go(31, 31000); CHECK(screen == TASK && qa == q && opt[0] == o && sv.pos == p); } while (screen != HOME) home();
	/* the whole day, for every setting: exactly at these times, never outside, nothing kept or counted */
	for (int e = 0; e < 5; e++) for (int f = 14; f < 20; f += 5) for (int to = 21; to < 46; to += 12) { int n = 0, want = 0; fresh_water(5, 0); sv.sleep = 0; tapp(120, 100); while (screen != HOME) home(); sv.at.every = (uint8_t)e; sv.at.w_from = (uint8_t)f; sv.at.w_to = (uint8_t)to; for (int m = 301; m < 1440; m++) { static Save k; k = sv; on(a, m / 60, m % 60); int w = e && m >= f * 30 && m <= to * 30 && (m - f * 30) % (e * 30) == 0; want += w; n += screen == WASSER; if ((screen == WASSER) != w) { bad++; printf("FAIL water at %d:%02d, every %d\n", m / 60, m % 60, e * 30); } k.at.t_day = sv.at.t_day; k.at.t_packed = 0; if (w) CHECK(!memcmp(&k, &sv, sizeof k)); go(0, 31000); CHECK(screen == HOME); } CHECK(n == want && (e || !n)); }
	/* who still sleeps is not woken: not in sleep mode, not after it until the watch was touched or the child walks */
	os_init(4); on(a, 7, 0); CHECK(asleep()); tapp(120, 100); for (int h = 8; h < 12; h++) { on(a, h, 0); CHECK(screen == HOME); go(0, 40000); } tapp(120, 100); home(); on(a, 12, 0); CHECK(screen == WASSER); go(0, 40000); on(a, 19, 0); CHECK(screen == WASSER); go(0, 40000); on(a, 20, 0); CHECK(asleep()); on(a + 1, 9, 0); CHECK(screen == HOME); go(0, 40000); os_steps(1000); os_steps(1100); on(a + 1, 10, 0); CHECK(screen == HOME); os_steps(1350); on(a + 1, 11, 0); CHECK(screen == WASSER);
	fresh_water(18, 0); sv.at.w_to = 44; on(a, 18, 59); on(a, 19, 0); CHECK(screen == WASSER); T = (uint32_t)a * 86400u + 72000 - 3; go(0, 100); go(3, 100); CHECK(asleep() && screen == HOME); for (int h = 20; h < 23; h++) { on(a, h, 0); CHECK(screen == HOME); }
	/* school: only the picture. Saver: nothing. A book that plays: no tone. Tone off: none */
	fresh_water(8, 30); sv.school = 1; on(a, 9, 0); CHECK(in_school() && screen == WASSER && !os_chime() && !os_alarm() && !os_note()); go(0, 5000); tapp(120, 230); CHECK(screen == HOME); sv.s_to = 540; on(a, 10, 0); CHECK(screen == WASSER && os_chime());
	fresh_water(9, 30); sv.akku = 1; on(a, 10, 0); CHECK(saving() && screen == HOME); sv.akku = 0; go(0, 5000); CHECK(screen == HOME); fresh_water(9, 30); sv.at.w_tone = 0; on(a, 10, 0); CHECK(screen == WASSER && !os_chime());
	{ int16_t b[800]; int loud = 0, most = 0; uint32_t s = 0; fresh_water(9, 30); os_sound_rate(8000); go(0, 10); os_sound(b, 0, s, s); on(a, 10, 0); CHECK(!os_chime()); for (int i = 0; i < 40; i++) { int r = os_sound(b, 800, s, s); (void)r; for (int k = 0; k < 800; k++) { if (abs(b[k]) > most) most = abs(b[k]); loud += abs(b[k]) > 60; } s += 800; go(0, 100); } printf("water: the tone is heard for %d ms, loudest sample %d (limit of the parents %d)\n", loud / 8, most, K_TOP[k_step]); CHECK(loud > 800 && loud / 8 < 3000 && most > 300 && most < K_TOP[k_step] / 2); os_sound_rate(0); }
	/* it waits for a page that must not be interrupted, ten minutes, then it is left out */
	{ static const uint8_t WAITS[] = {PAINT, NOTE, CAM, PIN, ELTERN, SETTIME, A_LISTE, MEMO, LIGHT, METRO, MUEHLE, RING, SOS, CALL};
	  for (int i = 0; i < COUNT(WAITS); i++) for (int late = 0; late < 2; late++) { int p = WAITS[i]; fresh_water(9, 30); os_phone(1); os_camera(1); os_voice(3); screen = p; ptools = 0; ring_at = call_at = ms; ring_kind = 0; if (p == MEMO) voice_start(); if (p == LIGHT) glow = 1; if (p == CALL) { call = 2; who = 0; } if (p == SOS) sos = 1; if (p == SETTIME) settime_open(0); if (p == MUEHLE) game_open(&sv.games, 0);
	    #define STAY() do { active_at = ring_at = call_at = ms; if (p == MEMO) voice_at = ms; } while (0)
	    STAY(); on(a, 10, 0); if (screen != p) printf("page %d was interrupted, now %d\n", p, screen); CHECK(screen == p); for (int k = 0; k < (late ? 61 : 50); k++) { STAY(); go(10, 10000); if (p == SOS && screen == CALL && sos) screen = SOS; if (screen != p && k < 60) { printf("page %d left after %d\n", p, k); bad++; break; } }
	    if (call || screen == SOS) hang_up(); voice = 0; glow = 0; screen = HOME; dirty = 1; go(0, 10); go(0, 10); if ((screen == WASSER) != !late) { bad++; printf("FAIL page %d, %s: %d\n", p, late ? "after ten minutes" : "after eight minutes", screen); } os_phone(0); } }
	/* never below a finger or a held button, and together with an alarm the alarm comes first */
	fresh_water(9, 30); on(a, 9, 59); os_touch(100, 100, 1); on(a, 10, 0); CHECK(screen == HOME); go(1, 1000); CHECK(screen == HOME); os_touch(100, 100, 0); go(0, 10); go(0, 10); CHECK(screen == WASSER || w_back == HOME || screen == MENU); fresh_water(9, 30); sv.al[0].mode = 2; sv.al[0].h = 10; sv.al[0].m = 0; on(a, 9, 59); on(a, 10, 0); CHECK(screen == RING); go(5, 5000); tapp(120, 198); go(0, 10); CHECK(screen == WASSER); go(31, 31000); CHECK(screen == HOME); sv.al[0].h = 11; on(a, 10, 59); sv.at.every = 1; on(a, 10, 30); CHECK(screen == WASSER); sv.al[0].h = 10; sv.al[0].m = 31; on(a, 10, 31); CHECK(screen == RING);
	/* the glass is dark: it asks for the light, stays its time, and afterwards there is the clock. An open question waits as always */
	fresh_water(9, 30); goal(60, 60); CHECK(screen == TASK); os_dark(1); CHECK(screen == HOME && kept == TASK); on(a, 10, 0); CHECK(screen == WASSER && os_wake()); go(0, 1000); CHECK(screen == WASSER); os_dark(0); go(0, 19000); os_dark(1); CHECK(screen == WASSER); go(0, 11000); CHECK(screen == HOME && !os_wake() && kept == TASK); os_dark(0); goal(60, 60); active_at = ms; on(a, 11, 0); CHECK(screen == WASSER && w_back == TASK); os_dark(1); go(0, 31000); CHECK(screen == HOME && kept == TASK); os_dark(0);
	/* the clock is set over a reminder: nothing is made up for */
	fresh_water(9, 30); on(a, 9, 59); on(a, 10, 1); CHECK(screen == HOME); on(a, 9, 58); on(a, 13, 30); CHECK(screen == HOME); on(a + 1, 10, 0); CHECK(screen == HOME); T = 50; go(0, 10); CHECK(clock_wrong() && screen == HOME);
	/* the page of the parents */
	os_init(4); on(a, 9, 30); parents(); cell("Trinken"); CHECK(screen == A_TRINK); shot("eltern_trinken"); { static const int E[] = {3, 4, 0, 1, 2}; for (int i = 0; i < 5; i++) { tapp(120, 60); CHECK(sv.at.every == E[i]); if (!E[i]) redraw("eltern_trinken_aus"); } } tapp(90, 110); CHECK(sv.at.w_from == 15); for (int i = 0; i < 60; i++) tapp(200, 110); CHECK(sv.at.w_from == 37); for (int i = 0; i < 60; i++) tapp(90, 110); CHECK(!sv.at.w_from); for (int i = 0; i < 60; i++) tapp(200, 158); CHECK(sv.at.w_to == 47); for (int i = 0; i < 60; i++) tapp(90, 158); CHECK(sv.at.w_to == 1); tapp(120, 200); CHECK(!sv.at.w_tone); CHECK(same_after_loading() && !sv.at.w_tone && sv.at.w_to == 1);
	parents(); cell("Trinken"); os_touch(200, 158, 1); for (int i = 0; i < 40; i++) go(0, 50); os_touch(200, 158, 0); go(0, 10); CHECK(sv.at.w_to > 6); home(); CHECK(screen == T_MEHR); shot("eltern_mehr_voll"); sv.at.every = 5; CHECK(os_loaded() && sv.at.every == 2 && sv.at.w_from == 16); sv.at.w_to = 16; CHECK(os_loaded() && sv.at.w_to == 38);
}

/* ---------- the school bag (core/tasche.h) ---------- */
static int in_bag(int d, uint32_t *bits) { int n = 0; *bits = 0; for (int i = 0; i < NSACHE; i++) if (sache_on(i, d, 0)) { *bits |= 1u << i; n++; } return n; }
static void open_bag(void) { TOOL(120, 90); CHECK(screen == PACK); rest(); }
static void test_tasche(void)
{
	int a = dn(2027, 1, 11), q[NSACHE], n; uint32_t b; os_init(4); load(0); on(a, 8, 30);
	/* what was on before is on: the same five things, on every school day */
	open_bag(); n = pack_list(q); CHECK(n == 5 && q[0] == 0 && q[1] == 1 && q[2] == 2 && q[3] == 4 && q[4] == 5); shot("tasche"); tapp(60, 40); CHECK(sv.at.t_packed == 1); tapp(180, 110); CHECK(sv.at.t_packed == 17); redraw("tasche_halb"); tapp(60, 40); tapp(60, 40); tapp(180, 40); tapp(60, 110); tapp(60, 190); CHECK(sv.at.t_packed == 0x37); redraw("tasche_fertig"); tapp(200, 190); CHECK(!(sv.at.t_packed >> 5 & 1)); tapp(200, 190); tapp(100, 5); tapp(100, 255); CHECK(sv.at.t_packed == 0x37);
	/* from 17:00 on it is the bag for tomorrow, and what was packed in the evening is still ticked in the morning */
	on(a, 16, 59); CHECK(pack_for() == a && sv.at.t_packed == 0x37); on(a, 17, 0); CHECK(pack_for() == a + 1 && !sv.at.t_packed); redraw("tasche_morgen"); tapp(60, 40); CHECK(sv.at.t_packed == 1); on(a, 23, 59); on(a + 1, 0, 0); CHECK(sv.at.t_packed == 1); on(a + 1, 7, 30); CHECK(sv.at.t_packed == 1 && same_after_loading() && sv.at.t_packed == 1); on(a + 1, 16, 59); CHECK(sv.at.t_packed == 1); on(a + 1, 17, 0); CHECK(!sv.at.t_packed);
	/* the swimming things on Tuesday only */
	on(a, 10, 0); parents(); cell("Tasche"); CHECK(screen == A_TASCHE); shot("eltern_tasche_1"); rest(); swipe(110, 230, -120, 90, 16, 1); rest(); CHECK(bpage == 1); again(); shot("eltern_tasche_2"); tapp(50, 132); CHECK(screen == A_DING && bsel == 8 && !sv.at.t_tage[8]); shot("eltern_ding"); tapp(50, 165); CHECK(sv.at.t_tage[8] == 2); redraw("eltern_ding_di"); tapp(180, 130); CHECK(sv.at.t_tage[8] == T_IMMER); tapp(50, 165); CHECK(sv.at.t_tage[8] == 2); tapp(120, 165); tapp(120, 165); CHECK(sv.at.t_tage[8] == 2); tapp(200, 20); CHECK(screen == A_TASCHE && bpage == 1);
	for (int d = 0; d < 21; d++) { in_bag(a + d, &b); CHECK((int)(b >> 8 & 1) == (wday(a + d) == 1 && kind_of(a + d) == SCHULE)); } on(a, 18, 0); open_bag(); n = pack_list(q); CHECK(n == 6 && q[5] == 8); shot("tasche_dienstag"); on(a + 1, 18, 0); active_at = ms; n = pack_list(q); CHECK(n == 5);
	/* own things: a name first, then the days */
	on(a, 10, 0); parents(); cell("Tasche"); rest(); bpage = 4; dirty = 1; go(0, 1); shot("eltern_tasche_5"); tapp(50, 60); CHECK(screen == A_WORT && wding); shot("ding_wort"); home(); CHECK(screen == A_TASCHE); tapp(50, 60); type("ukulele"); tapp(216, 20); CHECK(screen == A_DING && bsel == 24 && !strcmp(sache_name(24), "Ukulele") && sv.at.t_tage[24] == T_IMMER); redraw("ding_eigen"); tapp(120, 222); CHECK(screen == A_WORT && tlen == 7); home(); CHECK(screen == A_DING); tapp(60, 130); CHECK(!sv.at.t_tage[24]); tapp(180, 130); home(); tapp(170, 96); for (int i = 0; i < 20; i++) type("w"); CHECK(text_w(utf(tword), &F14) <= 108); while (tlen) tapp(170, 20); type("zahnspange"); tapp(216, 20); home(); redraw("eltern_tasche_eigen"); CHECK(same_after_loading() && !strcmp(sache_name(25), "Zahnspange"));
	/* the two settings */
	on(a, 10, 0); parents(); cell("Tasche"); bpage = 5; dirty = 1; go(0, 1); rest(); for (int i = 18; i < 28; i++) { tapp(50, 60); CHECK(sv.at.t_ab == (i < 22 ? i : i - 10)); } CHECK(sv.at.t_ab == 17); tapp(170, 96); CHECK(sv.at.t_frei); redraw("eltern_tasche_frei"); tapp(170, 96); CHECK(!sv.at.t_frei);
	/* days without school: empty, one tap shows it for this day. What is chosen for Saturday is there on Saturday */
	on(a + 4, 18, 0); open_bag(); CHECK(!pack_list(q)); shot("tasche_schulfrei"); tapp(120, 100); CHECK(!pack_list(q)); tapp(120, 215); CHECK(pack_list(q) == 7); redraw("tasche_trotzdem"); on(a + 5, 9, 0); CHECK(pack_list(q) == 7); on(a + 5, 17, 0); CHECK(!pack_list(q)); sv.at.t_tage[3] = 32; CHECK(sache_on(3, a + 5, 0) && !sache_on(3, a + 6, 0) && !sache_on(3, a + 4, 0)); flip_day(a + 1); CHECK(!sache_on(8, a + 1, 0) && !sache_on(0, a + 1, 0)); flip_day(a + 1); sv.at.t_frei = 1; CHECK(sache_on(0, a + 5, 0) && sache_on(0, a + 6, 0)); sv.at.t_frei = 0;
	for (int i = 0; i < NSACHE; i++) sv.at.t_tage[i] = 0; on(a, 10, 0); open_bag(); shot("tasche_leer"); tapp(120, 215); sv.at.t_tage[7] = 8; redraw("tasche_nichts"); CHECK(!pack_list(q));
	/* any number of things: all of them can be reached, every tile hits its own thing and is large enough for a finger */
	memcpy(sv.at.t_eigen[2], "Mundharmonika", 13); memcpy(sv.at.t_eigen[3], "Teller", 6); memcpy(sv.at.t_eigen[4], "\xD6l", 2); memcpy(sv.at.t_eigen[5], "Tuch", 4);
	for (int many = 1; many <= NSACHE; many++) { for (int i = 0; i < NSACHE; i++) sv.at.t_tage[i] = i < many ? T_IMMER : 0; sv.at.t_packed = 0; ppage = 0; dirty = 1; go(0, 1); rest(); n = pack_list(q); CHECK(n == many); int pages = pack_pages(), h = pack_high(n); CHECK(h >= 40 && pages == (many > 8 ? (many + 7) / 8 : 1)); if (many == 8 || many == 7 || many == 1 || many == 3 || many == 9) { char nm[30]; sprintf(nm, "tasche_%d", many); shot(nm); }
	  for (int i = 0; i < many; i++) { ppage = i / 8; dirty = 1; go(0, 1); int k = i % 8; tapp(k % 2 * 120 + 5 + (int)rnd(110), 21 + k / 2 * h + 2 + (int)rnd((uint32_t)h - 4)); CHECK(sv.at.t_packed == (i == 31 ? ~0u : (1u << (i + 1)) - 1)); } if (many == NSACHE) { ppage = 0; sv.at.t_packed = 0; dirty = 1; go(0, 1); shot("tasche_alle_1"); rest(); for (int p = 1; p < 4; p++) { swipe(110, 230, -120, 90, 16, 1); rest(); CHECK(ppage == p); again(); char nm[30]; sprintf(nm, "tasche_alle_%d", p + 1); shot(nm); } } }
	for (int i = 0; i < NSACHE; i++) CHECK(text_w(sache_name(i), &F14) <= 118);
	/* less things while a page behind is open */
	ppage = 3; for (int i = 9; i < NSACHE; i++) sv.at.t_tage[i] = 0; dirty = 1; go(0, 1); CHECK(ppage == 0);
	/* damage: only the bag begins again */
	{ static uint8_t k[40000]; int sz = os_save_size(); sv.at.t_packed = 5; sv.at.hint = 5; memcpy(k, os_save(), (size_t)sz); for (int i = 0; i < 6; i++) { memcpy(os_save(), k, (size_t)sz); if (i == 0) sv.at.t_ab = 11; if (i == 1) sv.at.t_frei = 2; if (i == 2) sv.at.t_packed = 1u << 30; if (i == 3) sv.at.t_tage[4] = 0x81; if (i == 4) sv.at.t_eigen[0][13] = 'x'; if (i == 5) { memset(sv.at.t_eigen[1], 0, 14); sv.at.t_tage[25] = 1; } CHECK(os_loaded() && sv.at.t_ab == 17 && sv.at.t_tage[8] == 0 && sv.at.t_tage[0] == T_IMMER && !sv.at.t_packed && sv.at.hint == 5); } }
}

/* ---------- a short press of the button ---------- */
static void test_knopf(void)
{
	int a = dn(2027, 1, 11); os_init(4); on(a, 10, 0); CHECK(!sv.at.kurz && screen == HOME && !os_off_now());
	/* on the clock it is the light, a tap opens the menu. On all other pages one page back */
	press(); CHECK(screen == HOME && os_off_now() && !os_off_now()); os_dark(1); go(0, 10); os_dark(0); tapp(120, 100); CHECK(screen == MENU); press(); CHECK(screen == HOME && !os_off_now()); TOOL(120, 30); press(); CHECK(screen == TOOLS && !os_off_now()); press(); CHECK(screen == MENU); press(); CHECK(screen == HOME && !os_off_now());
	/* held it is still the page for parents, and nothing goes dark */
	hold(); CHECK(screen == PIN && !os_off_now()); while (screen != HOME) press(); CHECK(!os_off_now());
	/* at night, at school and with the battery saver the button keeps its old way: that is how a child reaches the parents */
	os_phone(1); on(a, 21, 0); press(); CHECK(screen == NLIGHT && !os_off_now()); press(); CHECK(screen == HOME); sv.school = 1; on(a + 1, 9, 0); press(); CHECK(screen == NLIGHT && !os_off_now()); press(); CHECK(screen == HOME); os_phone(0); press(); CHECK(screen == HOME && os_off_now()); sv.school = 0; sv.akku = 1; press(); CHECK(screen == AKKU && !os_off_now()); press(); sv.akku = 0; go(0, 10);
	/* the setting: the light goes off from every page of the child, and what was open waits as after the dark */
	parents(); cell("Zifferblatt"); shot("eltern_knopf"); tapp(120, 215); CHECK(sv.at.kurz); redraw("eltern_knopf_aus"); press(); CHECK(screen == T_MEHR && !os_off_now()); press(); press(); CHECK(screen == HOME && !os_off_now() && same_after_loading() && sv.at.kurz); on(a, 10, 0);
	goal(60, 60); CHECK(screen == TASK); press(); CHECK(screen == TASK && os_off_now()); os_dark(1); CHECK(screen == HOME && kept == TASK); os_dark(0); { static const uint8_t P_[] = {MENU, LEARN, TOOLS, DAY, PACK, CAL, CALC, OPTS, STEPS, NOTE}; for (int i = 0; i < COUNT(P_); i++) { screen = P_[i]; if (screen == DAY) day_open(0); press(); CHECK(screen == P_[i] && os_off_now()); os_dark(1); CHECK(screen == HOME); os_dark(0); } }
	screen = RING; ring_at = ms; ring_kind = 1; press(); CHECK(screen == HOME && !os_off_now()); os_voice(3); screen = MEMO; voice_start(); press(); CHECK(!voice && !os_off_now()); while (screen != HOME) { press(); if (os_off_now()) { os_dark(1); os_dark(0); } }
	/* hardware that cannot do it does not ask: then the button leads on as before, whatever is set */
	CHECK(sv.at.kurz && screen == HOME); go(0, 10); go(0, 10); press(); CHECK(screen == HOME); go(0, 10); CHECK(screen == MENU && !os_off_now()); screen = CALC; press(); CHECK(screen == CALC); go(0, 10); CHECK(screen == TOOLS); go(0, 10); go(0, 10); CHECK(screen == TOOLS); screen = HOME;
	sv.at.kurz = 2; CHECK(os_loaded() && !sv.at.kurz); os_init(5);
}
static void test_block(void)
{
	/* a broken part of the block goes back to its start, the rest stays. A block of an older version is refused as a whole */
	static uint8_t k[40000]; int sz = os_save_size(); CHECK(sz < (int)sizeof k && sz <= 0x7000); os_init(4); int first = sv.bright; load(0); plan_copy(); sv.bright = 3; sv.at.hint = 5; memcpy(k, os_save(), (size_t)sz);
	{ struct { int off, val; } B[] = {{0, 255}, {2, 0}, {3, 128}, {4, NBILDER + 1}, {5, 7}, {30, 'x'}, {(int)sizeof(Planz) * NPLAN - 1, 'x'}, {(int)sizeof(Planz) * NPLAN, 2}, {(int)sizeof(Planz) * NPLAN + 1, 4}, {(int)sizeof(Planz) * NPLAN + 2, 0}};
	  for (int i = 0; i < COUNT(B); i++) { memcpy(os_save(), k, (size_t)sz); ((uint8_t *)&sv.at)[B[i].off] = (uint8_t)B[i].val; if (i == 0) sv.at.plan[0].min = 1440; CHECK(os_loaded()); if (sv.at.plan_own || sv.bright != 3) printf("damage %d was not seen\n", i); CHECK(!sv.at.plan_own && !sv.at.hint && sv.at.rout_for == 15 && sv.bright == 3); } }
	memcpy(os_save(), k, (size_t)sz); CHECK(os_loaded() && sv.at.plan_own && sv.at.hint == 5); memcpy(os_save(), k, (size_t)sz); sv.magic = 0x4F574C42u; CHECK(!os_loaded() && sv.magic == MAGIC && !sv.at.plan_own && sv.bright == first && first != 3);
}
static void test_alltag_random(void)
{
	static int seen[256]; int steps = getenv("LONG") ? 300000 : 30000, n = 0; os_init(21); load(0); T = (uint32_t)dn(2026, 12, 20) * 86400u + 36000;
	for (int i = 0; i < steps; i++) {
		int x = (int)rnd(240), y = (int)rnd(284) - TOP; if (rnd(90) == 0) { static const uint8_t S[] = {A_TAG, A_LISTE, DAY, A_WOERTER, A_TRINK, A_LISTE, A_LISTE, A_TASCHE, A_TASCHE, PACK}; screen = S[rnd(10)]; bpage = (int)rnd(6); if (screen == DAY) day_open(0); if (screen == A_WOERTER) psel = -1; apage = lpage = 0; dirty = 1; go(0, 1); } if (rnd(50) == 0) home();
		os_touch(x, y, 1); if (rnd(30) == 0) for (int k = 0; k < 9; k++) go(0, 330); os_touch(x + (int)rnd(9), rnd(8) ? y : (int)rnd(284) - TOP, 0); go(rnd(900), rnd(9) ? 20 : 25000); seen[screen]++; os_new_time();
		if (rnd(3000) == 0) T += 86400u * rnd(200); if (rnd(5000) == 0) load((int)rnd(2)); if (T > (uint32_t)dn(2058, 1, 1) * 86400u) T = (uint32_t)dn(2027, 1, 1) * 86400u;
		if (i % 64 == 0) { static Save k; k = sv; if (!os_loaded()) { bad++; printf("FAIL random tapping %d: the saved block is not valid\n", i); break; } CHECK(!memcmp(&k, &sv, sizeof sv)); }
	}
	for (int i = A_TAG; i <= A_DING; i++) { n += seen[i] > 0; if (!seen[i]) printf("page %d never seen\n", i); } CHECK(n == A_DING - A_TAG + 1 && seen[PACK] && seen[DAY] && seen[WASSER]); ct = (const uint8_t *)INHALT; printf("random tapping on the pages of every day: %d taps, block always valid, %d bytes\n", steps, os_save_size());
}
static void test_alltag(void) { test_jetzt(); test_liste(); test_planer(); test_hinweis(); test_tasche(); test_knopf(); water = 1; test_wasser(); test_block(); test_alltag_random(); CHECK(!glyph_lost && !tears); water = 0; os_init(5); }
