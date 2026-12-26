/* ---------- the telephone: contacts, friends, their numbers and rules (core/kontakte.h). Included by test.c. Only invented numbers ---------- */
#define N1 "+491510000001"                               /* Mama, immer */
#define N3 "+491510000003"                               /* Oma, zeit */
#define F1 "+491510000091"                               /* Mia, freund */
static uint32_t kpk[4096]; static size_t kpn;
static void kon_pack(int i) { FILE *f = fopen(i ? "build/test_alt.bin" : "build/test_inhalt.bin", "rb"); CHECK(f != 0); if (f) { kpn = fread(kpk, 1, sizeof kpk, f); fclose(f); CHECK(os_content(kpk, (uint32_t)kpn)); } }
static void kon_change(const char *from, const char *to) /* another packet: a text of the same length, and the right check sum */
{
	uint8_t *d = (uint8_t *)kpk; size_t l = strlen(from); int hit = 0; CHECK(l == strlen(to));
	for (size_t i = kpk[1] - l; i > 100; i--) if (!memcmp(d + i, from, l)) { memcpy(d + i, to, l); hit++; } CHECK(hit);
	uint32_t a = 1, b = 0; for (uint32_t i = 12; i < kpk[1]; i++) { a = (a + d[i]) % 65521; b = (b + a) % 65521; } kpk[2] = b << 16 | a; CHECK(os_content(kpk, (uint32_t)kpn));
}
static int kon_school;                                   /* a day with school */
static void kon_fresh(int pack) { kon_pack(pack); os_init(21); os_phone(1); M += 100000; at(kon_school, 14, 0); CHECK(!rests() && screen == HOME && !kneu); }
static void kon_page(int friends) { while (screen != HOME) home(); if (locked() || saving()) { screen = PEOPLE; active_at = ms; dirty = 1; go(0, 1); } else { home(); tapp(120, 214); } CHECK(screen == PEOPLE); if (friends) tapp(130, 0); CHECK(ktab == friends); }
static void kon_parents(int friends) { kon_page(0); tapp(207, 0); CHECK(screen == PIN); pin1234(); CHECK(screen == K_LISTE); if (friends) tapp(130, 0); CHECK(ktab == friends); }
static void wait_(void) { go(0, 450); }                  /* a slower finger: see calm() */
static void digits(const char *s) { wait_(); for (; *s; s++) { int k = *s == '+' ? 9 : *s == '0' ? 10 : *s - '1'; tapp(k % 3 * 80 + 40, 76 + k / 3 * 46 + 20); } }
static void wipe(void) { wait_(); for (int i = 0; i < 30; i++) tapp(200, 230); CHECK(klen == (screen == K_CODE)); }
static void number(const char *s) { CHECK(screen == K_KONTAKT); tapp(120, 110); CHECK(screen == K_NUM); wipe(); digits(s); tapp(194, 53); }
static void call_name(const char *s) { CHECK(screen == K_KONTAKT); tapp(120, 63); CHECK(screen == K_KNAME); wait_(); while (tlen) tapp(170, 20); type(s); tapp(216, 20); CHECK(screen == K_KONTAKT); }
static int reload(void) { static uint8_t k[40000]; int n = os_save_size(), ok; CHECK(n < (int)sizeof k); memcpy(k, os_save(), (size_t)n); os_init(5); memcpy(os_save(), k, (size_t)n); ok = os_loaded(); os_phone(1); go(0, 10); return ok; }
static void kon_shot(const char *n) { dirty = 1; go(0, 1); shot(n); }

#define tapp(x, y) do { go(0, 450); (tapp)(x, y); } while (0)          /* from here on a slower finger. (tapp)() is the second touch of a double tap */

