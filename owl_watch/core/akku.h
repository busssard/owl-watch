/* The battery: its sign on the pages, the battery saver, and how dark the glass gets. Part of owl.c, included there behind asleep() and closed().
 *
 *   sign    clock page, pages menu, learn and tools show the same sign in the same place. Red below 15 percent, a flash while it charges
 *   saver   begins at 30, 20 or 10 percent, ends when the watch charges or has 5 percent more again. The clock page is black then, a press of
 *           the button leads to the parents, SOS and the parent area. Alarm, timer and calls go on, everything else rests where it was
 *   light   see light_level() in nacht.h */

enum { AKKU = 60, AKKUNOTE };                            /* two more pages: after a press of the button, and the notice at the beginning */
static int rolling(void);
static void film_end(void), voice_end(void), sos_ask(void), ask_pin(int mode), handset(int x, int y, uint16_t c, uint16_t bg), row(int i, const char *k, const char *v);
static void draw_battery(int x, int y, uint16_t line, uint16_t ground), fokus_line(int y);

/* ---------- how full is it? ----------
 * One measurement can be wrong, and the voltage drops while a call or the camera runs. So this is a slow average over two minutes, nothing is
 * measured during a call and half a minute after it, and the saver waits until the average has been low for a whole minute.
 * sv.akku: 0 ready, 1 the saver is on, 2 the parents have switched it off until the watch is charged. sv.akku_from: 0 never, 10, 20, 30 percent */
#define AKKU_SLOW 120
static int akku_raw, akku_avg, akku_n, akku_rest, akku_low, akku_cable, akku_lost, akku_back;     /* akku_avg: 1024 for one percent. akku_back: the page the child was on */
static uint32_t akku_s;

static int saving(void) { return MIT_SPAREN && sv.akku == 1; }
static int has_sign(int s) { return (s == HOME && (charging || !asleep())) || s == NLIGHT || s == MENU || s == LEARN || s == TOOLS || (charging && !whole && s != CAM && s != GALLERY); }
static void akku_reset(void)
{
	sv.akku = 0; sv.akku_from = 20;                    /* 20: the original software never says less than 10 */
	akku_raw = battery = -1; akku_avg = akku_n = akku_rest = akku_low = akku_cable = akku_lost = akku_back = charging = 0; akku_s = ms / 1000;
}
static int akku_ok(void) { return sv.akku < 3 && sv.akku_from <= 30 && sv.akku_from % 10 == 0; }

static void akku_show(int percent, int cable)            /* what the pages show. The black page of the saver is only drawn once a minute, but the cable is seen at once */
{
	int plug = cable != charging, was = has_sign(screen), more = percent != battery;
	battery = percent; charging = cable; if (plug ? was || has_sign(screen) : more && was && !saving()) dirty = 1;
}
static void akku_count(void)                             /* one more measurement for the average. The first ones count more, so it is soon right after a start */
{
	int d;
	if (akku_n < AKKU_SLOW) akku_n++;
	akku_avg += (akku_raw * 1024 - akku_avg) / akku_n; d = akku_avg - battery * 1024;
	if (battery < 0 || d > 1000 || d < -1000) akku_show((akku_avg + 512) / 1024, charging);      /* no change to and fro between two numbers */
}
static void akku_measured(int percent, int plugged)      /* os_battery() */
{
	akku_raw = percent > 100 ? 100 : percent; plugged = plugged != 0;
	if (plugged != charging) { if (akku_n > 2) akku_n = 2; akku_show(battery, plugged); }        /* the voltage jumps with the cable: begin a new average */
	if (!akku_n && akku_raw >= 0) akku_count();
}

