/* The telephone: family and friends, their numbers, calls, SOS, and the pages on which parents change them. Part of owl.c, included there behind termine.h.
 *
 *   family   8 places. "immer" can be reached at any time and is what SOS calls, the others share the time of the family (sv.call_i, sv.talk)
 *   friends  5 places on a page of their own, with a time of their own (sv.fcall_i, sv.ftalk). 0 minutes: no friends at all. SOS never calls them, and they
 *            can neither call nor be called in sleep mode, school mode and with the battery saver
 *   numbers  are kept in Save and nowhere else, always as +49151... Children see the last four digits, the whole number is behind the PIN
 *   packet   the contacts of the content packet are only the first filling. After that the watch is right, a new packet asks the parents */

enum { K_LISTE = 120, K_KONTAKT, K_NUM, K_KNAME, K_CODE, K_NEU };      /* the pages, all behind the PIN */
#define FARBE RGB(0x0E7C86)                              /* the colour of the friends */
static int ktab, ksel, ksure, kback, knext, knote, ktwin, ktest, kres, kneu;      /* ktab 1: friends. kback: where the list goes back to, knext: where to go after the question about a new packet. knote: an explanation covers the
                                                          * keys. ktest: 1 the parents try this number, kres: how that ended, as in os_call_event(). kneu: a new packet waits for an answer */
static char knum[20]; static int klen;                   /* the number that is being typed */
static uint32_t calm_at; static int calm_x, calm_y;     /* a finger that touches twice does not press what has come up below it: when and where the page changed. calm_x -1: at any place */
static void calm(int x) { calm_at = ms; calm_x = x; calm_y = ty; }
static int is_calm(void) { return ms - calm_at < 400 && (calm_x < 0 || (tx - calm_x < 40 && calm_x - tx < 40 && ty - calm_y < 40 && calm_y - ty < 40)); }
static const uint8_t *kseen;                             /* the packet that has been looked at */

/* ---------- numbers ---------- */
enum { N_OK, N_EMPTY, N_PREFIX, N_SHORT, N_LONG, N_SOS, N_TWICE, N_CODE };
static int cc_len(const char *d)                         /* how many digits the country code has, by the plan of the ITU */
{
	static const uint16_t TWO[] = {0, 0, 0x181, 0x25F, 0x3FB, 0x1FE, 0x7F, 0, 0x56, 0x13F};      /* bit b of a: ab is a whole code. The others have three digits */
	if (d[0] == '1' || d[0] == '7' || !d[0]) return 1;
	if (!d[1]) return 2;
	return TWO[d[0] - '0'] >> (d[1] - '0') & 1 ? 2 : 3;
}
static int num_is(const char *n, const char *s) { while (*s && *n == *s) { n++; s++; } return !*s && !*n; }
/* What was typed or what the network says becomes +49151... into out, 24 bytes. The 0 in front of an area code belongs to the number only in Italy */
static int num_norm(char *out, const char *in)
{
	static const struct { uint8_t cc, low, high; } LAND_[] = {{49, 6, 11}, {43, 6, 13}, {41, 9, 9}, {44, 9, 10}, {33, 9, 9}, {31, 9, 9}, {32, 8, 9}};      /* they never have a 0 behind the country code. Digits without it */
	char *p = out; const char *d = in; int i, n, c, low = 0, high = 15;
	out[0] = 0; for (n = 0; in[n]; n++) if (n > 21 || ((in[n] < '0' || in[n] > '9') && (in[n] != '+' || n))) return N_LONG;
	if (!n || num_is(in, "+")) return N_EMPTY;
	*p++ = '+';
	if (in[0] == '+') d++; else if (in[0] == '0' && in[1] == '0') d += 2; else if (in[0] == '0') { p = num(p, sv.cc); if (sv.cc != 39) d++; } else return n == 3 || (n < 7 && in[0] == '1' && in[1] == '1') ? N_SOS : N_PREFIX;      /* 112, 110, 144, 11833 */
	for (; *d && p - out < 22; d++) *p++ = *d;
	*p = 0; if (out[1] == '0' || !out[1]) return N_PREFIX;
	c = cc_len(out + 1); n = 0; if (slen(out) - 1 <= c) return N_SHORT;
 for (i = 1; i <= c && out[i]; i++) n = n * 10 + out[i] - '0';
	for (i = 0; i < COUNT(LAND_); i++) if (LAND_[i].cc == n) { low = LAND_[i].low; high = LAND_[i].high; if (out[c + 1] == '0') { for (p = out + c + 1; *p; p++) *p = p[1]; } break; }      /* +49 (0)151 */
	if (num_is(out + c + 1, "112") || num_is(out + c + 1, "110")) return N_SOS;
	if (n == 49 && out[3] == '1' && out[4] >= '5' && out[4] <= '7') low = 10;      /* mobile */
	i = slen(out) - 1; if (i > 15 || i - c > high) return N_LONG;
	return i < 7 || i - c < low ? N_SHORT : N_OK;
}
static int num_ok(const char *n, int room)               /* a whole number as it is kept. Less strict than typing, so that everything goes that tools/inhalt.py lets through */
{
	int i, k = 1; if (n[0] != '+' || n[1] < '1' || n[1] > '9') return 0;
	for (; k < room && n[k] >= '0' && n[k] <= '9'; k++) { }
	for (i = k; i < room; i++) if (n[i]) return 0;
	if (k < 8 || k > 16 || k >= room) return 0;
	i = 1 + cc_len(n + 1); return !num_is(n + i, "112") && !num_is(n + i, "110");
}
static char *num_groups(char *b, const char *n)          /* +49 151 000 000 1, or 0151 000 000 1 as long as it is typed like this */
{
	int i, k = n[0] == '+' ? 1 + cc_len(n + 1) : n[0] == '0' ? 4 : 3; char *p = b;
	for (i = 0; n[i]; i++) { if (i == k) { *p++ = ' '; k += 3; } *p++ = n[i]; }
	*p = 0; return b;
}

