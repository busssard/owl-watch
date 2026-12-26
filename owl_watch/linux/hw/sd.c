/* The storage chip HXSD04G on the memory card block of the MT6261 (MSDC, 0xA0130000), one data line, no DMA.
 *
 * Where it comes from. "stock" is the old software of this watch (backup/firmware_original.bin, unpacked):
 *   registers and bits      DZ09 msdc.h (GPL 2)
 *   pins 31 to 36, mode 1   stock table 0x1012e660, written by 0x10010a14: clock, command, data 0 to 3 (names: DZ09 gpio.h)
 *                           27 to 30 (0x102b932c) are the camera, they have nothing to do with this chip
 *   supply VMC, 0xA07001C0  stock 0x1006995c switches regulator 0x12, table 0x100e7f3c says 0x12 is this register. Only bit 0 is
 *                           touched and the voltage is left as it is, exactly as in stock
 *   clock gate              stock 0x10085534: 8 to 0xA0010324 is on, 8 to 0xA0010314 is off
 *   clock source            stock 0x1001191e: bit 0 of 0xA001010C, bits 3 and 4 of MSDC_CFG zero is source 0, 94.5 MHz (table 0x101d3b38).
 *                           Speed is that / 4 / divider. Stock changes to the sources 1 to 3 later, ALTROM and re-mt6261 stay with 0, so do we
 *   pad settings            stock 0x1000e79c and 0x100e9430: 9 | 5 << 19 | 1 << 24, and 0x22222 (47 k pull up)
 *   command words           stock 0x1022b008 (start), 0x1022b258 (read 0x891), 0x10321614 (status 0x8D)
 *                           Write is 0x2898 from DZ09 sdcmd.h. Stock (0x1022b3bc) has 0x2B98, another kind of answer, but it uses DMA
 *   waiting times           stock 0x10326764: 550 ms for a command, 0x10321de8: 1650 ms for data
 * Without DMA the words are moved by hand through MSDC_DAT. Stock does that too, but only for 8 bytes (0x1022dfa8). That whole blocks and
 * writing work this way, and that bit 15 of SDC_STA does not mean busy, is known only from ALTROM and re-mt6261, who tried it on real
 * cards. No code was taken from there. */
#include "a23.h"
#include "sd.h"

#define MS(o) R32(0xA0130000u + (o))
#define VMC   R16(0xA07001C0u)
enum { CFG = 0, STA = 4, DAT = 0x10, IOCON = 0x14, IOCON1 = 0x18, SDCFG = 0x20, CMD = 0x24, ARG = 0x28, SDSTA = 0x2C, RESP = 0x30, CMDSTA = 0x40, DATSTA = 0x44, TUNE = 0x80 };
#define TRY(x) if ((e = (x)) != 0) return e

Sd sd;
static uint8_t tmp[512];

/* time is up. The second count is for the case that the clock of the chip stands still */
static int late(uint32_t t, uint32_t *n, uint32_t ms) { return TICKS - t > ms * 33u || ++*n > ms * 10000u; }
static int until(uint32_t reg, uint32_t bits, uint32_t want, uint32_t ms) { uint32_t t = TICKS, n = 0; while ((MS(reg) & bits) != want) if (late(t, &n, ms)) return 0; return 1; }
static void speed(unsigned div)                         /* stock 0x10015218: the clock stops while it is changed */
{
	sd.div = (uint8_t)div; MS(SDCFG) &= ~(1u << 16); MS(CFG) = (MS(CFG) & ~0xFF18u) | div << 8; MS(SDCFG) |= 1u << 16;
}
static void flush(void) { MS(STA) = 1u << 14; until(STA, 1u << 14, 0, 10); }
static void reset(void) { MS(CFG) |= 2; wait_ms(1); MS(CFG) &= ~2u; flush(); }