/* what goes on while the saver is on. Everything else leads back to the black page, without new tasks in between */
static int akku_goes_on(int s) { return s == HOME || s == AKKU || s == AKKUNOTE || s == RING || s == PEOPLE || s == CALL || s == SOS || s == BRIGHT || (for_parents(s) && s != PAINT); }
static void akku_begin(void)
{
	film_end(); voice_end(); geraet_leave(HOME);                             /* a film or a memo is kept, a task, a game or a drawing just stays as it is */
	akku_back = akku_goes_on(screen) || screen == CAM || screen == GALLERY || screen == LIGHT || screen == NLIGHT || screen == PAINT ? HOME : screen;
	sv.akku = 1; screen = locked() ? HOME : AKKUNOTE; active_at = ms; dirty = 1;        /* no bright page in the night or at school */
}
static void akku_end(int how) { if (saving()) { dirty = 1; if (screen == AKKU || screen == AKKUNOTE) screen = HOME; } sv.akku = (uint8_t)how; akku_low = 0; }
static void akku_second(void)                            /* once a second */
{
	int limit = sv.akku_from * 1024, sure = akku_n >= 10;
	if (call || screen == CAM || voice == 1) akku_rest = 30; else if (akku_rest) akku_rest--;
	if (akku_raw >= 0) { akku_lost = 0; if (!akku_rest) akku_count(); }
	else if (akku_n && ++akku_lost >= 30) { akku_n = akku_avg = 0; akku_show(-1, charging); }
	if (!charging) akku_cable = 0; else if (akku_cable < 5) akku_cable++;                /* a loose cable does not count */
	akku_low = limit && sure && !charging && akku_avg <= limit + 512 ? akku_low + 1 : 0;
	if (saving() && (!limit || akku_cable == 5 || (sure && akku_avg >= limit + 5 * 1024))) akku_end(0);
	if (sv.akku == 2 && (akku_cable == 5 || (akku_n >= 60 && akku_avg >= limit + 30 * 1024))) akku_end(0);         /* the second: it was charged while it was switched off */
	if (MIT_SPAREN && !sv.akku && akku_low >= 60 && !tdown && !rolling() && !filming && (akku_goes_on(screen) ? screen == HOME : screen != PAINT)) akku_begin();      /* never into a call, an alarm or the parent area */
}
static void akku_tick(void)
{
	if (ms / 1000 != akku_s) { akku_s = ms / 1000; akku_second(); }
	if (saving()) {
		if (!akku_goes_on(screen)) { screen = screen == PAINT ? SETUP : HOME; dirty = 1; }
		if ((screen == AKKU && ms - active_at > 20000) || (screen == AKKUNOTE && (locked() || ms - active_at > 60000))) { screen = HOME; dirty = 1; }
	} else if (akku_back && screen == HOME) {             /* full again: the child finds its page as it was, if it is still allowed */
		if (!locked() && !(akku_back == TASK && closed())) screen = akku_back;
		akku_back = HOME; active_at = ms; dirty = 1;
	}
}

/* ---------- the sign ----------
 * The only battery sign of the watch, 29 x 14 points. While the cable is in it has a bolt, white with a dark edge, so that it is clear on the filling and on the
 * empty part. Full and still at the cable: the bolt stays, all is green. line: the colour of the case, ground: what is behind it */
static void draw_battery(int x, int y, uint16_t line, uint16_t ground)
{
	int i = battery * 18 / 100, k, night = asleep(); if (i < 2) i = 2;      /* at night nothing is brighter than EMBER */
	rrect(x, y, 26, 14, 4, line); rect(x + 26, y + 4, 3, 6, line); rrect(x + 2, y + 2, 22, 10, 2, ground); rect(x + 4, y + 4, i, 6, charging && !night ? GREEN : line);
	for (k = 0; charging && k < 5; k++) {
		static const int8_t B[] = {3, -8, -5, 1, -1, 1, -3, 8, 5, -1, 1, -1}; int16_t p[12];
		for (i = 0; i < 12; i++) p[i] = (int16_t)(B[i] + (i & 1 ? y + 7 + (k == 0) - (k == 1) : x + 13 + (k == 2) - (k == 3)));
		poly(p, 6, k < 4 ? night ? 0 : INK : night ? EMBER : WHITE);
	}
}
/* In the row above the page, in the middle: there it is never cut off by the round corners, no finger aims at it, and its own dark ground makes it readable on every
 * colour, painting and photo. Always on the pages of has_sign(). While it charges on all pages that leave this row free */
