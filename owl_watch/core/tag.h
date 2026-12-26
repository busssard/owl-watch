/* "Mein Tag": what is now and what comes next, the whole day, and the pages on which parents change the plan. Part of owl.c, included by termine.h.
 *
 *   now       one large picture, the next one small below it, as on the "now and next" boards of schools. The ring around the picture gets smaller until the
 *             next change, like the red disc of a Time Timer: nobody has to read a clock for that
 *   moves     everything is worked out from the time whenever the page is drawn, once a minute. So it is right after midnight and after setting the clock too
 *   day       a push up or the arrow: all lines, always at the present one. Who turns the pages has 20 seconds, then it follows the time again
 *   routine   is "now" for some minutes (rout_for), then what was before goes on. Nothing is ticked off, counted or remembered
 *   plan      comes from the content packet until parents change it. Then a copy in Save counts, and later packets do not touch it. One tap brings the prepared one back */

#define DJETZT 500                                       /* dfirst: the page "now". Smaller: the first line of the list */
#define DAY_FREE 20000                                   /* ms: so long the list stays where the child has put it */
static int dday, dfrom, dgrid, gl_dots; static uint32_t dscroll;      /* dday: today when the page was drawn. dfrom: the page on which the pages came to rest */
static int wding, psel, pkind, lpage, apage, psure; static uint32_t psure_at;                /* the editor: chosen line, -1 a new one. Kind of day, page of the list, page of words and pictures */
static void chip(int x, int y, int w, const char *s, int on), pm(int x, int y, int w, int h), word_open(int to, const uint8_t *old), gl_go(int d), gl_stop(void);

/* ---------- pictures for words ----------
 * The first key that is in the name decides, so the longer words come first. Without the first letter, then large and small are the same */
static const struct { char key[9]; uint8_t pic; } KEYW[] = {{"chulweg", RANZEN}, {"ausaufg", HEFT}, {"chule", SCHULHAUS}, {"ufstehen", SONNE}, {"rühst", TASSE}, {"ittag", TELLER}, {"bendess", BROT}, {"bendbro", BROT}, {"ähne", 12}, {"ahnarzt", 6},
	{"ücherei", REGAL}, {"orlesen", 19}, {"esen", 19}, {"chlaf", BETT}, {"usruh", BETT}, {"raußen", DRAUSSEN}, {"usflug", 7}, {"reie Zei", DRACHEN}, {"inkauf", KORB}, {"amilie", FAMILIE}, {"chwimm", 3}, {"urnen", 4}, {"port", 4}, {"pazier", SCHUH},
	{"piele", SPIEL}, {"asteln", PALETTE_}, {"alen", PALETTE_}, {"eiern", 0}, {"eburtst", 0}, {"reund", 5}, {"esuch", 5}, {"ort", 8}, {"usik", 2}, {"Chor", 2}, {"nstrumen", GEIGE}, {"aden", 13}, {"usche", 13}, {"aare", 14}, {"räum", 16}, {"rzt", 1}, {"rinken", GLAS}, {"Tier", 17}, {"lume", 18}, {"erien", 11}};
static int wort_bild(const char *s)
{
	int i, k;
	for (i = 0; i < COUNT(KEYW); i++) for (k = 0; s[k]; k++) { const char *a = KEYW[i].key, *b = s + k; while (a < KEYW[i].key + 9 && *a && *a == *b) { a++; b++; } if (a == KEYW[i].key + 9 || !*a) return KEYW[i].pic; }
	return NBILD - 1;
}

/* ---------- the lines of the plan, from the packet or from the watch ---------- */
#define PLAN_OWN (MIT_PLANER && sv.at.plan_own)
static int plan_n(void) { return PLAN_OWN ? NPLAN : N_PLAN; }
static int plan_min(int i) { return !PLAN_OWN ? (int)(PLAN[i].h * 60 + PLAN[i].m) : sv.at.plan[i].name[0] ? sv.at.plan[i].min : -1; }      /* -1: a free place */
static uint32_t plan_days(int i)
{
	uint32_t d = PLAN_OWN ? sv.at.plan[i].days : PLAN[i].days; if (!PLAN_OWN && N_PARTS < 8) d = d == 2 ? 14 : d == 3 ? 15 : d;      /* before there were kinds of days, "wochenende" meant every free day */
	return d;
}
static const char *plan_name(int i) { static char b[56]; return PLAN_OWN ? letters(b, sv.at.plan[i].name, 27) : T(PLAN[i].name); }
static int plan_pic(int i) { return PLAN_OWN && sv.at.plan[i].pic ? sv.at.plan[i].pic - 1 : wort_bild(plan_name(i)); }

