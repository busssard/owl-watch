/* Host test: walks through the watch, checks the limits, writes screenshots as PPM. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stddef.h>
#include "../core/owl.c"
/* The sip of water comes every hour and would lie over the pages that other tests look at. So it is off there, and on where water is 1 */
static int water;
static void init_(uint32_t seed) { os_init(seed); if (!water) sv.at.every = 0; }
#define os_init init_
extern int glyph_lost;
static uint32_t T, M = 1000; static int shotn, bad;
static void go(uint32_t ds, uint32_t dm) { T += ds; M += dm; os_tick(T, M); }
static void at(int d, int h, int m) { T = (uint32_t)((9854 + d) * 86400 + h * 3600 + m * 60); go(0, 10); }  /* day 0: 24 Dec 2026 */
static void tapp(int x, int y) { os_touch(x, y, 1); os_touch(x, y, 0); go(0, 10); }
static void press(void) { os_home(1); go(0, 50); os_home(0); go(0, 10); }
static void home(void) { if (screen == HOME && up_from(HOME) == MENU) tapp(120, 100); else press(); }      /* from the clock to the menu it is a tap, there the button switches the light off */
static void hold(void) { os_home(1); go(0, 50); go(2, 2100); os_home(0); go(0, 10); }
#define CHECK(c) do { if (!(c)) { bad++; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)
/* the pages for 240 x 240 fill the rest of the glass with their first and last row */
static int band(int from, int k) { for (int i = 0; i < W * TOP; i++) if (glass[from * W + i] != glass[k * W + i % W]) return 0; return 1; }
static int banded(void) { return band(0, TOP) && band(TOP + H, TOP + H - 1); }
static void shot(const char *n) { char f[99]; if (!whole && ((battery < 0 && !charging) || (saving() && screen == HOME) || !has_sign(screen)) && !seite()) CHECK(banded()); sprintf(f, "build/%02d_%s.ppm", shotn++, n); FILE *o = fopen(f, "wb"); fprintf(o, "P6 240 %d 255\n", GLASS_H);
	for (int j = 0; j < W * GLASS_H; j++) { int c = glass[j], r = c >> 11, g = c >> 5 & 63, b = c & 31; fputc(r << 3 | r >> 2, o); fputc(g << 2 | g >> 4, o); fputc(b << 3 | b >> 2, o); } fclose(o); }
