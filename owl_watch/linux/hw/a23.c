/* The parts of the A23 (board Y36 / T47 V6.0): touch, motion sensor, battery, motor, light.
 *
 * Where it comes from. "stock" is the software that was in the watch, copied on 25 Dec 2026 (backup/firmware_original.bin):
 *   screen start sequence   stock 0x1009206c, recorded by running it in an emulator
 *   touch pins 10, 11, 4    stock 0x1012e67f, 0x1012e680, 0x1012e67c, used by 0x102431b8 (address 0x2a, that is 0x15)
 *   motion sensor settings  stock 0x103d7d54 and 0x103d7e08 (address 0x24, that is 0x12)
 *   battery, motor, light   ALTROM (battery.c, vibr.c, helpers.c), which has it from the DZ09 project
 *   motion sensor pins      stock pin table 0x1012e660: 43 and 44 are in mode 1 = SCL, SDA (names from DZ09 gpio.h)
 *   both light channels     stock 0x10055e18 switches 1 and 2 (0xA0700C10, 0xA0700C20). Start 0x1000ff9c, level 0x1008ac00, both run in an emulator
 *   power                   stock switches no supply for screen, touch or motion sensor (all calls of 0x10083b74 checked)
 * First run on the real watch, 25 Dec 2026: screen, button, touch chip number and battery right. The motion sensor was not found, although
 * its owner has seen it work with stock. Two things were missing: stock knows a third kind (number 0xFA or 0x90 to 0x9F), and the input
 * switch of the pins. Now it is asked in three ways: the I2C block of the chip as stock does, the pins by hand, the same swapped. */
#include "a23.h"

void pin_mode(unsigned p, unsigned mode) { uint32_t a = 0xA0020C00u + (p >> 3) * 16, s = (p & 7) * 4; R32(a) = (R32(a) & ~(15u << s)) | mode << s; }
FAST void pin_dir(unsigned p, int out) { R32(0xA0020000u + (p >> 5) * 16 + (out ? 4 : 8)) = 1u << (p & 31); }        /* +4 sets, +8 clears, as in stock */
FAST void pin_put(unsigned p, int v) { R32(0xA0020300u + (p >> 5) * 16 + (v ? 4 : 8)) = 1u << (p & 31); }
FAST int  pin_get(unsigned p) { return (int)(R32(0xA0020400u + (p >> 5) * 16) >> (p & 31) & 1); }

/* 0 none, 1 up, 2 down. Registers from DZ09 gpio.h. A pin has either the first or the second pair, the other writes do nothing. The last
 * line opens the input of the pin: pins 37 to 44 have such a switch, and aladeng-v7k-watchos sets it for this very bus */
void pin_pull(unsigned p, int how)
{
	uint32_t o = (p >> 5) * 16, b = 1u << (p & 31);
	R32((how == 1 ? 0xA0020504u : 0xA0020508u) + o) = b; R32((how ? 0xA0020104u : 0xA0020108u) + o) = b;
	R32((how == 1 ? 0xA0020A08u : 0xA0020A04u) + o) = b; R32((how ? 0xA0020B24u : 0xA0020B28u) + o) = b;
	R32(0xA0020904u + o) = b;
}

/* ---------- an I2C bus on two pins ----------
 * Run from the slow memory it took 87 us for a bit, 6 ms for the place of the finger, and that 30 times in every picture: the dice stood still
 * meanwhile. Now it runs in the memory inside the chip, and the pauses are measured with the clock of the chip at the start: about 100 kHz */