static void tag_reset(void) { uint8_t *p = (uint8_t *)sv.at.plan; int i; for (i = 0; i < (int)sizeof sv.at.plan; i++) p[i] = 0; sv.at.plan_own = sv.at.hint = sv.at.kurz = 0; sv.at.rout_for = 15; }
static int tag_ok(void)                                  /* for a block that comes back from the flash. A broken plan is no reason to lose the other settings */
{
	int i, k, ok = sv.at.plan_own < 2 && sv.at.kurz < 2 && sv.at.hint <= 15 && sv.at.hint % 5 == 0 && sv.at.rout_for >= 5 && sv.at.rout_for <= 30 && sv.at.rout_for % 5 == 0;
	for (i = 0; ok && i < NPLAN; i++) {
		const Planz *z = &sv.at.plan[i]; int c, end = 0;
		for (k = 0; k < 27; k++) { c = z->name[k]; if (!c) end = 1; else if (end || c < 32 || (c > 126 && c < 160)) ok = 0; }
		if (!z->name[0]) ok = ok && !z->min && !z->days && !z->pic; else ok = ok && z->min < 1440 && z->days & 15 && !(z->days & 0x80F0) && z->pic <= NBILDER;
	}
	return ok;
}

/* ---------- what is now, what is next ---------- */
#define Z_SRC(k) ((k) % 40000 / 10000 * 10000)
#define Z_MIN(k) ((k) / 40000 - 1)                       /* -1: all day */
static int day_act(int t) { int i, a = -1; for (i = 0; i < zn; i++) if (Z_SRC(zl[i]) != Z_ROUT && Z_MIN(zl[i]) >= 0 && Z_MIN(zl[i]) <= t) a = i; return a; }      /* the last thing in zl that has begun and is no routine, -1: none */
static int day_rout(int t, int a) { int i, r = -1; for (i = a + 1; i < zn && Z_MIN(zl[i]) <= t; i++) if (Z_SRC(zl[i]) == Z_ROUT && t < Z_MIN(zl[i]) + sv.at.rout_for) r = i; return r; }      /* a routine that is now */
static int day_now(void) { int t = hh * 60 + mi, a = day_act(t), r = day_rout(t, a); return r >= 0 ? r : a; }      /* the line of today that is marked, zl must be the list of today. -1: today nothing has begun, it is still the last thing of yesterday */
typedef struct { int pic, from, to, npic, back; char name[56], next[56]; } Jetzt;          /* from, to: minutes from the beginning of today, to 0: nothing follows. npic -1: nothing follows. back: the next thing is only that the one before goes on */
static void put_name(char *to, const char *s)            /* at most 55 bytes, never half a letter: nobody knows how long the names of a packet are */
{
	int n = slen(s), i; if (n > 55) for (n = 55; n && (s[n] & 0xC0) == 0x80; ) n--;
	for (i = 0; i < n; i++) to[i] = s[i];
	to[n] = 0;
}
static void jetzt(Jetzt *j)
{
	int t = hh * 60 + mi, a, r, n, i, ka = -1, kr = -1, kn = -1, from = 0; Zeile z;
	day_list(today(), 1); a = day_act(t); r = day_rout(t, a); if (a >= 0) { ka = zl[a]; from = Z_MIN(ka); }
	if (r >= 0) kr = zl[r];
	for (n = 0; n < zn && Z_MIN(zl[n]) <= t; n++) { }
	j->to = 0; j->back = 0; if (n < zn) { kn = zl[n]; j->to = Z_MIN(kn); }
	if (ka < 0) { day_list(today() - 1, 1); if ((i = day_act(1439)) >= 0) { ka = zl[i]; from = Z_MIN(ka) - 1440; } }
	if (kn < 0) { day_list(today() + 1, 1); for (n = 0; n < zn && Z_MIN(zl[n]) < 0; n++) { } if (n < zn) { kn = zl[n]; j->to = Z_MIN(kn) + 1440; } }
	if (kr >= 0) { from = Z_MIN(kr); i = from + sv.at.rout_for; if (!j->to || i < j->to) { j->to = i; j->back = 1; kn = ka; } ka = kr; }
	j->from = from; j->pic = j->npic = -1; j->next[0] = 0; put(j->name, "Freie Zeit");
	if (kn >= 0) { z = zeile(kn); j->npic = z.pic; put_name(j->next, z.name); }
	if (ka >= 0) { z = zeile(ka); j->pic = z.pic; put_name(j->name, z.name); } else if (kn >= 0) j->pic = DRACHEN;
	day_list(today(), 1);
}
static void in_text(char *b, int to)                     /* "in 25 min, 18:00 Uhr". What is tomorrow only has its time */
{
	int m = to - hh * 60 - mi; char *p = b;
	if (to >= 1440) p = put(p, "morgen um "); else { p = put(p, "in "); if (m > 59) { p = put(num(p, m / 60), " h"); if (m % 60) p = put(p, " "); } if (m % 60) p = put(num(p, m % 60), " min"); p = put(p, ", "); }
	put(hm(p, to / 60 % 24, to % 60), " Uhr");
}