static void test_numbers(void)
{
	static const struct { int cc; const char *in, *out; int e; } A[] = {
		{49, "015100000001", "+4915100000001", N_OK}, {49, "01510000001", "+491510000001", N_OK}, {49, "+491510000001", "+491510000001", N_OK}, {49, "00491510000001", "+491510000001", N_OK}, {49, "+4901510000001", "+491510000001", N_OK}, {49, "004901510000001", "+491510000001", N_OK},
		{49, "03023125000", "+493023125000", N_OK}, {41, "0790000001", "+41790000001", N_OK}, {43, "06640000001", "+436640000001", N_OK}, {39, "0600000001", "+390600000001", N_OK}, {49, "+390600000001", "+390600000001", N_OK}, {49, "+41790000001", "+41790000001", N_OK}, {49, "+420600000001", "+420600000001", N_OK}, {49, "+15550000001", "+15550000001", N_OK},
		{49, "", 0, N_EMPTY}, {49, "+", 0, N_EMPTY}, {49, "112", 0, N_SOS}, {49, "110", 0, N_SOS}, {49, "0112", 0, N_SOS}, {49, "+49112", 0, N_SOS}, {49, "0049110", 0, N_SOS}, {49, "+490112", 0, N_SOS}, {49, "115", 0, N_SOS}, {49, "116117", 0, N_SOS}, {49, "11833", 0, N_SOS}, {41, "144", 0, N_SOS}, {43, "133", 0, N_SOS}, {43, "+43112", 0, N_SOS},
		{49, "1510000001", 0, N_PREFIX}, {49, "1", 0, N_PREFIX}, {49, "+0151", 0, N_PREFIX}, {49, "0", 0, N_SHORT}, {49, "0151", 0, N_SHORT}, {49, "0151000000", 0, N_SHORT}, {49, "0151000000001", 0, N_LONG}, {49, "+4", 0, N_SHORT}, {49, "+49", 0, N_SHORT}, {49, "+42", 0, N_SHORT}, {49, "+420", 0, N_SHORT}, {41, "079000001", 0, N_SHORT}, {41, "07900000011", 0, N_LONG},
		{49, "+3901234567890123456", 0, N_LONG}, {49, "015100000000000000000000000000000000", 0, N_LONG}, {49, "anonym", 0, N_LONG}};
	char b[24]; os_init(1);
	for (int i = 0; i < COUNT(A); i++) { sv.cc = (uint16_t)A[i].cc; int e = num_norm(b, A[i].in); if (e != A[i].e || (A[i].out && strcmp(A[i].out, b))) { bad++; printf("FAIL number %s: %d %s\n", A[i].in, e, b); } if (!e) CHECK(num_ok(b, slen(b) + 1)); }
	/* whatever is typed: no writing behind the end, and what is accepted can be kept */
	sv.cc = 49; for (int n = 0; n < 300000; n++) { char in[30], o[28]; memset(o, 'z', sizeof o); int l = (int)rnd(23); for (int i = 0; i < l; i++) in[i] = (char)('0' + (rnd(3) ? rnd(10) : rnd(2))); in[l] = 0; if (l && rnd(2)) in[0] = '+'; int e = num_norm(o, in); if (o[24] != 'z' || (!e && !num_ok(o, slen(o) + 1))) { bad++; printf("FAIL number %s\n", in); break; } num_groups(b, e ? "" : o); }
	{ static const char *const C[] = {"1", "7", "20", "27", "30", "33", "39", "41", "43", "44", "48", "49", "90", "211", "352", "353", "420", "421", "598", "880", "971"}; for (int i = 0; i < COUNT(C); i++) { sprintf(b, "%s5550", C[i]); CHECK(cc_len(b) == (int)strlen(C[i])); } }
	num_groups(b, "+491510000001"); CHECK(!strcmp(b, "+49 151 000 000 1")); num_groups(b, "01510000001"); CHECK(!strcmp(b, "0151 000 000 1")); num_groups(b, "+420600000001"); CHECK(!strcmp(b, "+420 600 000 001"));
}