static unsigned rounds = 100, half = 400;                /* of the loop below: in a microsecond, in half a bit */
FAST static void spin(unsigned n) { while (n--) __asm__ volatile(""); }
static void us(unsigned n) { spin(n * rounds); }
static void pace_open(void) { uint32_t t = TICKS; while (TICKS == t) ; t = TICKS; spin(100000); t = TICKS - t; rounds = t < 9 ? 400 : 3277 / t + 1; }
FAST static void hi(unsigned p) { pin_dir(p, 0); }                  /* let go, the resistor pulls it up */
FAST static void push(unsigned p) { pin_put(p, 1); pin_dir(p, 1); } /* stock pushes the lines up, so maybe there is no strong resistor */
FAST static void lo(unsigned p) { pin_put(p, 0); pin_dir(p, 1); }
FAST static int clk(const Bus *b) { int n = 0; push(b->scl); hi(b->scl); spin(half); while (!pin_get(b->scl)) if (++n > 2000) return 0; return 1; }
FAST static void bus_start(const Bus *b) { hi(b->sda); clk(b); spin(half); lo(b->sda); spin(half); lo(b->scl); }
FAST static void bus_stop(const Bus *b) { lo(b->sda); spin(half); clk(b); spin(half); hi(b->sda); spin(half); }
FAST static int bus_out(const Bus *b, unsigned v)
{
	int i, ack;
	for (i = 7; i >= 0; i--) { if (v >> i & 1) push(b->sda); else lo(b->sda); spin(half); if (!clk(b)) return 0; lo(b->scl); }
	hi(b->sda); spin(half); if (!clk(b)) return 0;
	ack = !pin_get(b->sda); lo(b->scl); return ack;
}
FAST static unsigned bus_in(const Bus *b, int more)
{
	unsigned v = 0; int i;
	hi(b->sda);
	for (i = 0; i < 8; i++) { spin(half); clk(b); v = v << 1 | (unsigned)pin_get(b->sda); lo(b->scl); }
	if (more) lo(b->sda); else hi(b->sda);
	spin(half); clk(b); lo(b->scl); hi(b->sda); return v;
}
/* ---------- the I2C block of the chip, 0xA0120000, on pins 44 and 43. Order and bits as in stock 0x100ba208, 98 kHz ---------- */
#define IIC(o) R16(0xA0120000u + (o))
static int block_go(unsigned addr, int rd, uint8_t *d, int n)
{
	uint32_t t, k = 0; int i, s;
	IIC(0x38) = 1; IIC(0x0C) = 15; IIC(0x08) = (uint16_t)((IIC(0x08) & ~7u) | 1); IIC(0x20) = (uint16_t)((IIC(0x20) & ~0x73Fu) | 0x120);
	IIC(0x18) = (uint16_t)((IIC(0x18) & 0xFF00u) | 1); IIC(0x48) &= (uint16_t)~1u; IIC(0x10) &= (uint16_t)~0x16u;
	IIC(0x04) = (uint16_t)((IIC(0x04) & 0xFF00u) | addr << 1 | (unsigned)rd); IIC(0x14) = (uint16_t)n;
	if (!rd) for (i = 0; i < n; i++) IIC(0) = d[i];
	IIC(0x24) = 1;
	for (t = TICKS; !(s = IIC(0x0C) & 15); ) if (TICKS - t > 132 || ++k > 200000) return 0;            /* 4 ms */
	IIC(0x0C) = 15;
	if (s != 1) return 0;                               /* bit 1: nobody answered */
	if (rd) for (i = 0; i < n; i++) d[i] = (uint8_t)IIC(0);
	return 1;
}
#define BLOCK(b) ((b)->sda == 255)

void bus_open(const Bus *b)
{
	if (BLOCK(b)) { pin_pull(44, 1); pin_mode(43, 1); pin_mode(44, 1); R32(0xA0010324u) = 1u << 6; return; }
	pin_pull(b->sda, 1); pin_pull(b->scl, 1); hi(b->sda); hi(b->scl); pin_mode(b->sda, 0); pin_mode(b->scl, 0); us(20);
}
int bus_ack(const Bus *b, unsigned addr)                /* is anybody there? */
{
	uint8_t r = 0; int ok;
	if (BLOCK(b)) return block_go(addr, 0, &r, 1);
	bus_start(b); ok = bus_out(b, addr << 1); bus_stop(b); return ok;
}
int bus_read(const Bus *b, unsigned addr, unsigned reg, uint8_t *d, int n)
{
	int i, ok; uint8_t r = (uint8_t)reg;
	if (BLOCK(b)) return block_go(addr, 0, &r, 1) && block_go(addr, 1, d, n);
	bus_start(b); ok = bus_out(b, addr << 1) && bus_out(b, reg);
	if (ok) { bus_stop(b); bus_start(b); ok = bus_out(b, addr << 1 | 1); }                             /* stop in between: stock 0x1033d998 */
	for (i = 0; ok && i < n; i++) d[i] = (uint8_t)bus_in(b, i < n - 1);
	bus_stop(b); return ok;
}
int bus_write(const Bus *b, unsigned addr, unsigned reg, unsigned v)
{
	int ok; uint8_t w[2] = {(uint8_t)reg, (uint8_t)v};
	if (BLOCK(b)) return block_go(addr, 0, w, 2);
	bus_start(b); ok = bus_out(b, addr << 1) && bus_out(b, reg) && bus_out(b, v); bus_stop(b); return ok;
}

