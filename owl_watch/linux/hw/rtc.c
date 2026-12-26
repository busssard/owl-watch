/* The clock of the MT6261 (RTC, 0xA0710000).
 *
 * CAREFUL. Register 0 also holds the switch that keeps the watch running on battery: bit 2, and bit 3 with it. Clearing them is how two
 * other projects switch their watch off (re-mt6261, aladeng-v7k-watchos), and bit 4 (CLRPKY) makes the clock forget everything. So:
 *   rtc_get() writes nothing here, rtc_set() touches register 0 only when the clock was lost anyway
 *   the alarm needs bit 0. It is changed alone, bits 1 to 3 go back as they were read, bits 4 and 5 are never written as 1
 *   nothing is written while the block is busy, or if it answers only ones
 *
 * Where it comes from. "stock" is the old software of this watch (backup/firmware_original.bin, unpacked):
 *   registers and bits      DZ09 rtc.h (GPL 2)
 *   unlock                  stock 0x100591b4: 0x586A, commit, 0x9136, commit. The same in DZ09 and aladeng-v7k-watchos
 *   commit and wait         stock 0x10080364: 1 to 0x74, then bit 6 of register 0 goes away
 *   is the clock valid      stock 0x10059058: two keys, and bit 15 of 0x78 clear
 *   read, set               stock 0x10071808, 0x100605f4. Plain numbers (not BCD), the year counts from 2000
 *   start a lost clock      stock 0x100803ac, 0x10058978, 0x10060550. The oscillator setting (0x4C) is left alone
 *   alarm                   stock 0x10058c50, it keeps the upper bits because other values are stored there. Switching on and off:
 *                           0x10058734 with mode 7 (all but the day of the week) and mode 0
 * A guess: Monday is 1 and Sunday 7, as in DZ09. Nothing here depends on it. */
#include "a23.h"
#include "rtc.h"

#define RTC(o) R16(0xA0710000u + (o))
enum { POWER = 0, IRQ_STA = 4, IRQ_EN = 8, TICK_EN = 0xC, AL_MASK = 0x10, TC = 0x14, AL = 0x30, KEY1 = 0x50, KEY2 = 0x54, PROT = 0x68, COMMIT = 0x74, CON = 0x78 };
static const uint8_t MASK[7] = {0x3F, 0x3F, 0x1F, 0x1F, 0x07, 0x0F, 0x7F};      /* second minute hour day weekday month year */
static const uint8_t DAYS[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};

static int idle(void)
{
	uint32_t t = TICKS, n = 0;
	R16(0xA0730010u) = 1u << 4;                          /* clock of the supply block, PD_PMU_F26M in DZ09 pctl.h. re-mt6261 found it is needed first */
	while (RTC(POWER) >> 6 & 1) if (TICKS - t > 200u * 33u || ++n > 2000000u) return 0;
	return 1;
}
static int commit(void) { RTC(COMMIT) = 1; return idle(); }
static int unlock(void) { if (!idle()) return 0; RTC(PROT) = 0x586A; if (!commit()) return 0; RTC(PROT) = 0x9136; return commit(); }
static int alive(void) { return RTC(KEY1) == 0xA357 && RTC(KEY2) == 0x67D2 && !(RTC(CON) >> 15); }
static void power(unsigned alarm) { RTC(POWER) = (uint16_t)(0x4300 | (RTC(POWER) & 0x0E) | alarm); }              /* 0x43 is the key */

static int split(uint32_t s, uint8_t *f)
{
	uint32_t d = s / 86400u, r = s % 86400u, y, m = 0;
	if (d >= 36525u) return 0;                           /* 2000 to 2099: every fourth year is a leap year */
	f[0] = (uint8_t)(r % 60); f[1] = (uint8_t)(r / 60 % 60); f[2] = (uint8_t)(r / 3600); f[4] = (uint8_t)((d + 5) % 7 + 1);       /* it began on a Saturday */
	y = d * 4 / 1461; d -= (y * 1461 + 3) / 4;
	while (d >= DAYS[m] + (uint32_t)(m == 1 && !(y & 3))) { d -= DAYS[m] + (uint32_t)(m == 1 && !(y & 3)); m++; }
	f[3] = (uint8_t)(d + 1); f[5] = (uint8_t)(m + 1); f[6] = (uint8_t)y; return 1;
}
static int join(const uint8_t *f, uint32_t *s)
{
	uint32_t y = f[6], d, m;
	if (f[0] > 59 || f[1] > 59 || f[2] > 23 || !f[5] || f[5] > 12 || y > 99 || !f[3] || f[3] > DAYS[f[5] - 1] + (f[5] == 2 && !(y & 3))) return 0;
	d = (y * 1461 + 3) / 4 + f[3] - 1u;
	for (m = 0; m + 1 < f[5]; m++) d += DAYS[m] + (uint32_t)(m == 1 && !(y & 3));
	*s = d * 86400u + f[2] * 3600u + f[1] * 60u + f[0]; return 1;
}

