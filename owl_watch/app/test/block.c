/* Makes a saved block as the watch does: somebody draws two notes and the clock face with a finger and records two memos. Writes the file UHR.A and what the glass showed */
#include "core/owl.c"
#include <stdio.h>
static uint32_t T = 9856u * 86400 + 15 * 3600, M = 1000;
static void go(int n) { while (n--) { M += 100; os_tick(T + M / 1000, M); os_dirty(); } }
static void line_(int x0, int y0, int x1, int y1) { for (int i = 0; i <= 20; i++) { os_touch(x0 + (x1 - x0) * i / 20, y0 + (y1 - y0) * i / 20, 1); go(1); } os_touch(x1, y1, 0); go(2); }
static void glass_(const char *dir, const char *n) { char p[300]; sprintf(p, "%s/%s.raw", dir, n); FILE *f = fopen(p, "wb"); fwrite(os_fb(), 2, W * GLASS_H, f); fclose(f); }
int main(int c, char **v)
{
	(void)c; os_init(7); os_voice(1); T -= T % 86400u; T += 15 * 3600; os_battery(80, 0); go(5);
	for (int p = 0; p < 2; p++) { screen = NOTE; ntools = 0; note_page = p; note_col = 1 + p; nthick = p; dirty = 1; go(3); line_(20, 10, 120, 100 - 40 * p); line_(120, 100 - 40 * p, 200, 10); line_(30, 150, 180, 150 - 30 * p); }
	screen = PAINT; ptools = 0; for (int i = 0; i < 6; i++) { pcol = i + 1; pthick = 2; dirty = 1; go(2); line_(20 + i * 30, -10 + i * 10, 40 + i * 30, 250 - i * 14); }
	screen = MEMO; for (int i = 0; i < 2; i++) { voice_start(); go(30 + 20 * i); voice_end(); go(600); }
	uint32_t n = ((uint32_t)os_save_size() + 3) & ~3u, s = 0, *w = (uint32_t *)os_save(), h[4]; for (uint32_t i = 0; i < n / 4; i++) s = (s << 5 | s >> 27) + w[i];
	char p[300]; for (int k = 0; k < 2; k++) { sprintf(p, "%s/UHR.%c", v[1], 'A' + k); FILE *f = fopen(p, "wb"); h[0] = 0x53574C4Fu; h[1] = n; h[2] = 5 + (uint32_t)k; h[3] = s ^ (uint32_t)k; fwrite(h, 4, 4, f); fwrite(w, 1, n, f); fclose(f); }      /* B is newer, but damaged */
	note_button(0); screen = NOTE; note_page = 0; points(sv.note[0], NW, 2, NCOL, 0, 0, NW, NH); glass_(v[1], "note1"); points(sv.paint, FP, 4, PALETTE, 0, 0, FP, FPH); glass_(v[1], "paint"); return 0;
}