/* ---------- the pages ---------- */
static int day_anchor(void) { int c; day_list(today(), 1); c = day_now() - 1; if (c > zn - 5) c = zn - 5; return c < 0 ? 0 : c; }      /* the first line of the list, so that the present one can be seen */
static void day_open(int tomorrow) { gl_stop(); dnext = tomorrow; dfirst = tomorrow ? 0 : DJETZT; dgrid = 0; dday = today(); dfrom = dfirst; day_list(today() + dnext, 1); }
static int day_up(void) { if (dfirst == DJETZT && !dnext) return MENU; day_open(0); return DAY; }
static void day_tick(void)                               /* from termin_tick() */
{
	int c; if (screen != DAY) return;
	if (dday != today()) { gl_stop(); dday = today(); dnext = 0; if (dfirst != DJETZT) dfirst = dgrid = day_anchor(); dirty = 1; }      /* midnight, or the clock was set: what was tomorrow is today now */
	if (gl > 1) dscroll = ms;                            /* the child turns the pages */
	if (gl) return;
	dfrom = dfirst; if (tdown || dnext || dfirst == DJETZT || ms - dscroll < DAY_FREE) return;
	c = day_anchor(); if (c != dfirst) { dfirst = dgrid = c; dirty = 1; }
}
static void arrow(int x, int y, int up, uint16_t col) { int cx = x, cy = y, i; if (up) P(-15, 8, 15, 8, 0, -11); else P(-15, -8, 15, -8, 0, 11); }
static void day_head(int day)
{
	char b[48]; int k = kind_of(day); rect(0, 0, W, H, PAPER); rect(0, 0, W, 21, RGB(KINDC[k])); rect(0, 201, W, 39, INK);
	dtext(put(b, dnext ? "Morgen " : "Heute "), day, MON); text(10, 10, b, &F14, WHITE, 0); text(230, 10, KINDN[k], &F14, WHITE, 2);
}
static void draw_jetzt(void)
{
	char b[64]; Jetzt j; int i, n = 0, t = hh * 60 + mi; jetzt(&j); day_head(today());
	for (i = 0; i < zn && Z_MIN(zl[i]) < 0 && n < 4; i++, n++) { int x = n & 1 ? 211 : 29, y = n > 1 ? 103 : 49; disc(x, y, 22, YELLOW); disc(x, y, 20, WHITE); bild(zeile(zl[i]).pic, x, y, 14); }      /* for the whole day, beside the ring */
	disc(120, 77, 54, MIST); if (j.to) { i = (j.to - t) * 360 / (j.to - j.from); pie(120, 77, 54, i < 4 ? 4 : i, CORAL); }      /* the last minute can still be seen */
	disc(120, 77, 41, WHITE); bild(j.pic < 0 ? DRACHEN : j.pic, 120, 77, 30);
	text(120, 145, j.name, fit(j.name, 230), INK, 1); rrect(5, 163, 230, 36, 12, WHITE);
	if (j.npic < 0) text(120, 181, "Danach kommt nichts mehr.", &F14, SLATE, 1);
	else { bild(j.npic, 26, 181, 14); put(put(b, "Danach: "), j.next); text(48, 173, text_w(b, &F14) > 184 ? j.next : b, text_w(b, &F18) > 184 ? &F14 : &F18, INK, 0); in_text(b, j.to); text(48, 190, b, &F14, SLATE, 0); }
	rrect(4, 203, 114, 35, 9, BLUE); arrow(28, 220, 0, WHITE); text(78, 220, "Der Tag", &F14, WHITE, 1); rrect(122, 203, 114, 35, 9, YELLOW); text(179, 220, "Morgen", &F18, INK, 1);
}
static void draw_day(void)
{
	char b[48]; int day = today() + dnext, i, c, a, t = hh * 60 + mi;
	if (dfirst == DJETZT) { draw_jetzt(); return; }
	day_list(day, 1); c = dnext ? -1 : day_now(); a = dnext ? -1 : day_act(t); if (dfirst > zn - 1) dfirst = 0;
	day_head(day); if (!zn) text(120, 100, "Alles frei", &F18, SLATE, 1);
	for (i = 0; i < 5 && dfirst + i < zn; i++) {
		int k = dfirst + i, y = 21 + i * 36, on = k == c, x = 60, own, past; Zeile z = zeile(zl[k]); own = z.src >= Z_OWN; past = !dnext && z.min >= 0 && z.min <= t && !on && k != a;
		if (on) rect(0, y, W, 36, GREEN); else if (own) rrect(3, y + 1, 234, 34, 9, past ? RGB(0xFFEEC2) : RGB(0xFFDD8A)); else if (i) rect(12, y, W - 24, 1, MIST);
		if (z.min >= 0) { hm(b, z.min / 60, z.min % 60); text(53, y + 18, b, &F18, on ? WHITE : past ? PAST : own ? INK : SLATE, 2); }
		if (z.min < 0 || text_w(z.name, &F14) <= 141) { int cx = z.min < 0 ? 34 : 75; if (on || own) disc(cx, y + 18, 16, WHITE); pale = past; bild(z.pic, cx, y + 18, on || own ? 12 : 14); pale = 0; if (z.min >= 0) x = 95; }      /* the longest names of a packet need the room of the picture */
		text(x, y + 18, z.name, text_w(z.name, &F18) > 236 - x ? &F14 : &F18, on ? WHITE : past ? PAST : INK, 0);
	}
	if (zn > 5) { rrect(2, 203, 68, 35, 9, dfirst ? BLUE : PANEL); arrow(36, 220, 1, dfirst ? WHITE : SLATE); rrect(170, 203, 68, 35, 9, dfirst + 5 < zn ? BLUE : PANEL); arrow(204, 220, 0, dfirst + 5 < zn ? WHITE : SLATE); }
	rrect(74, 203, 92, 35, 9, YELLOW); text(120, 220, dnext ? "Heute" : "Jetzt", &F18, INK, 1);
}
static void day_tap(int x, int y)
{
	if (dfirst == DJETZT) { if (y >= 160 && (y < 198 || x < 120)) gl_go(1); else if (y >= 198) day_open(1); return; }
	if (y < 198) return;
	if (x >= 72 && x < 168) { day_open(0); return; }
	dscroll = ms; gl_go(x < 120 ? -1 : 1);
}
static void tag_hint(void)                               /* on the clock page: what comes next, small, in the last minutes before it. Only if the parents want it */
{
	Jetzt j; int left; if (!sv.at.hint || rests() || clock_wrong()) return;
	jetzt(&j); left = j.to - hh * 60 - mi; if (j.npic < 0 || j.back || left > sv.at.hint) return;
	disc(215, 24, 22, INK); disc(215, 24, 20, MIST); pie(215, 24, 20, left * 360 / sv.at.hint, CORAL); disc(215, 24, 15, WHITE); bild(j.npic, 215, 24, 10);
}