static void test_edit(void)
{
	kon_fresh(0); CHECK(sv.fcall_i == 2 && FRIENDMIN[sv.fcall_i] == 10 && sv.cc == 49 && sos_count() == 2 && !strcmp(sv.kon[0].num, N1) && !strcmp(sv.kon[NFAM].num, F1) && !strcmp(kname(NFAM), "Mia") && !sv.kon[NFAM].immer && free_place(NKON - 1));
	Kon before[NKON]; memcpy(before, sv.kon, sizeof before);
	/* a child gets no further than the PIN: neither with the pencil nor with a long press */
	kon_page(0); shot("kon_familie"); tapp(130, 0); CHECK(ktab == 1); shot("kon_freunde"); tapp(207, 0); CHECK(screen == PIN); shot("kon_pin"); tapp(40, 210); CHECK(screen == PEOPLE && ktab == 1);
	for (int i = 0; i < 2; i++) { tapp(207, 0); for (int k = 0; k < 4; k++) tapp(200, 160); CHECK(screen == PIN); tapp(40, 210); } CHECK(!memcmp(before, sv.kon, sizeof before)); sv.pin_bad = 0;
	os_touch(60, 50, 1); go(0, 300); go(0, 300); go(0, 300); CHECK(screen == PEOPLE); go(0, 300); CHECK(screen == PIN); os_touch(60, 50, 0); go(0, 10); CHECK(screen == PIN && !call); home(); CHECK(screen == HOME);
	kon_page(1); os_touch(60, 50, 1); for (int i = 0; i < 5; i++) go(0, 300); os_touch(60, 50, 0); go(0, 10); CHECK(screen == PIN && pin_to == K_KONTAKT); pin1234(); CHECK(screen == K_KONTAKT && ksel == NFAM); shot("kon_freund"); home(); CHECK(screen == K_LISTE && ktab == 1); shot("kon_liste_freunde"); home(); CHECK(screen == PEOPLE);
	/* a new friend on the free place */
	kon_parents(0); shot("kon_liste"); tapp(130, 0); { int x, y, h; kon_box(NKON - 1, &x, &y, &h); tapp(x + 60, y + 20); } CHECK(screen == K_KONTAKT && ksel == NKON - 1); shot("kon_neu"); call_name("emma"); CHECK(!strcmp(kname(NKON - 1), "Emma"));
	tapp(120, 110); CHECK(screen == K_NUM && !klen); shot("kon_tasten"); digits("0151"); CHECK(!strcmp(knum, "0151")); digits("+"); CHECK(klen == 4); CHECK(same()); tapp(194, 53); CHECK(knote == N_SHORT); kon_shot("kon_zu_kurz"); tapp(40, 230); CHECK(!knote && klen == 4 && screen == K_NUM); digits("0000095"); CHECK(same()); shot("kon_nummer"); tapp(194, 53); CHECK(screen == K_KONTAKT && !strcmp(sv.kon[NKON - 1].num, "+491510000095")); shot("kon_fertig");
	CHECK(!sv.kon[NKON - 1].immer); tapp(120, 160); CHECK(!sv.kon[NKON - 1].immer);      /* a friend never gets "immer" */
	/* refused: emergency numbers, too long, without area code, the number of the family */
	tapp(120, 110); wipe(); digits("112"); CHECK(same()); tapp(194, 53); CHECK(knote == N_SOS); kon_shot("kon_notruf"); tapp(120, 230); wipe(); digits("0110"); tapp(194, 53); CHECK(knote == N_SOS); tapp(120, 230); wipe(); digits("015100000009999"); CHECK(num_check((char[24]){0}) == N_LONG); kon_shot("kon_zu_lang"); wipe(); digits("1510000099"); tapp(194, 53); CHECK(knote == N_PREFIX); tapp(120, 230); wipe(); digits("01510000001"); tapp(194, 53); CHECK(knote == N_TWICE); kon_shot("kon_doppelt"); tapp(120, 230);
	home(); CHECK(screen == K_KONTAKT && !strcmp(sv.kon[NKON - 1].num, "+491510000095"));
	/* a double tap on the number types nothing, neither does one on "Gut", one on "Fertig" does not open the name, one on a contact opens only the contact */
	tapp(180, 110); (tapp)(180, 110); CHECK(screen == K_NUM && klen == 13); wipe(); digits("01"); tapp(194, 53); CHECK(knote); tapp(120, 230); (tapp)(120, 230); CHECK(!knote && klen == 2); wipe(); digits("01510000095"); tapp(194, 53); (tapp)(194, 60); CHECK(screen == K_KONTAKT); home(); { int x, y, h; kon_box(NKON - 1, &x, &y, &h); tapp(x + 60, y + 20); (tapp)(x + 60, y + 20); } CHECK(screen == K_KONTAKT && ksel == NKON - 1 && !strcmp(sv.kon[ksel].num, "+491510000095"));
	/* the last key deletes on and on */
	tapp(120, 110); CHECK(klen == 13); os_touch(200, 230, 1); for (int i = 0; i < 12; i++) go(0, 300); os_touch(200, 230, 0); go(0, 10); CHECK(klen == 0); CHECK(same()); tapp(194, 53); CHECK(screen == K_KONTAKT && !sv.kon[NKON - 1].num[0] && sv.kon[NKON - 1].name[0]); number("01510000095"); CHECK(!strcmp(sv.kon[NKON - 1].num, "+491510000095"));
	/* deleting asks once more, and a double tap deletes nothing */
	tapp(60, 213); CHECK(ksure); shot("kon_weg"); (tapp)(60, 213); CHECK(!ksure && screen == K_KONTAKT && !free_place(NKON - 1)); tapp(60, 213); tapp(180, 213); CHECK(screen == K_LISTE && free_place(NKON - 1));
	/* only a number: the children see four digits as a name. Neither name nor number: the place stays free */
	{ int x, y, h; kon_box(NKON - 1, &x, &y, &h); tapp(x + 60, y + 20); } tapp(120, 110); tapp(194, 53); CHECK(screen == K_KONTAKT && free_place(NKON - 1)); tapp(120, 63); tapp(216, 20); CHECK(free_place(NKON - 1)); tapp(120, 213); CHECK(!ksure); number("01510000095"); CHECK(!strcmp(kname(NKON - 1), "Nr. 0095"));
	/* family: the rule can be changed. Names of two words, letters outside ASCII */
	home(); tapp(43, 0); CHECK(!ktab); tapp(60, 40); CHECK(ksel == 0); shot("kon_mama"); tapp(120, 160); CHECK(!sv.kon[0].immer && sos_count() == 1); home(); tapp(180, 40); CHECK(ksel == 1); shot("kon_einzige"); tapp(120, 160); CHECK(!sos_count()); home(); CHECK(screen == K_LISTE); shot("kon_liste_ohne_sos"); tapp(60, 80); CHECK(ksel == 2); call_name("oma gertrud"); CHECK(!strcmp(kname(2), "Oma Gertrud") && kon_split(kname(2)) > 0); home(); tapp(180, 80); call_name("w\xC3\xB6lfi"); CHECK(!strcmp(kname(3), "Wölfi")); while (screen != HOME) home();
	kon_page(0); shot("kon_zwei_zeilen"); home(); home();
	/* the first contact of an empty family gets "immer" by itself, the second does not */
	for (int i = 0; i < NKON; i++) kon_clear(&sv.kon[i]); kon_page(0); shot("kon_leer"); kon_parents(0); tapp(60, 80); number("01510000061"); CHECK(sv.kon[2].immer && sos_count() == 1); home(); tapp(180, 80); number("01510000062"); CHECK(!sv.kon[3].immer); while (screen != HOME) home();
	/* country code */
	parents(); cell("Telefon"); CHECK(screen == SETUP && setpage == 5); shot("kon_telefon"); tapp(120, 180); CHECK(screen == K_CODE && klen == 3); shot("kon_vorwahl"); tapp(200, 230); CHECK(num_check((char[24]){0}) == N_CODE); tapp(194, 53); CHECK(knote == N_CODE); kon_shot("kon_vorwahl_falsch"); tapp(120, 230); digits("1"); CHECK(same()); tapp(194, 53); CHECK(sv.cc == 41 && screen == SETUP && setpage == 5); tapp(120, 180); wipe(); tapp(194, 53); CHECK(knote && sv.cc == 41); tapp(120, 230); digits("49"); digits("9"); tapp(194, 53); CHECK(knote); tapp(120, 230); tapp(200, 230); home(); CHECK(screen == SETUP && sv.cc == 41); sv.cc = 49;
	tapp(120, 60); CHECK(screen == K_LISTE); home(); CHECK(screen == SETUP && setpage == 5); home(); CHECK(screen == ELTERN);
	/* without calls everything can be prepared */
	os_phone(0); cell("Telefon"); shot("kon_ohne_telefon"); tapp(120, 60); CHECK(screen == K_LISTE); tapp(60, 80); CHECK(screen == K_KONTAKT); tapp(180, 213); CHECK(!call && screen == K_KONTAKT); os_phone(1); while (screen != HOME) home();
	/* the glass goes dark: the pages of the parents close, nothing half typed is kept, the PIN is asked again */
	kon_parents(0); tapp(60, 80); tapp(120, 110); digits("9"); { Kon a = sv.kon[2]; os_dark(1); go(0, 10); CHECK(screen == HOME); os_dark(0); CHECK(kon_equal(&a, &sv.kon[2])); } kon_page(0); CHECK(ktab == 0); tapp(207, 0); CHECK(screen == PIN); home();
	/* an incoming call while a parent is typing, then after two minutes the page closes by itself */
	sv.kon[2].immer = 1; kon_parents(0); tapp(60, 80); tapp(120, 110); CHECK(screen == K_NUM); CHECK(os_call_incoming("+491510000061") && screen == CALL); tapp(60, 205); CHECK(screen == HOME); kon_parents(0); tapp(60, 80); go(121, 121000); CHECK(screen == HOME);
}