/* ---------- the contacts ---------- */
static int friends_on(void) { return FRIENDMIN[sv.fcall_i] > 0; }
static const char *kname(int i)
{
	static char b[28]; const Kon *k = &sv.kon[i]; int n = slen(k->num);
	if (k->name[0] || !n) return letters(b, k->name, 12);
	put(put(b, "Nr. "), k->num + n - 4); return b;       /* never more than four digits, also on the pages for children */
}
static int free_place(int i) { return !sv.kon[i].name[0] && !sv.kon[i].num[0]; }
static int is_sos(int i) { return i < NFAM && sv.kon[i].immer && sv.kon[i].num[0]; }      /* the only place that says whom SOS may call */
static int sos_count(void) { int i, n = 0; for (i = 0; i < NFAM; i++) n += is_sos(i); return n; }
static int has_number(int from, int to) { for (; from < to; from++) if (sv.kon[from].num[0]) return 1; return 0; }
static int kon_split(const char *s)                      /* a name next to its picture: 0 one line, otherwise the place of the space where the second one begins, -1 it does not fit */
{
	char b[28]; int i, k = 0; if (text_w(s, &F14) <= 74) return 0;
	for (i = 0; s[i]; i++) { b[i] = s[i]; if (s[i] == ' ' && i) { b[i] = 0; if (text_w(b, &F14) <= 74 && text_w(s + i + 1, &F14) <= 74) k = i; b[i] = ' '; } }
	return k ? k : -1;
}
static int kon_ok(const Kon *k, int i)                   /* for a block that comes back from the flash */
{
	int j, n = 0; const uint8_t *w = k->name;
	while (n < 12 && w[n] >= 32 && (w[n] < 127 || w[n] >= 0xA0)) n++;
	for (j = n; j < 12; j++) if (w[j]) return 0;
	if (w[0] == ' ' || k->immer > (i < NFAM && (n || k->num[0]))) return 0;
	for (j = 0; j < 17 && !k->num[j]; j++) { }
	return j == 17 || num_ok(k->num, 17);
}
static void kon_clear(Kon *k) { int j; uint8_t *p = (uint8_t *)k; for (j = 0; j < (int)sizeof *k; j++) p[j] = 0; }
static int kon_equal(const Kon *a, const Kon *b) { int j; const uint8_t *p = (const uint8_t *)a, *q = (const uint8_t *)b; for (j = 0; j < (int)sizeof *a; j++) if (p[j] != q[j]) return 0; return 1; }

/* ---------- what the packet has ---------- */
#define FREUN PART(Freund, 10)
#define N_FREUN (N_PARTS > 10 ? (int)CW[24] : 0)             /* packets from before there were friends stay valid */
static const char *pc_text(uint32_t at) { return at < CW[1] ? T(at) : ""; }
static int pc_kon(int i, Kon *k)                         /* contact i of the packet, 0: there is none */
{
	const char *s, *n; char b[28]; int j = 0, c; kon_clear(k);
	if (i < NFAM) { if (i >= N_PEOPLE) return 0; s = pc_text(PEOPL[i].name); n = pc_text(PEOPL[i].number); k->immer = PEOPL[i].always == 1; }
	else { i -= NFAM; if (i >= N_FREUN) return 0; s = pc_text(FREUN[i].name); n = pc_text(FREUN[i].number); }
	while (*s && j < 12) {                               /* one byte for each letter */
		c = (uint8_t)*s++; if (c > 127) { c = (c == 0xC2 || c == 0xC3) && (*s & 0xC0) == 0x80 ? (c & 3) << 6 | (*s & 63) : 0; while ((*s & 0xC0) == 0x80) s++; }
		if (c > 32 - (j > 0) && c != 127 && (c < 127 || c >= 0xA0)) k->name[j++] = (uint8_t)c;
	}
	while (j && (k->name[j - 1] == ' ' || kon_split(letters(b, k->name, 12)) < 0)) k->name[--j] = 0;
	if (slen(n) < 17 && num_ok(n, slen(n) + 1)) put(k->num, n);
	if (!j && !k->num[0]) k->immer = 0;
	return j || k->num[0];
}
static int pc_numbers(int from, int to) { Kon k; int n = 0; for (; from < to; from++) n += pc_kon(from, &k) && k.num[0]; return n; }
static uint32_t pc_sum(void)                             /* 0: the packet has no numbers, so it has nothing to offer */
{
	Kon k; uint32_t h = 2166136261u; int i, j; if (!pc_numbers(0, NKON)) return 0;
	for (i = 0; i < NKON; i++) { pc_kon(i, &k); for (j = 0; j < (int)sizeof k; j++) h = (h ^ ((const uint8_t *)&k)[j]) * 16777619u; }
	return h | 1;
}
static int pc_part(int i) { return i < NFAM ? pc_numbers(0, NFAM) > 0 : pc_numbers(NFAM, NKON) > 0; }      /* a page of the packet without numbers leaves this page of the watch as it is */
static int pc_same(void) { Kon k; int i; for (i = 0; i < NKON; i++) { pc_kon(i, &k); if (pc_part(i) && !kon_equal(&k, &sv.kon[i])) return 0; } return 1; }
static int pc_loses(int i)                               /* a number of the watch that would be gone */
{
	Kon k; int j; if (!sv.kon[i].num[0] || !pc_part(i)) return 0;
	for (j = 0; j < NKON; j++) if (pc_part(j) && pc_kon(j, &k) && num_is(k.num, sv.kon[i].num)) return 0;
	return 1;
}
static void pc_take(void)                                /* only without an own contact, or when the parents have said yes */
{
	int i, names = !pc_numbers(0, NKON); Kon k; for (i = 0; i < NKON; i++) if (names || pc_part(i)) { pc_kon(i, &k); sv.kon[i] = k; }
	sv.kon_sum = pc_sum(); sv.kon_own = 0; kneu = 0;
}
static void pc_look(void)                                /* after a start and when a packet has come */
{
	uint32_t s = pc_sum(); kseen = ct; ct_new = kneu = 0;
	if (!sv.kon_own && !has_number(0, NKON)) pc_take(); else if (s && s != sv.kon_sum) { if (pc_same()) sv.kon_sum = s; else kneu = 1; }
}
static void kontakt_reset(void) { int i; for (i = 0; i < NKON; i++) kon_clear(&sv.kon[i]); sv.kon_sum = 0; sv.kon_own = 0; sv.cc = 49; sv.fcall_i = 2; sv.ftalk = 0; ktab = ksel = ksure = knote = ktest = kres = klen = kneu = 0; if (MIT_TELEFON) pc_look(); }
static void kontakt_loaded(void)                         /* a damaged contact is no reason to lose the others or the settings */
{
	int i; char b[8]; if (!MIT_TELEFON) return;
	for (i = 0; i < NKON; i++) if (!kon_ok(&sv.kon[i], i)) { kon_clear(&sv.kon[i]); sv.kon_own = 1; }
	if (sv.fcall_i >= COUNT(FRIENDMIN)) sv.fcall_i = 2;
	num(b, sv.cc); if (!sv.cc || sv.cc > 999 || cc_len(b) != slen(b)) sv.cc = 49;
	sv.kon_own = sv.kon_own != 0;
	pc_look();
}