/* ---------- for the parents: change the plan ---------- */
static const char *const FERTIG[] = {"Aufstehen", "Frühstück", "Schulweg", "Schule", "Hort", "Mittagessen", "Hausaufgaben", "Draußen spielen", "Freie Zeit", "Abendessen", "Zähne putzen", "Vorlesen", "Schlafen", "Lesen", "Musik", "Sport",
	"Schwimmen", "Spiele spielen", "Basteln", "Malen", "Freunde treffen", "Familienzeit", "Einkaufen", "Spaziergang", "Aufräumen", "Baden", "Ausruhen", "Bücherei", "Ausflug", "Besuch", "Tier füttern"};
#define PLAN_NEW 900                                     /* 15:00, where a new line begins */
static void latin(uint8_t *to, const char *s, int max)   /* one byte for each letter. What needs more is left out */
{
	int n = 0; for (; *s; s++) { int c = (uint8_t)*s; if (c > 127) { int m = c < 0xE0 ? 1 : c < 0xF0 ? 2 : 3; c = m == 1 ? (c & 31) << 6 | (s[1] & 63) : 0; s += m; } if (c && n < max) to[n++] = (uint8_t)c; }
	while (n && to[n - 1] == ' ') n--;
	while (n < max) to[n++] = 0;
}
static void plan_copy(void)                              /* before the first change: the plan of the packet becomes the plan of the watch, line by line in the same places */
{
	int i, n = N_PLAN < NPLAN ? N_PLAN : NPLAN; if (PLAN_OWN) return;
	for (i = 0; i < n; i++) { Planz *z = &sv.at.plan[i]; latin(z->name, T(PLAN[i].name), 27); if (!z->name[0]) continue; z->min = (uint16_t)plan_min(i); z->days = (uint16_t)(plan_days(i) & 0x7F0F); z->pic = 0; if (!(z->days & 15) || z->min > 1439) z->name[0] = 0; if (!z->name[0]) { uint8_t *p = (uint8_t *)z; int k; for (k = 0; k < (int)sizeof *z; k++) p[k] = 0; } }
	sv.at.plan_own = 1;
}
static int plan_slot(void) { int i; if (!PLAN_OWN) return N_PLAN < NPLAN ? N_PLAN : -1; for (i = 0; i < NPLAN; i++) if (!sv.at.plan[i].name[0]) return i; return -1; }      /* a free place, -1: full */
static Planz *plan_change(void)                          /* the chosen line, to be changed. A new one begins here */
{
	plan_copy(); if (psel >= 0) return &sv.at.plan[psel];
	psel = plan_slot(); if (psel < 0) return 0;
	sv.at.plan[psel].min = PLAN_NEW; sv.at.plan[psel].days = (uint16_t)(1 << pkind); return &sv.at.plan[psel];
}
static void plan_word(const uint8_t *w) { if (!MIT_PLANER) return; Planz *z = plan_change(); int i; if (!z) { screen = A_LISTE; return; } for (i = 0; i < 27; i++) z->name[i] = w[i]; z->pic = 0; screen = A_ZEILE; }
static void ding_named(void);
static void plan_named(void) { uint8_t w[27]; int i; if (!tlen) return; if (wding) { ding_named(); return; } for (i = 0; i < 27; i++) w[i] = i < 14 ? tword[i] : 0; plan_word(w); }      /* the keyboard is done */
static int plan_list(void) { int i; zn = 0; for (i = 0; i < plan_n(); i++) if (plan_min(i) >= 0 && plan_days(i) >> pkind & 1) line_add(plan_min(i), i); return zn ? (zn + 3) / 4 : 1; }      /* the lines for one kind of day. Gives the number of pages */
static const int16_t KX[] = {0, 58, 110, 166, 240}; static const char *const KSHORT[] = {"Schule", "Sa So", "Ferien", "Feiertag"};

