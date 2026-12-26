/* Sound for everything: alarm, timer, games and gadgets. Part of owl.c, included there behind the running state. Needs owl.h and ms, nothing else:
 * no floating point, no library, no file.
 *
 *   numbers   every sample has a number. It goes on in silence too, k_rate of them a second. What number n sounds like depends only on n and on what has
 *             been started, never on the size of the blocks or on how often they are fetched. So the hardware layer makes some in advance, and when
 *             a finger comes it fetches the same numbers once more and writes over what nobody has heard yet. The seam cannot be heard
 *   sound     up to six sine waves, each with its own strength and its own way to fade. Beginning and end are always soft, so nothing clicks
 *   beat      the place of every beat is counted in samples with the remainder kept. The error stays below one sample, after an hour too
 *   limit     the parents set it with klang_limit(). No sample is ever above it, whatever sounds at the same time
 *   voice     one second from the microphone, 8 bits a sample (mu law, sounds like 13), played faster or slower for each key */

typedef struct { uint16_t ratio, half; uint8_t part; } Welle;          /* ratio 1024: the tone itself. half: ms until half as strong, 0 never. part of 255 */
typedef struct { uint16_t on, off, life; uint8_t loud, how, n; Welle w[6]; } Klang;      /* ms for beginning, end, and at most altogether */
enum { K_KLAVIER, K_FLOETE, K_GLOCKEN, K_ORGEL, K_ACHTBIT, K_STIMME, K_GONG, K_ATEM, K_TICK, K_TACK, K_WECKER, K_KINDS };
enum { K_SHORT = 1, K_SING = 2, K_AIR = 4, K_STEPS = 8, K_ALARM = 16 };       /* high tones fade faster, trembles a little, breath in it, coarse steps, above the limit */
static const Klang KLANG[K_KINDS] = {
	{3, 160, 4000, 170, K_SHORT, 6, {{1024, 520, 112}, {2049, 380, 70}, {3076, 260, 36}, {4108, 170, 20}, {5144, 120, 11}, {6185, 80, 6}}},
	{45, 90, 7000, 130, K_SING | K_AIR, 3, {{1024, 0, 200}, {2048, 0, 36}, {3072, 0, 12}}},
	{2, 900, 3500, 165, K_SHORT, 4, {{2048, 600, 160}, {4096, 260, 24}, {5644, 140, 45}, {11060, 50, 26}}},
	{18, 70, 12000, 145, 0, 5, {{512, 0, 45}, {1024, 0, 90}, {2048, 0, 65}, {3072, 0, 25}, {4096, 0, 30}}},
	{2, 40, 6000, 80, K_STEPS, 4, {{1024, 0, 150}, {3072, 0, 50}, {5120, 0, 30}, {7168, 0, 21}}},
	{4, 90, 4000, 190, 0, 0, {{0, 0, 0}}},
	{14, 1600, 4200, 215, 0, 6, {{1024, 1100, 78}, {1031, 1000, 52}, {1546, 760, 44}, {2079, 520, 36}, {2796, 300, 27}, {3850, 160, 18}}},     /* two waves close together: it breathes */
	{900, 1500, 20000, 110, 0, 3, {{1024, 0, 205}, {2048, 0, 38}, {3072, 0, 12}}},
	{1, 30, 90, 200, 0, 2, {{1024, 13, 200}, {2740, 6, 55}}},
	{1, 40, 110, 235, 0, 2, {{1024, 17, 200}, {2740, 8, 55}}},
	{4, 300, 1400, 255, K_ALARM, 4, {{1024, 260, 140}, {2048, 180, 60}, {3072, 110, 35}, {5530, 60, 20}}} };

#define K_VOICES 6
#define K_SEG 64                                         /* fading and pitch are worked out every 64 samples and go straight in between */
#define K_LIMITS 3
#define K_MOST 29000                                     /* only the alarm */
static const uint16_t K_TOP[K_LIMITS + 1] = {0, 5200, 9200, 16400};      /* the loudest sample for each setting, 5 dB apart. 32767 is all the amplifier can take */
static const uint16_t K_HALF[33] = {32768, 32066, 31379, 30706, 30048, 29405, 28774, 28158, 27554, 26964, 26386, 25821, 25268, 24726, 24196, 23678, 23170,
	22674, 22188, 21713, 21247, 20792, 20347, 19911, 19484, 19066, 18658, 18258, 17867, 17484, 17109, 16743, 16384};      /* half as much in 32 steps */