/* ---------- calls ---------- */
static int talk_left(void) { int l = CALLMIN[sv.call_i] * 60 - sv.talk; return l > 0 ? l : 0; }
static int friend_left(void) { int l = FRIENDMIN[sv.fcall_i] * 60 - sv.ftalk; return l > 0 ? l : 0; }      /* the two times know nothing of each other */
static int may_call(int i)
{
	if (i < 0 || i >= NKON || !sv.kon[i].num[0]) return 0;
	if (i >= NFAM) return !rests() && friend_left() > 0;
	return sv.kon[i].immer || (!locked() && talk_left() > 0);
}
static void hang_up(void)
{
	int back = ktest && (call != 2 || ms - call_at < 120000);      /* after a long talk nobody knows who holds the watch, so the pages of the parents stay closed */
	if (ktest) calm(-1);                                 /* perhaps the other side was faster than the finger on "Auflegen" */
	ktest = call = 0; sos = 0; active_at = ms; screen = back ? K_KONTAKT : HOME; dirty = 1;
	if (ring_late) { ring_late = 0; ring_at = ms; screen = RING; }
}
static void dial(int i) { if (!MIT_TELEFON) return; who = i; call = 1; call_at = ms; screen = CALL; dirty = 1; }
/* SOS tries everybody marked "immer", one after the other, three times round. A mailbox can answer too, so the child is told to go on if nobody speaks */
static void sos_next(void)
{
	int i, k = MIT_TELEFON ? sos_count() : 0;
	if (!k || sos > 3 * k) { hang_up(); return; }
	k = (sos - 1) % k; sos++;
	for (i = 0; i < NFAM; i++) if (is_sos(i) && k-- == 0) { dial(i); return; }
}
static void sos_ask(void) { if (!MIT_TELEFON) return; film_end(); voice_end(); call = 0; sos = 0; ktest = 0; call_at = ms; screen = SOS; dirty = 1; }
static int soon_rests(void)                              /* a friend is told a minute before sleep or school ends the call */
{
	int t = hh * 60 + mi + 1;
	return (sv.sleep == 1 && !asleep() && t % 60 == 0 && t / 60 % 24 == sv.from) || (sv.school && t == sv.s_from && sv.s_off != today() && kind_of(today()) == SCHULE);
}
static void leave(int to);
static void kontakt_tick(uint32_t old)                   /* from os_tick(), old: the second before */
{
	if (!MIT_TELEFON) return;
	if (ct_new || kseen != ct) pc_look();
	if (screen == SOS && !sos_count()) { if (ms - call_at >= 120000) hang_up(); }
	else if (screen == SOS && ms - call_at >= 5000) { sos = 1; sos_next(); }
	if (call == 1 && ms - call_at >= 30000) os_call_event(3);
	if (call == 3 && ms - call_at >= 30000) hang_up();
	if (call && who >= NFAM && !ktest && rests()) hang_up();
	if (call == 2 && !sos && !ktest && !sv.kon[who].immer) {
		uint16_t *t = who < NFAM ? &sv.talk : &sv.ftalk; if (now > old && now - old < 5) *t = (uint16_t)(*t + now - old);
		if (!(who < NFAM ? talk_left() : friend_left())) hang_up();
	}
	if (screen < K_LISTE && screen != PEOPLE && screen != PIN) ktab = 0;
}
int os_call_want(void) { return call; }                  /* the same numbers: 0 none, 1 dial, 2 talk, 3 it rings and the child has not decided yet */
static int emergency(const char *d)                      /* digits without +: is this, or what follows its country code, a number for help from strangers? */
{
	static const char *const N[] = {"000", "110", "111", "112", "113", "114", "115", "116", "117", "118", "119", "120", "122", "133", "140", "141", "142", "143", "144", "145", "147", "190", "191", "192", "193", "911", "988", "999", "1414", "1415", "19222", "116000", "116111", "116117", "116123"};
	int i; for (i = 0; i < COUNT(N); i++) if (num_is(d, N[i]) || num_is(d + cc_len(d), N[i])) return 1;
	return 0;
}
int os_call_allowed(const char *number)                  /* the last lock in front of the network. SOS only calls whom the parents have marked "immer", and nobody ever calls police, ambulance or fire brigade */
{
	int i, n = slen(number); if (n < 8 || number[0] != '+') return 0;
	for (i = 1; i < n; i++) if (number[i] < '0' || number[i] > '9') return 0;
	if (emergency(number + 1) || !num_ok(number, n + 1)) return 0;
	for (i = 0; i < NKON; i++) if (num_is(number, sv.kon[i].num) && (!sos || is_sos(i))) return 1;
	return 0;
}
int os_sos(void) { return (screen == SOS && sos_count()) || (call && sos); }      /* 1: help is on its way, a held button must not switch the watch off now */
const char *os_call_number(void) { return call ? sv.kon[who].num : ""; }
void os_call_event(int what)
{
	if (!call) return;
	if (ktest && what != 2) kres = what;
	if (what == 1 && call == 1) { call = 2; call_at = ms; dirty = 1; }
	else if (what == 3 && sos) sos_next();
	else if (what == 2 || what == 3) hang_up();
}
static int kon_calls(const char *number)                 /* the network says +49151..., 0049151..., 0151... or 49151... The whole number counts, not only its end. Who is it and may call now? -1 nobody */
{
	char b[24], c[24]; int i = slen(number); if (!MIT_TELEFON || i < 6 || i > 20) return -1;
	if (number[0] != '+' && number[0] != '0') { b[0] = '+'; put(b + 1, number); number = b; }
	num_norm(c, number);
	for (i = 0; i < NKON; i++) if (num_is(c, sv.kon[i].num) && may_call(i)) return i;      /* grandma and grandpa may share a number: the first one who may call now */
	return -1;
}
int os_call_known(const char *number) { return kon_calls(number) >= 0; }
int os_call_incoming(const char *number)
{
	int i = !has_phone || call || (screen == SOS && sos_count()) ? -1 : kon_calls(number); if (i < 0) return 0;
	leave(CALL); screen = CALL; who = i; call = 3; call_at = ms; dirty = 1; return 1;
}