static void draw_tagset(void)
{
	char b[12]; rect(0, 0, W, H, INK); header("Mein Tag", "Zurück"); put(num(b, sv.at.hint), " min");
	if (MIT_PLANER) row(0, "Tagesplan ändern", ">"); if (PLAN_OWN) row(1, "Vorbereiteter Plan", psure ? "sicher?" : "holen"); else row(1, "Plan", "vorbereitet");
	row(2, "Hinweis auf der Uhr", sv.at.hint ? b : "aus"); put(num(b, sv.at.rout_for), " min"); if (MIT_ROUTINEN) row(3, "Routine ist jetzt für", b);
}
static void draw_plan(void)
{
	if (!MIT_PLANER) return;
	int i, n = plan_list(); char b[40], *p; if (lpage >= n) lpage = n - 1;
	whole = 1; rect(0, -TOP, W, GLASS_H, INK); header("Tagesplan", "Zurück"); for (i = 0; i < 4; i++) chip(KX[i], 41, KX[i + 1] - KX[i], KSHORT[i], i == pkind);
	for (i = 0; i < 4 && lpage * 4 + i < zn; i++) {
		int y = 78 + i * 36, k = zl[lpage * 4 + i] % 40000, d = (int)plan_days(k) >> 8, w, days = 0; if (d == 127) d = 0;      /* all seven are no limit */
		for (w = 0; w < 7; w++) days += d >> w & 1;
		rrect(4, y, 232, 34, 9, PANEL); hm(b, plan_min(k) / 60, plan_min(k) % 60); text(56, y + 17, b, &F18, YELLOW, 2); disc(79, y + 17, 16, WHITE); bild(plan_pic(k), 79, y + 17, 12);
		text(99, y + (d ? 10 : 17), plan_name(k), &F14, WHITE, 0); if (d) { p = put(b, "nur"); if (days > 4) put(num(put(p, " an "), days), " Tagen"); else for (w = 0; w < 7; w++) if (d >> w & 1) p = put(put(p, " "), DAYN[w]); text(99, y + 25, b, &F14, MIST, 0); }
	}
	if (!zn) text(120, 140, "Hier steht noch nichts.", &F18, MIST, 1);
	rrect(12, 224, 56, 33, 10, lpage ? BLUE : PANEL); arrow(40, 240, 1, lpage ? WHITE : SLATE); rrect(172, 224, 56, 33, 10, lpage + 1 < n ? BLUE : PANEL); arrow(200, 240, 0, lpage + 1 < n ? WHITE : SLATE);
	i = plan_slot() >= 0; rrect(72, 224, 96, 33, 10, i ? GREEN : PANEL); text(120, 240, i ? "+ Neu" : "Alles voll", i ? &F18 : &F14, i ? WHITE : MIST, 1);
}
static void plan_time(void) { char b[8]; int m = plan_min(psel); rect(74, 90, 92, 42, INK); hm(b, m / 60, m % 60); text(120, 111, b, &F26, YELLOW, 1); }
static void draw_zeile(void)
{
	if (!MIT_PLANER) return;
	int i, d = (int)plan_days(psel), k = d & 15, w = d >> 8, never = w && ((k == 1 && !(w & 31)) || (k == 2 && !(w & 96)));
	whole = 1; rect(0, -TOP, W, GLASS_H, INK); header("Eintrag", "Fertig");
	rrect(4, 44, 46, 42, 10, WHITE); bild(plan_pic(psel), 27, 65, 16); rrect(54, 44, 182, 42, 10, PANEL); text(64, 65, plan_name(psel), text_w(plan_name(psel), &F18) > 164 ? &F14 : &F18, YELLOW, 0);
	pm(4, 90, 66, 42); plan_time(); for (i = 0; i < 4; i++) chip(KX[i], 136, KX[i + 1] - KX[i], KSHORT[i], k >> i & 1);
	for (i = 0; i < 7; i++) chip(1 + i * 34, 173, 34, DAYN[i], w >> i & 1);
	text(120, 216, never ? "So kommt es nie vor." : w && w != 127 ? "Nur an diesen Wochentagen." : "An allen Wochentagen.", &F14, never ? YELLOW : MIST, 1);
	if (psure) { rrect(12, 227, 106, 31, 10, BLUE); text(65, 242, "Nein", &F18, WHITE, 1); rrect(122, 227, 106, 31, 10, CORAL); text(175, 242, "Ja, weg", &F18, WHITE, 1); }
	else { rrect(62, 227, 116, 31, 10, CORAL); text(120, 242, "Löschen", &F18, WHITE, 1); }
}
static void draw_woerter(void)
{
	if (!MIT_PLANER) return;
	int i; rect(0, 0, W, H, INK); header("Was?", "Zurück");
	for (i = apage * 8; i < apage * 8 + 8 && i <= COUNT(FERTIG); i++) { int x = i % 2 * 115, y = 44 + i % 8 / 2 * 49; const char *s = i ? FERTIG[i - 1] : "Eigenes Wort"; rrect(x + 1, y + 1, 113, 47, 10, i ? WHITE : BLUE); bild(i ? wort_bild(s) : 9, x + 58, y + 17, 13); text(x + 58, y + 39, s, &F14, i ? INK : WHITE, 1); }
}
static void draw_bilder(void)
{
	if (!MIT_PLANER) return;
	int i; rect(0, 0, W, H, INK); header("Bild", "Zurück");
	for (i = apage * 20; i < apage * 20 + 20 && i < NBILDER; i++) { int x = i % 5 * 46, y = 44 + i % 20 / 5 * 49; rrect(x + 1, y + 1, 44, 47, 9, WHITE); bild(i, x + 23, y + 24, 17); }
}
static int sure(void)                                    /* the second tap counts, but not the second half of a double tap */
{
	if (!psure) { psure = 1; psure_at = ms; return 0; }
	return ms - psure_at > 400;
}
static void zeile_tap(int x, int y)
{
	if (!MIT_PLANER) return;
	Planz *z; int i, d = (int)plan_days(psel);
	if (ty >= 224) {
		if (!psure) { if (x >= 60 && x < 180) sure(); return; }
		if (x < 120) psure = 0; else if (sure()) { uint8_t *p = (uint8_t *)plan_change(); for (i = 0; i < (int)sizeof *z; i++) p[i] = 0; psure = 0; screen = A_LISTE; }
		return;
	}
	psure = 0; if (y < 42) { if (x > 145) screen = A_LISTE; return; }
	if (y < 88) { apage = 0; screen = x < 52 ? A_BILDER : A_WOERTER; return; }
	if (y < 134) return;                                 /* the time: alltag_step() */
	if (y < 172) { for (i = 3; KX[i] > x; i--) { } if (d & 15 & ~(1 << i)) d ^= 1 << i; } else if (y < 209) { i = x / 34 > 6 ? 6 : x / 34; d ^= 256 << i; } else return;      /* one kind of day always stays. No weekday: all of them */
	z = plan_change(); z->days = (uint16_t)d;
}
static void plan_tap(int x, int y)
{
	if (!MIT_PLANER) return;
	int i;
	if (y < 41) { if (x > 145) screen = A_TAG; return; }
	if (y < 77) { for (i = 3; KX[i] > x; i--) { } if (i != pkind) lpage = 0; pkind = i; return; }
	if (ty < 222) { plan_list(); i = lpage * 4 + (ty - 78) / 36; if (i < zn && ty >= 78 && i < lpage * 4 + 4) { psel = zl[i] % 40000; psure = 0; screen = A_ZEILE; } return; }
	if (x < 70) gl_go(-1); else if (x >= 170) gl_go(1); else if (plan_slot() >= 0) { psel = -1; apage = 0; screen = A_WOERTER; }
}

