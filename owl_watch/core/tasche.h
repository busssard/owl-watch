/* The school bag: 24 things and 6 own ones. Part of owl.c, included by termine.h behind tag.h.
 *
 *   parents   choose for each thing the weekdays, or "immer". So the swimming things are only there on Tuesday
 *   evening   from 17:00 on (t_ab) the page shows the bag for tomorrow
 *   free      on days without school the bag is empty, only what is chosen for Saturday or Sunday is there. One tap shows it all the same, and parents can change that (t_frei)
 *   marks     what is in already. Only for the child, nobody else sees them, and with the bag of the next day they are gone */
#define T_IMMER 0x80                                     /* in t_tage, otherwise bits 0 to 6: Monday to Sunday. 0: not in the bag */
static const struct { const char *name; uint8_t pic; } SACHE[NFERTIG] = {{"Brotdose", DOSE}, {"Flasche", FLASCHE}, {"Hausaufgaben", HEFT}, {"Turnbeutel", TURNBEUTEL}, {"Mäppchen", MAEPPCHEN}, {"Jacke", JACKE}, {"Noten", NOTEN}, {"Schlüssel", SCHLUESSEL},
	{"Schwimmsachen", BRILLE}, {"Regenjacke", REGENJACKE}, {"Gummistiefel", STIEFEL}, {"Mütze", MUETZE}, {"Handschuhe", HANDSCHUHE}, {"Sonnencreme", CREME}, {"Buch", 19}, {"Bücherei", REGAL},
	{"Instrument", GEIGE}, {"Malsachen", PALETTE_}, {"Taschentücher", TUECHER}, {"Hefte", HEFTE}, {"Geld", GELD}, {"Fahrradhelm", HELM}, {"Kuscheltier", TEDDY}, {"Hausschuhe", HAUSSCHUH}};
static int ppage, bpage, bsel, pshow, pday;              /* page of the child and of the parents, the chosen thing. pshow: show the bag although the day is free, only for the day pday */