/* ---------- the pages for children ---------- */
static void kon_box(int i, int *x, int *y, int *h) { int f = i >= NFAM; i -= f * NFAM; *h = f ? 54 : 40; *x = i % 2 * 120; *y = 23 + i / 2 * *h; }
static int kon_at(int x, int y) { int i = ktab ? NFAM + (y - 23) / 54 * 2 : (y - 23) / 40 * 2; if (y < 23 || y >= (ktab ? 185 : 183)) return -1; i += x >= 120; return i < NKON ? i : -1; }
static void kon_tabs(uint16_t bar, uint16_t page, uint16_t fg, int friends)      /* the row at the top, up to the edge of the glass */
{
	static const char *const N[] = {"Familie", "Freunde"}; int i;
	whole = 1; rect(0, -TOP, W, GLASS_H, page); rect(0, -TOP, W, TOP + 18, bar);
	for (i = 0; i < 1 + friends; i++) { if (i == ktab) { rrect(6 + i * 83, -16, 82, 44, 12, page); rect(6 + i * 83, 18, 82, 10, page); } text(47 + i * 83, 2, N[i], &F18, i == ktab ? fg : WHITE, 1); }
}
static void kon_disc(int i, int x, int y, int r, uint16_t c)      /* the first letter on a coloured disc */
{
	const char *n = kname(i); char b[4]; int k = 0; b[k++] = n[0]; if ((uint8_t)n[0] >= 0xC0) b[k++] = n[1]; b[k] = 0;
	disc(x, y, r, c); text(x, y, b, &F18, WHITE, 1);
}
static void kon_label(int i, int x, int cy, uint16_t c)  /* the name in one or two lines */
{
	char b[28]; const char *n = kname(i); int k = kon_split(n); put(b, n);
	if (k <= 0) { text(x, cy, n, &F14, c, 0); return; }
	b[k] = 0; text(x, cy - 8, b, &F14, c, 0); text(x, cy + 8, b + k + 1, &F14, c, 0);
}
static void draw_people(void)
{
	if (!MIT_TELEFON) return;
	static const uint32_t C[] = {0xE5533D, 0x2C66D9, 0x1F8A5B, 0x6B4FC4}; int i, n = 0, night = asleep(), r = rests(); char b[32], *p; const char *s = b;
	if (!friends_on()) ktab = 0;
	kon_tabs(ktab ? FARBE : BLUE, night ? NIGHT : PAPER, night ? MIST : INK, friends_on());
	disc(207, -1, 18, WHITE); bild(9, 207, -1, 16);
	for (i = ktab ? NFAM : 0; i < (ktab ? NKON : NFAM); i++) {
		int x, y, h, ok = may_call(i); if (free_place(i)) continue;
		n++; kon_box(i, &x, &y, &h); rrect(x + 3, y + 1, 114, h - 2, 12, ok ? WHITE : night ? PANEL : MIST);
		kon_disc(i, x + 22, y + h / 2, ktab ? 16 : 14, !ok ? SLATE : ktab ? FARBE : RGB(C[i % 4])); kon_label(i, x + 41, y + h / 2, ok ? INK : SLATE);
	}
	if (!n) wrap(120, 80, 200, 26, ktab ? "Noch keine Freunde. Eltern tippen auf den Stift." : "Noch keine Nummern. Eltern tippen auf den Stift.", &F18, night ? MIST : INK);
	b[0] = 0;
	if (ktab && r) s = r == REST_NIGHT ? "Nach dem Schlafen geht es." : r == REST_SCHOOL ? "Nach der Schule geht es." : "Bitte erst die Uhr laden.";
	else if (in_school()) s = "Jetzt gehen Eltern und SOS.";
	else if (!night) { p = num(put(b, "noch "), ((ktab ? friend_left() : talk_left()) + 59) / 60); put(num(put(p, " von "), ktab ? FRIENDMIN[sv.fcall_i] : CALLMIN[sv.call_i]), " min"); }
	text(120, 194, s, &F14, night ? MIST : SLATE, 1);
	rrect(8, 205, 224, 50, 18, CORAL); text(120, 230, "SOS", &F26, WHITE, 1);
}
static void people_tap(int x, int y)
{
	if (!MIT_TELEFON) return;
	int i; if (y >= 202) { sos_ask(); return; }
	if (y < 22) { if (x >= 174) { ask_pin(0); pin_to = K_LISTE; kback = PEOPLE; } else ktab = x >= 89 && friends_on(); return; }
	i = kon_at(x, y); if (i >= 0 && may_call(i)) dial(i);
}
static void draw_call(void)
{
	if (!MIT_TELEFON) return;
	char b[24]; int t = (int)((ms - call_at) / 1000), f = who >= NFAM, left = f ? friend_left() : talk_left(); uint16_t bg = sos ? CORAL : call == 2 ? GREEN : f ? FARBE : BLUE; const char *n = kname(who), *l = 0; const Kon *k = &sv.kon[who];
	rect(0, 0, W, H, bg); handset(120, 26, WHITE, bg); text(120, 66, n, fit(n, 228), WHITE, 1);
	put(put(b, "Nummer: ... "), k->num + slen(k->num) - 4); text(120, 90, b, &F14, WHITE, 1);
	if (call == 2) {
		hm(b, t / 60, t % 60); text(120, 122, b, &F44, WHITE, 1);
		if (sos) l = "Meldet sich niemand?"; else if (ktest) l = "Das ist ein Test."; else if (!k->immer && (left <= 60 || (f && soon_rests()))) l = "Gleich ist die Zeit um.";
		if (l) text(120, 158, l, &F14, sos || ktest ? WHITE : YELLOW, 1);
	} else text(120, 126, call == 3 ? "ruft an" : sos ? "Hilfe wird gerufen" : "Es klingelt ...", &F18, WHITE, 1);
	if (call == 3) { rrect(6, 176, 110, 58, 20, CORAL); text(61, 205, "Nein", &F18, WHITE, 1); rrect(124, 176, 110, 58, 20, GREEN); text(179, 205, "Ja", &F26, WHITE, 1); }
	else if (sos) { rrect(6, 176, 110, 58, 20, INK); text(61, 205, "Auflegen", &F18, WHITE, 1); rrect(124, 176, 110, 58, 20, WHITE); text(179, 205, "Nächste", &F18, INK, 1); }
	else { rrect(40, 176, 160, 58, 24, CORAL); text(120, 205, "Auflegen", &F18, WHITE, 1); }
}
static void draw_sos(void)
{
	if (!MIT_TELEFON) return;
	char b[4]; int t = 5 - (int)((ms - call_at) / 1000);
	rect(0, 0, W, H, CORAL);
	if (!sos_count()) {                                  /* nobody can be called: say so at once */
		text(120, 22, "SOS hat keine Nummer.", &F18, WHITE, 1); wrap(120, 56, 220, 24, "Hol jetzt einen Erwachsenen.", &F26, WHITE); wrap(120, 126, 220, 20, "Eltern müssen hier eine Nummer eintragen.", &F14, WHITE);
		button(6, 176, 110, 58, "Zurück", INK, WHITE); button(124, 176, 110, 58, "Eltern", WHITE, INK); return;
	}
	text(120, 30, "Hilfe rufen in", &F18, WHITE, 1); disc(120, 100, 48, WHITE); num(b, t < 1 ? 1 : t); text(120, 100, b, &F44, CORAL, 1);
	rrect(20, 168, 200, 62, 24, INK); text(120, 199, "Abbrechen", &F26, WHITE, 1);
}
static void sos_tap(int x, int y)
{
	if (!MIT_TELEFON) return;
	int none = !sos_count(); if (y < 160) return;
	hang_up(); if (none && x >= 120) { ask_pin(0); pin_to = K_LISTE; kback = PEOPLE; }
}