#include "wasser.h"
#include "tasche.h"

/* ---------- all of these pages together ---------- */
static int alltag_step(int x, int y)                     /* buttons that count on while they are held */
{
	if (MIT_WASSER && screen == A_TRINK) return trink_step(x, y);
	if (MIT_PLANER && screen == A_ZEILE && y >= 88 && y < 134 && (x < 72 || x >= 168)) { Planz *z = plan_change(); z->min = (uint16_t)((z->min / 5 * 5 + (x < 120 ? 1435 : 5)) % 1440); plan_time(); changed(74, 90, 92, 42); psure = 0; return 1; }
	return 0;
}
static int alltag_gone(void) { if (screen == A_ZEILE && (psel < 0 || psel >= plan_n() || plan_min(psel) < 0)) screen = A_LISTE; return 0; }      /* a new packet can take away the line that is open */
static void alltag_draw(void)
{
	alltag_gone();
	switch (screen) {
	case A_TAG: draw_tagset(); break;
	case A_TRINK: draw_trink(); break;
	case A_TASCHE: draw_tasche(); break;
	case A_DING: draw_ding(); break;
	case WASSER: draw_wasser(); break;
	case A_LISTE: draw_plan(); break;
	case A_ZEILE: draw_zeile(); break;
	case A_WOERTER: draw_woerter(); break;
	case A_BILDER: draw_bilder(); break;
	case A_WORT: draw_wort(); break;
	}
}
static void alltag_tap(int x, int y)
{
	int i; alltag_gone();
	switch (screen) {
	case A_TAG:
		if (y < 44) { if (x > 145) screen = T_MEHR; return; }
		i = (y - 44) / 49; if (i != 1) psure = 0;
		if (i == 0 && MIT_PLANER) { lpage = 0; pkind = kind_of(today()); psure = 0; screen = A_LISTE; }
		if (i == 1 && PLAN_OWN && sure()) { uint8_t h = sv.at.hint, r = sv.at.rout_for, k = sv.at.kurz; tag_reset(); sv.at.hint = h; sv.at.rout_for = r; sv.at.kurz = k; psure = 0; }
		if (i == 2) sv.at.hint = (uint8_t)((sv.at.hint + 5) % 20);
		if (i > 2 && MIT_ROUTINEN) sv.at.rout_for = (uint8_t)(sv.at.rout_for % 30 + 5);
		break;
	case A_TRINK: trink_tap(x, y); break;
	case A_TASCHE: tasche_tap(x, y); break;
	case A_DING: ding_tap(x, y); break;
	case WASSER: if (ms - w_at > 600) wasser_close(); break;      /* a finger that was on its way to something else does not close it unseen */
	case A_LISTE: plan_tap(x, y); break;
	case A_ZEILE: if (alltag_step(x, y)) by_itself(); else zeile_tap(x, y); break;
	case A_WOERTER:
		if (!MIT_PLANER) return;
		i = apage * 8 + (y - 44) / 49 * 2 + (x >= 117); if (y < 44) { if (x > 145) screen = psel < 0 ? A_LISTE : A_ZEILE; return; }
		if (!i) { wding = 0; word_open(A_WORT, 0); return; }
		if (i <= COUNT(FERTIG)) { uint8_t w[27]; latin(w, FERTIG[i - 1], 27); plan_word(w); }
		break;
	case A_BILDER: if (!MIT_PLANER) return; i = apage * 20 + (y - 44) / 49 * 5 + x / 46; if (y < 44) { if (x > 145) screen = A_ZEILE; } else if (x < 230 && i < NBILDER) { plan_change()->pic = (uint8_t)(i + 1); screen = A_ZEILE; } break;
	case A_WORT: word_key(x, y); break;
	}
}
static int alltag_up(int s) { if (s == WASSER) return w_back; psure = 0; return s == A_TAG || s == A_TRINK ? T_MEHR : s == A_TASCHE ? ELTERN : s == A_DING ? A_TASCHE : s == A_WORT && wding ? sv.at.t_eigen[bsel - NFERTIG][0] ? A_DING : A_TASCHE : s == A_LISTE ? A_TAG : s == A_ZEILE ? A_LISTE : s == A_WORT ? A_WOERTER : s == A_BILDER || psel >= 0 ? A_ZEILE : A_LISTE; }
static int alltag_pages(void) { return screen == A_TASCHE ? (T_TILES + 5) / 6 : !MIT_PLANER ? 0 : screen == A_LISTE ? plan_list() : screen == A_WOERTER ? (COUNT(FERTIG) + 8) / 8 : (NBILDER + 19) / 20; }      /* for seiten.h */
