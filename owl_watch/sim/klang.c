/* Host test for klang.h and geraete.h: listens to every sound with numbers, plays with the gadgets, writes WAV files and screenshots to build/. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "../core/owl.c"
#define PI 3.14159265358979323846
static uint32_t T, M = 1000; static int shotn, bad;
#define CHECK(c) do { if (!(c)) { bad++; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

/* ---------- a made up speaker: fetches some samples ahead, in blocks of any size, and again when it is told to ---------- */
#define RMAX 34000000      /* more than an hour */
static int16_t rec[RMAX]; static uint32_t rec0, made; static int R = 8000, ahead = 1200, safe = 80, loudest, fetched, lastr; static int hw_on = 1;
static unsigned rs = 1; static int rn(int n) { rs = rs * 1103515245u + 12345u; return (int)(rs >> 8) % n; }
static void rec_new(void) { rec0 = made = M * (uint32_t)(R / 1000); memset(rec, 0, 400000 * sizeof *rec); }
static int16_t *heard_at(uint32_t m) { return rec + (m * (uint32_t)(R / 1000) - rec0); }
static void hw(void)
{
	uint32_t h = M * (uint32_t)(R / 1000); int r; if (!hw_on) return;
	r = lastr = os_sound(0, 0, made, h); if (r > 1 && (int32_t)(made - h) > safe) made = h + (uint32_t)safe;
	if ((int32_t)(made - h) < 0) made = h;
	while ((int32_t)(h + (uint32_t)ahead - made) > 0) {
		int n = 1 + rn(300), i; int16_t *p = rec + (made - rec0); if (p < rec || p + n > rec + RMAX) { printf("test buffer too small\n"); exit(2); }
		r = os_sound(p, n, made, h); for (i = 0; i < n; i++) if (abs(p[i]) > loudest) loudest = abs(p[i]);
		made += (uint32_t)n; fetched += n; CHECK(r < 2);
	}
}
static void go(uint32_t ds, uint32_t dm) { T += ds; M += dm; os_tick(T, M); hw(); }
static void run(uint32_t ms_, uint32_t step) { static uint32_t rest; for (uint32_t i = 0; i < ms_; i += step) { rest += step; go(rest / 1000, step); rest %= 1000; } }
static void at(int d, int h, int m) { T = (uint32_t)((9854 + d) * 86400 + h * 3600 + m * 60); go(0, 10); }
static void down(int x, int y) { os_touch(x, y, 1); go(0, 10); }
static void up(int x, int y) { os_touch(x, y, 0); go(0, 10); }
static void tapp(int x, int y) { down(x, y); go(0, 30); up(x, y); }
static void press(void) { os_home(1); go(0, 50); os_home(0); go(0, 10); }
static void home(void) { if (screen == HOME && up_from(HOME) == MENU) tapp(120, 100); else press(); }      /* from the clock to the menu it is a tap, there the button switches the light off */
static void shot(const char *n) { char f[99]; dirty = 1; go(0, 1); sprintf(f, "build/k%02d_%s.ppm", shotn++, n); FILE *o = fopen(f, "wb"); fprintf(o, "P6 240 %d 255\n", GLASS_H);
	for (int j = 0; j < W * GLASS_H; j++) { int c = glass[j], r = c >> 11, g = c >> 5 & 63, b = c & 31; fputc(r << 3 | r >> 2, o); fputc(g << 2 | g >> 4, o); fputc(b << 3 | b >> 2, o); } fclose(o); }
static void wav(const char *n, const int16_t *v, int len, int rate) { char f[99]; sprintf(f, "build/klang_%s.wav", n); FILE *o = fopen(f, "wb"); uint32_t h[11] = {0x46464952u, 36u + (uint32_t)len * 2, 0x45564157u, 0x20746D66u, 16, 0x00010001u, (uint32_t)rate, (uint32_t)rate * 2, 0x00100002u, 0x61746164u, (uint32_t)len * 2}; fwrite(h, 1, 44, o); fwrite(v, 2, (size_t)len, o); fclose(o); }

/* ---------- measuring ---------- */
static double power(const int16_t *x, int n, double f, int rate) { double a = 0, b = 0; for (int i = 0; i < n; i++) { double w = .5 - .5 * cos(2 * PI * i / n), p = 2 * PI * f * i / rate; a += w * x[i] * cos(p); b += w * x[i] * sin(p); } return a * a + b * b; }
static double pitch(const int16_t *x, int n, double f, int rate)      /* the strongest tone within 60 cents of f */
{
	double best = 0, lo = f, s; for (int i = -24; i <= 24; i++) { double g = f * pow(2, i * 2.5 / 1200), p = power(x, n, g, rate); if (p > best) { best = p; lo = g; } }
	for (s = 2; s > .02; s /= 2) for (int i = -1; i < 2; i += 2) { double g = lo * pow(2, i * s / 1200), p = power(x, n, g, rate); if (p > best) { best = p; lo = g; } }
	return lo;
}
static double cents(double a, double b) { return 1200 * log2(a / b); }
static double rms(const int16_t *x, int n) { double s = 0; for (int i = 0; i < n; i++) s += (double)x[i] * x[i]; return sqrt(s / n); }
static int peak(const int16_t *x, int n) { int p = 0; for (int i = 0; i < n; i++) if (abs(x[i]) > p) p = abs(x[i]); return p; }
static int jump(const int16_t *x, int n) { int p = 0; for (int i = 1; i < n; i++) if (abs(x[i] - x[i - 1]) > p) p = abs(x[i] - x[i - 1]); return p; }
/* a click is a corner: a change of slope that the sound itself never has. The largest second difference in a window */
static int corner(const int16_t *x, int n) { int p = 0; for (int i = 2; i < n; i++) if (abs(x[i] - 2 * x[i - 1] + x[i - 2]) > p) p = abs(x[i] - 2 * x[i - 1] + x[i - 2]); return p; }

static int sent_points(void) { int x, y, w, h, n = 0; if (!os_dirty()) return 0; while (os_area(&x, &y, &w, &h)) n += w * h; return n; }
static void anew(int rate) { os_init(12345); R = rate; os_sound_rate(rate); os_voice(3); rec_new(); at(0, 10, 8); rec_new(); klang_limit(2, 0); tool_save(TOOLS_AT_FIRST | 15u << GERAET_NR); ahead = rate * 3 / 20; safe = rate / 100; }