typedef struct {
	uint32_t at, on, off, rel, up, down, inc[6], fall[6]; int32_t slope;      /* at: number of the first sample. The rest counts from there */
	uint8_t kind, n, use, stop; uint16_t loud, id;       /* use: 0 free, 1 begins with the next block, 2 has its place. stop: 1 shall end softly, 2 fast, 3 and 4 it does */
} Ton;
static Ton k_ton[K_VOICES], k_click[2];
typedef struct { uint32_t at, n, from; int rest, bpm, per, on; } Takt;      /* at: a beat that is over, n: its number. on: 1 begins with the next block, 2 runs. from: the first block */
static Takt k_takt, k_last;                              /* k_last: the one before. Its last beat may sound to its end, on 1 until the next block, then 2. from: no beat after that */
static int k_rate, k_step = 2, k_quiet, k_new, k_keep; static uint16_t k_id;          /* k_rate 0: this watch has no speaker. k_new: fetch again, 1 something ends, 2 something begins. k_keep: the speaker stays awake in silence too */
static uint32_t k_heard, k_heard_ms, k_made; static int16_t k_sin[2049];      /* k_sin: once round, so fine that nothing has to be worked out between two places */

/* ---------- the voice of the child. One block, so that the hardware layer can keep it ---------- */
#define K_TAPE 8000
static struct { uint32_t check; uint32_t mhz; int32_t n; uint8_t v[K_TAPE]; } k_tape;     /* mhz: pitch in thousandths of a hertz, 0 none was found */
static uint32_t tape_sum(void) { uint32_t s = 0x51AB5EEDu ^ k_tape.mhz ^ (uint32_t)k_tape.n << 7; int i; for (i = 0; i < K_TAPE; i++) s = (s << 5 | s >> 27) + k_tape.v[i]; return s; }
static int tape_new, tape_there;                                 /* checked when the keyboard opens and after a recording */
static int tape_ok(void) { return k_tape.n >= 400 && k_tape.n <= K_TAPE && k_tape.mhz >= 60000 && k_tape.mhz <= 1500000 && k_tape.check == tape_sum(); }
static uint8_t mu_in(int v) { int s = v < 0 ? 128 : 0, e = 7, m; if (v < 0) v = -v; if (v > 32635) v = 32635; v += 132; for (m = 0x4000; !(v & m) && e; m >>= 1) e--; return (uint8_t)(s | e << 4 | (v >> (e + 3) & 15)); }
static int mu_out(int c) { int v = (((c & 15) << 3) + 132) << (c >> 4 & 7); return c & 128 ? 132 - v : v - 132; }

/* ---------- small sums ---------- */
static int k_wave(uint32_t p) { int i = (int)(p >> 21), a = k_sin[i]; return a + ((k_sin[i + 1] - a) * (int)(p >> 13 & 255) >> 8); }      /* 2^32 is once round, 16384 is 1 */
static int k_fade(uint32_t k, uint32_t fall)             /* 32768 at the beginning, half after 2^20 */
{
	uint32_t x = k * fall, s = x >> 20; int i = (int)(x >> 15 & 31), a = K_HALF[i];
	return s > 15 ? 0 : (a - ((a - K_HALF[i + 1]) * (int)(x & 32767) >> 15)) >> s;
}
static int k_soft(uint32_t x) { int a = x > 32768 ? 32768 : (int)x; return ((a * a >> 15) * (98304 - 2 * a)) >> 15; }      /* 0 to 32768, begins and ends flat */
static uint32_t k_ms(int t) { return (uint32_t)t * (uint32_t)(k_rate ? k_rate / 1000 : 8); }      /* ms into samples */
static uint32_t k_when(uint32_t t)                       /* number of the sample that is heard at the time t in ms */
{
	return k_heard + (t - k_heard_ms) * (uint32_t)(k_rate ? k_rate / 1000 : 8);
}
static uint32_t k_now(void) { return k_when(ms); }
static uint32_t k_pitch(uint32_t mhz) { return (uint32_t)((uint64_t)mhz * 2251799814u >> (k_rate > 8000 ? 23 : 22)); }      /* thousandths of a hertz into steps of the wave */

static void klang_init(void)
{
	int i; for (i = 0; i <= 2048; i++) { int k = i & 1023, a = (k > 512 ? 1024 - k : k) * 45, d = a >> 8; d = SIN90[d] + (d < 90 ? ((SIN90[d + 1] - SIN90[d]) * (a & 255) + 128) >> 8 : 0); k_sin[i] = (int16_t)(i & 1024 ? -d : d); }
	for (i = 0; i < K_VOICES; i++) k_ton[i].use = 0;
	k_takt.on = k_last.on = k_new = k_quiet = k_keep = 0;
}