/* ---------- the pages for parents ---------- */
static const char *kon_warn(void) { return !MIT_TELEFON ? 0 : kneu ? "PC: neu" : has_phone && !sos_count() ? "SOS fehlt" : 0; }      /* for the menu of the parents */
static int kon_after_pin(void) { knext = pin_to ? pin_to : ELTERN; ksure = 0; if (pin_to == K_KONTAKT) kres = 0; return kneu ? K_NEU : knext; }
static void draw_liste(void)
{
	int i; const char *s; char b[48];
	kon_tabs(ktab ? FARBE : BLUE, INK, WHITE, 1); rrect(176, -14, 56, 30, 10, YELLOW); text(204, 1, "Fertig", &F14, INK, 1);
	for (i = ktab ? NFAM : 0; i < (ktab ? NKON : NFAM); i++) {
		int x, y, h; const Kon *k = &sv.kon[i]; kon_box(i, &x, &y, &h); rrect(x + 3, y + 1, 114, h - 2, 10, PANEL);
		if (free_place(i)) { text(x + 60, y + h / 2, "+", &F26, MIST, 1); continue; }
		rrect(x + 3, y + 1, 8, h - 2, 4, k->immer ? CORAL : ktab ? FARBE : BLUE);
		if (kon_split(kname(i))) { kon_label(i, x + 17, y + h / 2, k->num[0] ? WHITE : YELLOW); continue; }      /* two lines: the colours say the rest */
		text(x + 17, y + h / 2 - 8, kname(i), &F14, WHITE, 0);
		text(x + 17, y + h / 2 + 9, !k->num[0] ? "ohne Nummer" : k->immer ? "immer" : ktab ? "eigene Zeit" : "mit Zeit", &F14, k->num[0] ? MIST : YELLOW, 0);
	}
	if (kneu || (pc_numbers(0, NKON) && !pc_same())) { rrect(8, 205, 224, 50, 18, VIOLET); text(120, 230, "Kontakte vom PC", &F18, WHITE, 1); }
	else wrap(120, 220, 204, 18, ktab ? "Freunde ruft SOS nie an." : "Rot: immer erreichbar, SOS ruft dort an.", &F14, MIST);
	if (ktab && !friends_on()) { text(120, 194, "Freunde sind aus: Zeit ist 0.", &F14, YELLOW, 1); return; }
	if (ktab) { put(num(put(b, "Eigene Zeit: "), FRIENDMIN[sv.fcall_i]), " min am Tag"); text(120, 194, b, &F14, MIST, 1); return; }
	for (i = 0; i < NFAM && !is_sos(i); i++) { }
	if (i < NFAM) { put(put(b, "SOS ruft zuerst "), kname(i)); s = b; } else s = "SOS hat noch keine Nummer.";
	text(120, 194, s, &F14, i < NFAM ? MIST : YELLOW, 1);
}
static void liste_tap(int x, int y)
{
	if (y < 22) { if (x >= 174) { screen = kback; if (kback == SETUP) setpage = 5; } else ktab = x >= 89; return; }
	if (y >= 202) { if (kneu || (pc_numbers(0, NKON) && !pc_same())) { knext = K_LISTE; ksure = 0; screen = K_NEU; } return; }
	x = kon_at(x, y); if (x >= 0) { ksel = x; ksure = kres = 0; screen = K_KONTAKT; }
}
static void draw_kontakt(void)
{
	const Kon *k = &sv.kon[ksel]; const char *n = kname(ksel); char b[32]; int f = ksel >= NFAM, last = is_sos(ksel) && sos_count() == 1;
	rect(0, 0, W, H, INK); header(f ? "Freunde" : "Familie", "Zurück"); rect(12, 36, 60, 4, f ? FARBE : k->immer ? CORAL : BLUE);
	rrect(4, 44, 232, 38, 10, PANEL); text(14, 63, "Name", &F14, MIST, 0); if (!k->name[0]) n = "tippen"; text(226, 63, n, &F18, YELLOW, 2);
	rrect(4, 85, 232, 50, 10, PANEL); text(14, 97, "Nummer", &F14, MIST, 0); if (k->num[0]) { num_groups(b, k->num); text(226, 119, b, &F18, YELLOW, 2); } else text(226, 110, "tippen", &F18, YELLOW, 2);
	if (f) { rrect(4, 138, 232, 46, 10, FARBE); text(120, 151, "eigene Telefonzeit", &F14, WHITE, 1); text(120, 170, "nie bei SOS, nicht nachts", &F14, WHITE, 1); }
	else { rrect(4, 138, 232, 46, 10, k->immer ? CORAL : BLUE); text(120, 151, k->immer ? "immer erreichbar" : "teilt die Telefonzeit", &F18, WHITE, 1); text(120, 172, k->immer ? last ? "die einzige Nummer für SOS" : "auch nachts und bei SOS" : "nicht nachts, nicht bei SOS", &F14, WHITE, 1); }
	if (free_place(ksel)) wrap(120, 200, 220, 18, "Beides antippen und eintragen. Es wird sofort gespeichert.", &F14, MIST);
	else if (ksure) { button(4, 188, 113, 50, "Nein", BLUE, WHITE); button(123, 188, 113, 50, "Ja, weg", CORAL, WHITE); }      /* a double tap on "Löschen" ends on "Nein" */
	else {
		button(4, 188, 113, 50, "Löschen", CORAL, WHITE); if (!has_phone || !k->num[0]) return;
		rrect(123, 188, 113, 50, 14, GREEN); text(179, kres ? 203 : 213, "Anruf testen", &F14, WHITE, 1); if (kres) text(179, 223, kres == 1 ? "verbunden" : "nicht erreicht", &F14, YELLOW, 1);
	}
}
static void kon_keep(Kon k)                              /* the contact ksel after a change. The first one of the family gets "immer", so that SOS has somebody */
{
	int i, n = ksel < NFAM; for (i = 0; i < NFAM; i++) n &= !sv.kon[i].immer;
	if (free_place(ksel) && n) k.immer = 1;
	if (!k.name[0] && !k.num[0]) k.immer = 0;
	if (!kon_equal(&k, &sv.kon[ksel])) { sv.kon[ksel] = k; sv.kon_own = 1; }
}
static int naming(void) { return MIT_TELEFON && screen == K_KNAME ? 2 : screen == A_WORT ? 3 : screen == T_NAME; }      /* which name the keyboard is writing. 0: an entry of the calendar, 3: tag.h */
static void kon_named(void) { if (!MIT_TELEFON) return; Kon k = sv.kon[ksel]; int i; for (i = 0; i < 12; i++) k.name[i] = tword[i]; kon_keep(k); screen = K_KONTAKT; }
static void num_open(int to, const char *s) { klen = 0; while (*s && klen < 18) knum[klen++] = *s++; knum[klen] = 0; knote = 0; screen = to; }
static void kontakt_tap(int x, int y)
{
	Kon *k = &sv.kon[ksel];
	if (y < 42) { if (x > 145) screen = K_LISTE; return; }
	if (y < 84) { word_open(K_KNAME, k->name); return; }
	if (y < 137) { num_open(K_NUM, k->num); return; }
	if (free_place(ksel)) return;
	if (y < 186) { if (ksel < NFAM) { k->immer ^= 1; sv.kon_own = 1; } return; }
	if (ksure) { if (x >= 120) { kon_clear(k); sv.kon_own = 1; screen = K_LISTE; } ksure = 0; }
	else if (x < 120) ksure = 1; else if (has_phone && k->num[0] && !call) { kres = 0; ktest = 1; dial(ksel); }
}