static int cmd(uint32_t word, uint32_t arg)
{
	uint32_t t, n = 0, s;
	if (!until(SDSTA, 1, 0, 550)) return SD_E_BUSY;
	(void)MS(CMDSTA); (void)MS(DATSTA);                  /* reading clears them */
	MS(ARG) = arg; MS(CMD) = word;
	for (t = TICKS; !(s = MS(CMDSTA) & 7); ) if (late(t, &n, 550)) return SD_E_STUCK;
	if ((word >> 7 & 7) == 3) s &= ~4u;                  /* this kind of answer has no checksum */
	return s & 2 ? SD_E_SILENT : s & 4 ? SD_E_CMDCRC : SD_OK;
}
static int status(void)                                 /* stock 0x1032672c: any of the upper 16 bits is an error, 25 and 26 mean protected */
{
	uint32_t r = sd.status = MS(RESP);
	return !(r >> 16) ? SD_OK : r >> 25 & 3 ? SD_E_LOCKED : SD_E_STATUS;
}
static int ask(uint32_t word, uint32_t arg) { int e = cmd(word, arg); return e ? e : status(); }
static int ready(uint32_t ms)                           /* until the chip is in state 4 (transfer) and takes data again */
{
	uint32_t t = TICKS, n = 0; int e;
	do { e = cmd(0x8D, sd.rca); if (e == SD_E_STUCK) return e; if (!e) { TRY(status()); if ((sd.status >> 8 & 31) == 9) return SD_OK; } } while (!late(t, &n, ms));
	return e ? e : SD_E_BUSY;
}
static void recover(void)                               /* the first question may still report the old error, so ask twice. 0x438C: stop */
{
	reset(); if (ready(20) && ready(20)) { cmd(0x438C, 0); reset(); ready(250); }
}
static uint32_t place(uint32_t lba) { return sd.big ? lba : lba << 9; }

static int get(uint32_t lba, uint8_t *d)
{
	uint32_t t, n = 0, s = 0, i = 0; int e;
	flush(); TRY(ask(0x891, place(lba)));
	for (t = TICKS; i < 512 || !(s & 1); ) {
		if (i < 512 && (MS(STA) >> 4 & 15)) { uint32_t w = MS(DAT); d[i] = (uint8_t)w; d[i + 1] = (uint8_t)(w >> 8); d[i + 2] = (uint8_t)(w >> 16); d[i + 3] = (uint8_t)(w >> 24); i += 4; continue; }
		s |= MS(DATSTA);
		if (s & 0x3FC) return SD_E_DATACRC;
		if (s & 2 || late(t, &n, 1650)) return SD_E_DATATIME;
	}
	return SD_OK;
}
static int put(uint32_t lba, const uint8_t *d)
{
	uint32_t t, n = 0, s = 0, i = 0; int e;
	TRY(ready(550)); flush(); TRY(ask(0x2898, place(lba)));
	for (t = TICKS; i < 512 || !(s & 1); ) {
		if (i < 512 && !(MS(STA) & 1)) { MS(DAT) = (uint32_t)d[i] | (uint32_t)d[i + 1] << 8 | (uint32_t)d[i + 2] << 16 | (uint32_t)d[i + 3] << 24; i += 4; continue; }
		s |= MS(DATSTA);
		if (s & 0x3FC) return SD_E_DATACRC;
		if (s & 2 || late(t, &n, 1650)) return SD_E_DATATIME;
	}
	return until(SDSTA, 0x11, 0, 1650) ? ready(550) : SD_E_BUSY;
}

int sd_read(uint32_t lba, void *d)                      /* three tries, each one slower */
{
	int e, i;
	if (!sd.open) return SD_E_CLOSED;
	if (lba >= sd.blocks) return SD_E_RANGE;
	for (i = 0; (e = get(lba, d)) != 0 && i < 2; i++) { recover(); if (sd.div < 64) speed(sd.div * 2u); }
	if (e) recover();
	return e;
}
int sd_write(uint32_t lba, const void *d)
{
	const uint8_t *p = d; int e, i;
	if (!sd.open) return SD_E_CLOSED;
	if (lba < sd.first || lba - sd.first >= sd.count) return SD_E_DENIED;     /* count is 0 unless sd_open() checked the range */
	if ((e = put(lba, p)) != 0) { recover(); return e; }
	TRY(sd_read(lba, tmp));
	for (i = 0; i < 512; i++) if (tmp[i] != p[i]) return SD_E_VERIFY;
	return SD_OK;
}