/* ---------- starting and ending ---------- */
static void k_set(Ton *v, int kind, uint32_t mhz, uint32_t to, int len, int loud)      /* to: the pitch glides there. len: ms, 0 as long as it lasts */
{
	const Klang *k = &KLANG[kind]; uint32_t inc = k_pitch(mhz), life = k_ms(k->life); int i, half;
	v->kind = (uint8_t)kind; v->n = 0; v->stop = 0; v->on = k_ms(k->on); v->rel = k_ms(k->off); v->slope = 0;
	if (len && k_ms(len) < life) { life = k_ms(len); if (v->on > life * 2 / 5) v->on = life * 2 / 5; if (v->rel > life / 2) v->rel = life / 2; }
	if (to) v->slope = ((int32_t)k_pitch(to) - (int32_t)inc) / (int32_t)(life / K_SEG);
	for (i = 0; i < k->n; i++) {
		uint64_t p = (uint64_t)inc * k->w[i].ratio >> 10; half = k->w[i].half; if (p > 1932735283u) break;       /* too high for this number of samples */
		if (k->how & K_SHORT) half = half * 700 / (440 + (int)(mhz / 1000));
		v->inc[v->n] = (uint32_t)p; v->fall[v->n++] = half ? (k_rate > 8000 ? 4194304u : 8388608u) / (uint32_t)half : 0;
	}
	if (kind == K_STIMME) {                              /* one wave that is not a sine: inc is the step on the tape, 65536 for each of its samples */
		uint32_t d = k_tape.mhz ? k_tape.mhz : 261626; if (mhz > 2000000) mhz = 2000000;
		inc = (mhz << 10) / (d >> 6); if (k_rate > 8000) inc >>= 1; if (inc < 1024) inc = 1024;
		v->inc[0] = inc; d = (uint32_t)(k_tape.n - 2) * 65536u / inc; if (d < life) life = d;
	}
	v->off = life > v->rel ? life - v->rel : 0; if (!v->off) v->rel = life;
	v->up = 8388608u / (v->on ? v->on : 1); v->down = 8388608u / (v->rel ? v->rel : 1);
	i = k->how & K_ALARM ? K_MOST : K_TOP[k_step]; v->loud = (uint16_t)(i * k->loud / 255 * 2 / 3 * loud >> 8);
}
static void klang_takt(int bpm, int per, int loud, uint32_t at);
static int klang_at(int kind, uint32_t mhz, uint32_t to, int len, int loud, uint32_t at)     /* loud: 256 is all. Gives a number to end it, 0 if it cannot sound now */
{
	int i, n = 0, f = -1, old = 0; Ton *v = 0;
	if (!k_rate || (k_quiet && !(KLANG[kind].how & K_ALARM)) || (kind == K_STIMME && !tape_there)) return 0;
	for (i = 0; i < K_VOICES; i++) {
		if (!k_ton[i].use) { f = i; continue; }
		if (k_ton[i].use == 2 && (int32_t)(k_ton[i].at - k_made) > 0) continue;      /* ordered for later */
		n++; if (k_ton[i].use == 2 && k_ton[i].stop % 2 == !!k_ton[i].stop && (int32_t)(k_made - k_ton[i].at) > old) { v = &k_ton[i]; old = (int32_t)(k_made - v->at); }
	}
	if (n >= 4 && v && !(KLANG[v->kind].how & K_ALARM)) v->stop = 2;                                     /* room for the next one: the oldest ends within 8 ms */
	if (f < 0) return 0;
	v = &k_ton[f]; k_set(v, kind, mhz, to, len, loud); v->at = at; v->use = at ? 2 : 1; if (!++k_id) k_id = 1;
	v->id = k_id; if (!at || (int32_t)(at - k_made) < 0) k_new |= 2;
	return v->id;
}
static int klang(int kind, uint32_t mhz, int loud) { return klang_at(kind, mhz, 0, 0, loud, 0); }      /* as soon as it can be heard */
static void klang_end(int id, int fast) { int i; for (i = 0; i < K_VOICES; i++) if (id && k_ton[i].use && k_ton[i].id == id && !k_ton[i].stop) { k_ton[i].stop = (uint8_t)(1 + fast); k_new |= 1; } }
static void klang_off(int alarm)                         /* ends within 8 ms: with 1 the alarm, with 0 everything else */
{
	int i; for (i = 0; i < K_VOICES; i++) if (k_ton[i].use && !(KLANG[k_ton[i].kind].how & K_ALARM) == !alarm) { if (k_ton[i].use == 1) k_ton[i].use = 0; else if (k_ton[i].stop != 4) k_ton[i].stop = 2; k_new |= 1; }
	if (!alarm) klang_takt(0, 0, 0, 0);
}
static void klang_limit(int step, int quiet)             /* from the settings, asked again and again: 1 to 3. quiet: school, sleep, battery saver. Only the alarm may sound then */
{
	if (step < 1 || step > K_LIMITS) step = 1;
	if (quiet && !k_quiet) klang_off(0);
	k_step = step; k_quiet = quiet;
}