/* ---------- the keys for a number ---------- */
static int num_check(char *out)                          /* what is wrong with the number that stands there */
{
	int i, r;
	if (screen == K_CODE) { put(out, knum); return klen < 2 ? N_EMPTY : knum[1] == '0' || cc_len(knum + 1) != klen - 1 ? N_CODE : N_OK; }
	r = num_norm(out, knum); if (r) return r;
	for (i = 0; i < NKON; i++) if ((i < NFAM) != (ksel < NFAM) && num_is(out, sv.kon[i].num)) { ktwin = i; return N_TWICE; }      /* the rules for friends would not hold for it */
	return N_OK;
}
static void num_line(void)
{
	static const char *const S_[][2] = {{"", ""}, {"mit Vorwahl, wie", "0151 oder +49"}, {"Vorwahl fehlt:", "0 oder + vorne"}, {"Da fehlen", "noch Ziffern"}, {"Das sind", "zu viele Ziffern"}, {"Kurze Nummern", "gehen hier nicht"}, {"Diese Nummer", "gibt es schon"}, {"Das ist keine", "Landesvorwahl"}};
	char b[32], c[24]; int e = num_check(c), cc = screen == K_CODE; const char *l = S_[e][0], *m = S_[e][1]; uint16_t col = e == N_OK ? WHITE : e == N_EMPTY ? MIST : YELLOW;
	rect(0, -TOP, W, 96, INK); rrect(8, -10, 224, 40, 12, WHITE);
	num_groups(b, knum); if (klen) text(120, 10, b, fit(b, 216), INK, 1); else text(120, 10, "Nummer", &F18, SLATE, 1);
	if (cc) { if (e == N_OK) { l = "gilt für Nummern,"; m = "die mit 0 beginnen"; } if (e == N_EMPTY) { l = "Deutschland 49,"; m = "Österreich 43"; } }
	else if (e == N_OK) { num_groups(b, c); if (num_is(knum, c)) { l = "Die Länge stimmt."; m = "Ziffern prüfen"; } else { l = "gespeichert als"; m = b; } }
	text(10, 43, l, &F14, col, 0); text(10, 62, m, &F14, col, 0);
	rrect(154, 34, 80, 38, 10, e == N_OK || (e == N_EMPTY && !cc) ? GREEN : PANEL); text(194, 53, "Fertig", &F18, e < N_PREFIX ? WHITE : MIST, 1);
}
static void num_note(void)
{
	static const char *const N[] = {"", "", "Bitte mit Vorwahl. Die Nummer beginnt mit 0 oder mit +.", "Die Nummer ist zu kurz. Fehlt am Ende eine Ziffer?", "Die Nummer ist zu lang. Ist eine Ziffer doppelt?",
		"112 und 110 rufen Feuerwehr und Polizei. Diese Uhr ruft bei SOS die Familie an. Übt 112 an einem Telefon.", "", "Diese Vorwahl gibt es nicht. Die Schweiz hat zum Beispiel 41."};
	char b[128];
	rrect(6, 78, 228, 126, 16, PAPER);
	if (knote == N_TWICE) put(put(put(b, "Diese Nummer hat schon "), kname(ktwin)), ". Bei Familie und Freunden gelten andere Regeln.");
	wrap(120, 98, 212, knote == N_SOS || knote == N_TWICE ? 19 : 25, knote == N_TWICE ? b : N[knote], knote == N_SOS || knote == N_TWICE ? &F14 : &F18, INK);
	rrect(60, 210, 120, 44, 18, GREEN); text(120, 232, "Gut", &F18, WHITE, 1);
}
static void draw_num(void)
{
	int i; char b[2] = {0, 0};
	whole = 1; rect(0, -TOP, W, GLASS_H, INK); num_line();
	if (knote) { num_note(); return; }
	for (i = 0; i < 12; i++) {
		int x = i % 3 * 80, y = 76 + i / 3 * 46, cx = x + 42, cy = y + 23; b[0] = (char)(i == 9 ? '+' : i == 10 ? '0' : '1' + i);
		rrect(x + 2, y + 1, 76, 44, 11, i == 11 ? CORAL : i == 9 && screen == K_CODE ? INK : PANEL);
		if (i == 11) { { uint16_t col = WHITE; int i; P(-15, 0, -5, -10, 14, -10, 14, 10, -5, 10); } line(cx - 1, cy - 4, cx + 7, cy + 4, 3, CORAL); line(cx + 7, cy - 4, cx - 1, cy + 4, 3, CORAL); }
		else if (i != 9 || screen != K_CODE) text(x + 40, cy, b, &F26, WHITE, 1);
	}
}
static int num_key(int k)                                /* 0 to 11 as on the page. 1: something has changed */
{
	int cc = screen == K_CODE;
	if (k == 11) { if (klen <= cc) return 0; knum[--klen] = 0; return 1; }
	if ((k == 9 && klen) || klen >= (cc ? 4 : 18)) return 0;
	knum[klen++] = (char)(k == 9 ? '+' : k == 10 ? '0' : '1' + k); knum[klen] = 0; return 1;
}
static void num_tap(int x, int y)
{
	char c[24]; int e, i, k;
	if (knote) { knote = 0; return; }
	if (y >= 76) { k = (y - 76) / 46 * 3 + (x / 80 > 2 ? 2 : x / 80); num_key(k > 11 ? 11 : k); num_line(); changed(0, -TOP, W, 96); by_itself(); return; }
	if (y < 32 || x < 150) return;
	e = num_check(c);
	if (screen == K_CODE) {
		if (e) { knote = N_CODE; return; }
		for (sv.cc = 0, i = 1; c[i]; i++) sv.cc = (uint16_t)(sv.cc * 10 + c[i] - '0');
		screen = SETUP; setpage = 5; return;
	}
	if (e > N_EMPTY) { knote = e; return; }
	{ Kon k_ = sv.kon[ksel]; for (i = 0; i < 17; i++) k_.num[i] = 0; if (!e) put(k_.num, c); kon_keep(k_); }
	kres = 0; screen = K_KONTAKT;
}