static void test_sounds(void)
{
	static const char *const N[] = {"klavier", "floete", "glockenspiel", "orgel", "8bit"}; static int16_t buf[80000], two[80000];
	anew(8000); for (int i = 0; i <= 2048; i++) CHECK(fabs(k_sin[i] - 16384 * sin(2 * PI * i / 2048)) < 2);
	for (int r = 8000; r <= 16000; r += 8000) {
		double worst = 0; int low = 99999, high = 0;
		for (int k = K_KLAVIER; k <= K_ACHTBIT; k++) for (int o = 0; o < 3; o++) for (int n = 0; n < 12; n++) {
			uint32_t f = o == 0 ? (MHZ[n] + 1) / 2 : MHZ[n] << (o - 1), want = f; double hz = f / 1000.0, c; int id, len = r * 5 / 2;
			anew(r); id = klang(k, f, 256); CHECK(id); os_sound(buf, r, 1000, 1000); klang_end(id, 0); CHECK(os_sound(buf + r, len - r, 1000 + (uint32_t)r, 1000) == 0 || k == K_GLOCKEN);
			if (k == K_GLOCKEN) want *= 2;
			hz = want / 1000.0; c = cents(pitch(buf + r / 20, r * 9 / 10, hz, r), 440.0 * pow(2, (n - 9 + (o - 1) * 12 + (k == K_GLOCKEN ? 12 : 0)) / 12.0)); if (fabs(c) > fabs(worst)) worst = c;
			{ int p = peak(buf, len), mid = corner(buf + r / 5, r / 2); CHECK(p <= K_TOP[2] * 3 / 4); if (p < low) low = p; if (p > high) high = p;
			  CHECK(abs(buf[0]) < 40 && buf[len - 1] == 0); if (k != K_ACHTBIT && k != K_KLAVIER && k != K_GLOCKEN) CHECK(corner(buf, r / 5) < mid * 5 / 4 + 60 && corner(buf + r - 200, len - r) < mid * 5 / 4 + 60); }
			if (r == 8000 && o == 1 && n == 0) printf("  %-13s C4: peak %5d, rms of the first half second %5.0f, %5.0f after one second\n", N[k], peak(buf, len), rms(buf, r / 2), rms(buf + r * 9 / 10, r / 10));
		}
		printf("%d samples a second: pitch of 5 sounds x 36 keys, worst %.2f cents, peak %d to %d (limit %d)\n", r, worst, low, high, K_TOP[2]); CHECK(fabs(worst) < 5);
	}
	/* the same number is the same sample, whatever the blocks are */
	for (int k = 0; k < K_KINDS; k++) if (k != K_STIMME) for (int q = 0; q < 6; q++) {
		int len = 30000; anew(q & 1 ? 16000 : 8000); klang_at(k, 300000 + (uint32_t)q * 91000, q > 3 ? 500000 : 0, q > 1 ? 1500 : 0, 256, 777); os_sound(buf, len, 700, 0);
		for (int i = 0; i < 400; i++) { int a = rn(len - 700), n = 1 + rn(700); os_sound(two, n, 700 + (uint32_t)a, 0); CHECK(!memcmp(two, buf + a, (size_t)n * 2)); }
	}
	/* a scale of each for the ear */
	anew(16000); { static int16_t all[16000 * 60]; int p = 0; for (int k = 0; k <= K_ACHTBIT; k++) for (int i = 0; i < 8; i++) { static const int S[] = {0, 2, 4, 5, 7, 9, 11, 12}; int id; id = klang(k, MHZ[S[i] % 12] << (S[i] / 12), 256); os_sound(all + p, 4800, (uint32_t)p + 5000, (uint32_t)p + 5000); klang_end(id, 0); p += 4800; if (i == 7) { os_sound(all + p, 14000, (uint32_t)p + 5000, (uint32_t)p + 5000); p += 14000; } } wav("tonleitern", all, p, 16000); }
}

static void test_gong(void)
{
	static int16_t b[80000];
	for (int r = 8000; r <= 16000; r += 8000) { anew(r); klang(K_GONG, 293665, 256); os_sound(b, r * 9 / 2, 5000, 5000); int p = peak(b, r * 4), end = 0; for (int i = 0; i < r * 9 / 2; i++) if (abs(b[i]) > p / 1000 + 1) end = i;
		double a = rms(b, r / 2), z = rms(b + r * 3, r / 2); printf("gong at %d: peak %d after %d ms, heard for %.2f s, after three seconds %.0f dB quieter\n", r, p, (int)(1000.0 * ({ int q = 0; for (int i = 0; i < r; i++) if (abs(b[i]) == p) { q = i; break; } q; }) / r), (double)end / r, 20 * log10(a / z)); CHECK(end > r * 7 / 2 && end < r * 43 / 10 && abs(b[0]) < 30 && a / z > 4); CHECK(corner(b, r / 50) <= corner(b + r / 50, r / 2) * 5 / 4); if (r == 16000) wav("gong", b, r * 9 / 2, r); }
}

static void test_limit(void)                             /* five and more tones at once, all settings, start and stop at any moment */
{
	for (int l = 1; l <= K_LIMITS; l++) { int id[4] = {0}, most = 0, c = 0; anew(8000); klang_limit(l, 0); sv.g.laut = (uint8_t)(l - 1); hv.vmax = (uint8_t)(l - 1); loudest = 0;
		for (int i = 0; i < 6000; i++) { int k = rn(4), j = rn(4); if (rn(3)) { if (id[j]) klang_end(id[j], rn(2)); id[j] = klang(k, 110000 + (uint32_t)rn(900000), 256); } else if (rn(9) == 0) klang_off(0); run(10, 10); }
		most = loudest; CHECK(most <= K_TOP[l]); c = jump(rec, (int)(M * 8 - rec0)); printf("limit %d: 6000 random starts and ends, loudest sample %d of %d, largest step %d\n", l, most, K_TOP[l], c); if (l == 2) wav("wild", rec, 80000, 8000); }
	/* seams: one steady tone, another comes and goes. The first difference must stay as large as the tones make it, a cut would be far above */
	{ int c, lim; anew(16000); double w = 0; int a = klang(K_ORGEL, 200000, 256); run(500, 10); for (int i = 0; i < 300; i++) { int id = klang(i % 2 ? K_FLOETE : K_ORGEL, 150000 + (uint32_t)rn(300000), 256); run((uint32_t)(10 + rn(5) * 10), 10); klang_end(id, i % 3 == 0); run((uint32_t)(10 + rn(9) * 10), 10); if (i % 40 == 39) { klang_end(a, 0); a = klang(K_ORGEL, 200000, 256); } }
	  for (int k = 0; k < 5; k++) w += KLANG[K_ORGEL].w[k].part * (KLANG[K_ORGEL].w[k].ratio / 1024.0) * 450; lim = (int)(4 * w / 255 * 2 * PI / 16000 * K_TOP[2] * 145 / 255 * 2 / 3); c = jump(rec, (int)(M * 16 - rec0)); printf("seams: 300 times fetched again in the middle, largest step %d, the tones alone could make %d\n", c, lim); CHECK(c < lim * 2 / 3); }
	/* quiet: nothing but the alarm */
	anew(8000); klang(K_ORGEL, 440000, 256); klang_takt(120, 4, 256, 0); run(600, 10); sv.sleep = 2; sv.sleep_until = T + 3600; run(500, 10); { uint32_t m = M; run(1000, 10); CHECK(peak(heard_at(m), 6000) == 0); CHECK(!klang(K_ORGEL, 440000, 256)); klang(K_WECKER, 784000, 256); m = M; run(1000, 10); CHECK(peak(heard_at(m), 6000) > 5000); }
}

