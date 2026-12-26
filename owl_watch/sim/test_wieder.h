/* Back to the open page after the dark (os_back_time), the switches of the games, what the hardware layer says about a memo, the careful start. Included by test.c */
#define WI 300000u
static void wi_new(void) { os_init(33); os_camera(0); os_voice(1); os_phone(0); os_battery(80, 0); os_back_time(WI); at(30, 15, 0); tool_save(0xFFFFFFFFu); }
static void wi_dark(int secs_) { os_dark(1); while (secs_ > 0) { int d = secs_ > 5 ? 5 : secs_; go((uint32_t)d, (uint32_t)d * 1000); secs_ -= d; } }      /* a look every 5 seconds, as on the watch */
static void wi_light(void) { os_dark(0); go(0, 40); }
static void test_wieder(void)
{
	static const int S[] = {MUEHLE, VIER, WORTE, CALC, CAL, DICE, NOTE, TIMER, STOPW, MEMO, STEPS, PACK, DAY, WAAGE}; static uint8_t g[sizeof glass];
	for (int i = 0; i < COUNT(S); i++) {
		wi_new(); tool_open(S[i]); dirty = 1; go(0, 10); if (S[i] == MUEHLE || S[i] == VIER) { tapp(120, 118); tapp(120, 118); tapp(120, 210); } int s = screen, p = game_page; go(1, 1000); memcpy(g, glass, sizeof g);
		wi_dark(120); CHECK(screen == s); wi_light(); CHECK(screen == s && (!IN_GAME || game_page == p)); go(3, 3000); CHECK(screen == s);      /* the same page, and it stays there */
		wi_dark(290); wi_light(); CHECK(screen == s); wi_dark(310); CHECK(screen == HOME); wi_light(); CHECK(screen == HOME);
	}
	/* a drawing goes on point for point */
	wi_new(); tool_open(NOTE); dirty = 1; go(0, 10); os_touch(40, 40, 1); os_touch(90, 90, 1); os_touch(90, 90, 0); go(0, 10); memcpy(g, glass, sizeof g); wi_dark(60); wi_light(); dirty = 1; go(0, 10); CHECK(screen == NOTE && !memcmp(g, glass, sizeof g));
	/* never the parents, the PIN, the lamp, the menus */
	{ static const int N[] = {MENU, TOOLS, LIGHT, PIN, SETUP, ELTERN, T_MEHR, REPORT, WERK, SETTIME}; for (int i = 0; i < COUNT(N); i++) { wi_new(); screen = N[i]; if (N[i] == LIGHT) lamp = 1; setpage = 1; dirty = 1; os_dark(1); CHECK(screen == HOME); wi_light(); CHECK(screen == HOME && !os_torch()); } }
	/* sleep, school and focus close it in the dark all the same */
	wi_new(); at(30, 19, 58); tool_open(CALC); go(0, 10); os_dark(1); CHECK(screen == CALC); go(150, 150000); CHECK(screen == HOME); wi_light(); CHECK(screen == HOME && asleep());
	/* no time to play is used up in the dark, and the alarm comes */
	wi_new(); tool_open(VIER); tapp(120, 118); { int u = sv.games.used; wi_dark(200); CHECK(sv.games.used - u < 3); wi_light(); }
	wi_new(); sv.timer_s = 60; tool_open(TIMER); tapp(120, 210); CHECK(timer_on); tool_open(CALC); go(0, 10); wi_dark(70); CHECK(screen == RING && os_alarm()); wi_light(); tapp(120, 198);
	/* without the wish of the hardware layer: the clock, as before */
	wi_new(); os_back_time(0); tool_open(CALC); os_dark(1); CHECK(screen == HOME); os_dark(0);
	/* two minutes without a touch in the light: still the clock */
	wi_new(); tool_open(CALC); for (int i = 0; i < 130; i++) go(1, 1000); CHECK(screen == HOME);

	/* the switches of the games */
	wi_new(); tool_save(TOOLS_AT_FIRST); hold(); CHECK(screen == PIN); pin1234(); CHECK(screen == ELTERN); screen = SETUP; setpage = 10; dirty = 1; go(0, 10); shot("eltern_spiele_schalter");
	for (int k = 0; k < 3; k++) for (int r = 0; r < 2; r++) { uint32_t t = sv.tools; tapp(40 + k * 78, 220); CHECK((sv.tools ^ t) == 1u << SPIELNR[k] && setpage == 10); if (!r && !k) shot("eltern_spiele_an"); }
	tapp(40, 220); screen = WERK; wpage = 2; dirty = 1; go(0, 10); shot("werkzeuge_spiele"); CHECK(tool_on(spiel_there(0)) && !tool_on(spiel_there(1)));
	{ int l = sv.games.limit, f = sv.code_free, c = sv.code_try; screen = SETUP; tapp(120, 60); CHECK(sv.code_free != f); tapp(120, 100); CHECK(sv.code_try != c); tapp(120, 140); CHECK(sv.games.limit != l); }

	/* a memo: recorded, refused, broken off, played */
	wi_new(); tool_open(MEMO); tapp(120, 60); CHECK(voice == 1 && os_voice_state() == 0x100); go(4, 4000); os_voice_over(1); CHECK(!voice && memos() == 1 && sv.memo[0].secs == 4);
	tapp(120, 60); CHECK(os_voice_state() == 0x101); go(2, 2000); os_voice_over(0); CHECK(!voice && memos() == 1 && memo_bad); dirty = 1; go(0, 10); shot("memo_ging_nicht");
	tapp(94, 210); CHECK(voice == 2 && os_voice_state() == 0x200 && !memo_bad); os_voice_over(1); CHECK(!voice && !memo_bad); tapp(94, 210); os_voice_over(0); CHECK(!voice && memo_bad && memos() == 1);
	os_voice_over(1); CHECK(!voice); tapp(120, 60); CHECK(voice == 1); wi_dark(20); CHECK(voice == 1 && screen == MEMO); wi_light(); tapp(120, 60); CHECK(!voice && memos() == 2 && sv.memo[0].secs >= 20);
	CHECK(!may_record()); os_voice(3); CHECK(may_record()); sv.memo_on = 0; CHECK(!may_record()); tool_open(MEMO); tapp(120, 60); CHECK(!voice);      /* the parents have the last word */

	/* the tools of the notes: colours, rubber, pages, pens, clearing asks once and only clears this page, back */
	wi_new(); tool_open(NOTE); dirty = 1; go(0, 10); for (int p = 0; p < NNOTE; p++) { tapp(212, 212); CHECK(ntools); tapp(41 + p * 78, 170); CHECK(note_page == p && !ntools); os_touch(20, 20, 1); os_touch(200, 160, 1); os_touch(200, 160, 0); go(0, 10); }
	{ int n[NNOTE]; for (int p = 0; p < NNOTE; p++) { n[p] = 0; for (int i = 0; i < NW * NH / 4; i++) n[p] += sv.note[p][i] != 0; CHECK(n[p] > 50); }
	  tapp(212, 212); shot("notiz_werkzeug"); tapp(118, 216); CHECK(nsure && ntools); shot("notiz_sicher"); { int k = 0; for (int i = 0; i < NW * NH / 4; i++) k += sv.note[2][i] != 0; CHECK(k == n[2]); }
	  tapp(40, 216); CHECK(!nsure && nthick == 1 && ntools); tapp(118, 216); CHECK(nsure); tapp(120, 40); CHECK(!nsure && !ntools); tapp(212, 212); CHECK(!nsure); tapp(118, 216); tapp(118, 216); CHECK(!ntools);
	  for (int p = 0; p < NNOTE; p++) { int k = 0; for (int i = 0; i < NW * NH / 4; i++) k += sv.note[p][i] != 0; CHECK(k == (p < 2 ? n[p] : 0)); }
	  for (int c = 0; c < 4; c++) for (int t = 0; t < 3; t++) { tapp(212, 212); tapp(40, 216); tapp(c * 60 + 30, 128); CHECK(note_col == ((c + 1) & 3) && !ntools); os_touch(20 + c * 50, 20 + t * 70, 1); os_touch(60 + c * 50, 30 + t * 70, 1); os_touch(60 + c * 50, 30 + t * 70, 0); go(0, 10); } shot("notiz_stifte");
	  { static uint16_t o_[W * GLASS_H]; memcpy(o_, glass, sizeof o_); dirty = 1; go(0, 10); CHECK(!memcmp(o_, glass, sizeof o_)); }      /* what the pen left is what the page draws */
	  tapp(212, 212); tapp(198, 216); CHECK(screen == TOOLS); tool_open(NOTE); CHECK(!ntools && note_col); }

	/* the careful start */
	wi_new(); tool_open(VIER); tapp(120, 118); sv.grade = 5; sv.note[1][7] = 0x55; sv.pin[0] = 9; { uint32_t t = sv.tools; os_careful(); CHECK(!sv.games.four.play.run && !sv.games.mill.play.run && sv.grade == 5 && sv.note[1][7] == 0x55 && sv.pin[0] == 9 && sv.tools == t && screen == HOME); CHECK(termin_loaded()); CHECK(os_loaded()); }
	os_back_time(0);
}