/* ---------- the beat ---------- */
static void takt_next(Takt *t) { int l = 60 * (k_rate ? k_rate : 8000); t->at += (uint32_t)(l / t->bpm); t->rest += l % t->bpm; if (t->rest >= t->bpm) { t->rest -= t->bpm; t->at++; } t->n++; }
static void takt_tidy(Takt *t, uint32_t to) { while ((int32_t)(to - t->at) > 4 * (k_rate ? k_rate : 8000)) takt_next(t); }      /* a beat long ago is enough to know all others */
static void klang_takt(int bpm, int per, int loud, uint32_t at)      /* every per-th beat is stressed. at: number of a sample with a stressed beat, 0 as soon as possible. bpm 0: stop */
{
	int i;
	if (k_takt.on) { k_new |= 1; if (k_takt.on == 2 && k_rate) { k_last = k_takt; k_last.on = 1; } k_takt.on = 0; }      /* what has begun may sound to its end */
	if (!bpm) return;
	for (i = 0; i < 2; i++) { k_set(&k_click[i], K_TICK + i, i ? 1568000 : 1046500, 0, 0, loud); k_click[i].use = 2; }
	k_takt.bpm = bpm; k_takt.per = per; k_takt.n = 0; k_takt.rest = 0; k_takt.at = at; k_takt.on = 1; k_new |= 2;
	if (!k_rate) { if (!at) k_takt.at = k_now(); k_takt.on = 2; }
}
static void takt_change(int bpm, int per)                /* while it runs: the last beat stays where it is, the next one comes in the new time */
{
	Takt t = k_takt; uint32_t now_ = k_now(), n = (uint32_t)(60 * (k_rate ? k_rate : 8000) / bpm);
	if (k_takt.on == 2) {
		while ((int32_t)(t.at - now_) <= 0) { k_takt = t; takt_next(&t); }
		if ((int32_t)(k_takt.at + n - now_) < (int32_t)k_ms(30)) k_takt.at = now_ + k_ms(30) - n;
		k_new |= 2;
	}
	k_takt.rest = 0; k_takt.bpm = bpm; k_takt.per = per;
}
static int takt_where(uint32_t *n)                       /* the beat that is heard now and how far it is to the next, 0 to 4095. -1: not yet begun */
{
	uint32_t now_ = k_now(); Takt t, u;
	if (k_takt.on != 2 || (int32_t)(now_ - k_takt.at) < 0) return -1;
	takt_tidy(&k_takt, now_); u = k_takt;
	do { t = u; takt_next(&u); } while ((int32_t)(now_ - u.at) >= 0);
	*n = t.n; return (int)((now_ - t.at) * 4096 / (u.at - t.at));
}