/* ---------- touch: CST816D ---------- */
static const Bus TOUCH = {10, 11}, MOTION[] = {{255, 255}, {44, 43}, {43, 44}};      /* 255: the block of the chip, the way of stock */
const Bus *bus_number(int i) { return i ? &MOTION[(i - 1) % 3] : &TOUCH; }
#define TOUCH_RESET 4
int touch_open(void)                                    /* returns the chip number, 0xB6 for a CST816D, or -1 */
{
	uint8_t id, two; int ok, slow;
	pace_open();
	for (slow = 3; ; slow *= 4) {                        /* 3 us for half a bit, or slower if the number does not come twice the same */
		half = (unsigned)slow * rounds; id = two = 0;
		pin_mode(TOUCH_RESET, 0); pin_put(TOUCH_RESET, 0); pin_dir(TOUCH_RESET, 1); bus_open(&TOUCH); wait_ms(10); pin_put(TOUCH_RESET, 1); wait_ms(60);
		ok = bus_read(&TOUCH, 0x15, 0xA7, &id, 1) && bus_read(&TOUCH, 0x15, 0xA7, &two, 1);
		if (ok && id == two && id && id != 255) break;
		if (slow > 40) { if (!ok) return -1; break; }
	}
	bus_write(&TOUCH, 0x15, 0xFE, 1);                   /* do not fall asleep, or it stops answering */
	return id;
}
int touch_read(int *x, int *y)                          /* 1 finger, 0 no finger, -1 no answer */
{
	uint8_t d[5];
	if (!bus_read(&TOUCH, 0x15, 0x02, d, 5)) return -1;
	*x = (d[1] & 15) << 8 | d[2]; *y = (d[3] & 15) << 8 | d[4];
	return (d[0] & 15) != 0 && *x < 240 && *y < 284;
}

/* ---------- motion sensor: three kinds of the QMA family, as in stock 0x103d7f9c. Settings recorded by running stock 0x103cf910 ---------- */
static const Bus *motion; static int motion_kind;
/* Which way the sensor sits on the board: for right, down and out of the glass the axis of the sensor (1 to 3), minus if it points the other
 * way. `owl test2` measures this line. At rest the value towards the sky is +1000 */
static int8_t motion_map[3] = {1, 2, -3};             /* measured on the real watch on 25 Dec 2026 */
void motion_turn(int x, int y, int z) { motion_map[0] = (int8_t)x; motion_map[1] = (int8_t)y; motion_map[2] = (int8_t)z; }

