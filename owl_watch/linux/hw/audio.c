/* One tone on the speaker. The sine generator of the audio front end makes it, so no DSP, no interrupt and no memory of the chip is used.
 *
 *   way of the sound   front end 0x82CD0000, converter and handset amplifier 0xA0720000, speaker amplifier 0xA0700D00, speaker
 *   order of the steps stock, run in an emulator on 25 Dec 2026 with the loudspeaker as output: 0x1004c9a4 (values), 0x1005d2c4 and 0x10081518
 *                      (clocks), 0x1006481c (handset amplifier), 0x10076d1c (speaker amplifier), the way back 0x1005d8a8, 0x10076d1c, 0x100647c8, 0x10081518
 *   sine generator     0x82CD0030, bits as in the MT6223 data sheet page 251 and DZ09 afe.h. Stock never uses it. DZ09 and ALTROM beep with it on
 *                      other MT6261 devices, ALTROM started over USB as we are
 *   its strength       7 is full, each step less is half: Linux, mt8186-misc-control.c, the same generator in a later chip
 *   its frequency      8000 / 64 * number. A GUESS, no source says it. A tuner app during "owl sound" settles it
 *
 * How loud: only the two amplifiers set the limit, so nothing in the digital part can make it louder than written here.
 *   speaker amplifier   0xA0700D00 bits 4, 5: 0 is -6 dB, 1 +3, 2 +6, 3 +12 (DZ09 pmu.h). Stock always has 3 (constant 0x100e8fd2), we have 0
 *   handset amplifier   0xA07200B4 bits 10 to 14: 30 is the quietest (stock ends there), 8 is 0 dB (DZ09 afe.c). 1 dB for each step is a GUESS
 * Soft is -6 dB and loud +4 dB from full scale, by these numbers. The first try with -28 and -18 dB was clean but very quiet on the real
 * watch (25 Dec 2026), the -6 dB tone too. Stock at three quarters of its volume (0xC0 in 0x10061354) stands at +14 dB, 10 dB above our loud.
 * How much of it reaches an ear depends on the speaker and can only be measured on the watch. */
#include "audio.h"

#define AFE 0x82CD0000u
#define ABB 0xA0720000u
#define SPK 0xA0700D00u
#define MD2G 0x82C00000u
#define ALL 0xFFFF
#define SINE R16(AFE + 0x30)             /* bit 15, 14: both converters take the sine. 13: mute. 8 to 10 strength, 0 to 7 frequency */
#define GAIN R16(ABB + 0xB4)
#define QUIET 30
#define GAINS(g) (uint16_t)((g) << 10 | 0x39C)       /* 0x39C: headphones quietest, as stock leaves them */

typedef struct { uint32_t a; uint16_t clear, set, us; } Step;
static const Step UP[] = {
	/* values, stock 0x1004c9a4. Left out: 0xA0720050 and 60, they belong to the microphone */
	{AFE + 0x24, ALL, 0x0E00}, {AFE + 0x180, ALL, 2}, {AFE + 0x1C, ALL, 2}, {AFE + 0x10, ALL, 0x083C}, {AFE + 0x2C, ALL, 0x3C}, {AFE + 0x0C, ALL, 0x80},
	{ABB + 0xA0, 0, 2}, {ABB + 0x90, ALL, 0x01B9, 10}, {ABB + 0x90, 0, 0x40}, {ABB + 0xA8, ALL, 0x1406}, {SPK, 0x30, 0},
	/* 8 kHz and clocks, stock 0x1005d2c4 and 0x10081518. Then our sine, muted, before anything can be heard */
	{AFE + 0x24, 0x3CC, 0}, {0xA001022Cu, 0, 0x13}, {ABB + 0xA4, 0, 1}, {ABB + 0xAC, 0, 3, 1}, {ABB + 0x9C, 0, 3}, {ABB + 0x80, 0, 0x60}, {ABB + 0xBC, ALL, 0x11A1}, {ABB + 0xB8, 0, 1},
	{MD2G + 0x28, ALL, 0x100}, {AFE + 0x214, 0, 0x0C}, {AFE + 0x20, 0, 1}, {AFE + 0x210, ALL, 1}, {AFE + 0x30, ALL, 0xE001},
	/* handset amplifier, stock 0x1004c85c and 0x1006481c. Stock passes through 0 dB here, we stay at the quietest against a click */
	{ABB + 0xC0, 3, 0}, {ABB + 0x84, 0, 0x6000}, {ABB + 0xB0, 1, 0}, {ABB + 0xB4, ALL, GAINS(QUIET)}, {ABB + 0xB0, 0, 1}, {ABB + 0x84, 0x1FF0, 0x0800}, {ABB + 0x80, 0, 0x10},
	/* speaker amplifier, stock 0x10076d1c */
	{SPK + 0x0C, ALL, 0x4800}, {SPK + 0x18, ALL, 0x0988}, {SPK + 0x1C, ALL, 0x0180, 2000}, {SPK + 0x1C, ALL, 0x0100, 10}, {ABB + 0x84, 0, 4}, {ABB + 0xB0, 1, 0},
	{SPK + 0x1C, 0, 0x80}, {SPK, 0, 1, 2000},
	/* stock only changes one bit here. We write all three again: in re-mt6261 they were lost as long as the amplifier was off */
	{SPK + 0x0C, ALL, 0x4800}, {SPK + 0x18, ALL, 0x0988}, {SPK + 0x1C, ALL, 0x0100}, {ABB + 0xB0, 0, 1} };
