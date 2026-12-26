/* pages that stick to the finger, tools that can be switched off. Part of test.c */
#ifdef NTERM
static int day_lines(void) { day_list(today(), 1); return zn; }
#else
static int day_lines(void) { int q[24]; return plan_today(q); }
#endif
static uint16_t ring_[320][W]; static int roll_, strip_at, moved_rows, frames_moved, tears;     /* what the screen chip keeps, the same way as in linux/hw/main.c */
static void ring_rows(int y, int h, int x, int w, int strip) { for (; h--; y++) memcpy(ring_[((roll_ + y) % 320 + 320) % 320] + x, (strip ? os_line(y + strip_at) : os_fb() + y * W) + x, (size_t)w * 2); }
static void host(void)                                   /* one round of the main loop, without the tick */
{
	int row, x, y, w, h;
	if (os_shift(&row)) { frames_moved++; while (row != strip_at) { int d = row - strip_at; d = d > 36 ? 36 : d < -36 ? -36 : d; if (d > 0) ring_rows(GLASS_H, d, 0, W, 1); else ring_rows(d, -d, 0, W, 1); strip_at += d; roll_ = (roll_ + d + 320) % 320; moved_rows += abs(d); }
		for (y = 0; y < GLASS_H; y++) if (memcmp(ring_[(roll_ + y) % 320], os_line(row + y), W * 2)) { if (!tears++) printf("torn at row %d: screen %d, gl %d, pos %d, base %d, sheets %d %d %d\n", y, screen, gl, gl_pos, gl_base, gl_have[0], gl_have[1], gl_have[2]); break; }
		return; }
	strip_at = 0; if (os_dirty()) while (os_area(&x, &y, &w, &h)) ring_rows(y + TOP, h, x, w, 0);
}
static int on_glass(void) { for (int y = 0; y < GLASS_H; y++) if (memcmp(ring_[(roll_ + y) % 320], os_fb() + y * W, W * 2)) return 0; return 1; }     /* the glass shows this page, and all of it */
static void step(uint32_t dm) { go(0, dm); host(); }
static void rest(void) { for (int i = 0; i < 40; i++) step(16); CHECK(!gl && !gl_pos && on_glass()); }
static void again(void) { rest(); static uint16_t was[W * GLASS_H]; memcpy(was, glass, sizeof was); dirty = 1; step(1); CHECK(!memcmp(was, glass, sizeof was)); rest(); }     /* drawing it again changes nothing */
static void ppm(const char *n) { char f[99]; sprintf(f, "build/%02d_%s.ppm", shotn++, n); FILE *o = fopen(f, "wb"); fprintf(o, "P6 240 %d 255\n", GLASS_H); for (int y = 0; y < GLASS_H; y++) for (int x = 0; x < W; x++) { int c = ring_[(roll_ + y) % 320][x], r = c >> 11, g = c >> 5 & 63, b = c & 31; fputc(r << 3 | r >> 2, o); fputc(g << 2 | g >> 4, o); fputc(b << 3 | b >> 2, o); } fclose(o); }
/* a finger that goes from y0 by way pixels in dur ms, with the same speed all the time. A place every 8 ms, a picture every pic ms */
static void swipe(int x, int y0, int way, int dur, int pic, int lift)
{
	uint32_t t0 = M; int next = pic;
	os_touch_at(x, y0, 1, M);
	for (int t = 1; t <= dur; t++) { M = t0 + (uint32_t)t; if (t % 8 == 0 || t == dur) os_touch_at(x, y0 + way * t / dur, 1, M); if (t == next) { next += pic; os_tick(T, M); host(); } }
	if (lift) os_touch_at(x, y0 + way, 0, M);
}
static void open_tools(void) { while (screen != HOME) home(); home(); tapp(180, 180); CHECK(screen == TOOLS && tpage == 0); rest(); }
static void test_seiten(void)
{
	int k, i, j; at(10, 10, 0); os_phone(0); while (screen != HOME) home(); step(1); rest(); sv.wipes = 0; tool_save(TOOLS_AT_FIRST);
	CHECK(SWING[0] == 100 && SWING[COUNT(SWING) - 1] == 0 && SWING_MS == 300); for (k = i = 0; i + 1 < COUNT(SWING); i++) k += (SWING[i] > 0 && SWING[i + 1] <= 0) || (SWING[i] < 0 && SWING[i + 1] >= 0); CHECK(k == 3);
	open_tools(); shot("werkzeug_1"); CHECK(tool_pages() == 2 && KACHEL[tool_at(8)].to == OPTS);
	{ /* one to one with the finger, behind the first six pixels */
	  os_touch_at(120, 200, 1, M); step(8); CHECK(!gl_pos); os_touch_at(120, 195, 1, M); step(8); CHECK(!gl_pos && gl == 1); os_touch_at(120, 193, 1, M); CHECK(gl_pos == 1);
	  for (i = 192; i > 0; i -= 7) { os_touch_at(123, i, 1, M); step(8); CHECK(gl_pos == 194 - i); } CHECK(gl_have[2] == 1 && gl_have[0] == -1); for (; i < 194; i += 11) { os_touch_at(123, i, 1, M); step(8); CHECK(gl_pos == 194 - i); }
	  for (; i > 150; i--) { os_touch_at(120, i, 1, M); step(16); } step(100); os_touch_at(120, 150, 0, M); CHECK(gl == 3 && gl_to == 0); rest(); CHECK(screen == TOOLS && tpage == 0 && !sv.wipes); }      /* not far enough and slow: back */
	{ /* after letting go: always onwards, never beyond, at rest after a quarter of a second */
	  static const int way[] = {-17, -30, -60, -100, -150, -200, -230}, dur[] = {40, 60, 90, 150, 300, 700}; int slowest = 0, turned = 0;
	  for (i = 0; i < 7; i++) for (j = 0; j < 6; j++) { int v = -way[i] * 1000 / dur[j], last, t = 0, to; tpage = 0; dirty = 1; step(1); rest(); swipe(120, 235, way[i], dur[j], 8, 1); if (v < FLICK && -way[i] <= 30) { step(1); CHECK(screen == OPTS || screen == CALC); open_tools(); continue; }     /* a tap that slipped */
	    CHECK(screen == TOOLS && gl == 3); to = gl_to; CHECK(to == (v >= FLICK || -way[i] - DEAD > GLASS_H * 2 / 5)); last = gl_pos; { int g0 = gl_pos; step(4); if (to && v > 260 && v < 2500) { int want = v * 4 / 1000, got = gl_pos - g0; CHECK(abs(got - want) <= 3); } last = gl_pos; t = 4; }
	    while (gl) { step(4); t += 4; if (gl) { if (to ? gl_pos < last : gl_pos > last) printf("way %d dur %d v %d: %d after %d at %d ms\n", way[i], dur[j], v, gl_pos, last, t); CHECK(to ? gl_pos >= last && gl_pos <= GLASS_H : gl_pos <= last && gl_pos >= 0); last = gl_pos; } } if (t > slowest) slowest = t; CHECK(tpage == to); turned += to; rest(); CHECK(on_glass()); }
	  printf("let go: at rest after at most %d ms, %d pages turned\n", slowest, turned); CHECK(slowest <= 252 && !tears); }
	sv.wipes = 0; tpage = 0; dirty = 1; step(1); rest(); swipe(120, 230, -90, 90, 16, 1); rest(); CHECK(tpage == 1 && sv.wipes == 1); shot("werkzeug_2"); again();
	for (i = 0; i < 3; i++) { swipe(120, i & 1 ? 230 : 10, i & 1 ? -90 : 90, 90, 16, 1); rest(); } CHECK(tpage == 0 && sv.wipes == 4); shot("werkzeug_ohne_pfeil"); swipe(120, 230, -90, 90, 16, 1); rest(); CHECK(tpage == 1 && sv.wipes == 4);
	{ /* the first and the last page give way, at most 40, and swing back to exactly the same place */
	  int far_ = 0; for (int p = 0; p < 2; p++) { int d = p ? -1 : 1; tpage = p; dirty = 1; step(1); rest(); swipe(120, p ? 250 : -10, d * 240, 400, 16, 0); k = -gl_pos * d; CHECK(k > 25 && k <= 40); far_ = k; for (i = 0; i < k; i++) CHECK(!os_line(gl_pos + (p ? GLASS_H - 1 - i : i))[77]); CHECK(os_line(gl_pos + (p ? GLASS_H - 1 - k : k))[40]);
	    if (!p) { host(); ppm("rand_oben"); } os_touch_at(120, p ? 10 : 230, 0, M); { int least = 99, t = 0; while (gl) { step(5); t += 5; if (-gl_pos * d < least) least = -gl_pos * d; } CHECK(least <= -2 && least >= -8 && t <= 310 && t >= 290); } CHECK(tpage == p && !gl_pos && on_glass()); rest(); }
	  printf("rubber: %d pixels when the finger goes 240\n", far_); }
	{ /* caught at any moment: it stands still under the finger, then goes on with it */
	  for (k = 0; k < 215; k += 7) { int p; tpage = 0; dirty = 1; step(1); rest(); swipe(120, 230, -90, 90, 8, 1); if (k) step((uint32_t)k); p = gl_base + gl_pos; os_touch_at(60, 100, 1, M); step(8); step(8); CHECK(gl_base + gl_pos == p); os_touch_at(60, 90, 1, M); step(8); if (gl_base + gl_pos != p + 4) printf("caught after %d: %d %d, gl %d\n", k, p, gl_base + gl_pos, gl); CHECK(gl_base + gl_pos == p + 4); for (i = 90; i > 40; i--) { os_touch_at(60, i, 1, M); step(8); } CHECK(abs(gl_base + gl_pos - p) <= 54); step(80); os_touch_at(60, 40, 0, M); CHECK(gl >= 3); rest(); again(); }
	  tpage = 0; dirty = 1; step(1); rest(); swipe(120, 230, -90, 90, 8, 1); step(60); os_touch_at(120, 100, 1, M); step(8); os_touch_at(120, 100, 0, M); rest(); CHECK(screen == TOOLS && tpage == 1); }      /* a finger that bounces does not turn it back */
	{ /* the way does not depend on the number of pictures */
	  static int way[5][20]; static const int pic[] = {4, 8, 16, 40, 57}; for (k = 0; k < 5; k++) { uint32_t t0; tpage = 0; dirty = 1; step(1); rest(); M = (M / 1000 + 1) * 1000; os_tick(T, M); t0 = M; swipe(120, 230, -70, 100, pic[k], 1);
	      for (i = 0; i < 20; i++) { uint32_t t = t0 + 112 + (uint32_t)i * 12; while (M + (uint32_t)pic[k] < t) step((uint32_t)pic[k]); M = t; os_tick(T, M); host(); way[k][i] = gl ? gl_pos : (tpage) * GLASS_H; } rest(); }
	  for (k = 1; k < 5; k++) for (i = 0; i < 20; i++) CHECK(way[k][i] == way[0][i]); printf("way after letting go, every 12 ms:"); for (i = 0; i < 20; i++) printf(" %d", way[0][i]); printf("\n"); }
	{ /* a tap that slips a little is still a tap, on a page that is turned as well as on one that stands alone */
	  for (i = 0; i < 9; i++) for (int dy = -14; dy <= 14; dy += 2) for (int dx = -12; dx <= 12; dx += 12) { open_tools(); int x = i % 3 * 80 + 40, y = i / 3 * 80 + 40; os_touch_at(x, y, 1, M); step(30); os_touch_at(x + dx / 2, y + dy / 2, 1, M); step(30); os_touch_at(x + dx, y + dy, 1, M); step(30); os_touch_at(x + dx, y + dy, 0, M); step(1); CHECK(screen == KACHEL[tool_at(i)].to && !gl && !gl_pos); }
	  while (screen != HOME) home(); rest(); for (int dy = -29; dy < 30; dy++) { while (screen != HOME) home(); rest(); swipe(120, 100, dy, 60, 16, 1); step(1); CHECK(screen == MENU); rest(); }
	  /* and directly after letting go, while it still swings, it counts at once, where the child has seen it */
	  for (k = 0; k < 330; k += 6) { while (screen != HOME) home(); rest(); swipe(120, 20, 200, 200, 16, 1); CHECK(screen == HOME && gl == 4); if (k) step((uint32_t)k); os_touch_at(120, 100, 1, M); step(8); os_touch_at(120, 100, 0, M); step(1); CHECK(screen == MENU && !gl && on_glass()); rest(); }
	  while (screen != MENU) home(); rest(); swipe(200, 20, 200, 200, 16, 1); step(1); CHECK(gl_pos < -25); os_touch_at(200, 130, 1, M); step(8); os_touch_at(200, 130, 0, M); step(1); CHECK(screen == DAY); }      /* row 130 of the glass shows row 100 of the page: Mein Tag, not Werkzeug */
	{ /* every page in both directions: it gives way and comes back to the same picture, or it stays still on purpose */
	  static const uint8_t ALL[] = {HOME, MENU, LEARN, TOOLS, TASK, DAY, CAM, GALLERY, ALARMS, ALARMSET, RING, CALC, CAL, LIGHT, OPTS, PIN, SETUP, SETTIME, TIMER, STOPW, STEPS, PACK, NOTE, MEMO, WAIT, DONE, PEOPLE, CALL, SOS, FACE, PAINT, DICE, WERK}, STILL[] = {CALC, RING, CALL, SOS, PAINT, DICE, NOTE};
	  int gave = 0, stood = 0; os_phone(1); os_camera(0);
	  for (i = 0; i < COUNT(ALL); i++) for (int d = -1; d < 2; d += 2) { int still = 0, ask; for (k = 0; k < COUNT(STILL); k++) still |= STILL[k] == ALL[i]; while (screen != HOME) { if (call || screen == SOS) hang_up(); home(); } sv.shot[0].used = 1; sv.level[0] = 0; screen = ALL[i]; if (screen == TASK) { app = CLOCK; new_task(); } if (screen == CAL) { cy = yy; cm = mo; cd = dd; } if (screen == CALL) { who = 0; call = 2; } call_at = ring_at = ms; sv.rest_until = now + 600; pinmode = 0; ptools = 0; tpage = wpage = 0; dfirst = 0; fview = 0;
	    dirty = 1; go(0, 1); host(); gl = gl_pos = 0; step(1); if (screen != ALL[i]) printf("page %d became %d\n", ALL[i], screen); CHECK(screen == ALL[i]); static uint16_t was[W * GLASS_H]; memcpy(was, glass, sizeof was); ask = ndraw; (void)ask; swipe(230, screen == NOTE ? (d > 0 ? 190 : 230) : d > 0 ? 10 : 230, screen == NOTE ? d * 40 : d * 200, 250, 16, 0);
	    if (still) { if (gl) printf("page %d is not still\n", ALL[i]); CHECK(!gl_pos && !gl); stood++; } else { k = gl_pos; CHECK(k * d < (seite() ? 0 : -10)); if (d > 0 || !seite()) { CHECK(k >= -40 && k <= 40); CHECK(!os_line(d > 0 ? k : k + GLASS_H - 1)[120]); } gave++; }
	    os_touch_at(230, screen == NOTE ? (d > 0 ? 230 : 190) : d > 0 ? 210 : 30, 0, M); if (still) { if (screen == DICE) has_throw = 0; continue; } for (k = 0; k < 40 && gl; k++) step(10); CHECK(!gl && !gl_pos && on_glass() && screen == ALL[i]); if (!seite() && screen != TIMER) CHECK(!memcmp(was, glass, sizeof was)); }
	  if (call) hang_up(); while (screen != HOME) { if (screen == SOS || call) hang_up(); home(); } os_phone(0); sv.rest_until = 0; printf("%d times a page gave way, %d times it stood still\n", gave, stood); rest();
	  at(10, 21, 0); step(1); CHECK(asleep()); swipe(120, 20, 200, 200, 16, 0); CHECK(!gl && !gl_pos); os_touch_at(120, 220, 0, M); at(11, 10, 0); step(1); rest();
	  sv.note[0][0] = 0; TOOL(200, 90); CHECK(screen == NOTE); rest(); swipe(100, 20, 120, 200, 16, 1); CHECK(!gl && !gl_pos); rest(); for (k = 0; k < NW * NH / 4; k++) sv.note[note_page][k] = 0; }
	{ /* sideways nothing moves, and it is no tap */
	  open_tools(); for (i = 0; i <= 160; i += 8) { os_touch_at(40 + i, 100 + i / 20, 1, M); step(8); CHECK(!gl_pos); } os_touch_at(200, 108, 0, M); step(1); CHECK(screen == TOOLS); rest(); }
	{ /* an alarm in the middle of it comes at once */
	  sv.al[0].mode = 2; sv.al[0].h = 11; sv.al[0].m = 0; at(11, 10, 59); open_tools(); swipe(120, 230, -90, 90, 16, 0); CHECK(gl == 2); T = (T / 60 + 1) * 60; step(8); CHECK(screen == RING && !gl && on_glass()); os_touch_at(120, 140, 0, M); step(8); CHECK(screen == RING); tapp(120, 198); step(1); CHECK(screen == HOME); sv.al[0].mode = 0;
	  open_tools(); swipe(120, 230, -90, 90, 16, 1); step(20); home(); step(1); CHECK(screen == MENU && !gl && on_glass()); rest();
	  open_tools(); swipe(120, 230, -90, 90, 16, 1); T = (T / 60 + 1) * 60; step(40); CHECK(gl == 3); rest(); CHECK(tpage == 1); again(); os_touch_at(120, 100, 1, M); os_touch(-1000, -1000, 0); step(1); CHECK(screen == TOOLS); rest(); }
	{ /* the glass goes dark while the finger pushes, as to_clock() does it: the finger is forgotten, the next one is a new one */
	  open_tools(); swipe(120, 230, -90, 90, 16, 0); CHECK(gl == 2); screen = HOME; tdown = 0; dirty = 1; step(10); CHECK(!gl && !gl_pos && on_glass()); os_touch_at(120, 100, 0, M); step(10); CHECK(screen == HOME); rest(); os_touch_at(120, 100, 1, M); step(8); CHECK(gl == 1 && !gl_pos && gl_n == 1); os_touch_at(120, 100, 0, M); step(1); CHECK(screen == MENU); rest(); }
	{ /* every choice of the parents: in order, no gap, nothing that is off, Optionen always the ninth */
	  for (int m = 0; m < 4096; m++) { int n = 0, seen_ = 0, before = -1, o = m >> 11 & 1, pages; tool_save((uint32_t)m); pages = tool_pages(); for (k = 0; k < 40; k++) { int t = tool_at(k); if (t < 0) { CHECK(k >= n || k == 8); continue; } if (k < 8) CHECK(n == k); CHECK(k / 9 < pages && m >> KACHEL[t].nr & 1 && !(seen_ >> t & 1)); seen_ |= 1 << t; n++; if (KACHEL[t].to == OPTS) { CHECK(k == 8); continue; } CHECK(t > before); before = t; }
	    CHECK(n == __builtin_popcount((unsigned)m) && pages == (m ? ((n - o > 8 || !o ? n : 9) + 8) / 9 : 0)); if (bad > 20) break;
	    if (m % 97 == 0 || m == 2048) { while (screen != HOME) home(); home(); tapp(180, 180); CHECK(m ? screen == TOOLS : screen == MENU); if (!m) { shot("menu_ohne_werkzeug"); continue; } for (int p = 0; p < pages; p++) for (i = 0; i < 9; i++) { screen = TOOLS; tpage = p; dirty = 1; go(0, 1); int t = tool_at(p * 9 + i); tapp(i % 3 * 80 + 5 + (int)rnd(70), i / 3 * 92 + 2 + (int)rnd(68)); CHECK(screen == (t < 0 ? TOOLS : KACHEL[t].to)); } } }
	  tool_save(0xFFF & ~0x452u); open_tools(); rest(); shot("werkzeug_einseitig"); CHECK(tool_pages() == 1 && !gl_edge(1)); }
	{ /* kept with a check of its own */
	  static uint8_t keep[40000]; int n = os_save_size(); CHECK(n < (int)sizeof keep); tool_save(0x123); sv.bright = 3; memcpy(keep, os_save(), (size_t)n); os_init(5); CHECK(sv.tools == TOOLS_AT_FIRST); memcpy(os_save(), keep, (size_t)n); CHECK(os_loaded() && sv.tools == 0x123); sv.tools ^= 16; CHECK(os_loaded() && sv.tools == TOOLS_AT_FIRST && sv.bright == 3); sv.bright = 2; }
	{ /* the page of the parents */
	  at(12, 10, 0); go(0, 200000); while (screen != HOME) home(); home(); screen = WERK; wpage = 0; dirty = 1; go(0, 1); rest(); swipe(120, 230, -100, 90, 16, 1); rest(); CHECK(wpage == 1); shot("eltern_werkzeuge2"); again(); tapp(60, 70); CHECK(sv.tools == (TOOLS_AT_FIRST & ~(1u << KACHEL[8].nr))); shot("eltern_optionen_aus"); step(1); swipe(120, 20, 100, 90, 16, 1); rest(); CHECK(wpage == 0); tapp(180, 210); CHECK(!(sv.tools >> KACHEL[7].nr & 1)); tapp(200, 20); CHECK(screen == up_from(WERK)); tool_save(TOOLS_AT_FIRST); }
	{ /* the way back is the way there, wherever the day was opened */
	  for (int day = 0; day < 7; day++) { at(13 + day, 9, 0); int n = day_lines(); screen = DAY; for (int from = 0; from <= n - 5; from++) { int p = from, seen_[99] = {0}; dgrid = 0; while (seite_neben(p, -1) >= 0) { int b = seite_neben(p, -1); CHECK(b < p && b >= p - 5 && seite_neben(b, 1) == p); p = b; } CHECK(p == 0); for (; p >= 0; p = seite_neben(p, 1)) { for (k = 0; k < 5; k++) seen_[p + k] = 1; int b = seite_neben(p, 1); CHECK(b < 0 ? p == n - 5 : seite_neben(b, -1) == p); } for (k = 0; k < n; k++) CHECK(seen_[k]); } } screen = HOME; }
	{ /* a finger that rests holds a button: the page does not give way any more, so what the button changes can be seen */
	  at(13, 14, 0); while (screen != HOME) home(); rest(); os_touch_at(120, 100, 1, M); step(300); step(300); CHECK(!gl); os_touch_at(120, 130, 1, M); step(8); CHECK(!gl_pos); os_touch_at(120, 100, 0, M); step(1); CHECK(screen == MENU); rest(); }
	{ /* the day in pages of five, and the clock faces */
	  at(13, 15, 0); while (screen != HOME) home(); home(); tapp(180, 60); CHECK(screen == DAY); rest(); int n = day_lines(); for (i = 0; i < 9; i++) { swipe(120, 230, -120, 90, 16, 1); rest(); again(); } CHECK(dfirst == n - 5); shot("tag_ende"); for (i = 0; i < 9; i++) { swipe(120, 20, 120, 90, 16, 1); rest(); } CHECK(dfirst == 0); shot("tag_anfang");
	  TOOL(200, 210); tapp(120, 160); CHECK(screen == FACE); fview = 3; dirty = 1; step(1); rest(); shot("zifferblatt_wischen"); swipe(120, 180, -120, 90, 16, 1); rest(); CHECK(fview == 4); tapp(214, 218); step(100); CHECK(gl == 3 && gl_pos > 60); step(100); rest(); CHECK(fview == 5); again(); tapp(26, 218); rest(); CHECK(fview == 4); }
	{ /* a series of pictures of one swipe */
	  tool_save(TOOLS_AT_FIRST); sv.wipes = 0; open_tools(); uint32_t t0 = M; k = 0; ppm("wisch"); os_touch_at(150, 220, 1, M); for (i = 8; i < 400; i += 8) { step(8); if (i <= 112) os_touch_at(150, 220 - i, 1, M); if (i == 120) os_touch_at(150, 220 - 112, 0, M); if (i % 40 == 0 && i <= 360) ppm("wisch"); } (void)t0; rest(); CHECK(tpage == 1); }
	{ /* random fingers for a long time */
	  int turns = 0, taps = 0, pushes = 0, stuck = 0, deep = 0; tears = 0; moved_rows = frames_moved = 0; M += 100000;
	  for (i = 0; i < (getenv("QUICK") ? 30000 : getenv("LONG") ? 400000 : 80000) && bad < 30; i++) { static int down, x, y, vx, vy, left; static uint32_t busy;
	    if (i % 149 == 0) { if (!asleep() && !down) { gl_stop(); sv.wipes = 0; tool_save(rnd(3) ? rnd(4096) : 4095); if (screen == CALL || screen == SOS) hang_up(); screen = (int[]){TOOLS, DAY, FACE, WERK, HOME, TOOLS, DAY, FACE, WERK, SETTIME, NOTE, TIMER}[rnd(12)]; st[0] = st[1] = 9; st[2] = st[3] = 1; st[4] = 2027; if (screen == TOOLS && !tool_pages()) screen = HOME; fview = wpage = tpage = 0; day_open(0); dfirst = 0; dirty = 1; } }      /* day_open(): this page counts its lines when it is opened */
	    if (i % 5000 == 0) { if (down) os_touch(-1000, -1000, down = 0); for (k = 0; k < 40; k++) step(16); at(20 + i / 5000, 8 + (int)rnd(14), (int)rnd(60)); step(1); }
	    if (!down && rnd(12) == 0) { down = 1; x = (int)rnd(240); y = (int)rnd(284) - TOP; vx = (int)rnd(9) - 4; vy = rnd(3) ? (int)rnd(61) - 30 : 0; left = (int)rnd(40); os_touch_at(x, y, 1, M); }
	    else if (down) { if (rnd(9) == 0) { vy = (int)rnd(61) - 30; } x += vx; y += vy; x = x < 0 ? 0 : x > 239 ? 239 : x; y = y < -TOP ? -TOP : y > 261 ? 261 : y; int was = gl; if (left-- > 0) os_touch_at(x, y, 1, M + rnd(5)); else { int s = screen, p = seite() ? *seite() : 0; down = 0; os_touch_at(x, y, 0, M); if (was == 2) pushes++; if (gl == 0) taps++; (void)s; (void)p; } }
	    if (rnd(700) == 0) home();
	    int b0 = gl_base; T += rnd(40) == 0; go(0, 1 + rnd(rnd(20) ? 20 : 120)); host(); if (gl_base != b0) turns++; if (gl_pos > GLASS_H + 40 || gl_pos < -GLASS_H - 40) deep++;
	    if (gl > 2) busy += 1; else busy = 0; if (busy > 400) stuck++; if (!gl && !gl_pos && !dirty && rnd(8) == 0) CHECK(on_glass());
	  }
	  os_touch(0, 0, 0); for (k = 0; k < 60; k++) step(16); CHECK(!gl && on_glass()); CHECK(!stuck && !tears && !deep); if (stuck || tears || deep) printf("stuck %d tears %d deep %d\n", stuck, tears, deep); printf("random fingers: %d pushes, %d pages turned, %d taps, %d pictures while moving, %d rows sent for each, instead of %d\n", pushes, turns, taps, frames_moved, moved_rows / (frames_moved + 1), GLASS_H); }
	if (call || screen == SOS) hang_up(); while (screen != HOME) home(); tool_save(TOOLS_AT_FIRST);
}