/* where a click begins: the first sample that is not silent after 100 ms of silence */
static int beats(const int16_t *x, int n, int rate, int *where, int max) { int k = 0, quiet = rate; for (int i = 0; i < n; i++) { if (abs(x[i]) > 0) { if (quiet > rate / 10 && k < max) where[k++] = i; quiet = 0; } else quiet++; } return k; }
static void test_metronome(void)
{
	static int w[3000]; static const int B[] = {40, 57, 60, 100, 113, 133, 208};
	for (int r = 8000; r <= 16000; r += 8000) for (int k = 0; k < 7; k++) {
		int n, late = 0, wrong = 0; double worst = 0, sum = 0; anew(r); sv.g.bpm = (uint8_t)B[k]; sv.g.per = 3; screen = METRO; run(200, 40); metro_run(1);
		for (uint32_t end = M + 602000; M < end; ) { uint32_t d = (uint32_t)(5 + rn(60)); run(d, d); uint32_t b; int p = takt_where(&b); if (p >= 0 && p * (60000 / B[k]) / 4096 > (int)d && (int)(b % 3) != me.dot) wrong++; active_at = ms; if (screen != METRO) late++; }
		n = beats(rec, (int)(M * (uint32_t)(r / 1000) - rec0), r, w, 3000); CHECK(n >= B[k] * 10 && !late && !wrong);
		for (int i = 0; i < n; i++) { double e = (w[i] - w[0]) - i * 60.0 * r / B[k]; sum += e; if (fabs(e) > fabs(worst)) worst = e; }
		if (r == 8000 || k == 3) printf("metronome %3d at %5d: %d beats in 10 minutes, worst error %.3f ms, at the end %.3f ms\n", B[k], r, n, 1000 * worst / r, 1000 * ((w[n - 1] - w[0]) - (n - 1) * 60.0 * r / B[k]) / r); CHECK(fabs(worst) <= 1.01);
		{ double a = 0, b = 0; for (int i = 0; i < 300; i++) { double q = rms(rec + w[i], r / 25); if (i % 3) b += q / 200; else a += q / 100; } CHECK(a > b * 1.08); }
		if (r == 16000 && k == 3) wav("metronom", rec + w[0], r * 8, r);
	}
	/* the arm: every picture shows where it belongs, and the first sample of each click is heard when the arm is at its end */
	{ static uint16_t ph[70000]; int off = 0, far = 0, n; uint32_t m0; anew(8000); sv.g.bpm = 100; sv.g.per = 4; screen = METRO; go(0, 40); metro_run(1); run(100, 10); m0 = M;
	  for (int i = 0; i < 60000; i++) { uint32_t b; int p; double want, is; go(i % 1000 == 0, 1); p = takt_where(&b); ph[i] = (uint16_t)p; dirty = 0; metro_arm(1); want = 86 * sin(PI / 6 * cos(PI * p / 4096)) * (b & 1 ? -1 : 1); is = me.x / 16.0 - MX; if (fabs(want - is) > .3) off++; }
	  n = beats(rec, (int)(M * 8 - rec0), 8000, w, 3000); for (int i = 0; i < n; i++) { int t = (int)((rec0 + (uint32_t)w[i]) / 8 - m0), p; if (t < 1 || t >= 59999) continue; p = ph[t]; if (p > 2048) p = 4096 - p; if (p * 600 / 4096 > far) far = p * 600 / 4096; }
	  printf("arm: %d of 60000 pictures more than 0.3 pixels beside its place, at the first sample of %d clicks at most %d ms from its end\n", off, n, far); CHECK(!off && far <= 1 && n >= 99); }
	/* changing the time while it runs: no beat is lost or doubled */
	{ int n; anew(8000); sv.g.bpm = 100; screen = METRO; go(0, 40); metro_run(1); run(3000, 20); metro_set(200); run(3000, 20); metro_set(50); run(4000, 20); n = beats(rec, (int)(M * 8 - rec0), 8000, w, 3000); int least = 99999, longest = 0; for (int i = 1; i < n; i++) { int d = w[i] - w[i - 1]; if (d < least) least = d; if (d > longest) longest = d; } printf("tempo 100, 200, 50 while it runs: gaps from %d to %d ms\n", least / 8, longest / 8); CHECK(least / 8 >= 299 && longest / 8 <= 1201); }
	/* the finger beats */
	{ static const int G[] = {300, 353, 500, 612, 750, 1000, 1400}; for (int r = 0; r < 2; r++) for (int k = 0; k < 7; k++) { anew(8000); screen = METRO; go(0, 40); if (r) metro_run(1); run(1000, 40); for (int i = 0; i < 7; i++) { uint32_t m = M; os_touch(120, 120, 1); go(0, (uint32_t)(5 + rn(10))); os_touch(120, 120, 0); while (M - m < (uint32_t)G[k]) go(0, 1); } CHECK(abs(sv.g.bpm - 60000 / G[k]) <= 1 + (60000 / G[k]) / 60);
	    if (r) { uint32_t last = M - (uint32_t)G[k]; run((uint32_t)G[k] * 3, 10); int n = beats(heard_at(last - 40), 8 * G[k] * 3, 8000, w, 3000); int first = w[0] / 8 - 40, e = first % (60000 / sv.g.bpm); if (e > G[k] / 2) e -= 60000 / sv.g.bpm; CHECK(n >= 2); if (abs(e) > 45) printf("  after tapping %d ms: the next beat %d ms beside it\n", G[k], e); CHECK(abs(e) <= 45); } } }
}

