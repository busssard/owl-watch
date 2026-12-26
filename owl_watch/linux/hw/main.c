/* Stage 2: Owl Watch on the A23. Runs from memory only, nothing is written to flash, so everything is forgotten after switching off. */
#include "a23.h"
#include "sd.h"
#include "rtc.h"
#include "audio.h"
#include "../../core/owl.h"

#define LCD   0xA0450000u
#define READY   do { int n_ = 0; while (pace && (R16(LCD) & 1)) if (++n_ > 2000) pace = 0; } while (0)      /* bytes that come too early are lost (measured by mt6261doom) */
#define CMD(c)  do { READY; R16(LCD + 0xF80) = (uint16_t)(c); } while (0)
#define DAT(d)  do { READY; R8(LCD + 0xF90) = (uint8_t)(d); } while (0)
#define WAITING R32(0x700048F0u)                /* bytes waiting in the factory loader (measured by mt6261doom) */
#define SERVICE ((void (*)(void))0xFFF01795u)

static int inverted, turn = 0x48, wires = 4, slow, pace = 1, fast = 1;             /* fast: the loop inside the chip, no byte was lost with it on the real watch on 25 Dec 2026 */

#define pin pin_mode
/* the start sequence of the GC9307 in this watch: command, number of values, values */
static const uint8_t START[] = {
	0xFE, 0, 0xEF, 0, 0x3A, 1, 0x05, 0x86, 1, 0x98, 0x89, 1, 0x13, 0x8B, 1, 0x80, 0x8D, 1, 0x33, 0x8E, 1, 0x0F, 0xEC, 3, 0x33, 0x07, 0xAF, 0xC9, 1, 0x05, 0xE8, 2, 0x12, 0x00,
	0xC3, 1, 0x10, 0xC4, 1, 0x10, 0xFF, 1, 0x62, 0x99, 1, 0x3E, 0x9D, 1, 0x4B, 0x98, 1, 0x3E, 0x9C, 1, 0x4B,
	0xF0, 6, 0xC7, 0x08, 0x08, 0x08, 0x05, 0x2E, 0xF1, 6, 0x45, 0x8F, 0x6F, 0x33, 0x36, 0x4F, 0xF2, 6, 0xC7, 0x08, 0x08, 0x08, 0x05, 0x2E, 0xF3, 6, 0x45, 0x8F, 0x6F, 0x33, 0x36, 0x4F };

/* 65 MHz, or 52 MHz when slow. aladeng-v7k-watchos found 65 too fast for its screen, ours was clean with it on 25 Dec 2026 */
static void line_clock(void) { R32(0xA001011Cu) = (R32(0xA001011Cu) & ~0x70u) | (slow ? 0x10 : 0); }

/* The screen chip keeps 320 rows and shows 284 of them, beginning with any row (commands 33 and 37). The datasheet of its sister GC9306 says: a new
 * beginning counts from the next picture of the glass on, so nothing tears. roll: which of its rows lies at the upper edge of the glass */
#define RING 320
#ifndef MIT_ROLLEN
#define MIT_ROLLEN 0                                     /* 1 only when the test E6 has passed on the real watch. 0: whole pictures, the two commands are never sent, except by E6 and E7 */
#endif
static int roll, at, can_roll = MIT_ROLLEN;                       /* at: which row of the strip of pages lies there. can_roll 0: send everything again instead */
static void roll_to(int r) { if (!can_roll && !roll && !r) return; roll = r; CMD(0x37); DAT(r >> 8); DAT(r); }

static void roll_all(void) { CMD(0x33); DAT(0); DAT(0); DAT(RING >> 8); DAT(RING & 255); DAT(0); DAT(0); roll_to(0); }      /* all rows take part, none is fixed */

