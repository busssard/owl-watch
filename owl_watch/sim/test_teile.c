/* Is the watch whole when parts are left out (core/teile.h)? Built once without each part by test_teile.py, with all warnings and the sanitizers.
 * Every page that is left must open and lead back, no page of a missing part may ever come, and a child who taps at random breaks nothing */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../core/owl.c"
extern int glyph_lost; static uint32_t T = 9862u * 86400 + 36000, M = 1000; static int bad;
#define CHECK(c) do { if (!(c) && bad++ < 9) printf("FAIL line %d: %s (page %d)\n", __LINE__, #c, screen); } while (0)
static void go(uint32_t ds, uint32_t dm) { int r; T += ds; M += dm; os_tick(T, M); if (!os_shift(&r)) os_dirty(); }
static void rest(void) { for (int i = 0; i < 30; i++) go(0, 16); }
static void tapp(int x, int y) { os_touch(x, y, 1); os_touch(x, y, 0); go(0, 10); rest(); }
static void press(void) { os_home(1); go(0, 50); os_home(0); go(0, 10); }
static void home(void) { if (screen == HOME && up_from(HOME) == MENU) tapp(120, 100); else press(); }      /* from the clock to the menu it is a tap, there the button switches the light off */
static void clock_page(void) { for (int i = 0; i < 9 && screen != HOME; i++) home(); CHECK(screen == HOME); }
static int missing(int s)                                /* a page that cannot be there in this build */
{
	switch (s) {
	case LEARN: case WAIT: case DONE: return !MIT_LERNEN && !MIT_FARBCODE;
	case TASK: return !MIT_LERNEN;
	case CAM: case GALLERY: return !MIT_KAMERA;
	case ALARMS: case ALARMSET: return !MIT_WECKER;
	case CALC: return !MIT_RECHNER;
	case STOPW: return !MIT_STOPPUHR;
	case STEPS: return !MIT_SCHRITTE;
	case PACK: return !MIT_TASCHE;
	case NOTE: return !MIT_NOTIZEN;
	case MEMO: return !MIT_MEMO;
	case PEOPLE: case CALL: case SOS: return !MIT_TELEFON;
	case FACE: return !MIT_GESICHTER;
	case PAINT: return !MIT_MALEN;
	case DICE: return !MIT_WUERFEL;
	case CODE: return !MIT_FARBCODE;
	case MUEHLE: return !MIT_MUEHLE;
	case VIER: return !MIT_VIER;
	case WORTE: return !MIT_CODEWORT;
	case AKKU: case AKKUNOTE: return !MIT_SPAREN;
	case FOKUS: case FOKUS_JA: return !MIT_FOKUS;
	case SHELF: case PLAYER: case HSLEEP: case HSTOP: return !MIT_HOEREN;
	case T_SCHULE: return !MIT_SCHULE;
	case A_TRINK: case WASSER: return !MIT_WASSER;
	case A_TASCHE: case A_DING: return !MIT_TASCHE;
	case A_LISTE: case A_ZEILE: case A_WOERTER: case A_BILDER: case A_WORT: return !MIT_PLANER;
	case T_ROUT: case T_ROUTE: return !MIT_ROUTINEN;
	case T_NAME: return !MIT_NAME;
	case T_WAS: case T_WORT: case T_WANN: case T_WIE: return !MIT_EINTRAEGE;
	default: return 0;
	}
}
int main(void)
{
	static uint32_t pk[4096]; FILE *f = fopen("build/test_inhalt.bin", "rb"); size_t n = f ? fread(pk, 1, sizeof pk, f) : 0; if (f) fclose(f);
	CHECK(n && os_content(pk, (uint32_t)n)); os_init(77); os_camera(1); os_voice(3); os_phone(1); os_battery(80, 0); go(0, 10); CHECK(screen == HOME); tool_save(0xFFFFFFFFu);
	/* every tool and back */
	for (int p = 0; p < tool_pages() * 9; p++) { int i = tool_at(p); if (i < 0) continue; clock_page(); tapp(120, 100); CHECK(screen == MENU); screen = TOOLS; tpage = p / 9; dirty = 1; rest(); tapp(p % 3 * 80 + 40, p % 9 / 3 * 80 + 30); CHECK(screen == KACHEL[i].to && !missing(screen)); home(); CHECK(screen == TOOLS); }
	/* the first menu: four fields, or fewer and larger */
	for (int k = 0; k < 4; k++) { int x, y, w, h; clock_page(); tapp(120, 100); if (!menu_box(k, &x, &y, &w, &h)) continue; tapp(x + w / 2, y + h / 2); CHECK(screen != MENU && !missing(screen)); home(); CHECK(screen == MENU); }
	/* the parents: every page and back, every line of every page */
	for (int i = 0; i < COUNT(FELD); i++) { int x, y, w; clock_page(); sv.school = MIT_SCHULE; screen = FELD[i].more ? T_MEHR : ELTERN; dirty = 1; go(0, 10); if (!feld_box(i, &x, &y, &w)) { CHECK(FELD[i].to == ELTERN); continue; } tapp(x + w / 2, y + 23); CHECK(FELD[i].to == ELTERN ? screen == ELTERN : screen == FELD[i].to && !missing(screen));
		if (screen == SETUP) for (int l = 0; l < 5; l++) for (int k = 0; k < 4; k++) { int p = setpage; tapp(120, 64 + l * 43); CHECK(!missing(screen)); if (screen != SETUP) { home(); CHECK(screen == SETUP); } CHECK(setpage == p); } }
	os_init(5); os_phone(1); go(0, 10); T = 9863u * 86400 + 36000; go(0, 10);
	if (MIT_TELEFON) { clock_page(); tapp(120, 100); tapp(120, 214); CHECK(screen == PEOPLE); { int x, y, h; kon_box(0, &x, &y, &h); tapp(x + 60, y + h / 2); } CHECK(call == 1); hang_up(); os_home(1); go(0, 50); go(2, 2100); go(3, 3000); CHECK(screen == SOS); os_home(0); go(6, 6000); CHECK(call == 1); hang_up(); }
	if (MIT_WECKER) { sv.al[0].mode = 2; sv.al[0].h = 11; sv.al[0].m = 0; T = 9863u * 86400 + 39600; go(0, 10); CHECK(screen == RING && os_alarm()); clock_page(); sv.al[0].mode = 0; }
	/* the focus: nothing but the clock, and it ends */
	if (MIT_FOKUS) { clock_page(); screen = FOKUS; dirty = 1; rest(); tapp(60, 60); CHECK(screen == FOKUS_JA && !focusing()); os_touch(120, 205, 1); for (int i = 0; i < 90; i++) go(0, 20); os_touch(120, 205, 0); CHECK(focusing() && os_fokus() && screen == HOME); for (int i = 0; i < 300; i++) { tapp((int)rnd(240), (int)rnd(284) - TOP); if (screen != CALL && screen != SOS) home(); go(1, 1000); CHECK(focusing() && (screen == HOME || screen == NLIGHT || screen == PEOPLE || screen == CALL || screen == SOS)); if (call || screen == SOS) hang_up(); } for (int i = 0; i < 320; i++) go(1, 1000); CHECK(!focusing()); clock_page(); }
	/* a child who taps at random: all parts that there are, day and night, battery empty and full, the glass on and off */
	os_init(9); os_camera(1); os_voice(3); os_phone(1); tool_save(0xFFFFFFFFu); int seen[256] = {0}, pages = 0;
	for (int i = 0; i < 60000 && bad < 9; i++) {
		int x = (int)rnd(240), y = (int)rnd(284) - TOP; if (rnd(12) == 0) home(); if (rnd(300) == 0) { screen = rnd(3) ? ELTERN : T_MEHR; dirty = 1; } if (rnd(500) == 0) { sv.sleep = (uint8_t)rnd(3); sv.school = MIT_SCHULE && rnd(2); }
		if (rnd(5) == 0) { os_touch(x, y, 1); for (int k = 0; k < 6; k++) { y += (int)rnd(31) - 15; os_touch(x, y, 1); go(0, 8); } }
		os_touch(x, y, 1); os_touch(x, y, 0); if (rnd(3) == 0) os_motion((int)rnd(3000) - 1500, (int)rnd(3000) - 1500, 1000, M); os_battery((int)(i / 200 % 100), rnd(9) == 0); if (rnd(200) == 0) { os_dark(1); go(1, 1000); os_dark(0); } if (rnd(400) == 0) os_call_incoming("+491510000001"); if (rnd(20) == 0) os_call_event(1 + (int)rnd(3));
		go(rnd(9) ? 1 : rnd(2000), 5 + rnd(1000)); os_new_time(); os_note(); os_hear_want(); os_steps((uint32_t)i); CHECK(!missing(screen)); if (!seen[screen]++) pages++;
		if (i % 5000 == 0) { static uint8_t k[32768]; int s = os_save_size(); memcpy(k, os_save(), (size_t)s); os_init(3); memcpy(os_save(), k, (size_t)s); CHECK(os_loaded()); os_camera(1); os_voice(3); os_phone(1); }
	}
	CHECK(!glyph_lost && pages > 12); printf("%s, %d pages seen\n", bad ? "FAILED" : "good", pages); return !!bad;
}