/* parents try a number: it costs no time, works at night, and leads back to the page of the contact, but not after a long talk */
static void test_try(void)
{
	kon_fresh(0); at(kon_school, 21, 0); sv.fcall_i = 0; CHECK(asleep() && !may_call(NFAM)); kon_parents(1); tapp(60, 50); CHECK(ksel == NFAM); tapp(180, 213); CHECK(call == 1 && ktest && !strcmp(os_call_number(), F1)); go(1, 1000); CHECK(call == 1); os_call_event(1); for (int i = 0; i < 60; i++) go(1, 1000); CHECK(call == 2 && !sv.ftalk && !sv.talk); shot("kon_probe"); tapp(120, 205); CHECK(!call && !ktest && screen == K_KONTAKT && kres == 1); shot("kon_probe_gut"); { Kon a = sv.kon[ksel]; (tapp)(120, 178); (tapp)(60, 205); CHECK(!ksure && screen == K_KONTAKT && kon_equal(&a, &sv.kon[ksel])); } go(1, 1000);
	tapp(180, 213); go(31, 31000); CHECK(!call && screen == K_KONTAKT && kres == 3); shot("kon_probe_nicht"); go(1, 1000); tapp(180, 213); os_call_event(1); for (int i = 0; i < 130; i++) go(1, 1000); tapp(120, 205); CHECK(!call && screen == HOME); CHECK(!sv.ftalk);
}