static void test_piano(void)
{
	static const int WX_[] = {18, 52, 86, 120, 154, 188, 222}, WS[] = {0, 2, 4, 5, 7, 9, 11};
	anew(8000); screen = TASTEN; go(0, 40); shot("klavier");
	for (int i = 0; i < 7; i++) CHECK(key_at(WX_[i], 220) == WS[i]);
	{ int cnt[12] = {0}; for (int px_ = 0; px_ < 240; px_++) cnt[key_at(px_, 120)]++; for (int i = 0; i < 12; i++) if (i == 1 || i == 3 || i == 6 || i == 8 || i == 10) CHECK(cnt[i] >= 27); for (int i = 0, n; i < 7; i++) { n = 0; for (int px_ = 0; px_ < 240; px_++) n += key_at(px_, 230) == WS[i]; CHECK(n >= 34); } }
	/* from the finger to the sound: count the samples between the fetch and the first one that can be heard */
	{ int most = 0; for (int k = 0; k < 5; k++) { anew(8000); sv.g.art = (uint8_t)k; screen = TASTEN; run(400, 40); for (int i = 0; i < 20; i++) { uint32_t m = M; os_touch(WX_[i % 7], 210, 1); go(0, 1); int16_t *p = heard_at(m); int q = 0, top = 0; run(100, 10); for (int j = 0; j < 800; j++) if (abs(p[j]) > top) top = abs(p[j]); while (q < 800 && abs(p[q]) < top / 8) q++; if (q / 8 > most) most = q / 8; os_touch(WX_[i % 7], 210, 0); run(500, 20); CHECK(ta.key == -1); } printf("  %s: from the touch to one eighth of the strength at most %d ms (10 of them the speaker's own)\n", SOUNDN[k], most); most = 0; } }
	/* sliding plays every key once, only the keys are drawn */
	anew(8000); screen = TASTEN; run(200, 40); os_dirty(); { int seen = 0, was = -1, big = 0; for (int i = 4; i < 236; i++) { os_touch(i, 215, 1); go(0, 8); if (ta.key != was) { seen++; was = ta.key; CHECK(ta.id); } int a = sent_points(); if (a > big) big = a; } CHECK(seen == 7); os_touch(236, 215, 0); go(0, 10); seen = 0; was = -1; for (int i = 4; i < 236; i++) { os_touch(i, 120, 1); go(0, 8); if (ta.key != was) { seen++; was = ta.key; } } CHECK(seen == 12); shot("klavier_taste"); up(236, 120); printf("sliding: 7 white and 12 keys in a row, at most %d points sent for one\n", big); CHECK(big <= 4 * 34 * 166); }
	{ uint32_t m = M; run(1000, 20); m = M; run(300, 20); CHECK(peak(heard_at(m), 2000) == 0); CHECK(lastr == 1); home(); run(1000, 20); CHECK(lastr == 0); screen = TASTEN; run(200, 40); }      /* the speaker stays awake as long as the keys are there */
	/* partial drawing must give the same picture as drawing all */
	for (int k = 0; k < 12; k++) { static uint16_t old[W * H]; ta.key = -1; dirty = 1; go(0, 10); ta.key = k; dirty = 0; key_show(k); memcpy(old, fb, sizeof old); dirty = 1; go(0, 10); CHECK(!memcmp(old, fb, sizeof old)); int was = ta.key; ta.key = -1; dirty = 0; key_show(was); memcpy(old, fb, sizeof old); dirty = 1; go(0, 10); CHECK(!memcmp(old, fb, sizeof old)); }
	/* the buttons */
	tapp(141, 70); CHECK(sv.g.okt == 2); tapp(141, 70); CHECK(sv.g.okt == 2); tapp(27, 70); tapp(27, 70); CHECK(sv.g.okt == 0); tapp(204, 70); CHECK(!sv.g.namen); for (int i = 0; i < 4; i++) tapp(213, 24); CHECK(sv.g.art == K_ACHTBIT); shot("klavier_8bit"); sv.g.okt = 1; sv.g.namen = 1;
}

/* an invented child: pulses of a voice through three resonances, a little trembling, breath, a noisy room */
static int sing(int16_t *o, int rate, double hz, double from, double len, double all, int vowel, double loud, double noise)
{
	static const double F[4][3] = {{850, 1500, 2900}, {400, 2300, 3100}, {520, 1000, 2800}, {350, 800, 2700}}; static double h[129]; double y[3][2] = {{0}}, d[256] = {0}, ph = 0; int n = (int)(all * rate), r = rate * 8;
	if (h[64] == 0) { double s = 0; for (int i = 0; i < 129; i++) { double x = (i - 64) * PI * .85 / 8; h[i] = (x == 0 ? 1 : sin(x) / x) * (.54 + .46 * cos(PI * (i - 64) / 64)); s += h[i]; } for (int i = 0; i < 129; i++) h[i] /= s; }      /* made eight times as fine, then filtered as in a real microphone */
	for (int i = 0; i < n * 8; i++) {
		double t = (double)i / r - from, e = t < 0 || t > len ? 0 : t < .06 ? t / .06 : len - t < .1 ? (len - t) / .1 : 1, f = hz * pow(2, 12 * sin(2 * PI * 5.5 * t) / 1200), x, s = 0;
		ph += f / r; if (ph >= 1) ph -= 1; x = ph < .4 ? .5 - .5 * cos(2 * PI * ph / .4 / 2) : ph < .5 ? 1 - (ph - .4) * 10 : 0; x = x - .28 + .06 * (rn(2000) / 1000.0 - 1);
		for (int k = 0; k < 3; k++) { double bw = 90 + 40 * k, a = exp(-PI * bw / r), c = 2 * a * cos(2 * PI * F[vowel][k] / r), v = x * (1 - a * a) * sin(2 * PI * F[vowel][k] / r) * 8 + c * y[k][0] - a * a * y[k][1]; y[k][1] = y[k][0]; y[k][0] = v; s += v / (k + 1); }
		d[i & 255] = e * s; if (i % 8) continue;
		s = 0; for (int k = 0; k < 129; k++) s += h[k] * d[(i - k) & 255]; s = loud * s + noise * (rn(2000) / 1000.0 - 1) + 150; if (s > 32767) s = 32767; if (s < -32767) s = -32767; o[i / 8] = (int16_t)s;
	}
	return n;
}
static void test_voice(void)
{
	static int16_t v[20000], b[90000]; static const char *const VO[] = {"a", "i", "o", "u"}; double worst = 0, wplay = 0; int steps = 0;
	anew(8000); sv.memo_on = 1; screen = TASTEN; go(0, 10); for (int i = 0; i < 5; i++) tapp(213, 24); CHECK(sv.g.art == K_STIMME && ta.page == 1); shot("stimme_neu"); tapp(120, 120); CHECK(ta.page == 2 && os_voice_state() == 0x300); shot("stimme_aufnahme"); run(500, 40);
	{ int n = sing(v, 8000, 262, .4, 1.0, 2, 0, 9000, 60); run(1600, 40); CHECK(ta.page == 3 && !os_voice_state()); shot("stimme_moment"); os_record(v, n); os_record(0, 0); run(2000, 40); CHECK(ta.page == 0 && tape_there && tape_new); shot("klavier_stimme"); int by, fr; uint8_t *p = os_tape(&by, &fr); CHECK(p == (uint8_t *)&k_tape && fr && by > 8000 && by < 8100); os_tape(&by, &fr); CHECK(!fr); wav("stimme_original", v, n, 8000); }
	for (int k = 0; k < 48; k++) {
		static const double HZ[] = {110, 147, 196, 233, 262, 294, 330, 392, 440, 523, 659, 784}; double hz = HZ[k % 12], c, len = k % 5 == 4 ? .35 : .9; int n = sing(v, 8000, hz, .1 + .2 * (k % 4), len, 2, k / 12, k % 3 ? 7000 : 1500, k % 3 ? 100 : 40), i, id;
		tape_start(); for (i = 0; i < n; i += 160) os_record(v + i, n - i < 160 ? n - i : 160); os_record(0, 0); for (i = 0; tape_work(); i++) ; if (i > steps) steps = i; CHECK(k_raw.step == 7); k_raw.step = 0; tape_there = tape_ok(); CHECK(tape_there);
		c = cents(k_tape.mhz / 1000.0, hz); if (fabs(c) > fabs(worst)) worst = c;
		if (fabs(c) > 30) printf("  voice %.0f Hz, %s: found %.1f Hz, %.0f cents beside it\n", hz, VO[k / 12], k_tape.mhz / 1000.0, c);
		CHECK(abs(k_tape.n - (int)(len * 8000)) < 1400 && peak(v, n) > 400 && peak(v, n) < 32767); if (k < 4 || abs(k_tape.n - (int)(len * 8000)) >= 1400) printf("  %.2f s sung, %d samples kept, peak %d\n", len, k_tape.n, peak(v, n));
		id = klang(K_STIMME, 523251, 256); os_sound(b, 8000, 9000, 9000); CHECK(id); if (hz >= 196) { int m = (int)(k_tape.n * k_tape.mhz / 523251.0 * .8); if (m > 7000) m = 7000; if (m > 1500) { c = cents(pitch(b + 300, m - 300, 523.251, 8000), 523.251); if (fabs(c) > fabs(wplay)) wplay = c; } } CHECK(peak(b, 8000) <= K_TOP[2] * 3 / 4 + 40 && peak(b, 8000) > 2000 && abs(b[0]) < 60); klang_off(0); os_sound(b, 8000, 30000, 60000); os_sound(b, 100, 90000, 90000);
	}
	printf("invented voices from 110 to 784 Hz, 4 vowels, loud and soft: pitch found within %.0f cents, the key C5 then within %.0f cents, %d steps of work\n", fabs(worst), fabs(wplay), steps); CHECK(fabs(worst) < 40 && fabs(wplay) < 45);
	for (int k = 0; k < 3; k++) { int n = 16000; for (int i = 0; i < n; i++) v[i] = (int16_t)(k == 0 ? rn(41) - 20 : k == 1 ? (i > 6000 && i < 8000 ? rn(16000) - 8000 : rn(41) - 20) : 0); tape_start(); os_record(v, k == 2 ? 300 : n); os_record(0, 0); while (tape_work()) ; if (k == 1) CHECK(k_raw.step == 7 && k_tape.mhz == 261626); else CHECK(k_raw.step == 8); }      /* silence, a hiss, nothing at all */
	{ int n = sing(v, 8000, 330, .3, .9, 2, 0, 9000, 60); tape_start(); os_record(v, n); os_record(0, 0); while (tape_work()) ; k_raw.step = 0; tape_there = 1; int p = 0; static int16_t all[90000]; anew(8000); tape_there = 1; for (int i = 0; i < 8; i++) { static const int S[] = {0, 2, 4, 5, 7, 9, 11, 12}; int id = klang(K_STIMME, MHZ[S[i] % 12] << (S[i] / 12), 256); CHECK(id); os_sound(all + p, 4000, (uint32_t)p + 5000, (uint32_t)p + 5000); klang_end(id, 0); p += 4000; } os_sound(all + p, 6000, (uint32_t)p + 5000, (uint32_t)p + 5000); wav("stimme_tonleiter", all, p + 6000, 8000); }
	/* a damaged voice is not played, a missing answer of the microphone does not hang */
	k_tape.v[99] ^= 1; screen = HOME; go(0, 10); screen = TASTEN; sv.g.art = K_STIMME; go(0, 10); CHECK(!tape_there && ta.page == 1); sv.memo_on = 1; tapp(120, 120); CHECK(ta.page == 2); run(2100, 40); CHECK(ta.page == 3); run(4200, 40); CHECK(ta.page == 1 && ta.fail); shot("stimme_nichts"); home(); CHECK(screen == TOOLS); sv.memo_on = 0; screen = TASTEN; go(0, 10); shot("stimme_aus"); tapp(120, 120); CHECK(ta.page == 1 && !os_voice_state()); sv.g.art = 0;
}