static uint32_t le(const uint8_t *p, int n) { uint32_t v = 0; while (n--) v = v << 8 | p[n]; return v; }
static uint32_t fat_size(const uint8_t *b)              /* blocks of a FAT volume, 0 if this is none */
{
	uint32_t c = b[13];
	if (b[510] != 0x55 || b[511] != 0xAA || (b[0] != 0xEB && b[0] != 0xE9) || le(b + 11, 2) != 512 || !c || c & (c - 1) || b[16] - 1u > 1) return 0;
	return le(b + 19, 2) ? le(b + 19, 2) : le(b + 32, 4);
}
int sd_free(uint32_t *first, uint32_t *count, int *blank)
{
	struct { uint32_t at, n; } part[4]; uint32_t end = 0, i, k; int e, used = 0;
	*first = *count = 0; if (blank) *blank = 0;
	TRY(sd_read(0, tmp));
	if ((end = fat_size(tmp)) == 0) {                    /* four partitions of 16 bytes from byte 446 */
		if (tmp[510] != 0x55 || tmp[511] != 0xAA) return SD_E_LAYOUT;
		for (i = 0; i < 4; i++) {
			const uint8_t *p = tmp + 446 + 16 * i; part[i].at = le(p + 8, 4); part[i].n = p[4] ? le(p + 12, 4) : 0;
			if (p[0] & 0x7F || p[4] == 0xEE || (p[4] && (!part[i].at || !part[i].n))) return SD_E_LAYOUT;     /* 0xEE: the newer table GPT */
			if (p[4]) used++;
		}
		if (!used) return SD_E_LAYOUT;
		for (i = 0; i < 4; i++) if (part[i].n) {         /* the volume inside may claim more than the table says, the larger one counts */
			if (part[i].at >= sd.blocks || part[i].n > sd.blocks - part[i].at) return SD_E_FULL;
			TRY(sd_read(part[i].at, tmp)); k = fat_size(tmp); if (k < part[i].n) k = part[i].n;
			if (k > sd.blocks - part[i].at) return SD_E_FULL;
			if (end < part[i].at + k) end = part[i].at + k;
		}
	}
	if (end >= sd.blocks) return SD_E_FULL;
	*first = end; *count = sd.blocks - end;
	if (!blank) return SD_OK;
	for (k = 0; k < 9; k++) {                            /* nine blocks from the first to the last free one */
		if ((e = sd_read(k == 8 ? sd.blocks - 1 : end + (sd.blocks - 1 - end) / 8 * k, tmp)) != 0) { *first = *count = 0; return e; }
		for (i = 0; i < 512; i++) if (tmp[i] != tmp[0] || (tmp[0] != 0 && tmp[0] != 0xFF)) return SD_OK;
	}
	*blank = 1; return SD_OK;
}