/* who may call and who may be called, in every mode. S: stranger */
static void test_modes(void)
{
	enum { DAY_, SLEEP_, NOW_, SCHOOL_, POWER_, FTIME_, TIME_, OFF_, MODES };
	static const char *const M_[] = {"day", "sleep", "sleep now", "school", "saver", "friend time gone", "family time gone", "friends off"};
	static const uint8_t WANT[MODES] = {7, 1, 1, 1, 3, 3, 5, 3};      /* bit 0 immer, bit 1 zeit, bit 2 friend */
	static const int WHO[] = {0, 2, NFAM}; static const char *const NR[] = {N1, N3, F1}, *const NAT[] = {"01510000001", "01510000003", "00491510000091"};
	for (int m = 0; m < MODES; m++) {
		kon_fresh(0); if (m == SLEEP_) at(kon_school, 21, 0); if (m == NOW_) { sv.sleep = 2; sv.sleep_until = T + 9999; } if (m == SCHOOL_) { sv.school = 1; at(kon_school, 9, 0); } if (m == POWER_) { save_now(); }
		if (m == FTIME_) sv.ftalk = 600; if (m == TIME_) sv.talk = 1800; if (m == OFF_) sv.fcall_i = 0; go(0, 10); CHECK(locked() == (m == SLEEP_ || m == NOW_ || m == SCHOOL_) && saving() == (m == POWER_));
		for (int k = 0; k < 3; k++) {
			int ok = WANT[m] >> k & 1; if (may_call(WHO[k]) != ok) { bad++; printf("FAIL %s: contact %d\n", M_[m], k); }
			CHECK(os_call_incoming(NR[k]) == ok); CHECK(call == (ok ? 3 : 0)); if (ok) { CHECK(who == WHO[k]); go(0, 10); hang_up(); go(0, 10); } CHECK(os_call_incoming(NAT[k]) == ok); if (ok) hang_up();
			if (k == 2 && !friends_on()) { kon_page(0); tapp(130, 0); CHECK(!ktab && screen == PEOPLE); } else { kon_page(k == 2); kon(WHO[k]); CHECK(call == ok && (!ok || !strcmp(os_call_number(), NR[k]))); }
			if (k == 1 || k == 2) { char n[40]; sprintf(n, "kon_%s_%d", M_[m], k); for (char *c = n; *c; c++) if (*c == ' ') *c = '_'; if (!call) { dirty = 1; go(0, 1); shot(n); } } if (call) hang_up(); screen = HOME; go(0, 10);
		}
		CHECK(!os_call_incoming("+4915199999999") && !os_call_incoming("") && !os_call_incoming("0000001") && !os_call_incoming("0000091") && !os_call_incoming("+431510000001") && !os_call_incoming("+49151000000") && !os_call_incoming("+4915100000011") && !os_call_incoming("112") && !os_call_incoming("anonym") && !os_call_incoming("+49151000000100000000000000000000") && !call);
		CHECK(!os_call_incoming("+491510000099"));
	}
	kon_fresh(0); CHECK(os_call_incoming("491510000001") && who == 0); hang_up(); os_phone(0); CHECK(!os_call_incoming(N1)); os_phone(1); sv.cc = 41; CHECK(!os_call_incoming("01510000001") && os_call_incoming(N1)); hang_up(); sv.cc = 49;
	/* grandma and grandpa share a number: it rings if one of the two may */
	put(sv.kon[3].num, N3); sv.kon[3].immer = 1; at(kon_school, 21, 0); CHECK(os_call_incoming(N3) && who == 3); hang_up();
	/* a call with a friend ends when sleep or school begins, and it is announced. One with the family goes on */
	kon_fresh(0); at(kon_school, 19, 58); CHECK(os_call_incoming(F1)); go(0, 10); shot("kon_freund_ruft"); tapp(180, 205); CHECK(call == 2); go(30, 1000); CHECK(!soon_rests()); go(31, 1000); CHECK(soon_rests()); kon_shot("kon_gleich_um"); at(kon_school, 19, 59); CHECK(call == 2); at(kon_school, 20, 0); CHECK(!call && screen == HOME);
	kon_fresh(0); at(kon_school, 19, 59); CHECK(os_call_incoming(N3)); tapp(180, 205); at(kon_school, 20, 0); CHECK(call == 2); hang_up(); kon_fresh(0); sv.school = 1; at(kon_school, 7, 59); sv.sleep = 0; go(0, 10); CHECK(soon_rests() && os_call_incoming(F1)); at(kon_school, 8, 0); CHECK(!call);
}

/* the two times side by side: none ever touches the other, both begin again on the next day */
static void test_times(void)
{
	kon_fresh(0); CHECK(talk_left() == 1800 && friend_left() == 600);
	kon_page(1); kon(NFAM); os_call_event(1); for (int i = 0; i < 100; i++) go(1, 1000); CHECK(sv.ftalk == 100 && !sv.talk); hang_up(); kon_page(0); kon(2); os_call_event(1); for (int i = 0; i < 50; i++) go(1, 1000); CHECK(sv.ftalk == 100 && sv.talk == 50); hang_up();
	kon_page(1); shot("kon_freunde_zeit"); kon(NFAM + 1); os_call_event(1); int n = 0; while (call && n < 5000) { go(1, 1000); n++; if (n == 450) shot("kon_freund_gleich_um"); } CHECK(n == 500 && sv.ftalk == 600 && sv.talk == 50); kon_page(1); shot("kon_freunde_um"); kon(NFAM); CHECK(!call); CHECK(may_call(2) && !os_call_incoming(F1)); home(); home();
	kon_page(0); kon(2); os_call_event(1); n = 0; while (call && n < 5000) { go(1, 1000); n++; } CHECK(n == 1750 && sv.talk == 1800 && sv.ftalk == 600 && !may_call(2) && may_call(0));
	parents(); cell("Bericht"); shot("kon_bericht"); while (screen != HOME) home();
	{ uint16_t a = sv.talk, b = sv.ftalk; CHECK(reload() && sv.talk == a && sv.ftalk == b); }
	/* a longer time for one of them leaves the other as it is */
	parents(); cell("Telefon"); tapp(120, 140); CHECK(sv.fcall_i == 3 && friend_left() == 300 && !talk_left()); shot("kon_telefon_zeiten"); for (int i = 0; i < 4; i++) tapp(120, 140); CHECK(!sv.fcall_i && !friends_on() && !may_call(NFAM)); shot("kon_telefon_aus"); tapp(120, 60); tapp(130, 0); CHECK(ktab == 1); shot("kon_liste_aus"); while (screen != HOME) home();
	kon_page(0); shot("kon_ohne_freunde"); tapp(130, 0); CHECK(!ktab); home(); home(); at(kon_school + 1, 9, 0); CHECK(!sv.talk && !sv.ftalk && talk_left() == 1800); sv.fcall_i = 2; CHECK(friend_left() == 600);
	/* friends may have more time than the family, and time of their own when the family has none */
	sv.call_i = 0; CHECK(!may_call(2) && may_call(NFAM) && may_call(0)); sv.fcall_i = 6; CHECK(friend_left() == 3600);
}