/* ---------- a new packet from the PC has other contacts ---------- */
static int kon_count(int from, int to) { int n = 0; for (; from < to; from++) n += sv.kon[from].num[0] != 0; return n; }
static void draw_neu(void)
{
	char b[96], *p; int i, n = 0, both = pc_part(NFAM);
	rect(0, 0, W, H, INK); header("Vom PC", "Später"); text(120, 56, "Neue Kontakte ersetzen", &F14, WHITE, 1); text(120, 74, "die Kontakte auf der Uhr?", &F14, WHITE, 1);
	for (i = 0; i < 2; i++) {
		int y = 100 + i * 22, a = i ? kon_count(0, NFAM) : pc_numbers(0, NFAM), c = i ? kon_count(NFAM, NKON) : pc_numbers(NFAM, NKON);
		text(12, y, i ? "Uhr" : "PC", &F14, YELLOW, 0); p = b; if (pc_part(0)) { p = num(put(b, "Familie "), a); if (both) p = put(p, ", "); } if (both) num(put(p, "Freunde "), c); text(56, y, b, &F14, WHITE, 0);
	}
	p = put(b, "Diese Nummern wären weg: "); for (i = 0; i < NKON; i++) if (pc_loses(i)) { if (++n < 3) p = put(put(p, n > 1 ? ", " : ""), kname(i)); }
	if (n > 2) put(p, " ...");
	wrap(120, 148, 224, 18, n ? b : "Keine Nummer geht verloren.", &F14, n ? YELLOW : MIST);
	if (ksure) { button(4, 188, 113, 50, "Nein", BLUE, WHITE); button(123, 188, 113, 50, "Ja", CORAL, WHITE); }
	else { button(4, 188, 113, 50, "Ersetzen", CORAL, WHITE); button(123, 188, 113, 50, "Behalten", GREEN, WHITE); }
}
static void neu_tap(int x, int y)
{
	if (y < 42) { if (x > 145) screen = knext; return; }
	if (y < 184) return;
	if (!ksure && x < 120) { ksure = 1; return; }
	if (ksure && x < 120) { ksure = 0; return; }
	if (ksure) { if (pc_numbers(0, NKON)) pc_take(); } else { sv.kon_sum = pc_sum(); kneu = 0; }      /* the same packet does not ask again. It can still be taken from the list */
	ksure = 0; screen = knext == K_KONTAKT ? K_LISTE : knext;
}