/* ---------- making the samples ---------- */
static void k_play(const Ton *v, uint32_t at, int m, int32_t *mix)      /* adds the samples at, at + 1 ... of one tone */
{
	int32_t t = (int32_t)(at - v->at), q[K_SEG]; const Klang *k = &KLANG[v->kind]; uint32_t end = v->off + v->rel;
	if (t < 0) { if (t + m <= 0) return; mix -= t; m += t; t = 0; }
	if ((uint32_t)t >= end) return;
	if ((uint32_t)m > end - (uint32_t)t) m = (int)(end - (uint32_t)t);
	while (m > 0) {
		uint32_t s = (uint32_t)t / K_SEG; int j = t % K_SEG, n = K_SEG - j, i, w; if (n > m) n = m;
		for (i = 0; i < n; i++) q[i] = 0;
		if (v->kind == K_STIMME) {
			uint32_t p = (uint32_t)t * v->inc[0], d = v->inc[0];
			for (i = 0; i < n; i++, p += d) {
				const uint8_t *b = k_tape.v + (p >> 16); int a = mu_out(b[0]); a += (mu_out(b[1]) - a) * (int)(p >> 8 & 255) >> 8;
				if (d > 98304) { uint32_t o = p + d / 2; int c; if (o >> 16 >= K_TAPE - 1) o = p; b = k_tape.v + (o >> 16); c = mu_out(b[0]); c += (mu_out(b[1]) - c) * (int)(o >> 8 & 255) >> 8; a = (a + c) / 2; }      /* two places for each step, that takes off the sharp edge */
				q[i] = a;
			}
		} else for (w = 0; w < v->n; w++) {
			int r = k->w[w].ratio >> 10, a = k_fade(s, v->fall[w]) * k->w[w].part >> 8, b = k_fade(s + 1, v->fall[w]) * k->w[w].part >> 8; uint32_t p = v->inc[w] * s + (uint32_t)(v->slope * r) * (s * (s - 1) / 2), d = v->inc[w] + (uint32_t)(v->slope * r) * s;
			p *= K_SEG;
			if (k->how & K_SING) {                       /* a flute trembles five times a second, a little later than it begins */
				uint32_t e = (uint32_t)(k_rate > 8000 ? 89335321 : 178670643); int g = s > 60 ? 60 : (int)s, x = k_wave(e * s) * g * 230 * r, y = k_wave(e * (s + 1)) * g * 230 * r;
				p += (uint32_t)x; d += (uint32_t)((y - x) >> 6);
			}
			p += d * (uint32_t)j; b -= a; a = a * K_SEG + b * j;
			for (i = 0; i < n; i++, p += d, a += b) q[i] += k_sin[p >> 21] * (a >> 6) >> 14;
		}
		if (k->how & K_AIR) for (i = 0; i < n; i++) { uint32_t x = (uint32_t)(t + i) * 2654435761u; x ^= x >> 15; x *= 2246822519u; q[i] += (int)(x >> 21) - 1024; }
		if (k->how & K_STEPS) for (i = 0; i < n; i++) q[i] = (q[i] + 2048) & ~4095;
		if ((uint32_t)t >= v->on && (uint32_t)(t + n) <= v->off) for (i = 0; i < n; i++) mix[i] += q[i] * v->loud >> 15;
		else for (i = 0; i < n; i++) {
			uint32_t x = (uint32_t)(t + i); int g = x < v->on ? k_soft(x * v->up >> 8) : 32768;
			if (x > v->off) g = g * (k_soft((end - x) * v->down >> 8) >> 1) >> 14;
			mix[i] += (q[i] * g >> 15) * v->loud >> 15;
		}
		mix += n; t += n; m -= n;
	}
}