static void tasche_reset(void)
{
	int i; uint8_t *p = sv.at.t_tage; for (i = 0; i < NSACHE; i++) p[i] = i < 6 && i != 3 ? T_IMMER : 0;
	p = sv.at.t_eigen[0]; for (i = 0; i < NEIGEN * 14; i++) p[i] = 0;
	sv.at.t_packed = 0; sv.at.t_ab = 17; sv.at.t_frei = 0;
}
static int tasche_ok(void)
{
	int i, ok = sv.at.t_ab >= 12 && sv.at.t_ab <= 21 && sv.at.t_frei < 2 && !(sv.at.t_packed >> NSACHE);
	for (i = 0; ok && i < NSACHE; i++) ok = !(sv.at.t_tage[i] & T_IMMER) || sv.at.t_tage[i] == T_IMMER;
	for (i = 0; ok && i < NEIGEN; i++) { int n = word_len(sv.at.t_eigen[i], 14); ok = n > 0 || (!n && !sv.at.t_tage[NFERTIG + i]); }
	return ok;
}
static const char *sache_name(int i) { static char b[32]; return i < NFERTIG ? SACHE[i].name : letters(b, sv.at.t_eigen[i - NFERTIG], 14); }
static void sache_bild(int i, int x, int y, int s)       /* an own thing is a label with its first letter */
{
	if (i < NFERTIG) { bild(SACHE[i].pic, x, y, s); return; }
	bild(ZETTEL, x, y, s); { uint8_t c[2]; char b[4]; c[0] = sv.at.t_eigen[i - NFERTIG][0]; c[1] = 0; letters(b, c, 1); text(x + s / 5, y, b, s > 15 ? &F18 : &F14, INK, 1); }
}
static int sache_on(int i, int day, int all)             /* is it in the bag of this day? all: although there is no school */
{
	int b = sv.at.t_tage[i], w = wday(day), free_ = kind_of(day) != SCHULE && !all && !sv.at.t_frei;
	return b & T_IMMER ? !free_ : b >> w & 1 && (!free_ || w > 4);
}
static int pack_for(void) { return today() + (hh >= sv.at.t_ab); }      /* the day whose bag is shown */
static int pack_list(int *q)
{
	int i, n = 0, d = pack_for(); if (pday != d) { pday = d; pshow = 0; }
	for (i = 0; i < NSACHE; i++) if (sache_on(i, d, pshow)) q[n++] = i;
	return n;
}
static int pack_pages(void) { int q[NSACHE], n = pack_list(q); return n > 8 ? (n + 7) / 8 : 1; }
static int pack_rows(int n) { return n > 8 ? 4 : (n + 1) / 2; }
static int pack_high(int n) { return n > 8 ? 55 : n > 6 ? 60 : 74; }      /* more than one page: room for the arrow below */
static void draw_pack(void)
{
	if (!MIT_TASCHE) return;
	int q[NSACHE], n = pack_list(q), rows = pack_rows(n), h = pack_high(n), i, all = n > 0, any = 0, d = pack_for(), k = kind_of(d); char b[48];
	if (ppage >= pack_pages()) ppage = 0;
	for (i = 0; i < n; i++) all &= (int)(sv.at.t_packed >> q[i] & 1);
	for (i = 0; i < NSACHE; i++) any |= sv.at.t_tage[i];
	whole = 1; rect(0, -TOP, W, GLASS_H, PAPER); rect(0, -TOP, W, 43, all ? GREEN : RGB(KINDC[k]));
	put(put(b, d == today() ? "Für heute, " : "Für morgen, "), DAYL[wday(d)]); text(16, 7, b, &F14, WHITE, 0); if (all) tick_mark(212, 7, WHITE);
	if (!n) {
		wrap(120, 92, 214, 27, !any ? "Hier ist noch nichts eingestellt." : k == SCHULE ? "Für diesen Tag gibt es nichts zu packen." : d == today() ? "Heute ist schulfrei." : "Morgen ist schulfrei.", &F18, INK);
		if (any && k != SCHULE) { rrect(30, 190, 180, 46, 16, BLUE); text(120, 212, "Tasche zeigen", &F18, WHITE, 1); }
		return;
	}
	for (i = 0; i < 8 && ppage * 8 + i < n; i++) {
		int j = ppage * 8 + i, s = q[j], x = i % 2 * 120, y = 21 + i / 2 * h, w = j == n - 1 && !(i & 1) ? 240 : 120, on = (int)(sv.at.t_packed >> s & 1), cx = x + w / 2, cy = y + (h - 14) / 2 + 1;
		rrect(x + 3, y + 3, w - 6, h - 5, 11, on ? GREEN : WHITE);
		if (on) tick_mark(cx, cy, WHITE); else sache_bild(s, cx, cy, h > 60 ? 22 : 17);
		text(cx, y + h - 11, sache_name(s), &F14, on ? WHITE : INK, 1);
	}
	if (rows < 4) text(120, 250, all ? "Alles dabei." : "Was ist schon drin?", &F14, all ? GREEN : SLATE, 1);
}
static void pack_tap(int x)
{
	if (!MIT_TASCHE) return;
	int q[NSACHE], n = pack_list(q), h = pack_high(n), r = (ty - 21) / h, k;
	if (!n) { if (ty >= 186 && kind_of(pack_for()) != SCHULE) pshow = 1; return; }
	k = ppage * 8 + r * 2 + (x >= 120); if (ty < 21 || r > 3) return;
	if (k == n && n & 1) k = n - 1;                      /* the last one alone is twice as wide */
	if (k < n) sv.at.t_packed ^= 1u << q[k];
}