static void panel(void)
{
	unsigned i;
	R32(0xA0010320u) = 0xFFFFFFFFu;                                                     /* clocks for all blocks */
	R32(0xA0020810u) = (R32(0xA0020810u) & ~(3u << 22)) | 2u << 22;                      /* strength of the lines, stock 0x10096144 */
	for (i = 45; i <= 49; i++) pin(i, 1);
	R16(LCD + 0x0C) = 1; wait_ms(1); R16(LCD + 0x0C) = 0; wait_ms(1);
	R32(LCD + 0x04) = 0; R16(LCD + 0x10) = 0; R32(LCD + 0x14) = 0; R32(LCD + 0x240) = 0; R32(LCD + 0x80) = 0; R32(LCD + 0x18) &= ~0xC0u;
	R32(LCD + 0x1C) = 0x7700;                       /* as stock. 77 is the time for reading, the 00 for writing is already the shortest (DZ09 lcdif.h) */
	line_clock();
	R32(LCD + 0x28) = wires == 3 ? 0x11004048 : 0x11004040;
	R16(LCD + 0x0C) = 1; wait_ms(1); R16(LCD + 0x0C) = 0; wait_ms(1);
	pin(45, 0); R32(0xA0020010u) |= 1u << 13; R32(0xA0020310u) &= ~(1u << 13); wait_ms(30);  /* reset the panel */
	R32(0xA0020310u) |= 1u << 13; R16(LCD + 0x10) = 1; pin(45, 1); wait_ms(120); pace = 1;
	for (i = 0; i < sizeof START; ) { unsigned n = START[i + 1]; CMD(START[i]); for (i += 2; n--; i++) DAT(START[i]); }
	CMD(0x36); DAT(turn);
	CMD(inverted ? 0x21 : 0x20); CMD(0x11); wait_ms(120); CMD(0x29); wait_ms(20);
	if (can_roll) roll_all();
	light(2);
}

static void window(int x0, int y0, int x1, int y1)
{
	CMD(0x2A); DAT(0); DAT(x0); DAT(0); DAT(x1); CMD(0x2B); DAT(y0 >> 8); DAT(y0); DAT(y1 >> 8); DAT(y1); CMD(0x2C);
}
static void row(const uint16_t *p, int n)               /* fast: the loop in the memory inside the chip, see lcdgfx.c */
{
	int x;
	if (fast) { READY; if (!blit(p, n)) fast = 0; return; }
	for (x = 0; x < n; x++) { DAT(p[x] >> 8); DAT(p[x]); }
}

/* Runs f with its stack in the memory inside the chip: half of all memory accesses while drawing go there. 2 KB are free (main.ld), the core needs
 * 1.6 KB at most (poly in ellipse in draw_face). main_loop itself keeps its stack outside, because nobody knows how much the factory loader needs */
__attribute__((naked, noinline, target("arm"))) static int inside(void *f, int a, int b, int c, int d)
{
	(void)f; (void)a; (void)b; (void)c; (void)d;
	__asm__("push {r4, lr}\n\tmov r4, sp\n\tmov r12, r0\n\tmov r0, r1\n\tmov r1, r2\n\tmov r2, r3\n\tldr r3, [r4, #8]\n\tmov sp, #0x70000000\n\tadd sp, sp, #0xA000\n\tblx r12\n\tmov sp, r4\n\tpop {r4, pc}");
}

/* ---------- motion sensor. Asked every 25 ms while the dice are there, also while a picture is being sent, so that no movement of the hand is lost ---------- */
static int motion; static uint32_t t_hand, t_zero;       /* t_zero: when the watch time began */
#define MS(t) (((t) - t_zero) / 33u)
static void hand(void)
{
	int v[3]; uint32_t t = TICKS;
	if (motion < 0 || t - t_hand < 25 * 33u || !os_wants_shake()) return;
	t_hand = t; if (inside(motion_glass, (int)v, 0, 0, 0)) inside(os_motion, v[0], v[1], v[2], (int)MS(t));
}