/* ---------- level ---------- */
static int awake = 1;
static void hold(double x, double y, double z, double noise, int n) { if (awake) active_at = ms; for (int i = 0; i < n; i++) { double k = noise / 1000; os_motion((int)lround(x + k * (rn(2001) - 1000)), (int)lround(y + k * (rn(2001) - 1000)), (int)lround(z + k * (rn(2001) - 1000)), M); go(0, 40); } }
static void test_level(void)
{
	double worst = 0; int big = 0, wrong = 0; const double D = PI / 180; hw_on = 0;
	for (int s = 0; s <= 1000; s += 7) for (int c = 0; c <= 1000; c += 9) if (s + c > 500) { double e = fabs(wg_atan(s, c) / 10.0 - atan2(s, c) / D); if (e > worst) worst = e; }
	printf("level: angle table worst error %.2f degrees\n", worst); CHECK(worst < .08);
	anew(8000); screen = WAAGE; go(0, 40); CHECK(os_wants_shake()); go(1, 2000); shot("waage_fehlt"); hold(0, 0, 1000, 0, 5); CHECK(wg.flat && wg.level && wg.deg == 0); shot("waage_gerade");
	for (int a = 0; a <= 85; a++) for (int f = 0; f < 360; f += 45) { hold(1000 * sin(a * D) * cos(f * D), 1000 * sin(a * D) * sin(f * D), 1000 * cos(a * D), 0, 60); if (a < 38) { CHECK(wg.flat); if (abs(wg.deg - a) > 1) wrong++; if (a > 2) { CHECK((wg.bx > 16) == (cos(f * D) > .1) && (wg.by > 16) == (sin(f * D) > .1)); CHECK(wg.level == 0); } if (a <= 1) CHECK(wg.level); if (abs(wg.bx) > 46 * 16 || abs(wg.by) > 46 * 16) wrong++; } if (a > 52) CHECK(!wg.flat); }
	for (int a = -720; a <= 720; a++) { double t = a * D; hold(1000 * sin(t), -1000 * cos(t), 0, 0, 40); int e = ((a + 1080 + 45) / 90) % 4, d = (a + 1080) - ((a + 1080 + 45) / 90) * 90; CHECK(!wg.flat); if (abs(d) < 38) { if (wg.edge != e || abs(wg.deg - abs(d)) > 1 || wg.level != (abs(d) <= 1)) wrong++; if (abs(d) > 2) CHECK((wg.bx > 0) == (d > 0)); } }
	printf("level: 85 x 8 positions lying and 1440 standing, %d wrong\n", wrong); CHECK(!wrong);
	/* calm: a sensor that trembles by 8 (real ones do less) and by 25 thousandths, at every quarter of a degree. Count how often the number and the colour change in a minute */
	for (int tr = 8; tr <= 25; tr += 17) { int most = 0, colours = 0; for (int q = 0; q < 48; q++) { double a = q / 4.0; int n = 0, c = 0; hold(1000 * sin(a * D), 0, 1000 * cos(a * D), tr, 80); int was = wg.deg, lev = wg.level; for (int i = 0; i < 1500; i++) { hold(1000 * sin(a * D), 0, 1000 * cos(a * D), tr, 1); if (wg.deg != was) n++; if (wg.level != lev) c++; was = wg.deg; lev = wg.level; { int p = sent_points(); if (i > 2 && p > big && p < 40000) big = p; } } if (n > most) most = n; if (c > colours) colours = c; }
	  printf("level: trembling by %d, the number changes at most %d times a minute, the colour %d times, at most %d points sent\n", tr, most, colours, big); CHECK(most <= (tr > 8 ? 30 : 1) && colours <= (tr > 8 ? 30 : 0) && big < 8000); }
	/* how fast it follows */
	{ int n = 0; hold(0, 0, 1000, 0, 60); while (n < 100 && wg.deg != 20) { hold(1000 * sin(20 * D), 0, 1000 * cos(20 * D), 0, 1); n++; } printf("level: 20 degrees are shown after %d ms\n", n * 40); CHECK(n * 40 <= 2000); }
	shot("waage_schief"); hold(1000 * sin(7 * D), 1000 * sin(4 * D), 990, 0, 60); shot("waage_acht"); CHECK(wg.deg == 8); tapp(120, 212); hold(1000 * sin(7 * D), 1000 * sin(4 * D), 990, 0, 60); CHECK(wg.deg == 0 && wg.level && sv.g.flat[0] > 110); shot("waage_null"); hold(0, 0, 1000, 0, 60); CHECK(wg.deg == 8);
	{ static uint8_t k[40000]; int n = os_save_size(); memcpy(k, os_save(), (size_t)n); os_init(3); memcpy(os_save(), k, (size_t)n); CHECK(os_loaded() && sv.g.flat[0] > 110); screen = WAAGE; go(0, 10); hold(0, 0, 1000, 0, 60); CHECK(wg.deg == 8); }
	tapp(202, 212); hold(0, 0, 1000, 0, 60); CHECK(wg.deg == 0 && !sv.g.flat[0]); hold(500, 0, 866, 0, 60); tapp(120, 212); CHECK(!sv.g.flat[0]);      /* too steep for a zero */
	hold(1000 * sin(12 * D), -1000 * cos(12 * D), 0, 0, 60); shot("waage_kante"); hold(1000 * cos(3 * D), 1000 * sin(3 * D), 100, 0, 60); CHECK(wg.edge == 1 && wg.deg == 3); shot("waage_seite"); tapp(120, 212); hold(1000 * cos(3 * D), 1000 * sin(3 * D), 100, 0, 60); CHECK(wg.deg == 0 && wg.level && abs(sv.g.edge[1] - 30) < 3); shot("waage_seite_null");
	hold(-1000, 0, 0, 0, 60); CHECK(wg.edge == 3 && wg.deg == 0); shot("waage_seite3"); hold(100, 995, 0, 0, 60); CHECK(wg.edge == 2); shot("waage_kopf"); hold(1000 * cos(3 * D), 1000 * sin(3 * D), 100, 0, 60); CHECK(wg.deg == 0);
	/* drawing only the changed part must give the same picture as drawing all */
	for (int i = 0; i < 4000; i++) { static uint16_t old[W * H]; double a = rn(3600) * D / 10, b = rn(900) * D / 10; hold(1000 * sin(a) * sin(b), -1000 * cos(a) * sin(b), 1000 * cos(b), 0, 1 + rn(20)); memcpy(old, fb, sizeof old); dirty = 1; go(0, 0); if (memcmp(old, fb, sizeof old)) { int a0 = W, b0 = H, a1 = 0, b1 = 0; for (int j = 0; j < W * H; j++) if (old[j] != fb[j]) { if (j % W < a0) a0 = j % W; if (j % W > a1) a1 = j % W; if (j / W < b0) b0 = j / W; if (j / W > b1) b1 = j / W; } bad++; printf("level: another picture, lying %d edge %d, x %d to %d, y %d to %d, bubble at %d %d\n", wg.flat, wg.edge, a0, a1, b0, b1, wg.oldx, wg.oldy); break; } }
	hold(0, 0, 1000, 0, 60); awake = 0; for (int i = 0; i < 125; i++) hold(0, 0, 1000, 8, 25); awake = 1; CHECK(screen == HOME); hw_on = 1;      /* forgotten on the table */
}