static uint32_t bits(const uint32_t *r, unsigned at, unsigned n) { uint32_t v = 0; while (n--) v = v << 1 | (r[(at + n) >> 5] >> ((at + n) & 31) & 1); return v; }
static int hello(void)                                  /* wake the chip and ask what it is */
{
	uint32_t t, n = 0, i, v2 = 0; int e;
	TRY(cmd(0, 0)); wait_ms(1);
	for (i = 0; i < 3 && !v2; i++) {                     /* 0x1AA: 2.7 to 3.6 V, and the pattern has to come back */
		if ((e = cmd(0x88, 0x1AA)) == SD_OK) { if ((MS(RESP) & 0xFFF) != 0x1AA) return SD_E_KIND; v2 = 1; } else { if (e == SD_E_STUCK) return e; TRY(cmd(0, 0)); wait_ms(1); }
	}
	for (t = TICKS, i = 0; ; i++) {                      /* the first round only asks. Then up to 1100 ms, as in stock 0x1022da14 */
		if (!(e = cmd(0xB7, 0)) && !(e = cmd(0x1A9, !i ? 0 : v2 ? 0x40FF8000u : 0x00FF8000u))) {
			sd.ocr = MS(RESP); if (!(sd.ocr & 0xFF8000)) return SD_E_KIND;
			if (i && sd.ocr >> 31) break;
		} else if (e == SD_E_STUCK || (!sd.ocr && i >= 5)) break;
		if (late(t, &n, 1100)) { e = sd.ocr ? SD_E_BUSY : e; break; }
		wait_ms(2);
	}
	if (e == SD_E_SILENT && !sd.ocr) { cmd(0, 0); wait_ms(1); return cmd(0x181, 0) ? SD_E_NOCARD : SD_E_KIND; }     /* 0x181: only an MMC answers */
	if (e) return e;
	sd.big = (uint8_t)(sd.ocr >> 30 & 1);
	TRY(cmd(0x502, 0)); for (i = 0; i < 4; i++) sd.cid[i] = MS(RESP + 4 * i);
	TRY(cmd(0x303, 0)); sd.rca = MS(RESP) & 0xFFFF0000u;
	TRY(cmd(0x109, sd.rca)); for (i = 0; i < 4; i++) sd.csd[i] = MS(RESP + 4 * i);
	TRY(cmd(0x387, sd.rca)); if (!until(SDSTA, 0x11, 0, 1650)) return SD_E_BUSY;
	TRY(ready(550)); TRY(ask(0x90, 512));
	/* size: places from the SD specification, the same as in stock 0x1022dbb8 */
	if (bits(sd.csd, 126, 2) == 1) sd.blocks = (bits(sd.csd, 48, 22) + 1) << 10;
	else if (bits(sd.csd, 126, 2) == 0 && bits(sd.csd, 80, 4) >= 9 && bits(sd.csd, 80, 4) <= 11) sd.blocks = (bits(sd.csd, 62, 12) + 1) << (bits(sd.csd, 47, 3) + 2 + bits(sd.csd, 80, 4) - 9);
	else return SD_E_KIND;
	sd.locked = bits(sd.csd, 12, 2) != 0;
	return SD_OK;
}

int sd_open(uint32_t first, uint32_t count)
{
	uint32_t f, n, i; int e;
	sd.open = 0; sd.first = sd.count = sd.blocks = sd.ocr = sd.rca = sd.status = 0;
	R16(0xA0730010u) = 1u << 4;                          /* clock of the supply block, PD_PMU_F26M in DZ09 pctl.h */
	for (i = 31; i <= 36; i++) pin_mode(i, 1);
	R32(0xA0010324u) = 1u << 3; R32(0xA001010Cu) |= 1;
	VMC &= (uint16_t)~1u; wait_ms(10); VMC |= 1; wait_ms(20); sd.supply = VMC;     /* off and on, as stock does. Bit 15 set: the voltage is there */
	MS(CFG) = 1u << 24 | 1; reset();
	MS(TUNE) &= ~0xC0u; MS(IOCON) = 0x01280009u; MS(IOCON1) = 0x00022222u;
	MS(SDCFG) = (MS(SDCFG) & 0x00F4F000u) | 0x50u << 24 | 512;
	speed(103);                                          /* 229 kHz, the divider of stock. 400 are allowed */
	MS(CFG) |= 0x80; wait_ms(2); MS(CFG) &= ~0x80u;      /* at least 74 clocks before the first command */
	TRY(hello());
	speed(4);                                            /* 5.9 MHz, 25 are allowed */
	sd.open = 1;
	if (!count) return SD_OK;
	if (sd.locked) return SD_E_LOCKED;
	TRY(sd_free(&f, &n, 0));
	if (first < f || first - f >= n || count > n - (first - f)) return SD_E_DENIED;
	sd.first = first; sd.count = count; return SD_OK;
}
void sd_close(void) { sd.open = 0; sd.count = 0; VMC &= (uint16_t)~1u; R32(0xA0010314u) = 1u << 3; }