static void akku_sign(void)
{
	int low = battery < 15 && !charging, night = asleep();
	if ((battery < 0 && !charging) || (saving() && screen == HOME) || !has_sign(screen)) return;
	rrect(100, -20, 41, 18, 9, night ? 0 : INK); draw_battery(106, -18, night ? low ? EMBER : ASH : low ? CORAL : WHITE, night ? 0 : INK);
}
static void akku_clock(void)                             /* the clock page of the saver */
{
	uint16_t c = asleep() ? EMBER : RGB(0x9A9AA6), s = asleep() ? EMBER : CORAL; char b[8];
	if (!MIT_SPAREN) return;
	rect(0, 0, W, H, 0); hm(b, hh, mi); text_big(120, 120, b, &F44, 14, c); fokus_line(182);
	if (battery >= 0 || charging) { draw_battery(197, 9, s, 0); if (battery >= 0) { put(num(b, battery), " %"); text(191, 16, b, &F18, s, 2); } }
}
static void akku_page(void)
{
	if (!MIT_SPAREN) return;
	char b[8];
	rect(0, 0, W, H, 0);
	if (screen == AKKUNOTE) {                             /* once, when the saver begins */
		const char *s = has_phone ? "Uhr und Anrufe gehen weiter." : "Uhr und Wecker gehen weiter.";
		rrect(65, 26, 102, 54, 12, MIST); rect(167, 43, 9, 20, MIST); rrect(71, 32, 90, 42, 7, 0); rrect(76, 37, 15, 32, 4, CORAL);
		text(120, 112, "Akku fast leer.", &F26, WHITE, 1); text(120, 145, "Bitte laden.", &F26, YELLOW, 1); text(120, 173, s, &F14, MIST, 1);
		rrect(60, 188, 120, 44, 20, GREEN); text(120, 210, "Gut", &F18, WHITE, 1); return;
	}
	hm(b, hh, mi); text(24, 22, b, &F26, WHITE, 0); text(216, 22, "Bitte laden.", &F18, YELLOW, 2);
	if (has_phone) { rrect(16, 42, 208, 62, 18, GREEN); handset(44, 73, WHITE, GREEN); text(136, 73, "Eltern anrufen", &F18, WHITE, 1); rrect(16, 112, 208, 62, 18, CORAL); text(120, 143, "SOS", &F26, WHITE, 1); }
	else wrap(120, 80, 204, 26, "Die Uhr spart Akku. Danach geht alles weiter.", &F18, MIST);
	rrect(16, 182, 208, 50, 18, PANEL); text(120, 207, "Für Eltern", &F18, MIST, 1);
}

/* ---------- input ---------- */
static int akku_tap(int x, int y)                        /* before all others, 1: done */
{
	(void)x;
	if (!saving()) return 0;
	if (screen == HOME) return 1;                         /* makes it lighter for a moment, nothing else */
	if (screen == AKKUNOTE) { screen = HOME; return 1; }
	if (screen != AKKU) return 0;
	if (y >= 178) ask_pin(0); else if (has_phone && y >= 38) { if (y < 108) screen = PEOPLE; else sos_ask(); }
	return 1;
}

/* ---------- the page for the parents ---------- */
static void akku_setup(void)
{
	if (!MIT_SPAREN) return;
	char b[16];
	put(num(b, sv.akku_from), " %"); row(0, "Akku sparen ab", sv.akku_from ? b : "nie");
	row(1, "Sparen", !sv.akku_from ? "aus" : sv.akku == 2 ? "aus bis Laden" : sv.akku ? "läuft" : "bereit");
	if (battery >= 0) put(num(b, battery), " %"); else put(b, "?");
	row(2, charging ? "Akku lädt" : "Akku jetzt", b); if (battery >= 0 || charging) draw_battery(104, 159, WHITE, PANEL);
	{ char c[40], *q = c; int y, m, d; if (restarts) q = put(num(q, (int)restarts), restarts > 1 ? " Neustarts" : " Neustart"); else q = put(q, "Kein Neustart");      /* by itself, after a fault */
	  if (restarts_since) { datum(restarts_since / 86400, &y, &m, &d); q = put(num(put(q, " seit "), d), ". "); put(q, MON[m]); }
	  text(12, 206, c, &F14, restarts ? YELLOW : MIST, 0); text(12, 226, "Version " OWL_VERSION, &F14, SLATE, 0); }
}
static void akku_setup_tap(int i)
{
	if (i == 0) { sv.akku_from = (uint8_t)((sv.akku_from + 10) % 40); akku_low = 0; }
	if (i == 1 && sv.akku_from) akku_end(sv.akku == 2 ? 0 : 2);
}