/* ---------- finger. Asked every 8 ms, also while a picture is being sent, so that a line on the notes stays smooth ---------- */
static int touch, finger, fx, fy, quiet; static uint32_t t_touch;
static struct { uint32_t points, places, down, gap, loops, start, show, shows, draw; } seen;       /* for the test */
/* A finger touches lower than it aims, so stock takes 7 rows off, near the lower edge less (0x102fca20). fx and fy stay as the chip gives them */
static void finger_is(int down)
{
	int y = fy > 268 ? fy - (284 - fy) / 2 : fy - 7;
	inside(os_touch_at, fx, (y < 0 ? 0 : y) - TOP, down, (int)MS(t_touch));
}
static void poll(void)
{
	static int lost; uint32_t t = TICKS, gap = t - t_touch; int x, y, f;
	hand();
	if (touch < 0 || quiet || gap < (finger ? 8 : 16) * 33u) return;
	f = inside(touch_read, (int)&x, (int)&y, 0, 0); t_touch = t;
	if (f < 0) { if (++lost > 20) { lost = 0; touch_open(); } return; }
	lost = 0;
	if (f) {
		seen.points++; if (finger) { seen.down += gap; if (gap > seen.gap) seen.gap = gap; }
		if (x != fx || y != fy) seen.places++;
		fx = x; fy = y;
	}
	if (f || finger) finger_is(f);
	finger = f;
}

/* Rows of the picture (strip 0) or of the strip of pages (1). y counts from the upper edge of the glass. Rows above and below it go to the 36 rows
 * that the chip keeps without showing them */
static void rows(int x, int y, int w, int h, int strip)
{
	int r = (roll + y + RING) % RING, n = 0; const uint16_t *p = os_fb() + y * W + x;
	for (; h > 0; r = 0) {
		int k = h < RING - r ? h : RING - r;
		window(x, r, x + w - 1, r + k - 1);
		for (h -= k; k--; y++, p += W) { row(strip ? os_line(at + y) + x : p, w); if ((n += w) >= 8 * W) { n = 0; poll(); } }
	}
}
/* Pages move: only the rows that come in are sent, then the chip shows them. At most 36 at once, so that nothing is written that can be seen */
static void shift(int to)
{
	if (!can_roll) { if (at != to) { at = to; rows(0, 0, W, GLASS_H, 1); } return; }
	while (at != to) {
		int d = to - at, most = RING - GLASS_H;
		if (d > most) d = most;
		if (d < -most) d = -most;
		rows(0, d > 0 ? GLASS_H : d, W, d > 0 ? d : -d, 1); at += d; roll_to((roll + d + RING) % RING);
	}
}
/* Only the parts that have changed are sent, everything with all = 1. A finger that draws meanwhile changes new parts, which come next */
static void show(int all)
{
	int x = 0, y = -TOP, w = W, h = GLASS_H; uint32_t t = TICKS;
	while (all || os_area(&x, &y, &w, &h)) {
		rows(x, y + TOP, w, h, 0);
		if (all) break;
	}
	t = TICKS - t; seen.shows++; if (t > seen.show) seen.show = t;
}
static void area(int x0, int y0, int x1, int y1, uint16_t c)
{
	int n;
	if (x0 > x1 || y0 > y1 || x1 >= W || y1 >= GLASS_H) return;
	roll_to(0); window(x0, y0, x1, y1);
	for (n = (x1 - x0 + 1) * (y1 - y0 + 1); n--; ) { DAT(c >> 8); DAT(c); }
}

/* only ask for more when everything is used up, as the factory loader does itself (0xFFF01D1E) */
static int byte_or_none(void) { static uint32_t last; if (!WAITING && TICKS - last > 16) { last = TICKS; SERVICE(); } return WAITING ? 1 : 0; }

/* The round button is the power key. A key in the matrix would count too, if this watch has one. */
static uint32_t key_rest[5];
static void keys_open(void) { int i; for (i = 0; i < 5; i++) key_rest[i] = R16(0xA00D0004u + i * 4); }
static int key_down(void)
{
	static int good; int i, k = power_key();
	good |= ~k;                                     /* a place that never says "released" does not count */
	if (k & good) return 1;
	for (i = 0; i < 5; i++) if (key_rest[i] & ~(uint32_t)R16(0xA00D0004u + i * 4)) return 1;
	return 0;
}