void os_sound_rate(int hz) { if (!MIT_KLANG) return; k_rate = hz >= 16000 ? 16000 : hz > 0 ? 8000 : 0; klang_init(); }
int os_sound(int16_t *to, int n, uint32_t at, uint32_t heard)
{
	if (!MIT_KLANG) return 0;
	int32_t mix[K_SEG]; int i, m, busy = k_takt.on || k_last.on || k_keep, top = K_TOP[k_step]; Ton *v;
	if (!k_rate) return 0;
	k_heard = heard; k_heard_ms = ms;
	for (v = k_ton; v < k_ton + K_VOICES; v++) {
		if (v->use == 2 && (int32_t)(heard - v->at - v->off - v->rel) > 0) v->use = 0;
		if (!v->use) continue;
		if (n > 0 && v->use == 1) { v->at = at; v->use = 2; }
		if (n > 0 && v->stop && v->stop < 3) {
			int32_t t = (int32_t)(at - v->at); if (t < 0 || (!t && v->stop == 2)) { v->use = 0; continue; }      /* it had not even begun */
			if (v->stop == 2) {                          /* 8 ms from here, beginning with the strength it has here */
				uint32_t e = v->off + v->rel; if ((uint32_t)t > e) t = (int32_t)e;
				if ((uint32_t)t > v->off) v->loud = (uint16_t)(v->loud * (k_soft((e - (uint32_t)t) * v->down >> 8) >> 1) >> 14);
				if (e - (uint32_t)t > k_ms(8)) { v->rel = k_ms(8); v->down = 8388608u / v->rel; v->off = (uint32_t)t; }
				else if ((uint32_t)t > v->off) { v->rel = e - (uint32_t)t; if (v->rel) v->down = 8388608u / v->rel; v->off = (uint32_t)t; }
			} else { uint32_t e = v->on + k_ms(50); if ((uint32_t)t > e) e = (uint32_t)t; if (e < v->off) v->off = e; }      /* the shortest touch can be heard too */
			v->stop += 2;
		}
		if (KLANG[v->kind].how & K_ALARM) top = K_MOST;
		if (v->use == 1 || (int32_t)(v->at + v->off + v->rel - at) > n) busy = 1;
	}
	if (n > 0) {
		if (k_takt.on == 1) { if (!k_takt.at) k_takt.at = at; k_takt.from = at; k_takt.on = 2; }
		if (k_last.on == 1) { k_last.from = at; k_last.on = 2; }
		k_new = 0; k_made = at + (uint32_t)n;
	}
	if (k_last.on == 2 && (int32_t)(heard - k_last.from) > k_rate / 8) k_last.on = 0;
	if (k_takt.on == 2) takt_tidy(&k_takt, heard);
	for (; n > 0; n -= m, at += (uint32_t)m) {
		m = n > K_SEG ? K_SEG : n; for (i = 0; i < m; i++) mix[i] = 0;
		for (v = k_ton; v < k_ton + K_VOICES; v++) if (v->use == 2) k_play(v, at, m, mix);
		for (i = 0; i < 2 && !k_quiet; i++) {
			Takt t = i ? k_last : k_takt; if (t.on != 2) continue;
			for (; (int32_t)(t.at - at) < m; takt_next(&t)) if ((int32_t)(at - t.at) < k_rate / 8 && ((int32_t)(t.at - t.from) < 0) == i) { v = &k_click[t.n % (uint32_t)t.per == 0]; v->at = t.at; k_play(v, at, m, mix); }
		}
		for (i = 0; i < m; i++) {                        /* one sound alone stays below three quarters of the limit. Above that it only comes nearer and nearer to it */
			int x = mix[i], s = x < 0, t = top * 3 / 4, r = top - t; if (s) x = -x;
			if (x > t) x = t + r - r * r / (x - t + r);
			*to++ = (int16_t)(s ? -x : x);
		}
	}
	return k_new & 2 ? 2 : k_new ? 3 : busy != 0;
}
/* the latest number between from and to where a silence of so many samples begins, as far as is known now. 0: there is none */
uint32_t os_sound_gap(uint32_t from, uint32_t to, int silence)
{
	if (!MIT_KLANG) return 0;
	uint32_t best = 0, e; int i, k; Takt t = k_takt;
	for (i = -1; i < K_VOICES; ) {
		const Ton *v = i < 0 ? 0 : &k_ton[i];            /* silence begins at the end of a tone, or 110 ms after a beat */
		if (v) { i++; if (v->use != 2) continue; e = v->at + v->off + v->rel; }
		else { if (t.on != 2 || (int32_t)(t.at - to) > 0) { i++; continue; } e = t.at + k_ms(110); takt_next(&t); }
		if ((int32_t)(e - from) < 0 || (int32_t)(to - e) < 0 || (best && (int32_t)(e - best) <= 0)) continue;
		for (k = 0; k < K_VOICES; k++) { v = &k_ton[k]; if (v->use == 2 && (int32_t)(e - v->at - v->off - v->rel) < 0 && (int32_t)(v->at - e) < silence) break; }
		if (k == K_VOICES && (k_takt.on != 2 || i >= 0 || (int32_t)(t.at - e) >= silence)) best = e;
	}
	return best;
}
#ifndef OWL_NO_TONE
/* for a speaker that knows only one plain tone: the strongest one that sounds now. Gives 0 silent, 1 soft, 2 loud */
int os_tone(int *hz)
{
	if (!MIT_KLANG) return 0;
	static int pitch, loud; uint32_t t = k_now(), n; int i, best = 0, p; int16_t one;
	if (t == k_made) { *hz = pitch; return loud; }       /* asked twice in the same ms */
	os_sound(&one, 1, t - 1, t - 1); p = takt_where(&n); *hz = 0;
	for (i = 0; i < K_VOICES; i++) {
		const Ton *v = &k_ton[i]; uint32_t x = t - v->at; int l;
		if (v->use != 2 || (int32_t)x < 0 || x >= v->off + v->rel) continue;
		l = v->loud * (x > v->off ? 1 : 2) + 1; if (l > best) { best = l; *hz = (int)(v->kind == K_STIMME ? (k_tape.mhz / 1000 * v->inc[0] >> 16) * (uint32_t)(k_rate / 8000) : ((uint64_t)(v->inc[0] + (uint32_t)v->slope * (x / K_SEG)) * (uint32_t)k_rate) >> 32); }
	}
	loud = best > 2 * 6000 ? 2 : best > 0;
	if (!best && p >= 0 && p * (60000 / k_takt.bpm) < 60 * 4096 && !k_quiet) { *hz = n % (uint32_t)k_takt.per ? 1046 : 1568; loud = 1; }
	pitch = *hz; return loud;
}
#endif