/* the way back of stock. Only 0x0701 is ours: the sine off again, its value after a reset (MT6223) */
static const Step DOWN[] = {
	{ABB + 0xC0, 0, 3}, {ABB + 0x84, 4, 0}, {SPK + 0x0C, 0, 0x0800}, {SPK, 1, 0}, {SPK + 0x0C, 0x4000, 0}, {SPK + 0x1C, 0x400, 0},
	{ABB + 0xB0, 1, 0}, {ABB + 0x84, 0x1C90, 0}, {ABB + 0x80, 0x1D, 0}, {ABB + 0x80, 0x60, 0}, {ABB + 0x9C, 3, 0}, {ABB + 0xAC, 3, 0}, {AFE + 0x30, ALL, 0x0701}, {AFE + 0x210, 1, 0}, {AFE + 0x20, 1, 0},
	{AFE + 0x214, 0x0F, 0}, {MD2G + 0x18, ALL, 0x100}, {ABB + 0xB8, 1, 0}, {ABB + 0xBC, ALL, 0x1021}, {ABB + 0xA4, 1, 0}, {0xA001022Cu, 0x10, 0} };
/* stock leaves these as they are when it is silent, we put back what we found. The amplifier comes first */
static const uint32_t KEEP[] = { SPK, SPK + 0x0C, SPK + 0x18, SPK + 0x1C, ABB + 0xC0, ABB + 0xA8, ABB + 0x90, ABB + 0xA0 };
#define COUNT(x) (sizeof(x) / sizeof(x)[0])

static const struct { uint8_t speaker, handset; } LEVEL[] = { {0, QUIET}, {3, 26}, {3, 16}, {3, 12} };       /* off, soft -6 dB, loud +4 dB, the last one +8 dB only for the test */
static int open, now; static unsigned number; static uint16_t kept[COUNT(KEEP)];

static void ticks(uint32_t n) { uint32_t t = TICKS, guard = 0; while (TICKS - t < n) if (++guard > n * 4000u) break; }
static void nap(unsigned us) { ticks(us / 30 + 2); }                       /* one tick is 30.5 us. Never shorter, never without an end */
static void walk(const Step *s, unsigned n) { for (; n--; s++) { R16(s->a) = (uint16_t)((R16(s->a) & ~s->clear) | s->set); if (s->us) nap(s->us); } }
static void sine(unsigned strength) { SINE = (uint16_t)(0xC000u | strength << 8 | number); nap(2000); }
static void gain(int g) { GAIN = GAINS(g); nap(2000); }