void main_loop(usb_t *u)
{
	uint32_t base = 0, since = 0, t_slow = 0, steps = 0; int usb = (R16(0xFFF01794u) & 0xFF00) == 0xB500, held = 0;
	int key = 0, mv, bright = -1, buzz = 0, content, picture = 0, cable = 0; int outputs = 0; uint32_t t_motor = 0, t_key = 0;
	panel(); touch = touch_open(); motion = motion_open(); battery_open(); mv = battery_mv(); keys_open();
	content = os_content((const void *)0x300000, 0x40000);     /* newer questions, sent after the program */
	os_init(TICKS); os_camera(0); os_voice(0); os_phone(0);
	u->send32(0x4F574C32, 1); u->send32(usb, 1);           /* "OWL2", keyboard possible */
	u->send32(touch, 1); u->send32(motion, 1); u->send32(mv, 1); u->send32(content, 1);
	base = (uint32_t)u->recv32(); t_zero = TICKS;              /* the PC sends the local time */
	for (;;) {
		uint32_t t = TICKS - t_zero, nt, t1 = TICKS;
		inside(os_tick, (int)(base + t / 32768u), (int)(t / 33u), 0, 0);
		if ((nt = os_new_time()) != 0) { base = nt - t / 32768u; }
		if (!picture) { int to; if (os_shift(&to)) shift(to); else { at = 0; if (os_dirty()) { t1 = TICKS - t1; if (t1 > seen.draw) seen.draw = t1; show(0); } } }
		if (outputs && TICKS - t_motor > 2u * 32768u) { motor(0); torch(0); outputs = 0; }                   /* never longer than 2 seconds, even if the PC is gone */
		if (os_light() != bright) light(bright = os_light());
		{ int b = os_alarm() && (t >> 14 & 3) == 0; if (b != buzz) motor(buzz = b); }              /* half a second in two seconds */
		{                                              /* after the motor two gentle notes, 1250 and 1000 Hz, then a pause. 1 soft, 2 loud */
			static int song; int p = (int)(t >> 12 & 15), a = os_alarm(), n = !a ? 0 : p >= 4 && p < 6 ? a : p >= 6 && p < 10 ? 2 + a : 5;
			if (n != song) { if (!n) tone_off(); else tone(n < 3 ? 1250 : 1000, n == 5 ? 0 : a); song = n; }
		}
		{ static int note; int n = os_alarm() ? 0 : os_note(); if (n != note) { if (n) tone((unsigned)n, 1); else if (!os_alarm()) tone_off(); note = n; } }      /* the police car of Farbcode, always soft and without the motor */
		if (held && TICKS - since > 2100u * 33u) { os_home(0); held = 0; }
		if (!picture) poll();
		seen.loops++;
		if (t - t_slow > 32768u) {
			uint32_t n; t_slow = t;
			if (motion >= 0 && motion_steps(&n)) os_steps(steps = n);
			mv = battery_mv(); os_battery(battery_percent(mv), plugged());
			if (plugged()) cable = 1; else if (cable && ++cable > 4) { tone_off(); R16(0xA003001Cu) = 0x1209; }      /* cable gone: restart into the old software, which looks after the battery */
		}
		if (!held && TICKS - t_key > 800) { int k = key_down(); if (k != key) { os_home(k); key = k; t_key = TICKS; } }       /* 25 ms against bouncing */
		if (!usb || !byte_or_none()) continue;
		switch (u->recv8()) {
		case 0xF0: { int px = u->recv8(), py = u->recv8(); os_touch(px, py, 1); os_touch(px, py, 0); break; }
		case 0xF1: os_home(1); os_home(0); break;
		case 0xF2: os_home(1); held = 1; since = TICKS; break;
		case 0xF4: {
			int c = u->recv8();
			if (c == 'i') inverted ^= 1;
			if (c == 'm') { static const uint8_t m[] = {0x48, 0x88, 0x28, 0xE8, 0x08, 0xC8}; static int k; k = (k + 1) % 6; turn = m[k]; }
			if (c == 'w') wires = 7 - wires;
			if (c == 's') slow ^= 1;
			panel(); light(bright); if (!picture) show(1);
			u->send32((int)((uint32_t)inverted << 24 | (uint32_t)turn << 16 | (uint32_t)wires << 4 | (uint32_t)slow), 1); break; }
		case 0xF5: {                                   /* report for the PC: finger, steps, battery, keys */
			int i; u->send32(finger << 31 | fx << 16 | fy, 1); u->send32((int)steps, 1); u->send32(plugged() << 16 | mv, 1);
			for (i = 0; i < 5; i++) u->send32(R16(0xA00D0004u + i * 4), 1);
			u->send32(power_key(), 1);
			break; }
		case 0xF6: { int on = u->recv8(); motor(on & 1); if ((on | outputs) & 2) torch(on >> 1 & 1); outputs = on; t_motor = TICKS; break; }      /* 1 motor, 2 torch */
		case 0xF7: {                                   /* test picture: a white frame at the very edge, red green blue white from the top, a black square top left */
			static const uint16_t c4[] = {0xF800, 0x07E0, 0x001F, 0x8410}; int px, py;
			picture = u->recv8(); if (!picture) { show(1); break; }
			roll_to(0); window(0, 0, W - 1, GLASS_H - 1);
			for (py = 0; py < GLASS_H; py++) {
				int edge = py < 2 || py > GLASS_H - 3, box = py >= 40 && py < 80; uint16_t row = c4[py * 4 / GLASS_H];
				for (px = 0; px < W; px++) { uint16_t c = edge || px < 2 || px > W - 3 ? 0xFFFF : box && px >= 40 && px < 80 ? 0 : row; DAT(c >> 8); DAT(c); }
			}
			break; }
		case 0xF8: { uint32_t a = (uint32_t)u->recv32(); u->send32((a & 3) ? 0 : (int)R32(a), 1); break; }       /* look at a register, to find faults */
		case 0xF9: { int v[3] = {0, 0, 0}, ok = motion_raw(v); u->send32(ok, 1); u->send32(v[0], 1); u->send32(v[1], 1); u->send32(v[2], 1); break; }
		case 0xFA: {                                   /* one block of the storage chip, only reading */
			static uint8_t b[512]; uint32_t lba = (uint32_t)u->recv32(); int i, e = sd_open(0, 0); if (!e) e = sd_read(lba, b);
			u->send32(e, 1); u->send32((int)sd.blocks, 1); u->send32((int)sd.supply, 1); for (i = 0; !e && i < 512; i++) u->send8(b[i], 1);
			break; }
		case 0xFB: { uint32_t s = 0; int e = rtc_get(&s); u->send32(e, 1); u->send32((int)s, 1); break; }       /* the clock, only reading */
		case 0xFC: {                                   /* a filled area: x0, y0 (2 bytes), x1, y1 (2), colour (2). The program waits until F7 00 */
			int x0 = u->recv8(), y0 = u->recv16(), x1 = u->recv8(), y1 = u->recv16(), c = u->recv16(); picture = 1; area(x0, y0, x1, y1, (uint16_t)c); u->send8('K', 1);
			break; }
		case 0xFD: {                                   /* ask a chip on a bus (0 touch, 1 to 3 motion sensor): bus, address, register, number. 0: only whether it is there */
			uint8_t d[15] = {0}; const Bus *q; int i, n = u->recv8(), a, r, ok; uint32_t took;
			q = bus_number(n); if (n) bus_open(q);
			a = u->recv8(); r = u->recv8(); n = u->recv8() & 15; took = TICKS;
			ok = n ? bus_read(q, (unsigned)a, (unsigned)r, d, n) : bus_ack(q, (unsigned)a); took = TICKS - took;
			u->send8(ok, 1); u->send32((int)took, 1); for (i = 0; i < n; i++) u->send8(d[i], 1);
			break; }
		case 0xFE: {                                   /* the two lines of the motion sensor by hand: pull of a pin (0 none, 1 up, 2 down), gives its level. 255: supply of the camera */
			int p = u->recv8(), v = u->recv8();
			if (p == 255) camera_power(v); else if (p == 43 || p == 44) { pin_mode((unsigned)p, 0); pin_dir((unsigned)p, 0); pin_pull((unsigned)p, v); wait_ms(3); }
			u->send8(p == 255 ? 1 : pin_get((unsigned)p & 63), 1);
			break; }
		case 0xE0: {                                   /* speed: stripes over a third of the screen. 0 as until now, 1 loop inside the chip, 2 the same with 52 MHz, 3 a hundred times 6 x 6 points */
			static uint16_t line[W]; int i, j, k = u->recv8() & 3, f = fast, sl = slow; uint32_t took;
			for (i = 0; i < W; i++) line[i] = i >> 3 & 1 ? 0xFD20 : 0x0335;
			picture = 1; roll_to(0); if (k < 3) { fast = k > 0; slow = k == 2; line_clock(); }
			took = TICKS;
			if (k < 3) { window(0, k * 94, W - 1, k * 94 + 93); for (i = 0; i < 94; i++) row(line, W); }
			else for (j = 0; j < 100; j++) { window(j, 100, j + 5, 105); for (i = 0; i < 6; i++) row(line, 6); }
			took = TICKS - took; u->send32((int)took, 1); u->send32(pace | fast << 1, 1); wait_ms(2); fast = f; slow = sl; line_clock();
			break; }
		case 0xE1: { int k = u->recv8(); fast = k & 1; slow = k >> 1 & 1; line_clock(); break; }                               /* the choice for all pictures: 1 loop inside the chip, 2 slower line */
		case 0xE4: quiet = u->recv8(); if (finger) finger_is(0); finger = 0; break;                                      /* 1: do not listen to the finger while the PC opens a page */
		case 0xE5: { int x = (int8_t)u->recv8(), y = (int8_t)u->recv8(), z = (int8_t)u->recv8(); if (x && y && z && x > -4 && y > -4 && z > -4 && x < 4 && y < 4 && z < 4) motion_turn(x, y, z); u->send8(motion_way(), 1); break; }
		case 0xEA: { int step = u->recv8(), much = u->recv16(); if (step > 7) light(bright); else light_by(step, much); u->send8('K', 1); break; }        /* for `owl light`: step of the current and promille of the time, step 255: as before */
		case 0xE8: {                                   /* sound test n, see audio.h: number of registers, then each with its value before, during and after the tone */
			const Seen *q = tone_test(u->recv8()); int i, k; u->send8(SEEN, 1);
			for (i = 0; i < SEEN; i++) { u->send32((int)q[i].a, 1); for (k = 0; k < 3; k++) u->send16(q[i].v[k], 1); }
			break; }
		case 0xE6: { int i, k = roll, was = can_roll; can_roll = 1; roll_all(); for (i = 1; i <= RING; i++) { roll_to((k + i) % RING); wait_ms(5); } can_roll = was; u->send8('K', 1); break; }      /* the picture runs upwards once and must end where it was */
		case 0xE7: at = 0; roll_to(0); can_roll = u->recv8() & 1; if (can_roll) roll_all(); if (!picture) show(1); break;       /* 0: this screen cannot do that, send everything again while pages move */
		case 0xE3: {                                   /* how the drawing went: 1 begin to count, 0 tell */
			if (u->recv8()) { static const uint8_t none[sizeof seen]; __builtin_memcpy(&seen, none, sizeof seen); seen.start = TICKS; break; }
			u->send32((int)seen.points, 1); u->send32((int)seen.places, 1); u->send32((int)seen.down, 1); u->send32((int)seen.gap, 1);
			u->send32((int)seen.loops, 1); u->send32((int)(TICKS - seen.start), 1); u->send32((int)seen.show, 1); u->send32((int)seen.shows, 1); u->send32((int)seen.draw, 1);
			break; }
		default: break;
		}
	}
}