/* ---------- for the parents ---------- */
#define T_TILES (NSACHE + 2)                             /* lines: behind the things two settings */
static char *tage_text(char *p, int t)
{
	int i, n = 0; for (i = 0; i < 7; i++) n += t >> i & 1;
	if (!t || t & T_IMMER) return put(p, t ? "immer" : "aus");
	if (n > 2) return put(num(p, n), " Tage");
	for (i = 0; i < 7; i++) if (t >> i & 1) { p = put(p, DAYN[i]); if (--n) p = put(p, " "); }
	return p;
}
static void draw_tasche(void)                            /* six lines on a page */
{
	if (!MIT_TASCHE) return;
	int i; char b[24]; whole = 1; rect(0, -TOP, W, GLASS_H, INK); header("Tasche", "Zurück");
	for (i = bpage * 6; i < bpage * 6 + 6 && i < T_TILES; i++) {
		int y = 42 + i % 6 * 36, own = i >= NFERTIG && i < NSACHE, empty = own && !sv.at.t_eigen[i - NFERTIG][0], t = i < NSACHE ? sv.at.t_tage[i] : 1;
		rrect(4, y + 1, 222, 34, 9, i >= NSACHE ? BLUE : t ? GREEN : PANEL);
		if (i == NSACHE) hm(b, sv.at.t_ab, 0); else if (i > NSACHE) put(b, sv.at.t_frei ? "wie sonst" : "leer"); else if (empty) put(b, "+"); else tage_text(b, t);
		if (i < NSACHE && !empty) { disc(24, y + 18, 16, WHITE); sache_bild(i, 24, y + 18, 12); }
		text(i < NSACHE ? 46 : 14, y + 18, i == NSACHE ? "Für morgen ab" : i > NSACHE ? "An freien Tagen" : empty ? "Eigenes" : sache_name(i), &F14, t || empty ? WHITE : MIST, 0); text(218, y + 18, b, &F14, t || empty ? WHITE : MIST, 2);
	}
}
static void draw_ding(void)
{
	if (!MIT_TASCHE) return;
	int i, t = sv.at.t_tage[bsel]; const char *s = sache_name(bsel);
	rect(0, 0, W, H, INK); header("Tasche", "Fertig"); rrect(4, 43, 232, 64, 12, WHITE); sache_bild(bsel, 40, 75, 26); text(76, 75, s, text_w(s, &F18) > 154 ? &F14 : &F18, INK, 0);
	chip(3, 111, 116, "aus", !t); chip(121, 111, 116, "immer", t == T_IMMER); for (i = 0; i < 7; i++) chip(1 + i * 34, 149, 34, DAYN[i], !(t & T_IMMER) && t >> i & 1);
	text(120, 198, !t ? "Nicht in der Tasche." : t & T_IMMER ? "An jedem Schultag." : "Nur an diesen Tagen.", &F14, MIST, 1);
	if (bsel >= NFERTIG) { rrect(50, 209, 140, 30, 10, BLUE); text(120, 223, "Name ändern", &F14, WHITE, 1); }
}
static void ding_name(void) { wding = bsel + 1; word_open(A_WORT, 0); for (tlen = 0; tlen < 14 && sv.at.t_eigen[bsel - NFERTIG][tlen]; tlen++) tword[tlen] = sv.at.t_eigen[bsel - NFERTIG][tlen]; }
static void ding_named(void) { int i; uint8_t *p = sv.at.t_eigen[bsel - NFERTIG]; if (!p[0]) sv.at.t_tage[bsel] = T_IMMER; for (i = 0; i < 14; i++) p[i] = tword[i]; screen = A_DING; }      /* the keyboard is done */
static void tasche_tap(int x, int y)
{
	int i = bpage * 6 + (ty - 42) / 36;
	if (y < 42) { if (x > 145) screen = ELTERN; return; }
	if (i >= T_TILES || ty >= 258) return;
	if (i == NSACHE) { sv.at.t_ab = (uint8_t)(sv.at.t_ab > 20 ? 12 : sv.at.t_ab + 1); return; }
	if (i > NSACHE) { sv.at.t_frei ^= 1; return; }
	bsel = i; if (i >= NFERTIG && !sv.at.t_eigen[i - NFERTIG][0]) ding_name(); else screen = A_DING;
}
static void ding_tap(int x, int y)
{
	uint8_t *t = &sv.at.t_tage[bsel]; int i = x / 34 > 6 ? 6 : x / 34;
	if (y < 42) { if (x > 145) screen = A_TASCHE; return; }
	if (y < 109) return;
	if (y < 147) *t = x < 120 ? 0 : T_IMMER; else if (y < 185) *t = (uint8_t)(*t & T_IMMER ? 1 << i : *t ^ 1 << i); else if (y >= 206 && bsel >= NFERTIG) ding_name();
}