/* ---------- the page "Telefon" of the parents ---------- */
static void kontakt_setup(void)
{
	if (!MIT_TELEFON) return;
	char b[8]; const char *s = kon_warn();
	row(0, "Kontakte", s ? s : ">");
	put(num(b, CALLMIN[sv.call_i]), " min"); row(1, "Zeit für Familie", sv.call_i ? b : "aus");
	put(num(b, FRIENDMIN[sv.fcall_i]), " min"); row(2, "Zeit für Freunde", friends_on() ? b : "aus");
	num(put(b, "+"), sv.cc); row(3, "Landesvorwahl", b);
	if (has_phone) wrap(120, 210, 230, 18, "SOS und Kontakte mit immer brauchen keine Zeit.", &F14, MIST); else wrap(120, 210, 230, 18, "Diese Uhr kann noch nicht telefonieren.", &F14, YELLOW);
}
static void kontakt_setup_tap(int i)
{
	if (!MIT_TELEFON) return;
	char b[8]; if (i == 0) { ktab = 0; kback = SETUP; screen = K_LISTE; }
	if (i == 1) sv.call_i = (uint8_t)((sv.call_i + 1) % COUNT(CALLMIN));
	if (i == 2) sv.fcall_i = (uint8_t)((sv.fcall_i + 1) % COUNT(FRIENDMIN));
	if (i == 3) { num(put(b, "+"), sv.cc); num_open(K_CODE, b); calm(tx); }
}

/* ---------- everything together ---------- */
static void kontakt_draw(void) { if (!MIT_TELEFON) return; if (screen == K_LISTE) draw_liste(); else if (screen == K_KONTAKT) draw_kontakt(); else if (screen == K_KNAME) draw_wort(); else if (screen == K_NEU) draw_neu(); else draw_num(); }
static void kontakt_page_tap(int x, int y)
{
	int s = screen, n = knote; if (!MIT_TELEFON || is_calm()) return;
	if (screen == K_LISTE) liste_tap(x, y); else if (screen == K_KONTAKT) kontakt_tap(x, y); else if (screen == K_KNAME) word_key(x, y); else if (screen == K_NEU) neu_tap(x, y); else num_tap(x, y);
	if (screen != s || knote != n) calm(tx);
}
static int kontakt_up(int s) { if (s == K_LISTE && kback == SETUP) setpage = 5; ksure = 0; return s == K_LISTE ? kback : s == K_KONTAKT ? K_LISTE : s == K_CODE ? SETUP : s == K_NEU ? knext : K_KONTAKT; }
static int kontakt_hold(void)                            /* a finger stays on the page: a contact opens for the parents, the last key deletes on and on. 1: something has changed */
{
	int i; if (!MIT_TELEFON) return 0;
	if (screen == PEOPLE) { if (ms - hold_at < 1000 || (i = kon_at(tx, ty)) < 0 || free_place(i)) return 0; ksel = i; ask_pin(0); pin_to = K_KONTAKT; kback = PEOPLE; dirty = 1; return 1; }
	if ((screen != K_NUM && screen != K_CODE) || knote || ty < 214 || tx < 160 || !num_key(11)) return 0;
	num_line(); changed(0, -TOP, W, 96); return 1;
}