/* SOS: nobody but "immer" in the family, whatever has been set */
static void test_sos(void)
{
	kon_fresh(0); for (int r = 0; r < 400; r++) {
		for (int i = 0; i < NKON; i++) { Kon *k = &sv.kon[i]; kon_clear(k); if (rnd(3)) { k->name[0] = (uint8_t)('A' + i); if (rnd(4)) sprintf(k->num, "+4915100000%02d", i + 10); k->immer = i < NFAM && rnd(2); CHECK(kon_ok(k, i)); } }
		int want = 0, got = 0, calls = 0; for (int i = 0; i < NFAM; i++) if (sv.kon[i].immer && sv.kon[i].num[0]) want |= 1 << i;
		screen = HOME; sv.sleep = rnd(2) ? 0 : 2; sv.sleep_until = T + 90000; sos_ask(); go(0, 10); if (!r || (!want && r < 60)) shot(want ? "kon_sos" : "kon_sos_ohne");
		go(5, 5000); if (!want) { CHECK(screen == SOS && !call); go(116, 116000); CHECK(screen == HOME); sos_ask(); go(0, 10); tapp(180, 205); CHECK(screen == PIN); pin1234(); CHECK(screen == K_LISTE); home(); home(); continue; }
		while (call && calls < 99) { calls++; CHECK(who < NFAM && !strcmp(os_call_number(), sv.kon[who].num)); got |= 1 << who; if (rnd(3)) os_call_event(3); else { os_call_event(1); go(1, 1000); tapp(180, 205); } } CHECK(got == want && calls == 3 * __builtin_popcount((unsigned)want)); screen = HOME;
	}
	kon_fresh(0); for (int i = 0; i < NFAM; i++) sv.kon[i].immer = 0; parents(); shot("kon_eltern_ohne_sos"); CHECK(kon_warn() != 0); cell("Telefon"); shot("kon_telefon_ohne_sos"); while (screen != HOME) home(); os_home(1); go(0, 50); go(2, 2100); go(3, 3000); os_home(0); CHECK(screen == SOS); CHECK(os_call_incoming(N3) && screen == CALL); hang_up(); sos_ask(); go(0, 10); tapp(60, 205); CHECK(screen == HOME); kon_fresh(0); sos_ask(); go(0, 10); CHECK(!os_call_incoming(N3) && !os_call_incoming(N1) && screen == SOS); tapp(120, 200); CHECK(screen == HOME);
}

/* what children see changes with the last four digits, never with the others */
static void test_private(void)
{
	static uint16_t a[9][W * GLASS_H]; kon_fresh(0);
	for (int r = 0; r < 2; r++) {
		if (r) for (int i = 0; i < NKON; i++) if (sv.kon[i].num[0]) { memcpy(sv.kon[i].num, "+430660", 7); } sv.kon[4].name[0] = 0; for (int i = 1; i < 12; i++) sv.kon[4].name[i] = 0;
		for (int p = 0; p < 9; p++) { sv.sleep = p == 8 ? 2 : 0; sv.sleep_until = T + 9999; call = sos = ktest = 0; ktab = p == 1; who = p == 3 ? NFAM : p == 4 ? 4 : 0; screen = p < 2 || p == 8 ? PEOPLE : p == 5 ? SOS : CALL; call_at = active_at = ms; if (screen == CALL) { call = p == 2 ? 1 : p == 3 || p == 4 ? 3 : 2; sos = p == 7; } dirty = 1; draw(); if (r) CHECK(!memcmp(a[p], glass, sizeof glass)); else memcpy(a[p], glass, sizeof glass); }
	}
	call = sos = 0; screen = HOME;
}

static void test_kept(void)
{
	kon_fresh(0); sv.kon[5].immer = 1; put(sv.kon[NKON - 1].num, "+491510000077"); sv.kon_own = 1; sv.cc = 43; sv.fcall_i = 5; Save k = sv; CHECK(reload()); CHECK(!memcmp(&k, &sv, sizeof sv) && !kneu);
	/* one damaged contact is emptied, everything else stays */
	static const struct { int off, val; } B[] = {{0, ' '}, {0, 3}, {11, 'x'}, {12, 2}, {13, '1'}, {14, '0'}, {15, 'a'}, {28, '1'}, {29, '1'}, {1, 0x85}};
	for (int i = 0; i < COUNT(B); i++) { sv = k; ((uint8_t *)&sv.kon[2])[B[i].off] = (uint8_t)B[i].val; CHECK(os_loaded()); if (!free_place(2)) { bad++; printf("FAIL damage %d stays\n", i); } CHECK(kon_equal(&k.kon[3], &sv.kon[3]) && sv.cc == 43); }
	sv = k; sv.kon[NFAM].immer = 1; CHECK(os_loaded() && free_place(NFAM)); sv = k; put(sv.kon[1].num, "+49112"); CHECK(os_loaded() && free_place(1)); sv = k; sv.cc = 0; sv.fcall_i = 99; CHECK(os_loaded() && sv.cc == 49 && sv.fcall_i == 2); sv = k; sv.cc = 4; CHECK(os_loaded() && sv.cc == 49);
	for (int r = 0; r < 20000; r++) { sv = k; for (int i = 0; i < 6; i++) ((uint8_t *)sv.kon)[rnd(sizeof sv.kon)] = (uint8_t)rnd(256); CHECK(os_loaded()); for (int i = 0; i < NKON; i++) if (!kon_ok(&sv.kon[i], i)) { bad++; r = 20000; } if (r % 50 == 0) { screen = PEOPLE; ktab = r / 50 % 2; dirty = 1; draw(); screen = K_LISTE; draw(); } }
	screen = HOME; glyph_lost = 0;
}