/* ---------- from the microphone to the tape, a little at a time ---------- */
#define K_RAW 16000                                      /* two seconds, the best one of them is kept */
static struct { int step, n, i, from, to, peak, high, low, mean, lag, win; uint16_t level[K_RAW / 80]; int32_t sum[104]; int hz[3], good[3]; uint8_t v[K_RAW]; } k_raw;      /* step: 0 nothing, 1 it comes in, 2 to 6 work, 7 good, 8 nothing heard */
static void tape_start(void) { k_raw.step = 1; k_raw.n = 0; }
void os_record(const int16_t *v, int n) { if (!MIT_KLAVIER) return; if (k_raw.step != 1) return; if (n <= 0) k_raw.step = 2; while (n-- > 0 && k_raw.n < K_RAW) k_raw.v[k_raw.n++] = mu_in(*v++); }
static uint32_t k_root(uint32_t v) { uint32_t r = 0, b = 1u << 30; while (b > v) b >>= 2; for (; b; b >>= 2) if (v >= r + b) { v -= r + b; r = (r >> 1) + b; } else r >>= 1; return r; }
static int tape_work(void)                               /* one step takes a few ms at most. Gives 1 as long as there is more to do */
{
	int i, k, n;
	switch (k_raw.step) {
	case 2: k_raw.i = 0; k_raw.step = 3; k_raw.peak = 0; break;
	case 3:                                              /* how loud is every hundredth of a second? */
		for (k = 0; k < 16 && k_raw.i < k_raw.n / 80; k++, k_raw.i++) { int s = 0, m = 0, x; for (i = 0; i < 80; i += 2) { x = mu_out(k_raw.v[k_raw.i * 80 + i]); s += x; } s /= 40; for (i = 0; i < 80; i += 2) { x = mu_out(k_raw.v[k_raw.i * 80 + i]) - s; m += x < 0 ? -x : x; } k_raw.level[k_raw.i] = (uint16_t)(m / 40); }
		if (k_raw.i < k_raw.n / 80) break;
		n = k_raw.i; for (i = k = 0; i < n; i++) if (k_raw.level[i] > k_raw.level[k]) k = i;
		if (n < 8 || k_raw.level[k] < 60) { k_raw.step = 8; break; }
		{ int lim = k_raw.level[k] / 8, gap = 0, a = k, b = k; for (i = k; i >= 0 && gap < 8; i--) if (k_raw.level[i] > lim) { a = i; gap = 0; } else gap++; for (gap = 0, i = k; i < n && gap < 8; i++) if (k_raw.level[i] > lim) { b = i; gap = 0; } else gap++;
		  a -= a > 0; b += b < n - 1; if (b - a >= 100) { a = k > a + 80 ? k - 80 : a; b = a + 99 < n - 1 ? a + 99 : n - 1; }
		  k_raw.from = a * 80; k_raw.to = (b + 1) * 80; }      /* silence at both ends is cut off, at most one second stays */
		if (k_raw.to - k_raw.from < 640) { k_raw.step = 8; break; }
		k_raw.step = 4; k_raw.i = k_raw.from; k_raw.high = k_raw.low = k_raw.sum[0] = 0; break;
	case 4:                                              /* the middle and the loudest place, 1000 samples at a time */
		if (k_raw.i >= k_raw.to) { k_raw.mean = k_raw.sum[0] / ((k_raw.to - k_raw.from) / 8); k_raw.peak = k_raw.high - k_raw.mean > k_raw.mean - k_raw.low ? k_raw.high - k_raw.mean : k_raw.mean - k_raw.low; if (k_raw.peak < 1) k_raw.peak = 1; k_raw.i = 0; k_raw.step = 5; break; }
		for (n = k_raw.i + 1000; k_raw.i < n && k_raw.i < k_raw.to; k_raw.i++) { int x = mu_out(k_raw.v[k_raw.i]); if (k_raw.i % 8 == 0) k_raw.sum[0] += x; if (x > k_raw.high) k_raw.high = x; if (x < k_raw.low) k_raw.low = x; }
		break;
	case 5: { int g = 30000 * 64 / k_raw.peak; n = k_raw.to - k_raw.from; if (g > 64 * 24) g = 64 * 24;       /* as loud as the other sounds, with soft ends */
		for (k = k_raw.i + 500, i = k_raw.i; i < k; i++) { int x = i < n ? (mu_out(k_raw.v[k_raw.from + i]) - k_raw.mean) * g / 64 : 0, e = n - i; if (i < 40) x = x * i / 40; if (i < n && e < 160) x = x * e / 160; k_tape.v[i] = mu_in(x); }
		k_raw.i = k; k_tape.n = n; if (k == K_TAPE) { k_raw.win = k_raw.lag = 0; k_raw.step = 6; } break; }
	case 6: {                                            /* how far must it be shifted until it looks the same again? At three places, 12 shifts at a time */
		int at = (k_tape.n - 424) * (k_raw.win + 1) / 4, a = 0; int16_t x[424]; if (at < 0) at = 0;
		for (i = -3; i < 420; i++) { a += mu_out(k_tape.v[at + i + 3]); if (i >= 0) { x[i] = (int16_t)(a >> 8); a -= mu_out(k_tape.v[at + i]); } }      /* four together, so only the lower waves count */
		for (k = 0; k < 12 && k_raw.lag < 104; k++, k_raw.lag++) {
			int c = 0, e = 1, l = k_raw.lag; for (i = 0; i < 316; i++) { int y = x[i + l], z = x[i]; c += z * y >> 4; e += (z * z + y * y) >> 5; }
			k_raw.sum[l] = c > 0 ? (int32_t)((uint32_t)c / ((uint32_t)e / 1024 + 1)) : 0;                                      /* 1024: exactly the same */
		}
		if (k_raw.lag < 104) break;
		{ const int32_t *s = k_raw.sum; int best = 0, l = 0, m, o, d; for (i = 7; i < 101; i++) if (s[i] > best && s[i] >= s[i - 1] && s[i] >= s[i + 1]) best = s[i];
		  for (i = 7; i < 101 && best && !l; i++) { d = 2 * s[i] - s[i - 1] - s[i + 1]; if (s[i] >= s[i - 1] && s[i] >= s[i + 1] && d > 0 && (s[i] + (s[i + 1] - s[i - 1]) * (s[i + 1] - s[i - 1]) / 8 / d) * 8 >= best * 7) l = i; }      /* the first one that is nearly as good as the best */
		  if (l) { m = 100 / l; o = l * m; for (i = l * m - m / 2 - 1; i <= l * m + m / 2 + 1; i++) if (i > 7 && i < 102 && s[i] > s[o]) o = i;      /* many waves together measure better than one */
			d = 2 * s[o] - s[o - 1] - s[o + 1]; d = d > 0 ? (s[o + 1] - s[o - 1]) * 128 / d : 0; if (d > 128) d = 128; if (d < -128) d = -128;
			k_raw.hz[k_raw.win] = (int)(2048000000u / (uint32_t)(o * 256 + d)) * m; }
		  k_raw.good[k_raw.win] = l ? best : 0; }
		k_raw.lag = 0; if (++k_raw.win < 3) break;
		{ int *h = k_raw.hz, *g = k_raw.good, a = -1, b = -1; for (i = 0; i < 3; i++) if (g[i] > 560) { if (a < 0 || h[i] < h[a]) a = i; if (b < 0 || h[i] > h[b]) b = i; }
		  n = 0; if (a >= 0) { n = h[a]; if (a != b) { k = 3 - a - b; n = g[k] > 560 ? h[k] : g[a] > g[b] ? h[a] : h[b]; } }      /* the middle one of three */
		  if (n < 60000 || n > 1500000) n = 261626;       /* a clap or a hiss has no pitch: then the middle C plays it as it is */
		  k_tape.mhz = (uint32_t)n; k_tape.check = tape_sum(); tape_there = tape_new = 1; k_raw.step = 7; }
		break; }
	default: return 0;
	}
	return k_raw.step < 7;
}
uint8_t *os_tape(int *bytes, int *fresh) { *bytes = (int)sizeof k_tape; *fresh = tape_new; tape_new = 0; return (uint8_t *)&k_tape; }
