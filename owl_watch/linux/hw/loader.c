/* Stage 1: runs in the 8 KB inside the chip, starts the 4 MB memory, takes the watch system over USB and starts it.
 * It never writes to the flash chip. After switching off, the watch is exactly as before. */
#include "mt6261.h"

static void nap(unsigned n) { volatile unsigned i; while (n--) for (i = 0; i < 100; i++) ; }
static void m16(uint32_t a, uint16_t v, uint16_t m) { R16(a) = (uint16_t)((R16(a) & ~m) | (v & m)); }

static void clocks(void)                        /* the only thing in which the two plans differ */
{
	R16(0xA0170048) = 0; R16(0xA017004C) = 0; R16(0xA0170700) = 0; nap(20);
	m16(0xA0170140, 1, 1); R16(0xA0170100) = 0x1400; R16(0xA0170104) = 0; R16(0xA0170640) = 1; m16(0xA0170100, 1, 1); nap(600);
	m16(0xA0170050, 0, 4);
#if PLAN == 1                                   /* plan A: the first boot code of this watch (backup, offset 0xd4a). Worked on the real watch on 25 Dec 2026 */
	R32(0xA0010100) |= 0x100; R32(0xA001011C) = 0xD001;
#else                                           /* plan B: mt6261doom, payload/src/lcdif_mt6261.c. The lines above are the same in both. Not tried on the real watch */
	R32(0xA001011C) = 0xD000;
#endif
	R32(0xA0010108) = 0x8008; nap(40); R32(0xA0010108) = 0xB620; nap(600);
}

static int until(uint32_t bit) { uint32_t n; for (n = 0; n < 200000; n++) if ((R32(0xA0050090) & 0x80) == bit) return 1; return 0; }

static int answers(void)                        /* 1 when 4 MB keep what is written: every 64 KB, then 256 KB without gaps */
{
	uint32_t i, ok = 1;
	for (i = 0x10000; i < 0x400000; i += 0x10000) R32(i) = i ^ 0x5AA5F00Fu;
	for (i = 0x10000; i < 0x400000; i += 0x10000) ok &= R32(i) == (i ^ 0x5AA5F00Fu);
	for (i = 0x20000; ok && i < 0x60000; i += 4) R32(i) = i * 0x9E3779B1u;
	for (i = 0x20000; ok && i < 0x60000; i += 4) ok &= R32(i) == i * 0x9E3779B1u;
	return (int)ok;
}

static int selftest(void)                       /* the memory block of the chip tests the memory by itself, as in the boot code of this watch */
{
	static const uint16_t pat[] = {0x5AA5, 0xFFFF}; uint32_t k, n;
	for (k = 0; k < 8; k++) {
		R32(0xA0050300) = 0; R32(0xA0050308) = 0x1000003F; R32(0xA0050300) = (uint32_t)pat[k >> 1 & 1] << 16 | (k >> 2) << 12 | (k & 1) << 13; R32(0xA0050300) |= 0x325;
		for (n = 0; !(R32(0xA0050318) & 2) && n < 50000; n++) ;
		if ((R32(0xA0050318) & 3) != 2) { R32(0xA0050300) = 0; return 0; }
	}
	R32(0xA0050300) = 0; return 1;
}

static int memory_own(void)                     /* from the first boot code of this watch. Places in the backup: 0x1534, search 0x14f4, self test 0x145e, last three values 0x1446, the others from the table 0x8dc to 0x90c */
{
	static const uint16_t zero[] = {0xD0, 0xD8, 0xE0, 0xF8, 0x100, 0x108, 0x110}; int i;
	R16(0xA0510000) = 2; nap(3); R16(0xA0510000) = 3; nap(3);                       /* memory at 0, flash at 0x10000000 */
	R32(0xA0050130) = 0x10001; R32(0xA0050138) = 0x10001; nap(2);
	R32(0xA0050070) = 0x11; R32(0xA0050088) = 1; R32(0xA0050150) = 0x5000; R32(0xA0050158) = 0x1001;
	for (i = 0; i < 7; i++) R32(0xA0050000 + zero[i]) = 0;
	nap(2);
	/* as in the watch: the longest delay of the data lines that works, else the shortest of the strobe. Found or not is to be seen in 0xA00500D0 and E0 */
	for (i = 31; i >= 0; i--) { R32(0xA00500D8) = R32(0xA00500D0) = (uint32_t)i * 0x01010101u; if (selftest()) break; }
	if (i < 0) { for (i = 1; i < 32; i++) { R32(0xA00500E0) = (uint32_t)i << 16; if (selftest()) break; } if (i == 32) R32(0xA00500E0) = 0; }
	R32(0xA0050090) = 0x300F0000; until(0x80); R32(0xA0050090) = 0x700F0000; until(0); R32(0xA0050090) = 0x100F0000;
	R32(0xA0050170) = 0x5431; R32(0xA0050178) = 0x5009; R32(0xA0050180) = 0x5046; nap(50);
	return answers();
}

__attribute__((section(".text._start"), noreturn, target("arm"))) void _start(void)   /* the chip starts us in ARM mode */
{
	usb_t *u = find_usb(); int ok;
	if (!u) for (;;) ;
	R32(0xA0030000) = 0x2200;                   /* watchdog off */
	R16(0xA0700A80) = (uint16_t)((R16(0xA0700A80) & ~(1u << 4)) | 1u << 3);                /* leave the timed download mode. Bit 3: the chip switches off when it is too hot, off after a start by USB, on in stock */
	R16(0xA0700A28) = (uint16_t)((R16(0xA0700A28) & ~(1u << 15)) | 1u << 14);
	R16(0xA0700A00) &= (uint16_t)~(3u << 3); R16(0xA0700A04) &= (uint16_t)~3u; R16(0xA0700A08) &= 1u << 8;     /* no charging while nobody supervises it (DZ09 pmu.c, lines 122 to 124). Its watchdog stays as it is */
	clocks();
	ok = memory_own() ? PLAN : 0;
	u->send32(0x4F574C31, 1); u->send32(ok, 1);         /* "OWL1", memory test: 0 failed, else the number of the plan */
	for (;;) {
		int c = u->recv8();
		if (c == 'L') {                         /* address, length, data, 16 bit sum: answers K or N */
			uint32_t a = (uint32_t)u->recv32(), n = (uint32_t)u->recv32(), i, sum = 0;
			for (i = 0; i < n; i++) { uint8_t b = (uint8_t)u->recv8(); if (a + i < 0x400000) R8(a + i) = b; }
			for (i = 0; i < n && a + i < 0x400000; i++) sum += R8(a + i);       /* what really is in the memory */
			u->send8((uint32_t)u->recv16() == (sum & 0xFFFF) ? 'K' : 'N', 1);
		} else if (c == 'J') { uint32_t a = (uint32_t)u->recv32(); u->send8('K', 1); ((void (*)(usb_t *))(uintptr_t)a)(u); }
	}
}