/* a packet from the PC: the first filling, and afterwards a question */
static void test_packet(void)
{
	/* the built in content has names without numbers. A packet with numbers fills them without a question, as nothing is lost */
	ct = (const uint8_t *)INHALT; os_init(3); os_phone(1); at(kon_school, 14, 0); CHECK(!has_number(0, NKON) && !strcmp(kname(0), "Mama") && !kneu && !sos_count()); kon_pack(0); go(0, 10); CHECK(!strcmp(sv.kon[0].num, N1) && !strcmp(sv.kon[NFAM].num, F1) && !kneu);
	/* the same packet after a restart: no question. The built in content: no question, the numbers stay */
	CHECK(reload() && !kneu); ct = (const uint8_t *)INHALT; go(0, 10); CHECK(!kneu && !strcmp(sv.kon[0].num, N1)); CHECK(reload() && !strcmp(sv.kon[0].num, N1)); kon_pack(0);
	/* changed on the watch: this stays after a restart */
	kon_parents(0); tapp(60, 80); number("01510000033"); home(); CHECK(sv.kon_own); while (screen != HOME) home(); CHECK(reload() && !kneu && !strcmp(sv.kon[2].num, "+491510000033"));
	/* another packet: nothing changes until a parent has decided */
	kon_change("+491510000002", "+491510000022"); go(0, 10); CHECK(kneu && !strcmp(sv.kon[1].num, "+491510000002") && !strcmp(sv.kon[2].num, "+491510000033")); CHECK(reload() && kneu); Kon before[NKON]; memcpy(before, sv.kon, sizeof before);
	hold(); pin1234(); CHECK(screen == K_NEU); shot("kon_pc_neu"); tapp(200, 20); CHECK(screen == ELTERN && kneu); shot("kon_eltern_pc"); home(); hold(); pin1234(); CHECK(screen == K_NEU); home(); CHECK(screen == ELTERN && kneu && !memcmp(before, sv.kon, sizeof before)); home();
	/* keep: the watch wins, and this packet does not ask again, also after a restart */
	hold(); pin1234(); tapp(180, 213); CHECK(screen == ELTERN && !kneu && !memcmp(before, sv.kon, sizeof before)); home(); CHECK(reload() && !kneu); hold(); pin1234(); CHECK(screen == ELTERN); home();
	/* but it can still be taken from the list */
	kon_parents(0); shot("kon_liste_pc"); tapp(120, 230); CHECK(screen == K_NEU); tapp(60, 213); CHECK(ksure && !memcmp(before, sv.kon, sizeof before)); shot("kon_pc_sicher"); tapp(60, 213); CHECK(!ksure && screen == K_NEU); tapp(60, 213); tapp(180, 213); CHECK(screen == K_LISTE && !strcmp(sv.kon[1].num, "+491510000022") && !strcmp(sv.kon[2].num, N3) && !kneu && !sv.kon_own); while (screen != HOME) home(); CHECK(reload() && !kneu);
	/* untouched numbers are asked about too, and a packet that says the same as the watch is not worth a question */
	kon_change("+491510000003", "+491510000053"); go(0, 10); CHECK(kneu && !strcmp(sv.kon[2].num, N3)); put(sv.kon[2].num, "+491510000053"); sv.kon_own = 1; CHECK(reload() && !kneu && sv.kon_own);
	/* a packet from before there were friends: it fills the family, and it does not touch the friends */
	kon_fresh(1); CHECK(N_PARTS < 11 && !strcmp(sv.kon[0].num, N1) && free_place(NFAM)); kon_page(1); shot("kon_keine_freunde"); home(); home(); put(sv.kon[NFAM].num, "+491510000077"); sv.kon[NFAM].name[0] = 'Z'; sv.kon_own = 1; kon_change("+491510000001", "+491510000021"); go(0, 10); CHECK(kneu); hold(); pin1234(); CHECK(screen == K_NEU); shot("kon_pc_alt"); tapp(60, 213); tapp(180, 213); CHECK(!strcmp(sv.kon[0].num, "+491510000021") && !strcmp(sv.kon[NFAM].num, "+491510000077")); while (screen != HOME) home();
	/* the question comes before the page that was asked for, also with the pencil */
	kon_change("+491510000004", "+491510000044"); go(0, 10); kon_page(0); tapp(207, 0); pin1234(); CHECK(screen == K_NEU); tapp(180, 213); CHECK(screen == K_LISTE); while (screen != HOME) home();
	/* letters outside ASCII, too long names, places outside the packet */
	kon_pack(0); { Kon k; uint32_t *q = kpk; q[q[17] / 4 + 1] = 0x7FFFFFF0; q[q[17] / 4 + 2] = q[1]; pc_kon(0, &k); CHECK(!k.name[0] && !k.num[0] && !k.immer); } kon_pack(0); kon_change("Schwester", "J\xC3\xB6rg \xC3\xBC."); { Kon k; pc_kon(7, &k); CHECK(!memcmp(k.name, "J\xF6rg \xFC.\0\0\0\0\0", 12)); } kon_change("J\xC3\xB6rg \xC3\xBC.", "\xE2\x82\xAC\xC3 \xFF" "xyz"); { Kon k; pc_kon(7, &k); CHECK(kon_ok(&k, 7) && k.name[0]); }
}