int rtc_get(uint32_t *s)
{
	uint8_t f[7]; int i, n;
	if (!idle()) return RTC_E_BUSY;
	if (!alive()) return RTC_E_LOST;
	for (n = 0; n < 5; n++) {                            /* again if the second changed in between */
		for (i = 0; i < 7; i++) f[i] = (uint8_t)(RTC(TC + 4 * i) & MASK[i]);
		if ((RTC(TC) & 0x3F) == f[0]) return join(f, s) ? RTC_OK : RTC_E_LOST;
	}
	return RTC_E_BUSY;
}
int rtc_set(uint32_t s)
{
	uint8_t f[7]; uint32_t now; int i, lost, ok = 1;
	if (!split(s, f)) return RTC_E_RANGE;
	if (!unlock()) return RTC_E_BUSY;
	if ((lost = !alive()) != 0) {
		RTC(IRQ_EN) = 0; RTC(TICK_EN) = 0; RTC(AL_MASK) = 0; power(0); ok &= commit();
		RTC(KEY1) = 0xA357; RTC(KEY2) = 0x67D2; ok &= commit() && unlock();
	}
	if (!ok) return RTC_E_BUSY;
	for (i = 0; i < 7; i++) RTC(TC + 4 * i) = f[i];
	if (!commit()) return RTC_E_BUSY;
	if (lost) {                                          /* reset the mark "was without power" */
		unsigned c = (RTC(CON) & 0x101E) | 0x1016;
		RTC(CON) = (uint16_t)(c & ~8u); ok &= commit(); RTC(CON) = (uint16_t)(c | 8); ok &= commit(); RTC(CON) = (uint16_t)(c & ~8u); ok &= commit();
		(void)RTC(IRQ_STA); if (!ok) return RTC_E_BUSY;
	}
	return rtc_get(&now) == RTC_OK && now - s <= 2 ? RTC_OK : RTC_E_WRITE;
}

static int arm(int on)
{
	RTC(IRQ_EN) = (uint16_t)((RTC(IRQ_EN) & ~5u) | (unsigned)on); power((unsigned)on);
	if (!commit()) return RTC_E_BUSY;
	return (RTC(IRQ_EN) & 1) == on && (RTC(POWER) & 1) == on ? RTC_OK : RTC_E_WRITE;
}
int rtc_alarm_clear(void) { int e; if (!unlock()) return RTC_E_BUSY; e = arm(0); (void)RTC(IRQ_STA); return e; }
int rtc_alarm_set(uint32_t s)
{
	uint8_t f[7]; uint32_t now; int i, e = rtc_get(&now);
	if (e) return e;
	if (s <= now || !split(s, f)) return RTC_E_RANGE;
	if ((e = rtc_alarm_clear()) != 0) return e;          /* the old one must not ring while the new one is written */
	for (i = 0; i < 7; i++) if (i != 4) RTC(AL + 4 * i) = (uint16_t)((RTC(AL + 4 * i) & ~(unsigned)MASK[i]) | f[i]);
	RTC(AL_MASK) = 0xFF90;                               /* bit 4: do not look at the day of the week */
	if (!commit()) return RTC_E_BUSY;
	for (i = 0; i < 7; i++) if (i != 4 && (RTC(AL + 4 * i) & MASK[i]) != f[i]) return RTC_E_WRITE;
	return arm(1);
}
int rtc_alarm_rang(void) { return idle() ? RTC(IRQ_STA) & 1 : 0; }                /* reading clears it */