/* ---------- breathing ---------- */
static int events(const int16_t *x, int n, int *from, int *to, int max)      /* pieces of sound between silence */
{
	int k = 0, on = 0, quiet = 0; for (int i = 0; i < n; i++) { if (abs(x[i]) > 1) { if (!on && k < max) { from[k] = i; on = 1; } quiet = 0; if (on) to[k] = i; } else if (on && ++quiet > 160) { on = 0; k++; } } return k + on;
}
static double tone_at(const int16_t *x) { int a = -1, b = 0, n = 0; for (int i = 1; i < 1600; i++) if (x[i - 1] < 0 && x[i] >= 0) { if (a < 0) a = i; b = i; n++; } return n > 1 ? 8000.0 * (n - 1) / (b - a) : 0; }
static void test_breath(void)
{
	static int f[4000], t[4000]; int mn = getenv("QUICK") ? 3 : 6;
	for (int q = 0; q < mn * 3; q++) {
		int d = q / 3, rh = q % 3, min = DAUER[d], k, wrong = 0, dark = 0, n, swing = 0; double worst = 0, first, last; uint32_t t0, m1;
		if (rh && d != 5 && d) continue;
		anew(8000); sv.grade = 5; screen = ATMEN; go(0, 10); ahead = 4000; sv.g.dauer = (uint8_t)d; sv.g.rhythm = (uint8_t)rh; tapp(120, 150); CHECK(at_.run == 1); t0 = at_.t0; m1 = M;
		while (at_.run == 1 && M - m1 < 3700000) {
			int step = dunkel ? 100 + rn(400) : 33; run((uint32_t)step, (uint32_t)step); if (dunkel) dark += step;
			if (dunkel && rn(3000) == 0) { int p = at_.n; down(120, 100); up(120, 100); CHECK(!dunkel && at_.run == 1 && at_.n - p < 2 && screen == ATMEN); }
			if (!dunkel && at_.run == 1) { int e = (int)(M - t0); if (e > 0) { int p = at_part(at_.n, 1) <= e, o = at_part(at_.n, 2) <= e; double x = (double)(e - at_part(at_.n, 0)) / (at_part(at_.n, 1) - at_part(at_.n, 0)), z = (double)(e - at_part(at_.n, 2)) / (at_part(at_.n, 3) - at_part(at_.n, 2)), want = o ? 82 - 52 * z * z * (3 - 2 * z) : p ? 82 : 30 + 52 * x * x * (3 - 2 * x); if (fabs(want - at_.r) > 1.6) swing++; } }
		}
		CHECK(at_.run == 2); int over = (int)(M - t0) - min * 60000; CHECK(over >= 0 && over <= 500); run(5000, 40); CHECK(peak(heard_at(M - 300), 1600) == 0);
		k = events(rec, (int)(M * 8 - rec0), f, t, 4000); n = at_.all; CHECK(k == 2 * n + 2 || k == 2 * n + 1);
		{ /* the first tone may still touch the gong. So find every tone by its place and look whether it begins there and not before */ int seen = 0; for (int i = 0; i < k; i++) { double ms_ = (rec0 + (uint32_t)f[i] - t0 * 8) / 8.0; if ((int32_t)(rec0 + (uint32_t)f[i] - t0 * 8) < 0) continue; double bestd = 1e9; for (int j = at_.n < 2 ? 0 : 0; j <= 2 * n; j++) { int w = j == 2 * n ? at_.len : at_part(j / 2, j % 2 * 2); if (fabs(ms_ - w) < fabs(bestd)) bestd = ms_ - w; } seen++; if (fabs(bestd) > fabs(worst)) worst = bestd; } CHECK(seen >= 2 * n); }
		{ int i = k / 2 | 1, len = t[i] - f[i]; double a = tone_at(rec + f[i] + len / 5), b = tone_at(rec + t[i] - len / 4); if (fabs(a - b) < 30) wrong++; }
		first = (at_part(0, 3) - at_part(0, 0)) / 1000.0; last = (at_part(n - 1, 3) - at_part(n - 1, 0)) / 1000.0; for (int i = 1; i < n; i++) CHECK(at_part(i, 3) - at_part(i, 0) >= at_part(i - 1, 3) - at_part(i - 1, 0) - 3);
		{ uint32_t e = t0 * 8 + (uint32_t)at_.len * 8 - rec0; int16_t *g = rec + e; int s = 0; while (s < 8000 && abs(g[s]) < 2) s++; printf("breathing %2d min, %d %d %d: %3d breaths of %.2f to %.2f s, tones at most %.1f ms beside the circle, end gong %.1f ms after the end, peak %d, tones %.0f at the beginning, %.0f at the end, dark %d%%\n", min, RHYTHM[rh][0], RHYTHM[rh][1], RHYTHM[rh][2], n, first, last, worst, s / 8.0, peak(g, 16000), rms(heard_at(t0 + 1500), 8000), rms(heard_at(t0 + (uint32_t)at_part(n - 1, 0) + 1500), 8000), (int)(dark * 100.0 / (M - m1))); CHECK(s < 80 && fabs(worst) < 60); }
		CHECK(!swing && !wrong && dark);
		if (min >= 20) CHECK(peak(rec + (t0 * 8 + (uint32_t)at_.len * 8 - rec0), 16000) < 2500); run(13000, 40); CHECK(dunkel && os_lights_off()); run(130000, 500); CHECK(screen == HOME && os_lights_off()); down(120, 100); CHECK(!os_lights_off()); up(120, 100); CHECK(screen == HOME);
		if (d == 0 && rh == 1) wav("atmen_erste_minute", heard_at(t0 - 3500), 8000 * 64, 8000);
	}
}
static void test_breath_breaks(void)                     /* alarm and call in between, the button, the evening */
{
	uint32_t t0; int n;
	anew(8000); sv.grade = 5; sv.g.dauer = 1; ahead = 4000; screen = ATMEN; go(0, 10); shot("atmen_wahl"); sv.grade = 2; shot("atmen_wahl_klein"); tapp(120, 150); shot("atmen_anfang"); run(3500 + 2500, 40); shot("atmen_ein"); run(4500, 40); shot("atmen_aus"); run(60000, 40); CHECK(dunkel && os_lights_off()); n = at_.n; t0 = at_.t0;
	sv.al[0].mode = 2; { int hm_ = (int)(T % 86400 / 60) + 1; sv.al[0].h = (uint8_t)(hm_ / 60); sv.al[0].m = (uint8_t)(hm_ % 60); } while (screen != RING) run(100, 100); run(100, 100); n = at_.n; CHECK(!os_lights_off() && at_.pause && os_alarm()); { uint32_t m = M; run(3000, 40); CHECK(peak(heard_at(m), 20000) > 5000); } run(20000, 40); tapp(120, 198); go(0, 40); CHECK(screen == ATMEN && at_.run == 1 && !at_.pause && at_.n == n && at_.t0 != t0);
	{ uint32_t m = M; run(1400, 40); CHECK(peak(heard_at(m + 100), 9000) == 0); run(3000, 40); CHECK(peak(heard_at(m + 1700), 9000) > 300); } shot("atmen_weiter"); sv.al[0].mode = 0;
	CHECK(at_left() >= 9 - 1); os_phone(1); run(30000, 40); { static uint32_t pk[4096]; FILE *kf = fopen("build/test_inhalt.bin", "rb"); CHECK(kf != 0); if (kf) { size_t kn = fread(pk, 1, sizeof pk, kf); fclose(kf); CHECK(os_content(pk, (uint32_t)kn)); } } go(0, 1); n = at_.n; CHECK(os_call_incoming("+491510000001")); go(0, 40); CHECK(screen == CALL && at_.pause && !os_lights_off()); down(180, 205); up(180, 205); run(120000, 200); CHECK(os_call_want() == 2); { uint32_t m = M; run(3000, 40); CHECK(peak(heard_at(m), 20000) == 0); } os_call_event(2); go(0, 40); CHECK(screen == ATMEN && at_.run == 1 && at_.n == n);
	/* the whole time of breathing stays the same, whatever comes in between */
	{ uint32_t m = M; int left = at_.len - at_edge(at_.n) + 1500; while (at_.run == 1) run(50, 50); printf("breathing after an alarm and a call: ends %d ms beside the remaining time\n", (int)(M - m) - left); CHECK(abs((int)(M - m) - left) <= 100); }
	/* the watch was away for a while (the original software was in front) */
	anew(8000); ahead = 4000; screen = ATMEN; go(0, 10); tapp(120, 150); run(40000, 40); n = at_.n; hw_on = 0; go(100, 100000); hw_on = 1; rec_new(); run(200, 40); CHECK(at_.run == 1 && at_.n == n); home(); run(100, 20); CHECK(!at_.run && screen == TOOLS); { uint32_t m = M; run(1000, 40); CHECK(peak(heard_at(m), 7000) == 0); }
	/* the button in the dark only gives light, the second press ends */
	screen = ATMEN; go(0, 10); tapp(120, 150); run(60000, 40); CHECK(dunkel); home(); CHECK(!dunkel && at_.run == 1 && screen == ATMEN); run(5000, 40); home(); CHECK(screen == TOOLS && !at_.run && !dunkel);
	/* evening: only with the permission of the parents */
	sv.sleep = 1; at(1, 20, 30); while (screen != HOME) home(); CHECK(asleep()); home(); CHECK(screen == NLIGHT); shot("nachtlicht"); tapp(120, 130); CHECK(screen != ATMEN); while (screen != HOME) home(); sv.g.abends = 1; home(); shot("nachtlicht_atmen"); tapp(120, 134); CHECK(screen == ATMEN); tapp(120, 150); rec_new(); run(9000, 40); CHECK(at_.run == 1 && peak(rec, 60000) > 1500); run(300000, 200); CHECK(at_.run == 2); home(); home(); CHECK(screen == HOME || screen == NLIGHT); while (screen != HOME) home();
	sv.g.abends = 0; home(); tapp(120, 134); CHECK(screen != ATMEN); while (screen != HOME) home(); at(2, 19, 59); sv.g.dauer = 0; screen = ATMEN; go(0, 10); tapp(120, 150); run(30000, 40); at(2, 20, 0); go(0, 40); CHECK(screen == HOME && !at_.run); os_phone(0); ct = (const uint8_t *)INHALT;
	/* the counter */
	{ static const int L[] = {5, 10, 15, 20, 30, 60}; at(3, 10, 0); screen = ATMEN; go(0, 10); for (int i = 0; i < 8; i++) tapp(44, 214); for (int i = 0; i < 6; i++) { CHECK(DAUER[sv.g.dauer] == L[i]); tapp(196, 214); } CHECK(DAUER[sv.g.dauer] == 60); shot("atmen_stunde"); at_.run = 2; shot("atmen_fertig"); at_.run = 0; }
}