/* a child taps and holds for weeks, sometimes a parent with the PIN joins in. Calls come from everybody */
static void test_kon_random(void)
{
	int steps = getenv("QUICK") ? 40000 : getenv("LONG") ? 3000000 : 80000, seen[K_NEU + 1] = {0}, in[4] = {0}, rang[4] = {0}, wrong = 0, child = 0, tries = 0, sosn = 0, edits = 0, asked = 0; uint32_t days = 0;
	kon_fresh(0); os_camera(1); os_voice(3);
	for (int i = 0; i < steps; i++) {
		static const char *const NR[] = {N1, N3, F1, "+491510000099"}; Kon was[NKON]; int parent = for_parents(screen) && screen != PIN; memcpy(was, sv.kon, sizeof was);
		if (rnd(50) == 0 && !call && screen != SOS) { while (screen != HOME && !saving()) home(); hold(); if (screen == PIN && rnd(8)) { sv.pin_until = sv.pin_bad = 0; for (int k = 0; k < 4; k++) sv.pin[k] = (uint8_t)(k + 1); pin1234(); if (screen == K_NEU) asked++; if (screen == ELTERN && rnd(2)) { screen = K_LISTE; kback = SETUP; dirty = 1; } } memcpy(was, sv.kon, sizeof was); parent = 1; }
		if (rnd(25) == 0) home(); if (rnd(4000) == 0) { kon_pack((int)rnd(2)); if (rnd(2)) kon_change(N1, rnd(2) ? "+491510000041" : "+491510000042"); } if (rnd(3000) == 0) sv.school ^= 1; if (rnd(3000) == 0) os_phone((int)rnd(5) > 0); if (screen == K_NEU || rnd(200) == 0) os_phone(1);
		os_battery((int)(i / 5000 % 4 == 3 ? 5 : 80), i / 5000 % 4 == 0);
		int x = (int)rnd(240), y = (int)rnd(284) - TOP; os_touch(x, y, 1); if (rnd(12) == 0) for (int k = 0; k < 6; k++) go(0, 330); if (rnd(20)) os_touch(x, y, 0); else { os_touch(x, y, 0); os_touch(x, y, 1); os_touch(x, y, 0); }
		go(rnd(8) ? rnd(4) : rnd(3600), rnd(5) * 700); days += rnd(1000) == 0; if (screen <= K_NEU) seen[screen]++;
		if (memcmp(was, sv.kon, sizeof was)) { edits++; if (!parent) child++; }
		if (call == 1 && rnd(3) == 0) os_call_event(1 + 2 * (int)rnd(2)); if (call == 2 && rnd(9) == 0) os_call_event(2);
		{ int k = (int)rnd(4), r = 0, w = 0; if (rnd(6) == 0) { int c0 = call, s0 = screen == SOS && sos_count(); in[k]++; r = os_call_incoming(NR[k]); int known = 0; for (int j = 0; j < NKON; j++) { known |= !strcmp(sv.kon[j].num, NR[k]); w |= !strcmp(sv.kon[j].num, NR[k]) && may_call(j); } rang[k] += r && (k < 3 || !known);      /* the parent types at random too, and sometimes the number of the stranger */
			 if (r != (w && has_phone && !c0 && !s0)) wrong++; } }
		if (call && !ktest && who >= NFAM && (rests() || sos || !friends_on())) { go(0, 1); if (call && who >= NFAM) wrong++; } if (call && sos) { sosn++; if (who >= NFAM || !sv.kon[who].immer) wrong++; } if (call && ktest) tries++; if (call && !sv.kon[who].num[0]) wrong++; if (sv.ftalk > FRIENDMIN[sv.fcall_i] * 60 + 3600) wrong++;
		for (int j = 0; j < NKON; j++) if (!kon_ok(&sv.kon[j], j)) wrong++;
		if (i % 256 == 0) { static Save k; k = sv; if (!os_loaded() || memcmp(&k, &sv, sizeof sv)) { bad++; printf("FAIL contacts, random tapping %d: the saved block is not valid\n", i); break; } } if (rnd(9000) == 0) CHECK(reload()); if (screen == PIN) { sv.pin_until = 0; }
	}
	printf("contacts, random tapping: %d steps, %d changes behind the PIN, %d without it, %d questions about a packet, %d steps in SOS, %d in a test call. Calls that rang: immer %d of %d, zeit %d of %d, friend %d of %d, stranger %d of %d. %d mistakes\n", steps, edits - child, child, asked, sosn, tries, rang[0], in[0], rang[1], in[1], rang[2], in[2], rang[3], in[3], wrong);
	CHECK(!wrong && !child && !rang[3] && rang[2] && edits && sosn && tries && asked); for (int s = K_LISTE; s <= K_NEU; s++) if (!seen[s]) { bad++; printf("FAIL page %d never seen\n", s); }
	{ int lost = glyph_lost; CHECK(!lost); }
}
#undef tapp
static void test_kontakte(void)
{
	os_init(1); kon_school = -1; for (int d = 20; d < 60 && kon_school < 0; d++) { at(d, 9, 0); if (kind_of(today()) == SCHULE) kon_school = d; }
	test_numbers(); test_edit(); test_try(); test_modes(); test_times(); test_sos(); test_private(); test_kept(); test_packet(); test_kon_random(); os_phone(0); ct = (const uint8_t *)INHALT; os_init(5);
}