static void right(void) { if (app == KNOW) { tapp(120, 129 + answer * 44); CHECK(explaining()); tapp(120, 206); } else { tapp(answer * 78 + 40, 206); CHECK(picked == answer); go(1, 1000); } }
static void wrong(void) { int k = (answer + 1) % 3; if (app == KNOW) tapp(120, 129 + k * 44); else tapp(k * 78 + 40, 206); CHECK(picked != answer && explaining()); }
static double lum(int c) { double v[3] = {(c >> 11) / 31.0, (c >> 5 & 63) / 63.0, (c & 31) / 31.0}, l = 0; static const double k[] = {.2126, .7152, .0722}; for (int i = 0; i < 3; i++) l += k[i] * (v[i] <= .03928 ? v[i] / 12.92 : pow((v[i] + .055) / 1.055, 2.4)); return l; }
static double contrast(int a, int b) { double x = lum(a), y = lum(b); return x > y ? (x + .05) / (y + .05) : (y + .05) / (x + .05); }
/* a puzzle is only fair if exactly one answer fits: count it independently of the code that made it */
static int one_odd(void) { int who = -1; for (int k = 0; k < 3; k++) { int v[3]; for (int i = 0; i < 3; i++) v[i] = k == 0 ? qs[i] & 3 : k == 1 ? qs[i] >> 2 & 3 : qs[i] >> 4; int o = v[0] == v[1] && v[1] != v[2] ? 2 : v[0] == v[2] && v[1] != v[2] ? 1 : v[1] == v[2] && v[0] != v[1] ? 0 : -1; if (o >= 0) { if (who >= 0 && who != o) return -1; who = o; } } return who; }
static void goal(int x, int y) { while (screen != HOME) home(); home(); CHECK(screen == MENU); tapp(60, 60); if (screen == LEARN) tapp(x, y); }
static void pin1234(void) { tapp(40, 60); tapp(120, 60); tapp(200, 60); tapp(40, 115); }
static void keys(const char *k) { for (; *k; k++) { int i = (int)(strchr(KEYS, *k) - KEYS); tapp(i % 4 * 60 + 30, 72 + i / 4 * 48); } }
static void kon(int i) { int x, y, h; kon_box(i, &x, &y, &h); CHECK(ktab == (i >= NFAM)); tapp(x + 60, y + h / 2); }      /* a contact on the page of the telephone */
/* a field of the parents' menu by its name, also behind "Mehr" */
static void cell(const char *n)
{
	int f = 0, x, y, w; while (screen == PIN) go(0, 10); CHECK(screen == ELTERN || screen == T_MEHR); while (f < COUNT(FELD) && strcmp(FELD[f].name, n)) f++; CHECK(f < COUNT(FELD)); if (f == COUNT(FELD)) return;
	if (FELD[f].more && screen == ELTERN) cell("Mehr"); else if (!FELD[f].more && screen == T_MEHR) tapp(200, 20);
	CHECK(feld_box(f, &x, &y, &w)); tapp(x + w / 2, y + 23);
}
static int tried(void) { return sv.tried[0] + sv.tried[1] + sv.tried[2] + sv.tried[3]; }
/* a tool by its old place in the grid of twelve, wherever it is now */
#include "places.h"
static void tool(int x, int y) { int nr = PLACES[y / 60 * 3 + x / 80], k = 0; tool_save(sv.tools | 1u << nr); while (k < 99 && (tool_at(k) < 0 || KACHEL[tool_at(k)].nr != nr)) k++; CHECK(k < 99 && screen == TOOLS); tpage = k / 9; dirty = 1; go(0, 1); tapp(k % 3 * 80 + 40, k % 9 / 3 * 80 + 40); }
#define TOOL(x, y) do { while (screen != HOME) home(); home(); tapp(180, 180); CHECK(screen == TOOLS); tool(x, y); } while (0)
static void tool(int x, int y);
#include "test_termine.h"
static void settle(void) { for (int i = 0; i < 120; i++) go(0, 33); }
/* all parts that are to be sent: how many, their points together, and the box around them */
static int bx0, by0, bx1, by1; static int areas(void) { int x, y, w, h, n = 0; bx0 = by0 = 999; bx1 = by1 = -999; while (os_area(&x, &y, &w, &h)) { CHECK(x >= 0 && y >= -TOP && w > 0 && h > 0 && x + w <= W && y + h <= H + TOP); n += w * h; if (x < bx0) bx0 = x; if (y < by0) by0 = y; if (x + w > bx1) bx1 = x + w; if (y + h > by1) by1 = y + h; } return n; }
static uint16_t panel[W * GLASS_H];                      /* what the screen of a watch shows that only gets the parts */
static int send(void) { int x, y, w, h, n = 0; if (!os_dirty()) return 0; while (os_area(&x, &y, &w, &h)) { n += w * h; for (; h--; y++) memcpy(panel + (y + TOP) * W + x, os_fb() + (y + TOP) * W + x, (size_t)w * 2); } return n; }
static int same(void) { static uint16_t keep[W * GLASS_H]; send(); int ok = !memcmp(panel, glass, sizeof glass); memcpy(keep, glass, sizeof glass); dirty = 1; go(0, 0); ok &= !memcmp(keep, glass, sizeof glass); send(); return ok; }   /* the parts were enough, and drawing everything again changes nothing */
#include "test_hoeren.h"
#include "test_farbcode.h"
#include "test_akku.h"
#include "test_zusammen.h"
#include "test_seiten.h"
#include "test_zeiten.h"
#include "test_kontakte.h"
#include "test_nacht.h"
#include "test_fokus.h"
#include "test_wieder.h"
#include "test_alltag.h"
int main(void)
{
	/* TEIL=1 to 13 runs one part alone, sim/run.py runs all of them side by side */
	int part = getenv("TEIL") ? atoi(getenv("TEIL")) : 0; setvbuf(stdout, 0, _IOLBF, 0); shotn = part * 1000;
	if (part > 1) { os_init(5); os_camera(1); at(0, 10, 0); settime_open(0); screen = HOME; }      /* a date for the page that sets the clock, some tests open it directly */
	#define TEIL(n) if (!part || part == (n))
	TEIL(1) {
	os_init(12345); os_camera(1);
	at(0, 10, 8); CHECK(wd == 3 && dd == 24 && mo == 11 && yy == 2026); shot("home"); at(0, 15, 42); shot("home_tag"); at(0, 18, 20); shot("home_abend");
	/* sleep mode 20 to 8: only a clock */
	at(0, 20, 0); shot("schlaf"); tapp(120, 120); CHECK(screen == HOME); home(); CHECK(screen == NLIGHT && os_light() == 0); shot("nachtlicht"); tapp(60, 60); CHECK(screen == HOME); home(); go(61, 61000); CHECK(screen == HOME); at(1, 7, 59); tapp(60, 60); CHECK(screen == HOME); at(1, 8, 0); tapp(60, 60); CHECK(screen == MENU); shot("menu"); tapp(60, -22); CHECK(screen == LEARN); home(); tapp(180, 261); CHECK(screen == TOOLS); home(); tapp(60, 262); tapp(60, -23); tapp(240, 60); CHECK(screen == MENU);      /* above and below the page is its edge, outside of the glass is nothing */
	/* learning */
	tapp(60, 60); CHECK(screen == LEARN); shot("lernen"); tapp(60, 60); CHECK(app == CLOCK); shot("uhr"); wrong(); shot("uhr_hilfe"); tapp(120, 206); CHECK(sv.pos == 1); right(); CHECK(sv.pos == 2);
	goal(180, 60); CHECK(app == NUMBERS); shot("rechnen"); wrong(); shot("rechnen_hilfe"); home(); CHECK(sv.pos == 3);
	goal(60, 180); CHECK(app == WORDS); shot("woerter"); wrong(); shot("woerter_hilfe"); tapp(120, 206);
	goal(180, 180); CHECK(app == KNOW); shot("wissen"); wrong(); shot("wissen_hilfe"); tapp(120, 206); CHECK(sv.pos == 5); right(); right(); right(); CHECK(screen == DONE && sv.rounds == 1); shot("fertig");
	home(); home(); shot("menu_pause"); tapp(60, 60); CHECK(screen == WAIT); shot("pause"); go(31 * 60, 10); CHECK(screen == HOME);
	for (int r = 0; r < 2; r++) { goal(180, 180); for (int i = 0; i < 8; i++) right(); CHECK(screen == DONE); go(31 * 60, 10); }
	CHECK(day_full()); goal(60, 60); CHECK(screen == WAIT); shot("genug");
	/* plan, tools */
	home(); home(); tapp(180, 60); CHECK(screen == DAY); shot("tag"); home(); CHECK(screen == MENU); tapp(180, 180); CHECK(screen == TOOLS); shot("werkzeug");
	tool(40, 30); CHECK(screen == ALARMS); tapp(60, 70); CHECK(screen == ALARMSET); tapp(172, 72); shot("wecker_stellen"); CHECK(sv.al[0].h == 7 && sv.al[0].m == 5); tapp(200, 20); CHECK(screen == ALARMS && sv.al[0].mode == 2); shot("wecker");
	at(2, 7, 4); CHECK(os_alarm() == 0 && screen == HOME); at(2, 7, 5); CHECK(screen == RING && os_alarm() == 2); shot("klingelt"); tapp(120, 198); CHECK(screen == HOME && !os_alarm()); go(20, 20000); CHECK(!os_alarm()); at(3, 7, 4); at(3, 7, 5); CHECK(os_alarm()); go(121, 121000); CHECK(!os_alarm()); sv.al[0].mode = 0;
	at(3, 10, 0); home(); tapp(180, 180); tool(120, 150); CHECK(screen == CALC); keys("12x12="); CHECK(cur == 144); keys("C7/2="); CHECK(cur == 3 && rem_ == 1); shot("rechner"); keys("C9999999x99999="); CHECK(calc_err == 1); keys("C5/0="); CHECK(calc_err == 2); keys("C3-10="); CHECK(cur == -7); keys("C2+3x4="); CHECK(cur == 20); keys("C8+"); keys("="); CHECK(cur == 8); keys("5"); CHECK(cur == 5);
	home(); tool(200, 150); CHECK(screen == CAL); tapp(222, 19); CHECK(cm == 0 && cy == 2027); tapp(18, 19); tapp(18, 19); CHECK(cm == 10); home(); tool(40, 210); CHECK(screen == LIGHT && os_light() == 2 && os_torch()); go(121, 121000); CHECK(screen == LIGHT && os_torch()); go(180, 180000); CHECK(screen == HOME && !os_torch() && !os_shines()); CHECK(os_light() == 2); CHECK(os_light() == 2);
	CHECK(!strcmp(fest(2027, 2, 28), "Ostersonntag") && !strcmp(fest(2026, 3, 6), "Ostermontag") && !strcmp(fest(2027, 4, 16), "Pfingsten"));
	/* camera: ten minutes a day, then closed */
	home(); tapp(60, 180); CHECK(screen == CAM); shot("kamera"); CHECK(os_camera_side() == 0); tapp(50, 20); CHECK(os_camera_side() == 1 && !shots()); shot("kamera_zu_mir"); tapp(120, 208); CHECK(shots() == 1 && sv.shot[0].seed >= SELF); tapp(200, 208); shot("bild_von_mir"); tapp(120, 208); CHECK(!shots()); while (screen != CAM) home(); tapp(50, 20); CHECK(os_camera_side() == 0); tapp(120, 208); CHECK(shots() == 1); tapp(40, 208); tapp(120, 208); CHECK(filming); tapp(50, 20); CHECK(filming && os_camera_side() == 0);     /* not in the middle of a film */ go(3, 3000); shot("film"); for (int i = 0; i < 14; i++) go(1, 1000); CHECK(!filming && shots() == 2 && sv.shot[0].secs == 15);
	tapp(200, 208); CHECK(screen == GALLERY); shot("bilder"); tapp(120, 90); CHECK(playing); tapp(207, 208); CHECK(view == 1); shot("foto"); tapp(120, 208); CHECK(shots() == 1); home(); CHECK(screen == CAM);
	{ int s = 0; while (screen == CAM && s < 2000) { go(1, 1000); active_at = ms; s++; if (s == 100) tapp(50, 20); }      /* both cameras share the minutes */
	  CHECK(sv.cam_used == 600 && screen == MENU); } shot("menu_kamera_zu"); tapp(60, 180); CHECK(screen == MENU); at(4, 10, 0); CHECK(cam_left() == 600);
	/* parent area */
	hold(); CHECK(screen == PIN); shot("pin"); tapp(40, 60); tapp(40, 60); tapp(40, 60); tapp(40, 60); CHECK(screen == PIN && pinbad); pin1234(); CHECK(screen == ELTERN); shot("eltern"); cell("Lernen"); CHECK(screen == SETUP && setpage == 0); shot("eltern_lernen"); tapp(200, 20); cell("Grenzen"); CHECK(setpage == 1); shot("eltern_grenzen");
	tapp(120, 60); CHECK(sv.sleep == 2 && asleep()); home(); CHECK(screen == ELTERN); home(); CHECK(screen == HOME); tapp(60, 60); CHECK(screen == HOME); shot("schlaf_jetzt"); hold(); pin1234(); cell("Grenzen"); CHECK(screen == SETUP); tapp(120, 60); CHECK(sv.sleep == 0 && !asleep()); at(4, 22, 0); tapp(60, 20); CHECK(screen == SETUP); home(); CHECK(screen == ELTERN); home(); home(); CHECK(screen == MENU); sv.sleep = 2; sv.sleep_until = now + 3600; go(1, 10); CHECK(screen == HOME); go(3600, 10); CHECK(sv.sleep == 1);
	at(5, 10, 0); hold(); pin1234(); cell("Bericht"); CHECK(screen == REPORT); shot("bericht"); tapp(200, 20); CHECK(screen == ELTERN); tapp(120, 25); CHECK(screen == SETTIME && !st_free); shot("uhr_stellen"); tapp(180, 205); tapp(200, 20); { uint32_t n = os_new_time(); CHECK(n == T - T % 60 + 3600); CHECK(!os_new_time() && screen == ELTERN); }
	cell("PIN ändern"); CHECK(screen == PIN && pinmode); tapp(120, 210); tapp(120, 210); tapp(120, 210); tapp(200, 160); CHECK(sv.pin[3] == 9 && sv.pin[0] == 0 && screen == ELTERN); home(); home(); tapp(180, 180); tool(200, 210); CHECK(screen == OPTS); shot("einstellungen");
	at(6, 10, 0); CHECK(sv.rounds == 0 && !tried());
	{ static uint8_t keep[32768]; CHECK(os_save_size() < (int)sizeof keep); int n = os_save_size(); memcpy(keep, os_save(), (size_t)n); os_init(7); memcpy(os_save(), keep, (size_t)n); CHECK(os_loaded() && sv.pin[3] == 9); os_save()[0] ^= 1; CHECK(!os_loaded() && sv.pin[3] == 4); }
	{ /* PIN: three free tries, then waiting. A restart and a turned back clock must not help */
	  #define BADPIN() do { for (int q = 0; q < 4; q++) tapp(40, 60); } while (0)
	  static uint8_t kk[32768]; int nn = os_save_size(); at(6, 11, 0); while (screen != HOME) home(); hold(); CHECK(screen == PIN); for (int q = 0; q < 3; q++) { sv.pin[0] = 9; BADPIN(); } CHECK(pin_wait() == 60); shot("pin_warten"); sv.pin[0] = 1; sv.pin[1] = 2; sv.pin[2] = 3; sv.pin[3] = 4;
	  pin1234(); CHECK(screen == PIN); go(30, 30000); pin1234(); CHECK(screen == PIN); memcpy(kk, os_save(), (size_t)nn); os_init(3); memcpy(os_save(), kk, (size_t)nn); CHECK(os_loaded()); go(1, 10); hold(); pin1234(); CHECK(screen == PIN); go(30, 30000); CHECK(!pin_wait()); BADPIN(); CHECK(pin_wait() == 300); go(301, 60000); BADPIN(); CHECK(pin_wait() == 900); go(901, 60000); BADPIN(); CHECK(pin_wait() == 3600 && sv.pin_today == 6); { uint32_t keep_t = T; T = 86400; go(0, 10); CHECK(pin_wait() == 3600); T = keep_t; } sv.pin_until = 0; go(0, 10); if (screen != PIN) { while (screen != HOME) home(); hold(); } pin1234(); CHECK(screen == ELTERN && !sv.pin_bad); cell("Bericht"); CHECK(screen == REPORT); sv.pin_today = 6; dirty = 1; go(0, 1); shot("bericht_pin"); while (screen != HOME) home(); }
	{ /* telephone: hidden without network hardware */
	  static uint32_t pk[4096]; FILE *kf = fopen("build/test_inhalt.bin", "rb"); CHECK(kf != 0); if (kf) { size_t kn = fread(pk, 1, sizeof pk, kf); fclose(kf); CHECK(!os_content(pk, (uint32_t)kn - 4)); pk[30] ^= 1; CHECK(!os_content(pk, (uint32_t)kn)); pk[30] ^= 1; CHECK(os_content(pk, (uint32_t)kn)); }
	  at(6, 12, 0); while (screen != HOME) home(); home(); shot("menu_ohne_telefon"); tapp(60, 210); CHECK(screen == CAM); home(); os_phone(1); dirty = 1; go(0, 1); shot("menu_telefon"); tapp(120, 214); CHECK(screen == PEOPLE); shot("telefon");
	  kon(2); CHECK(screen == CALL && os_call_want() == 1 && !strcmp(os_call_number(), "+491510000003")); shot("anruf"); os_call_event(1); for (int i = 0; i < 100; i++) go(1, 1000); CHECK(sv.talk == 100); shot("gespraech"); home(); CHECK(screen == CALL); tapp(120, 205); CHECK(!os_call_want() && screen == HOME);
	  home(); tapp(120, 214); kon(3); os_call_event(1); for (int i = 0; i < 2000 && call; i++) go(1, 1000); CHECK(sv.talk == 1800 && !call); home(); tapp(120, 214); shot("telefon_zeit_um"); kon(2); CHECK(screen == PEOPLE && !call); kon(0); CHECK(call == 1); os_call_event(1); for (int i = 0; i < 4000; i++) go(1, 1000); CHECK(call == 2 && sv.talk == 1800); os_call_event(2); CHECK(!call);
	  CHECK(!os_call_incoming("+491510000003") && !os_call_incoming("+4915199999999") && !os_call_incoming("") && !os_call_incoming("+49151000000")); CHECK(os_call_incoming("+491510000001") && screen == CALL && os_alarm()); go(0, 10); shot("anruf_kommt"); tapp(180, 205); CHECK(os_call_want() == 2); tapp(120, 205);
	  at(6, 21, 0); CHECK(asleep() && screen == HOME); home(); CHECK(screen == NLIGHT); shot("nachtlicht_telefon"); tapp(120, 198); CHECK(screen == PEOPLE); shot("telefon_nachts"); go(1, 1000); CHECK(screen == PEOPLE); kon(2); CHECK(!call); kon(0); CHECK(call == 1); go(1, 1000); CHECK(screen == CALL); tapp(120, 205); CHECK(!os_call_incoming("+491510000004") && os_call_incoming("+491510000002")); tapp(60, 205);
	  /* SOS: keep holding the button, even at night. Five seconds to cancel, then one parent after the other */
	  os_home(1); go(0, 50); go(2, 2100); CHECK(screen == PIN); go(3, 3000); CHECK(screen == SOS); shot("sos"); os_home(0); go(1, 1000); CHECK(screen == SOS); tapp(120, 200); CHECK(screen == HOME && !call);
	  os_home(1); go(0, 50); go(2, 2100); go(3, 3000); os_home(0); go(5, 5000); CHECK(call == 1 && !strcmp(os_call_number(), "+491510000001")); go(0, 10); shot("sos_ruft"); go(31, 31000); CHECK(!strcmp(os_call_number(), "+491510000002")); os_call_event(3); CHECK(!strcmp(os_call_number(), "+491510000001")); os_call_event(1); go(3, 3000); shot("sos_spricht"); tapp(180, 205); CHECK(!strcmp(os_call_number(), "+491510000002")); { int k = 0; while (call && k < 20) { os_call_event(3); k++; } CHECK(k == 3); }
	  at(7, 6, 59); sv.al[0].mode = 2; sv.al[0].h = 7; sv.al[0].m = 0; CHECK(os_call_incoming("+491510000001")); os_touch(180, 205, 1); os_touch(180, 205, 0); go(0, 10); at(7, 7, 0); CHECK(screen == CALL && call == 2); os_call_event(2); CHECK(screen == RING); tapp(120, 198); sv.al[0].mode = 0; os_phone(0); ct = (const uint8_t *)INHALT; }
	{ /* clock faces */
	  at(7, 10, 8); while (screen != HOME) home(); sv.shot[0].used = 1; sv.shot[0].seed = 13; for (int f = 0; f < FACES; f++) { int k = 0; sv.painted = 1; for (int i = 0; i < FP * FPH / 2; i++) sv.paint[i] = (uint8_t)((i / 5 % 8) | (i / 160 % 8) << 4); sv.face = (uint8_t)f; sv.face_shot = sv.shot[0]; at(7, 10, 8 + 0); dirty = 1; go(0, 1); { char nm[30]; sprintf(nm, "zifferblatt_%02d", f); shot(nm); } (void)k; }
	  /* on every plain colour: the light edge or the dark core must stand out. 3:1 is the usual limit for large signs (WCAG 1.4.11) */
	  { double worst = 99; const int cores[] = {INK, SAFE_H, SAFE_M}; for (int c = 0; c < 65536; c++) for (int k = 0; k < 3; k++) { double x = contrast(c, WHITE), y = contrast(c, cores[k]), m = x > y ? x : y; if (m < worst) worst = m; } printf("clock on a painting or photo: worst contrast %.2f to 1 over all 65536 colours, core against edge %.2f, %.2f, %.2f\n", worst, contrast(INK, WHITE), contrast(SAFE_H, WHITE), contrast(SAFE_M, WHITE)); CHECK(worst >= 3); }
	  sv.face = 0; sv.face_day = 0; sv.painted = 0; sv.face_shot.used = 0; for (int i = 0; i < FP * FPH / 2; i++) sv.paint[i] = 0; TOOL(200, 210); CHECK(screen == OPTS); shot("einstellungen_neu"); tapp(120, 160); CHECK(screen == FACE); tapp(214, 218); CHECK(fview == 1); shot("zifferblatt_wahl"); tapp(26, 218); CHECK(fview == 0); tapp(26, 218); CHECK(fview == 11); tapp(26, 218); CHECK(fview == 9); tapp(120, 218); CHECK(sv.face == 9 && screen == HOME && face_locked());
	  TOOL(200, 210); tapp(120, 160); tapp(26, 218); shot("zifferblatt_gesperrt"); tapp(120, 218); CHECK(sv.face == 9 && screen == FACE); at(8, 10, 0); TOOL(200, 210); tapp(120, 160); tapp(26, 218); tapp(120, 218); CHECK(sv.face == 8);
	  while (screen != HOME) home(); hold(); pin1234(); cell("Zifferblatt"); CHECK(screen == SETUP && setpage == 6); shot("eltern_zifferblatt"); tapp(120, 60); CHECK(screen == PAINT && !ptools); shot("malen_leer");
	  tapp(212, 212); CHECK(ptools && !sv.painted); shot("malen_werkzeug"); tapp(210, 128); CHECK(pcol == 3 && !ptools); os_touch(20, 80, 1); for (int i = 0; i < 200; i += 9) os_touch(20 + i, 100 + isin(i * 4) * 80 / 16384, 1); os_touch(300, 300, 1); os_touch(0, 0, 0); go(0, 10); CHECK(sv.painted);
	  tapp(212, 212); tapp(40, 216); CHECK(ptools && pthick == 2); tapp(90, 170); CHECK(pcol == 5 && !ptools); { os_dirty(); os_touch(60, 150, 1); go(0, 10); CHECK(os_dirty()); os_touch(64, 152, 1); go(0, 10); CHECK(os_dirty()); CHECK(areas() < 1500); os_touch(150, 170, 1); os_touch(150, 170, 0); }
	  CHECK((sv.paint[(111 * FP + 0) / 2] & 7) == 0); dirty = 1; go(0, 1); send(); os_touch(2, 258, 1); os_touch(120, 260, 1); os_touch(120, 260, 0); CHECK((sv.paint[(140 * FP + 20) / 2] & 7) == 5 && glass[(GLASS_H - 2) * W + 60] == RGB(PALETTE[5])); os_touch(60, -22, 1); os_touch(180, -20, 1); os_touch(180, -20, 0); CHECK((sv.paint[60 / 2] & 7) == 5 && glass[120] == RGB(PALETTE[5]) && glass[120] != glass[TOP * W + 120]); send(); CHECK(!memcmp(panel, glass, sizeof glass)); shot("malen");
	  tapp(212, 212); tapp(118, 216); CHECK(psure && sv.painted); tapp(120, 50); CHECK(!ptools && sv.painted); tapp(212, 212); tapp(198, 216); CHECK(screen == SETUP); sv.face = 10; while (screen != HOME) home(); shot("zifferblatt_gemalt"); CHECK(whole); for (int i = 0; i < FP; i++) CHECK(glass[i * 2] == RGB(PALETTE[sv.paint[i / 2] >> i % 2 * 4 & 7]) && glass[(GLASS_H - 1) * W + i * 2 + 1] == RGB(PALETTE[sv.paint[((FPH - 1) * FP + i) / 2] >> i % 2 * 4 & 7])); sv.face = 0; sv.painted = 0; }
	{ /* drawing must feel direct: a stroke sends only the points around it, and never draws the whole picture again */
	  int w, most = 0; at(6, 13, 30); TOOL(200, 90); CHECK(screen == NOTE); go(0, 10); os_dirty(); os_touch(40, 60, 1); go(0, 15); CHECK(os_dirty()); w = areas(); CHECK(w <= 36 + 48 * 48);      /* the pen, and the round button that steps aside */
	  for (int i = 1; i <= 40; i++) { uint16_t mark = fb[239 * W]; fb[239 * W] = 0x1234; os_touch(40 + i * 4, 60 + i, 1); go(0, 15); CHECK(fb[239 * W] == 0x1234); fb[239 * W] = mark; CHECK(os_dirty()); w = areas(); if (w > most) most = w; CHECK(!os_dirty()); }
	  os_touch(200, 100, 0); go(0, 15); printf("drawing: at most %d points per step instead of %d\n", most, W * GLASS_H); CHECK(most < 200); go(0, 15); os_dirty(); tapp(212, 212); CHECK(ntools); CHECK(os_dirty()); CHECK(areas() == W * GLASS_H); tapp(120, 50); CHECK(!ntools); for (int i = 0; i < NW * NH / 4; i++) sv.note[0][i] = 0; note_col = 1; }
	{ /* the notes fill the whole glass */
	  CHECK(screen == NOTE); dirty = 1; go(0, 0); CHECK(whole); send(); os_touch(10, -22, 1); os_touch(200, -22, 1); os_touch(200, 183, 1); os_touch(200, 261, 1); os_touch(200, 261, 0); go(0, 5); CHECK(send() > 0 && !memcmp(panel, glass, sizeof glass) && same()); CHECK(glass[100] == RGB(NCOL[1]) && glass[(GLASS_H - 1) * W + 200] == RGB(NCOL[1]) && (sv.note[note_page][((NH - 1) * NW + 100) / 4] & 3) == 1 && glass[(GLASS_H - 1) * W] == RGB(NCOL[0])); shot("notiz_rand");
	  for (int i = 0; i < NW * NH / 4; i++) sv.note[note_page][i] = 0; dirty = 1; go(0, 0); }
	{ /* dice: only shaking on this page counts, every side equally often */
	  at(6, 14, 0); while (screen != HOME) home(); os_shake(); CHECK(screen == HOME && !os_wants_shake()); TOOL(120, 210); CHECK(screen == DICE && os_wants_shake()); shot("wuerfel_neu"); os_shake(); go(0, 300); shot("wuerfel_rollt"); settle(); CHECK(thrown[0] >= 1 && thrown[0] <= 6); shot("wuerfel_w6");
	  for (int k = 0; k < 6; k++) { int cnt[21] = {0}, n = 0; double chi = 0; static const double lim[] = {16.3, 20.5, 24.3, 27.9, 31.3, 43.8}; rnd_s = 2026u + (uint32_t)k; /* the same throws, whatever was tested before */ tapp(k * 40 + 20, 176); CHECK(sv.die == k && !has_throw); while (n < 60000) { go(0, 701 + (int)rnd(90)); os_shake(); for (int j = 0; j < NDICE; j++, n++) { CHECK(thrown[j] >= 1 && thrown[j] <= SIDES[k]); cnt[thrown[j]]++; } } for (int j = 1; j <= SIDES[k]; j++) { double e = 60000.0 / SIDES[k]; chi += (cnt[j] - e) * (cnt[j] - e) / e; } printf("W%d: 60000 throws, chi square %.1f (limit %.1f)\n", SIDES[k], chi, lim[k]); CHECK(chi < lim[k]); settle(); go(0, 1); char nm[20]; sprintf(nm, "wuerfel_%d", SIDES[k]); shot(nm); }
	  tapp(206, 218); CHECK(sv.dice == 2); tapp(120, 60); settle(); shot("wuerfel_zwei"); tapp(206, 218); tapp(120, 60); settle(); shot("wuerfel_drei"); tapp(206, 218); CHECK(sv.dice == 4); tapp(120, 60); { int a = thrown[0]; tapp(120, 60); CHECK(a == thrown[0]); } settle(); shot("wuerfel_vier"); tapp(206, 218); tapp(206, 218); CHECK(sv.dice == 5);
	  /* the button "Resultat": only with two dice or more that lie still, a tap there throws nothing, the next throw hides the sum */
	  for (int k = 1; k < 6; k += 4) for (int n = 1; n <= NDICE; n++) { int t[NDICE]; char nm[24]; tapp(k * 40 + 20, 176); while (sv.dice > n) tapp(34, 218); while (sv.dice < n) tapp(206, 218); CHECK(!has_throw && !result_at(120, 130)); tapp(120, 60); CHECK(has_throw == 1 && !dice_sum && !result_at(120, 130)); settle(); CHECK(has_throw == 2 && result_at(120, 130) == (n > 1));
	    if (n == 1) { tapp(120, 130); CHECK(has_throw == 1); settle(); continue; }
	    for (int i = 0; i < n; i++) CHECK(dbox[i][1] >= -TOP && dbox[i][0] >= 0 && dbox[i][2] <= W && dbox[i][3] < RESY); for (int i = 0; i < n; i++) for (int j = 0; j < i; j++) CHECK(dbox[i][0] >= dbox[j][2] || dbox[j][0] >= dbox[i][2] || dbox[i][1] >= dbox[j][3] || dbox[j][1] >= dbox[i][3]);
	    sprintf(nm, "resultat_W%d_%d", SIDES[k], n); shot(nm); memcpy(t, thrown, sizeof t); tapp(120, 130); CHECK(dice_sum && has_throw == 2 && !memcmp(t, thrown, sizeof t) && same()); sprintf(nm, "resultat_W%d_%d_summe", SIDES[k], n); shot(nm); tapp(120, 130); CHECK(dice_sum && has_throw == 2 && !memcmp(t, thrown, sizeof t));
	    os_back_time(300000); os_dark(1); go(60, 60000); os_dark(0); go(0, 10); CHECK(screen == DICE && dice_sum && has_throw == 2 && !memcmp(t, thrown, sizeof t)); os_back_time(0);
	    tapp(20, 130); CHECK(has_throw == 1 && !dice_sum); settle(); CHECK(!dice_sum); os_touch(70, 130, 1); os_touch(170, 130, 1); os_touch(170, 130, 0); CHECK(has_throw == 1 && !dice_sum); settle(); tapp(120, 130); CHECK(dice_sum); }
	  home(); CHECK(screen == TOOLS);
	  /* the dice follow the hand. The samples come every 25 ms, however slow the screen is */
	  #define QUIET(n, d) do { for (int q_ = 0; q_ < (n); q_++) { M += (d); os_motion(20 * (q_ & 1), -10, 1000, M); go(0, 0); } } while (0)
	  TOOL(120, 210); while (sv.dice > 3) tapp(34, 218); QUIET(40, 25); CHECK(!has_throw);
	  for (int d = 25; d <= 40; d += 15) for (int len = 1; len * d <= 80; len++) { for (int i = 0; i < len; i++) { M += (uint32_t)d; os_motion(1500, 0, 1000, M); go(0, 0); } QUIET(20, (uint32_t)d); CHECK(!has_throw); }      /* one bump throws nothing */
	  for (int i = 0; i < 6; i++) { M += 25; os_motion(i % 3 ? 0 : 1500, 0, 1000, M); QUIET(19, 25); } CHECK(!has_throw);                                                         /* and steps do not either */
	  for (int hz = 3; hz <= 5; hz++) for (int mg = 1500; mg <= 2000; mg += 250) { int begin = -1; for (int i = 1; i <= 20; i++) { M += 25; os_motion((int)(mg * sin(i * .025 * hz * 6.2832)), 0, 1000, M); go(0, 0); if (has_throw && begin < 0) begin = i * 25; } CHECK(begin > 0); if (mg == 1750) printf("shaking with 1.75 g, %d times a second: the dice fly after %d ms\n", hz, begin); QUIET(200, 25); CHECK(has_throw == 2); has_throw = 0; dirty = 1; go(0, 0); }
	  { /* every picture: the parts sent are enough, the rest of the page is untouched. All kinds, one to five dice */
	    int pairs = 0, deep = 0;
	    for (int k = 0; k < 6; k++) for (int n = 1; n <= NDICE; n++) { static uint16_t page[W * GLASS_H]; int most = 0, sum = 0, cnt = 0, lowest = 999; sv.die = (uint8_t)k; sv.dice = (uint8_t)n; has_throw = 0; dirty = 1; go(0, 0); send(); memcpy(page, glass, sizeof glass);
	      for (int i = 0; i < 160; i++) { M += 25; os_motion(i < 60 ? (int)(1750 * sin(i * .6)) : 0, i < 60 ? (int)(1500 * sin(i * .45 + 1)) : 300, 900, M); if (i % 3 == 0) { go(0, 0); int a = send(); if (a && has_throw == 1) { if (a > most) most = a; sum += a; cnt++; } CHECK(!memcmp(panel, glass, sizeof glass)); CHECK(!memcmp(page + (TOP + TABLE + 2) * W, glass + (TOP + TABLE + 2) * W, (H + TOP - TABLE - 2) * W * 2)); if (has_throw == 1) for (int q = 0; q < n; q++) { CHECK(dpx[q] >= reach() * 16 && dpx[q] <= (W - reach()) * 16 && dpy[q] <= (TABLE - reach()) * 16 && dpy[q] >= (reach() - TOP) * 16); if (dbox[q][1] < lowest) lowest = dbox[q][1]; for (int z = 0; z < q; z++) { pairs++; double dx = (dpx[q] - dpx[z]) / 16., dy = (dpy[q] - dpy[z]) / 16.; deep += dx * dx + dy * dy < 2. * fly_r() * fly_r(); } } if (i % 12 == 0) CHECK(same()); } }
	      CHECK(has_throw == 2 && same() && lowest >= -TOP); if (k == 1) printf("%d W6: %d points a picture, at most %d, instead of %d\n", n, sum / cnt, most, W * GLASS_H); if (k == 0 && n == 3) shot("wuerfel_ruhe"); } printf("two dice cover each other by a third in %.1f of 100 pictures\n", 100. * deep / pairs); CHECK(deep * 20 < pairs); }
	  { /* how fast: from one side to the other, and how soon they turn with the hand */
	    int cross = 0, crosses = 0, turns = 0, late = 0; sv.die = 1; sv.dice = 1; has_throw = 0; dirty = 1; go(0, 0);
	    for (int hz = 3; hz <= 5; hz++) { int side = 0, left = 0, sg = 0, tn = 0; for (int i = 1; i < 1200; i++) { int f = (int)(1750 * sin(i * .005 * hz * 6.2832)), s = f > 0 ? -1 : 1; M += 5; if (i % 5 == 0) os_motion(f, 0, 1000, M); go(0, 0); if (has_throw != 1) continue; if (s != sg) { sg = s; tn = i; } if (tn && dvx[0] * s > 0) { turns++; late += (i - tn) * 5; tn = 0; }
	        int e = reach() * 16 + 40, at_ = dpx[0] < e ? -1 : dpx[0] > W * 16 - e ? 1 : 0; if (at_ && side && at_ != side) { cross += (i - left) * 5; crosses++; } if (at_) { side = at_; left = i; } } QUIET(200, 25); }
	    CHECK(crosses > 10); if (crosses) { printf("1.75 g: a die crosses the table in %d ms, and turns %d ms after the hand\n", cross / crosses, late / turns); CHECK(cross / crosses >= 120 && cross / crosses <= 320 && late / turns <= 100); } }
	  { /* a screen that needs 300 ms for a picture must not change the flight */
	    static int way[2][64][7]; static const uint32_t start = 50000000; const uint32_t was = M;
	    for (int slow = 0; slow < 2; slow++) { M = active_at = start; go(0, 0); sv.die = 1; sv.dice = 3; has_throw = mhave = 0; rnd_s = 4711; dirty = 1; go(0, 0); for (int i = 1; i <= 204; i++) { M = start + (uint32_t)i * 25; os_motion(i < 100 ? (int)(1750 * sin(i * .6)) : 30, i < 100 ? (int)(1200 * sin(i * .5 + 1)) : 200, 950, M); if (!slow || i % 12 == 0) go(0, 0); if (i % 12 == 0) { int *q = way[slow][i / 12]; for (int k = 0; k < 3; k++) { q[2 * k] = dpx[k]; q[2 * k + 1] = dpy[k]; } q[6] = has_throw; } } CHECK(has_throw == 2); for (int k = 0; k < 3; k++) way[slow][60][k] = thrown[k]; }
	    int far_ = 0, flew = 0; for (int i = 1; i <= 13; i++) for (int k = 0; k < 6; k++) { int d = abs(way[0][i][k] - way[1][i][k]) / 16; if (d > far_) far_ = d; if (i > 1) flew += abs(way[1][i][k] - way[1][i - 1][k]) / 16; } printf("300 ms for a picture: at most %d pixels beside the way with 25 ms, of %d pixels flown\n", far_, flew); CHECK(far_ <= 2 && flew > 1000 && !memcmp(way[0][60], way[1][60], sizeof way[0][60])); M = active_at = was + 100000; go(0, 0); }
	  { while (screen != DICE) TOOL(120, 210); sv.dice = 3; sv.die = 5; has_throw = 0; dirty = 1; go(0, 0); shot("wuerfel_flug0"); for (int i = 0; i < 24; i++) { M += 25; os_motion(i / 5 % 2 ? 1800 : -1800, i / 7 % 2 ? 900 : -900, 1000, M); go(0, 0); if (i % 4 == 3 && i > 3) shot("wuerfel_flug"); }
	    QUIET(120, 25); CHECK(has_throw == 2); int a = thrown[0]; QUIET(30, 25); CHECK(a == thrown[0] && has_throw == 2); }
	  { os_touch(60, 60, 1); go(0, 20); os_touch(180, 70, 1); go(0, 20); os_touch(180, 70, 0); CHECK(has_throw == 1 && dvx[0] > 300); settle(); CHECK(has_throw == 2 && same()); M += 25; os_motion(3000, 0, 0, M); home(); os_motion(-3000, 0, 0, M + 9); CHECK(screen == TOOLS); while (sv.dice > 1) sv.dice--; } }
	{ /* timer, stopwatch, steps, school bag, notes, voice memo */
	  
	  at(6, 15, 0); TOOL(120, 30); CHECK(screen == TIMER); shot("timer"); tapp(200, 210); CHECK(sv.timer_s == 360); tapp(30, 210); tapp(30, 210); CHECK(sv.timer_s == 240); tapp(120, 210); CHECK(timer_on); go(100, 100000); shot("timer_laeuft"); home(); home(); home(); while (screen != HOME) home(); shot("home_timer");
	  go(130, 130000); CHECK(screen == HOME && timer_on); go(11, 11000); CHECK(screen == RING && !timer_on && os_alarm()); shot("timer_fertig"); tapp(120, 198); CHECK(screen == HOME && !os_alarm());
	  TOOL(200, 30); CHECK(screen == STOPW); tapp(60, 206); go(75, 75300); shot("stoppuhr_laeuft"); tapp(60, 206); { uint32_t t = sw_time(); CHECK(t >= 75300 && t < 75400); go(5, 5000); CHECK(sw_time() == t); } shot("stoppuhr"); tapp(180, 206); CHECK(!sw_time());
	  TOOL(40, 90); CHECK(screen == STEPS); shot("schritte_ohne"); os_steps(500); CHECK(sv.steps == 0); os_steps(620); CHECK(sv.steps == 120); os_steps(30); CHECK(sv.steps == 150); os_steps(3512); go(0, 10); CHECK(sv.steps == 3632); shot("schritte"); os_steps(90000); CHECK(sv.steps == 3632); os_steps(90010); sv.steps_on = 0; os_steps(90050); CHECK(sv.steps == 3642); sv.steps_on = 1;
	  TOOL(120, 90); CHECK(screen == PACK); shot("tasche"); at(7, 7, 0); CHECK(sv.steps == 0); at(7, 14, 0);
	  TOOL(200, 90); CHECK(screen == NOTE); os_touch(20, 20, 1); for (int i = 0; i < 200; i += 7) os_touch(20 + i, 90 + isin(i * 3) * 60 / 16384, 1); os_touch(200, 60, 0); go(0, 10); CHECK(screen == NOTE); tapp(212, 212); shot("notiz_menue"); tapp(90, 128); CHECK(note_col == 2 && !ntools); os_touch(60, 150, 1); os_touch(180, 150, 1); os_touch(180, 230, 1); os_touch(180, 230, 0); go(0, 10); shot("notiz"); { static uint16_t old[W * GLASS_H]; memcpy(old, glass, sizeof old); dirty = 1; go(0, 1); CHECK(!memcmp(old, glass, sizeof old)); } for (int i = 1; i < 4; i++) { tapp(212, 212); tapp(i % 3 * 78 + 41, 170); CHECK(note_page == i % 3 && !ntools); } tapp(212, 212); tapp(210, 128); CHECK(!note_col && !ntools); os_touch(120, 150, 1); os_touch(120, 150, 0); CHECK((sv.note[0][(86 * NW + 60) / 4] & 3) == 0);
	  TOOL(40, 150); CHECK(screen == MEMO); shot("memo_fehlt"); os_voice(3); dirty = 1; go(0, 1); shot("memo_neu"); tapp(120, 60); CHECK(os_voice_state() == 0x100); go(7, 7000); shot("memo_aufnahme"); tapp(120, 60); CHECK(!os_voice_state() && memos() == 1 && sv.memo[0].secs == 7); shot("memo"); tapp(94, 210); CHECK(os_voice_state() == 0x200); go(8, 8000); CHECK(!os_voice_state());
	  for (int i = 0; i < 12; i++) { tapp(120, 60); if (voice == 1) { go(31, 31000); CHECK(!voice); } } CHECK(memos() == NMEMO && sv.memo[0].secs == 30); { int m = 0; for (int i = 0; i < NMEMO; i++) m |= 1 << sv.memo[i].slot; CHECK(m == 1023); } dirty = 1; go(0, 1); shot("memo_voll"); { int sl = sv.memo[0].slot; tapp(150, 210); CHECK(memos() == 9); tapp(120, 60); CHECK(os_voice_state() == (0x100 | sl)); home(); CHECK(memos() == 10 && screen == TOOLS && !voice); }
	  at(7, 19, 59); TOOL(40, 150); tapp(150, 210); tapp(120, 60); CHECK(voice == 1); at(7, 20, 0); CHECK(!voice && screen == HOME);
	  at(8, 10, 0); hold(); if (screen == PIN) { tapp(120, 210); tapp(120, 210); tapp(120, 210); tapp(200, 160); if (screen != ELTERN) { screen = PIN; npin = 0; pin1234(); } } cell("Tasche"); CHECK(screen == A_TASCHE); tapp(200, 20); cell("Extras"); CHECK(setpage == 4); shot("eltern_extras"); tapp(120, 100); CHECK(!sv.memo_on); tapp(200, 20); cell("Telefon"); CHECK(setpage == 5); shot("eltern_telefon"); tapp(200, 20); CHECK(screen == ELTERN); TOOL(40, 150); tapp(120, 60); CHECK(!voice); sv.memo_on = 1;
	  os_battery(80, 0); while (screen != HOME) home(); shot("home_akku"); akku_n = 0; os_battery(9, 0); go(0, 10); shot("home_akku_leer"); }
	{ /* the glass goes dark on every page: the clock comes, and nothing is lost */
	  static Save was; int n = 0; os_camera(0); os_voice(0); at(7, 10, 0); sv.rounds = 0; sv.rest_until = 0; while (screen != HOME) home();
	  #define DARK() do { was = sv; os_dark(1); CHECK(screen == HOME); go(0, 10); CHECK(screen == HOME && !memcmp(was.paint, sv.paint, sizeof sv.paint) && !memcmp(was.note, sv.note, sizeof sv.note)); CHECK(same()); os_dark(0); go(0, 10); CHECK(screen == HOME); n++; } while (0)
	  for (int p = HOME; p <= DICE; p++) if (p != RING && p != CALL && p != SOS) {
	    screen = p; picked = -1; setpage = 0; if (p == TASK) { app = NUMBERS; new_task(); } dirty = 1; go(0, 10); if (screen == p) DARK(); CHECK(sv.pos == was.pos && sv.rounds == was.rounds); while (screen != HOME) home(); }
	  CHECK(n >= 28);
	  { goal(180, 60); CHECK(screen == TASK && app == NUMBERS); int a = qa, b = qb, k = kind, o = opt[0]; DARK(); goal(180, 60); CHECK(screen == TASK && qa == a && qb == b && kind == k && opt[0] == o && picked < 0);
	    DARK(); goal(60, 60); CHECK(screen == TASK && app == CLOCK && !kept); home(); }
	  { goal(180, 60); wrong(); int pos = sv.pos; DARK(); CHECK(sv.pos == (pos + 1) % TASKS[sv.tasks_i] && !kept); goal(180, 60); CHECK(picked < 0); home(); }        /* an answered question counts, as with the button */
	  { TOOL(120, 150); CHECK(screen == CALC); keys("12+30"); int32_t c = cur, a = acc; DARK(); TOOL(120, 150); CHECK(cur == c && acc == a && c == 30); keys("="); CHECK(cur == 42 || acc == 42); home(); TOOL(120, 150); CHECK(!cur); home(); }
	  { TOOL(120, 210); throw_dice(); settle(); CHECK(has_throw == 2); int f = thrown[0]; DARK(); TOOL(120, 210); go(0, 10); CHECK(has_throw == 2 && thrown[0] == f); home(); TOOL(120, 210); CHECK(!has_throw); home(); }
	  { TOOL(200, 150); CHECK(screen == CAL); tapp(200, 20); int m = cm; DARK(); TOOL(200, 150); CHECK(cm == m); home(); }
	  sv.at.every = 0;                                    /* a refused block has switched the sip of water on again */
	  { TOOL(120, 30); if (!timer_on) tapp(120, 210); CHECK(timer_on && os_long_light()); uint32_t e = timer_end; DARK(); CHECK(timer_on && timer_end == e && !os_long_light()); os_dark(1); go(3600, 3600000); CHECK(screen == RING && os_alarm()); os_dark(0); go(0, 10);
	    CHECK(screen == RING); tapp(120, 198); os_dark(1); CHECK(screen == HOME); os_dark(0); }                                                                                                             /* a timer rings also in the dark, and stays */
	  { while (screen != HOME) home(); at(7, 10, 0); TOOL(200, 30); CHECK(screen == STOPW); if (!sw_on) tapp(60, 206); DARK(); CHECK(sw_on); TOOL(200, 30); tapp(60, 206); CHECK(!sw_on && sw_time() > 0); tapp(180, 206); home(); }
	  { os_voice(3); sv.memo_on = 1; for (int i = 0; i < NMEMO; i++) sv.memo[i].used = 0; TOOL(40, 150); tapp(120, 60); CHECK(voice == 1); os_dark(1); go(3, 3000); CHECK(screen == MEMO && voice == 1); go(31, 31000); CHECK(!voice && screen == HOME && memos() == 1); os_dark(0); sv.memo[0].used = 0; os_voice(0); }   /* a recording runs to its end */
	  hold(); CHECK(screen == PIN); tapp(40, 60); DARK(); hold(); CHECK(screen == PIN && !npin); pin1234(); CHECK(screen == ELTERN); DARK(); home(); CHECK(screen == MENU); home();        /* parents: closed, the PIN again */
	  { TOOL(200, 90); CHECK(screen == NOTE && os_long_light()); os_touch(20, 20, 1); os_touch(90, 90, 1); DARK(); os_touch(90, 90, 0); go(0, 10); CHECK(screen == HOME && !ndraw); } }
	os_camera(0); at(7, 10, 0); while (screen != HOME) home(); home(); tapp(60, 180); shot("kamera_fehlt"); os_camera(1); home();
	/* many random tasks at every level: options must be unique and the answer right */
	for (int a = 0; a < APPS; a++) for (int l = 0; l < 4; l++) for (int mx = 0; mx < 4; mx++) for (int i = 0; i < 3000; i++) {
		sv.grade = (uint8_t)(1 + i % 6);
		app = a; sv.level[a] = (uint8_t)l; sv.max_i = (uint8_t)mx; sv.times = i & 1; new_task();
		if (opt[0] == opt[1] || opt[1] == opt[2] || opt[0] == opt[2] || opt[0] < 0 || opt[1] < 0 || opt[2] < 0) bad++;
		if (a == NUMBERS) { int r = kind == Q_MUL ? qa * qb : kind == Q_SUB ? qa - qb : qa + qb; if (opt[answer] != r || r < 0 || qa < 1 || (kind == Q_ADD && r > LIMIT[mx]) || (kind == Q_SUB && qa > LIMIT[mx])) bad++; }
		if (a == PUZZLE) {
			if (kind == Q_SERIES) { int s1 = qs[1] - qs[0], s2 = qs[2] - qs[1], s3 = qs[3] - qs[2], last = qs[4] - qs[3]; if (opt[answer] != qs[4] || !(s1 == s2 && s2 == s3 ? last == s3 : s2 == 2 * s1 && s3 == 2 * s2 ? last == 2 * s3 : s2 == s1 + 1 && s3 == s2 + 1 && last == s3 + 1)) bad++; if (qs[4] < 0 || qs[0] > 999) bad++; }
			if (kind == Q_PATTERN) { int fits = 0, a6 = -1; for (int per = 2; per <= 3; per++) { int ok = 1; for (int j = per; j < 5; j++) ok &= qs[j] == qs[j - per]; if (ok) { fits++; a6 = qs[5 - per]; break; } } if (!fits) { int ff = (qs[0] & 3) == (qs[2] & 3) && (qs[1] & 3) == (qs[3] & 3) && (qs[0] & 3) == (qs[4] & 3), cc = qs[0] >> 2 == qs[3] >> 2 && qs[1] >> 2 == qs[4] >> 2; if (!ff || !cc) bad++; a6 = (qs[1] & 3) | (qs[2] & ~3); } if (opt[answer] != a6) { bad++; printf("Muster\n"); } }
			if (kind == Q_ODD && one_odd() != answer) { bad++; printf("Anders %d %d %d\n", qs[0], qs[1], qs[2]); }
			if (kind == Q_PAIR) { int w = 0; for (int k = 0; k < 3; k++) { int m = k == 0 ? 3 : k == 1 ? 12 : 16; if ((qs[0] & m) != (qs[1] & m)) w |= m; } if (opt[answer] != qs[3] || (qs[2] & ~w) != (qs[3] & ~w) || (qs[1] & w) != (qs[3] & w) || (qs[0] & w) != (qs[2] & w) || !w) { bad++; printf("Paar\n"); } }
		}
		if (a == CLOCK) { if (opt[answer] != qa * 60 + qb || qa < 1 || qa > 12 || qb > 55) bad++; for (int k = 0; k < 3; k++) if (opt[k] < 60 || opt[k] >= 780) bad++; }
		if (a == WORDS && opt[answer] != (kind == Q_LETTER ? T(WORT[qa].de)[qhole] : kind == Q_ARTICLE ? WORT[qa].art : qa)) bad++;
		if (a == KNOW && opt[answer] != (kind == Q_FACT ? 0 : qa)) bad++;
	}
	/* no knowledge question comes twice before all have come once */
	{ int nf = N_FRAGE, nl = N_LAND, n = nf + 2 * nl; static int seen[20000]; app = KNOW; sv.grade = 6; for (int i = 0; i < n; i++) { new_task(); int q = kind == Q_FACT ? qa : kind == Q_FLAG ? nf + qa : nf + nl + qa; CHECK(!seen[q]); seen[q] = 1; } printf("%d Wissensfragen, keine doppelt\n", n);
	  for (int g = 1; g <= 6; g++) { sv.grade = (uint8_t)g; for (int i = 0; i < 2000; i++) { app = KNOW; new_task(); CHECK((int)(kind == Q_FACT ? FRAGE[qa].lv : LAND[qa].lv) <= g); app = WORDS; sv.level[WORDS] = (uint8_t)(i % 4); new_task(); CHECK((int)WORT[qa].lv <= g && !(kind == Q_LETTER && WORT[qa].pic > 10)); } } sv.grade = 2; }
	/* every text must fit on the screen */
	{ int wide = 0; char b[64]; for (int i = 0; i < N_FRAGE; i++) { const char *o[] = {T(FRAGE[i].ja), T(FRAGE[i].nein1), T(FRAGE[i].nein2)}; for (int k = 0; k < 3; k++) if (text_w(o[k], &F18) > 212) { wide++; printf("zu breit: %s\n", o[k]); } if (wrap(120, 40, 226, 23, T(FRAGE[i].frage), &F18, INK) > 3) { wide++; printf("Frage zu lang: %s\n", T(FRAGE[i].frage)); } if (wrap(120, 100, 224, 23, T(FRAGE[i].mehr), &F18, INK) > 4) { wide++; printf("Text zu lang: %s\n", T(FRAGE[i].mehr)); } }
	  for (int i = 0; i < N_PAUSE; i++) if (text_w(T(PAUSE[i]), &F18) > 232) { wide++; puts(T(PAUSE[i])); } for (int i = 0; i < N_WORT; i++) { if (text_w(T(WORT[i].en), &F14) > 70 || text_w(T(WORT[i].fr), &F14) > 70) { wide++; puts(T(WORT[i].fr)); } sprintf(b, "%s auf Französisch?", T(WORT[i].de)); if (text_w(b, &F14) > 230) wide++; } for (int i = 0; i < N_PLAN; i++) if (text_w(T(PLAN[i].name), &F14) > 164) { wide++; puts(T(PLAN[i].name)); } CHECK(!wide); }
	/* a child who taps at random all day: count how much is possible */
	{ int total = 0, cam = 0, night = 0; os_init(99); os_camera(1); at(9, 0, 0); screen = HOME;
	  for (int s = 0; s < 86399 && !getenv("QUICK"); s++) { int a = tried(), scr = screen; if (rnd(9) == 0) home(); tapp((int)rnd(240), (int)rnd(240)); go(1, 1000); if (for_parents(screen)) screen = HOME; if (tried() > a) total += tried() - a; if (asleep() && scr == HOME && screen != HOME && screen != RING && screen != NLIGHT && screen != PIN && screen != SETUP && screen != ELTERN) night++; cam = sv.cam_used; }
	  printf("random tapping once per second for 24 h: %d tasks (limit 24), %d s camera (limit 600), %d screens opened in sleep mode\n", total, cam, night); CHECK(total <= 24 && cam <= 600 && !night); }
	{ static const char *const KN[] = {"reihe", "muster", "anders", "paar"}; os_init(8); at(8, 10, 0); app = PUZZLE; for (int g = 0; g < 2; g++) for (int k = 0; k < 4; k++) { sv.grade = (uint8_t)(g ? 4 : 2); sv.level[PUZZLE] = (uint8_t)(g ? 3 : 1); do new_puzzle(sv.level[PUZZLE]); while (kind != Q_SERIES + k); screen = TASK; picked = -1; dirty = 1; go(0, 1); char nm[40]; sprintf(nm, "knobeln_%s", KN[k]); shot(nm); picked = (answer + 1) % 3; dirty = 1; go(0, 1); strcat(nm, "_hilfe"); shot(nm); } }
	/* pages for a look */
	os_init(5); at(8, 10, 0); screen = TASK; app = KNOW; picked = -1; answer = 1; kind = Q_FLAG; qa = 4; opt[0] = 1; opt[1] = 4; opt[2] = 9; dirty = 1; go(0, 1); shot("flagge"); kind = Q_CITY; qa = 0; opt[1] = 0; dirty = 1; go(0, 1); shot("hauptstadt"); picked = 1; dirty = 1; go(0, 1); shot("genau");
	app = WORDS; picked = -1; for (qa = 0; qa < N_WORT; qa++) { kind = qa < 4 ? Q_LETTER : qa < 7 ? Q_ARTICLE : qa < 9 ? Q_ENGLISH : Q_FRENCH; qhole = 1; answer = 0; opt[0] = kind == Q_LETTER ? 'o' : kind == Q_ARTICLE ? 0 : qa; opt[1] = kind == Q_LETTER ? 'e' : 1; opt[2] = kind == Q_LETTER ? 'a' : 2; dirty = 1; go(0, 1); shot("wort"); }
	for (int i = 0; i < N_LAND; i++) flag(i, 8 + i % 4 * 58, 8 + i / 4 * 56, 48, 36); shot("flaggen");
	}
	TEIL(2) test_termine();
	TEIL(3) hear_test();
	TEIL(4) test_code();
	TEIL(5) test_code_days();
	TEIL(6) { os_init(4); at(7, 10, 8); test_light(); test_pictures(); test_night(); }
	TEIL(7) { zeiten_test(); timer_test(); blitz_test(); zusammen_test(); offen_test(); dunkel_test(); tabellen_test(); einzeln_test(); }
	TEIL(8) akku_test();
	TEIL(9) test_kontakte();
	TEIL(10) test_seiten();
	TEIL(11) test_alltag();
	TEIL(12) test_fokus();
	TEIL(13) test_wieder();
	CHECK(!glyph_lost); printf(bad ? "%d checks FAILED\n" : "all checks passed\n", bad); return !!bad;
}