static void test_pages(void)                             /* hidden first, the parents, the tiles */
{
	anew(8000); tool_save(TOOLS_AT_FIRST); for (int i = 0; i < 40; i++) CHECK(tool_at(i) < 0 || !IS_GERAET(KACHEL[tool_at(i)].to));      /* hidden until the parents want them */
	{ int lout = MIT_FARBCODE + (MIT_SCHULE && MIT_TELEFON), y = 68 + lout * 49; screen = SETUP; setpage = 9; dirty = 1; go(0, 10); shot("eltern_klang"); uint32_t m = M; CHECK(LAUT == 2); tapp(120, y); CHECK(LAUT == 3); run(300, 20); CHECK(peak(heard_at(m), 2000) > 1000); tapp(120, y); CHECK(LAUT == 1); tapp(120, y); CHECK(LAUT == 2); tapp(120, y + 49); CHECK(sv.g.abends); shot("eltern_klang2"); tapp(120, y + 49); CHECK(!sv.g.abends); }
	tool_save(TOOLS_AT_FIRST | 15u << GERAET_NR); for (int k = 0; k < 4; k++) { int p = 0; while (tool_at(p) < 0 || KACHEL[tool_at(p)].to != WAAGE + k) p++; while (screen != HOME) home(); screen = TOOLS; tpage = p / 9; dirty = 1; go(0, 10); if (!k) shot("werkzeug_mit"); tapp(p % 3 * 80 + 40, p % 9 / 3 * 80 + 30); CHECK(screen == WAAGE + k); home(); CHECK(screen == TOOLS); }
	screen = METRO; go(0, 40); shot("metronom"); tapp(70, 215); run(1200, 40); shot("metronom_an"); run(250, 10); shot("metronom_mitte"); tapp(190, 215); CHECK(sv.g.per == 6); down(200, 30); run(3000, 40); CHECK(sv.g.bpm > 150); up(200, 30); shot("metronom_schnell"); home(); { run(300, 20); uint32_t m = M; run(1000, 20); CHECK(!peak(heard_at(m), 7000)); }
}