void tone_open(void)
{
	unsigned i;
	if (open) return;
	R32(0xA0010320u) = 1u << 8;              /* clock for the part of the chip with the front end (DZ09 pctl.h, PD_MD2G_26M) */
	for (i = 0; i < COUNT(KEEP); i++) kept[i] = R16(KEEP[i]);
	walk(UP, COUNT(UP)); open = 1; now = 0;
}
/* 7 steps of 6 dB with the generator, then 1 dB each with the amplifier. Backwards the same way */
static void hush(void)
{
	int i;
	if (!now) return;
	for (i = LEVEL[now].handset; i < QUIET; ) gain(++i);
	for (i = 7; i--; ) sine((unsigned)i);
	SINE |= 0x2000; now = 0;
}
static void play(unsigned hz, int loud)
{
	unsigned i; int g;
	tone_open(); hush();
	if (!loud) return;
	R16(SPK) = (uint16_t)((R16(SPK) & ~0x30u) | LEVEL[loud].speaker << 4);
	number = (hz + 62) / 125; if (number < 1) number = 1; if (number > 28) number = 28;       /* 8000 / 64 = 125 Hz for each step, up to 3500 Hz */
	for (i = 0; i < 8; i++) sine(i);
	for (g = QUIET; g > LEVEL[loud].handset; ) gain(--g);
	now = loud;
}
void tone(unsigned hz, int loud) { play(hz, loud < 0 ? 0 : loud > 2 ? 2 : loud); }
void tone_off(void)
{
	unsigned i;
	if (!open) return;
	hush(); walk(DOWN, COUNT(DOWN)); open = 0;
	for (i = 0; i < COUNT(KEEP); i++) R16(KEEP[i]) = kept[i];
}

/* ---------- only for the test ---------- */
/* The second way shares nothing with the first but the speaker amplifier: no front end, no converter. The amplifier is switched on and off in the
 * rhythm of the tone. re-mt6261 heard its key tones this way (docs/HARDWARE_NOTES.md). It buzzes. Louder by the amplifier only: -6, +6, +12 dB */
static void knock(unsigned hz, unsigned db, unsigned ms)
{
	uint32_t t = TICKS, half = 16384u / hz, n = ms * 32768u / 1000u / half, k, guard;
	for (k = 1; k <= n; k++) {
		R16(SPK) = (uint16_t)(db << 4 | (k & 1));
		for (guard = 0; TICKS - t < k * half; ) if (++guard > half * 4000u) break;
	}
}
static Seen seen[SEEN] = {
	{0xA001022Cu}, {MD2G + 0x08}, {AFE + 0x20}, {AFE + 0x24}, {AFE + 0x30}, {AFE + 0x210}, {AFE + 0x214}, {AFE + 0x1F8}, {AFE + 0x1F8},      /* 1F8 twice: DZ09 calls it the sample on its way. A GUESS */
	{ABB + 0x80}, {ABB + 0x84}, {ABB + 0x90}, {ABB + 0x9C}, {ABB + 0xA0}, {ABB + 0xA8}, {ABB + 0xAC}, {ABB + 0xB0}, {ABB + 0xB4}, {ABB + 0xB8}, {ABB + 0xC0},
	{SPK}, {SPK + 0x0C}, {SPK + 0x18}, {SPK + 0x1C} };
static void look(int k) { int i; for (i = 0; i < SEEN; i++) seen[i].v[k] = R16(seen[i].a); }

const Seen *tone_test(int n)
{
	static const uint16_t note[] = {1000, 1250, 1500}; static const uint8_t db[] = {0, 2, 3}; unsigned i;
	tone_off(); look(0);
	if (n >= 1 && n <= 3) { play(note[n - 1], n); look(1); wait_ms(700); tone_off(); }
	else if (n >= 4 && n <= 6) {
		for (i = 0; i < COUNT(KEEP); i++) kept[i] = R16(KEEP[i]);
		R16(SPK + 0x0C) = 0x4800; R16(SPK + 0x18) = 0x0988; R16(SPK + 0x1C) = 0x0180; nap(2000); R16(SPK + 0x1C) = 0x0100;
		R16(SPK) = (uint16_t)(db[n - 4] << 4 | 1); R16(SPK + 0x0C) = 0x4800; R16(SPK + 0x18) = 0x0988; R16(SPK + 0x1C) = 0x0100; look(1);
		knock(note[n - 4], db[n - 4], 700);
		R16(SPK) &= (uint16_t)~1u; for (i = 0; i < COUNT(KEEP); i++) R16(KEEP[i]) = kept[i];
	}
	look(2); return seen;
}