static void motion_set(const uint8_t *t, int n) { int i; for (i = 0; i < n; i += 2) { if (t[i] == 0xFF) wait_ms(t[i + 1]); else bus_write(motion, 0x12, t[i], t[i + 1]); } }
static void motion_until(unsigned reg, unsigned bits, int again)          /* stock 0x103df034: up to 100 times */
{
	uint8_t v = 0; int i;
	for (i = 0; i < 100 && (v & bits) != bits; i++) { if (again) bus_write(motion, 0x12, reg, bits); wait_ms(2); if (!bus_read(motion, 0x12, reg, &v, 1)) return; }
}
int motion_open(void)                                   /* the chip number, 0x100 more if stock does not know it either, -1 if nobody answers */
{
	static const uint8_t q6981[] = {0x36, 0xB6, 0xFF, 50, 0x36, 0x00, 0xFF, 5, 0x11, 0x80, 0xFF, 2, 0x10, 0x05, 0x27, 0, 0x28, 0, 0x29, 0, 0x16, 0, 0x19, 0, 0x10, 0x2A, 0x0F, 0x04, 0xFF, 4,
		0x12, 0x8F, 0x13, 0x0C, 0x14, 0x13, 0x15, 0x10, 0x32, 0x01, 0x27, 0x60, 0x28, 0x60, 0x29, 0x60, 0x16, 0x0C, 0x20, 0x00};
	static const uint8_t q7981[] = {0x36, 0xB6, 0xFF, 50, 0x36, 0x00, 0xFF, 5, 0x0F, 0x02, 0x10, 0xE1, 0x11, 0x80, 0x5F, 0x80, 0x5F, 0x00, 0xFF, 20, 0x12, 0x94, 0x13, 0x80, 0x13, 0x00,
		0x14, 0x24, 0x15, 0x20, 0x1F, 0x69, 0x20, 0x05};
	static const uint8_t q6100a[] = {0x36, 0xB6, 0xFF, 5, 0x36, 0x00, 0xFF, 100}, q6100b[] = {0x4A, 0x20, 0x50, 0x51, 0x56, 0x01, 0x0F, 0x02, 0x10, 0x60, 0x11, 0x84, 0x4A, 0x28, 0xFF, 5, 0x20, 0x05, 0xFF, 5,
		0x5F, 0x80, 0xFF, 5, 0x5F, 0x00, 0xFF, 5, 0x13, 0x80, 0xFF, 1, 0x13, 0x7F, 0x12, 0x8F, 0x14, 0x1C, 0x15, 0x19, 0x1E, 0x00, 0x1F, 0x68};
	int i, k, other = -1;
	for (i = 0; i < 3; i++) {
		uint8_t id = 0; int ok = 0;
		motion = &MOTION[i]; bus_open(motion);
		if (!bus_write(motion, 0x12, 0x36, 0xB6)) continue;
		wait_ms(2); bus_write(motion, 0x12, 0x36, 0x00);
		for (k = 0; k < 5; k++) {                        /* stock asks up to five times */
			ok |= bus_read(motion, 0x12, 0x00, &id, 1);
			motion_kind = id == 0xA9 || (id >= 0xB0 && id <= 0xB6) ? 1 : id >= 0xE0 && id <= 0xE7 ? 2 : id == 0xFA || id >> 4 == 9 ? 3 : 0;
			if (motion_kind) break;
			wait_ms(5);
		}
		if (ok && !motion_kind) other = 0x100 | id;
		if (!motion_kind) continue;
		if (motion_kind == 1) motion_set(q6981, sizeof q6981);
		if (motion_kind == 2) motion_set(q7981, sizeof q7981);
		if (motion_kind == 3) { motion_set(q6100a, sizeof q6100a); motion_until(0x11, 0x84, 1); bus_write(motion, 0x12, 0x33, 8); wait_ms(5); motion_until(0x33, 5, 0); motion_set(q6100b, sizeof q6100b); }
		return id;
	}
	motion = 0; return other;
}
int motion_way(void) { return motion ? (int)(motion - MOTION) + 1 : 0; }  /* 1 the block of the chip, 2 by hand, 3 by hand with swapped lines */
static int steps_once(uint32_t *n)                      /* the third byte is at 14 or 13, stock 0x103cf7fc */
{
	uint8_t a[2], h = 0;
	if (!bus_read(motion, 0x12, 7, a, 2) || (motion_kind > 1 && !bus_read(motion, 0x12, motion_kind == 2 ? 14 : 13, &h, 1))) return 0;
	*n = (uint32_t)h << 16 | (uint32_t)a[1] << 8 | a[0]; return 1;
}
int motion_steps(uint32_t *n)                           /* counted by the sensor itself. Read twice, because the bytes can change in between */
{
	uint32_t a, b;
	if (!motion || !steps_once(&a) || !steps_once(&b) || a != b) return 0;
	*n = a; return 1;
}

/* the three axes of the sensor in thousandths of g. It puts its bits at the top of 16 (stock 0x1039cf70). Range 8 g for the first kind, else 4 g */
int motion_raw(int *v)
{
	uint8_t d[6]; int i, one = motion_kind == 1 ? 4096 : 8192;
	if (!motion || !bus_read(motion, 0x12, 1, d, 6)) return 0;
	for (i = 0; i < 3; i++) v[i] = (int16_t)(uint16_t)((d[2 * i] & 0xFC) | d[2 * i + 1] << 8) * 1000 / one;
	return 1;
}
int motion_glass(int *v)                                /* the same, turned the way one looks at the glass */
{
	int r[3], i;
	if (!motion_raw(r)) return 0;
	for (i = 0; i < 3; i++) { int m = motion_map[i]; v[i] = m < 0 ? -r[-m - 1] : r[m - 1]; }
	return 1;
}

/* ---------- the round button is the power key, two places show it, 0 = pressed ----------
 * bit 0 of the answer: 0xA0730048 bit 0, the one stock reads (0x100601e0). Its clock is switched on in battery_open()
 * bit 1 of the answer: 0xA0700A80 bit 15 (DZ09 pmu.c, aladeng-v7k-watchos) */