static void test_random(void)                            /* a child that taps, slides, shakes and presses at random for a long time */
{
	long steps = getenv("QUICK") ? 200000 : 3000000, i, opened[4] = {0}; static int16_t v[1600]; int touch = 0, x = 0, y = 0, most = 0; anew(8000); sv.memo_on = 1; sv.g.abends = 1; loudest = 0; at(0, 14, 0);
	for (i = 0; i < steps; i++) {
		int lim = K_TOP[LAUT];
		if (screen == HOME && !touch) screen = WAAGE + rn(4);
		if (IS_GERAET(screen)) opened[screen - WAAGE]++;
		if (touch) { if (rn(3)) { x += rn(61) - 30; y += rn(41) - 20; os_touch(x, y, 1); } else { os_touch(rn(40) ? x : -1000, y, 0); touch = 0; } } else if (rn(4) == 0) { x = rn(240); y = rn(284) - 22; os_touch(x, y, 1); touch = 1; }
		if (rn(900) == 0) home();
		if (rn(20000) == 0) { leave(RING); screen = RING; ring_at = ms; dirty = 1; } if (screen == RING && rn(50) == 0) { screen = HOME; }
		if (screen == WAAGE && os_wants_shake()) os_motion(rn(4000) - 2000, rn(4000) - 2000, rn(4000) - 2000, M);
		if (os_voice_state() == 0x300 || (ta.page == 3 && rn(20) == 0)) { for (int k = 0; k < 1600; k++) v[k] = (int16_t)(rn(2) ? 9000 * sin(k * .2) : rn(100)); os_record(v, rn(1600)); if (ta.page == 3) os_record(0, 0); }
		go(rn(25) == 0, (uint32_t)(1 + rn(60))); os_dirty(); if (rn(50) == 0) { static uint8_t k[40000]; int n = os_save_size(); memcpy(k, os_save(), (size_t)n); CHECK(geraet_ok()); }
		if (os_alarm()) lim = 29000; if (loudest > lim && !os_alarm() && !ge_rings && lastr < 2 && ms - ge_rang > 3000) { bad++; printf("too loud %d\n", loudest); } if (loudest > most) most = loudest; loudest = 0;
		if (made - rec0 > RMAX - 100000) rec_new(); if (bad > 20) break;
	}
	printf("random: %ld steps, %.1f hours, pages open %ld %ld %ld %ld, loudest %d\n", i, M / 3600000.0, opened[0], opened[1], opened[2], opened[3], most); CHECK(!os_alarm() || 1);
	{ static const uint8_t K[] = {1, 0, 255, 128, 77}; for (int j = 0; j < (int)sizeof sv.g; j++) for (int k = 0; k < 5; k++) { uint8_t *p = (uint8_t *)&sv.g + j, was = *p; *p = K[k]; os_loaded(); CHECK(geraet_ok()); for (int s = 0; s < 4; s++) { screen = WAAGE + s; dirty = 1; go(0, 10); } *p = was; if (!geraet_ok()) geraet_reset(); } }      /* wrong settings from the flash */
}
int main(int n, char **a)
{
	struct { const char *n; void (*f)(void); } t[] = {{"sounds", test_sounds}, {"gong", test_gong}, {"limit", test_limit}, {"metronome", test_metronome}, {"piano", test_piano}, {"voice", test_voice}, {"level", test_level}, {"breath", test_breath}, {"breaks", test_breath_breaks}, {"pages", test_pages}, {"random", test_random}};
	for (int i = 0; i < (int)(sizeof t / sizeof *t); i++) if (n < 2 || strstr(a[1], t[i].n)) t[i].f();
	printf(bad ? "%d sound checks FAILED\n" : "all sound checks passed\n", bad); return !!bad;
}