int power_key(void) { return (R16(0xA0730048u) & 1 ? 0 : 1) | (R16(0xA0700A80u) >> 15 & 1 ? 0 : 2); }

/* ---------- battery: only measured. The loader has stopped the charging ---------- */
void battery_open(void)
{
	R16(0xA0730010u) = 1u << 4 | 1u << 2;               /* power chip and ADC clock on. Each 1 only opens its own gate, a 0 changes nothing (CLR0 in fernvale-clockgate.h) */
	R16(0xA079000Cu) = 1u << 7; R16(0xA079000Cu) &= (uint16_t)~(1u << 7);
	R16(0xA0790000u) = 0; R16(0xA0790004u) = 0; R16(0xA0790008u) = 0; R16(0xA0700A28u) |= 1u << 4;
}
int battery_mv(void)
{
	uint32_t sum = 0, i, n;
	for (i = 0; i < 16; i++) { R16(0xA0790004u) &= (uint16_t)~1u; R16(0xA0790004u) |= 1; for (n = 0; n < 20000 && (R16(0xA079000Cu) & 1); n++) ; sum += R16(0xA0790010u) & 0x3FF; }
	return (int)(sum * 350 / 1023);                     /* 5600 mV at full scale, 16 samples */
}
int battery_percent(int mv) { return mv < 2500 || mv > 4600 ? -1 : mv <= 3400 ? 0 : mv >= 4150 ? 100 : (mv - 3400) * 100 / 750; }
int plugged(void) { return R16(0xA0700A00u) >> 5 & 1; }

/* Stock switches the motor only with bit 0 (0x10087228) and leaves the voltage as the chip starts, 2.8 V. Bit 11 comes from its start routine */
void motor(int on) { R16(0xA07001B0u) = (uint16_t)((R16(0xA07001B0u) & ~1u) | 1u << 11 | 2 | (on ? 1 : 0)); }
/* stock 0x10398c0c: pin 8 high, and the key light goes on with it */
void torch(int on) { pin_put(8, on); pin_mode(8, 0); pin_dir(8, 1); R16(0xA0700C80u) = (uint16_t)((R16(0xA0700C80u) & ~1u) | (on ? 1 : 0)); }
/* stock 0x102c1788: 2.8 V for the camera. Its bus is the one of the motion sensor */
void camera_power(int on) { R16(0xA0700130u) = (uint16_t)((R16(0xA0700130u) & ~0x71u) | 1u << 4 | 2 | (on ? 1 : 0)); }
/* Two channels let a current through the light. Bits 4 to 6: how much, 0 is 4 mA, 1 is 8 mA, 4 is 20 mA (table of stock, DZ09 pmu.h). Bit 0 of 0xA0700C00: 1 steady,
 * 0 only while the pulse of PWM3 is high. Stock always leaves 24 mA and makes its levels with the pulse, 20 to 100 percent, 20000 times a second
 * (0xA0740018 = 0, 0xA074001C = 649, 0xA0740020 = 130 to 650). So with the smallest current and a short pulse any light can be made, as dark as one likes.
 * Slower than stock here, 1587 times a second: the shortest pulses stay long enough for the channels, and no eye sees it.
 * promille: how much of the time the light is on, 1000 is steady */
void light_by(int step, int promille)
{
	uint32_t a;
	if (promille < 1000) { R16(0xA0730010u) = 1; R16(0xA0740018u) = 0; R16(0xA074001Cu) = 8191; R16(0xA0740020u) = (uint16_t)(promille * 8192 / 1000); }        /* clock of PWM3 on, 13 MHz, length, how long high */
	R16(0xA0700C00u) = (uint16_t)((R16(0xA0700C00u) & ~1u) | (promille < 1000 ? 0 : 1));
	for (a = 0xA0700C10u; a <= 0xA0700C20u; a += 16) R16(a) = (uint16_t)((R16(a) & ~0x7Fu) | (uint32_t)(step & 7) << 4 | 9);
}
/* 0 is the darkest that can still be read, 0.4 mA instead of the 16 of level 1. `sudo ./owl light` finds the right number for LIGHT_LOW, so far it is a guess */
#define LIGHT_LOW 50
void light(int level) { static const uint8_t l[] = {0, 1, 4, 7}; light_by(l[level & 3], level ? 1000 : LIGHT_LOW); }
