/* Checked against three sources: DZ09 sfi.c, the payload of mediatek_flash (ilyakurdyukov, proven on MT6261 phones) and the old
 * software of this watch: 0x101d21ca (take over the bus), 0x101d2244 (start and wait), 0x101d220e (give it back).
 * ALTROM flash.c waits for the ready bit to go away instead of coming, against all three, so it was not followed.
 *
 * THIS CODE MUST RUN FROM INTERNAL MEMORY OR PSRAM. While the flash erases or writes it cannot deliver program code. */
#include "flash.h"

#define SFI(o)   R32(0xA0140000u + (o))
#define GP(i)    R32(0xA0140800u + 4 * (i))
#define ROOM     160u                                         /* bytes in the exchange memory of the block */
#define TICKMS   33u

static uint32_t id_;

static int wait_bit(uint32_t reg, uint32_t bit, uint32_t want)
{
	uint32_t t = TICKS, n = 0;
	while ((SFI(reg) & bit) != want) if (TICKS - t > 100u * TICKMS || ++n > 4000000u) return 0;
	return 1;
}

/* sends out[0..n) and then takes in m bytes. Plain SPI only */
static int xfer(const uint8_t *out, uint32_t n, const uint8_t *more, uint32_t k, uint8_t *in, uint32_t m)
{
	uint32_t i, w = 0; int ok = 1;
	if (n + k + m > ROOM) return 0;
	for (i = 0; i < n + k; i++) {
		w |= (uint32_t)(i < n ? out[i] : more[i - n]) << (i & 3) * 8;
		if ((i & 3) == 3 || i == n + k - 1) { GP(i >> 2) = w; w = 0; }
	}
	SFI(0x44) |= 1u << 9;                                     /* no reading of the memory window meanwhile */
	ok &= wait_bit(0x44, 1u << 13, 1u << 13) && wait_bit(0x08, 1u << 8, 1u << 8);
	if (ok) {
		SFI(0x10) = n + k; SFI(0x14) = m;
		SFI(0) = (SFI(0) & ~0x10u) | 8;
		SFI(0) |= 0xC;
		ok &= wait_bit(0, 2, 2) && wait_bit(0, 1, 0);
		SFI(0) &= ~0x14u; ok &= wait_bit(0, 2, 0);
		SFI(0) &= ~8u;    ok &= wait_bit(0, 8, 0);
	}
	SFI(0x44) &= ~(1u << 9);
	for (i = 0; ok && i < m; i++) in[i] = (uint8_t)(GP((n + k + i) >> 2) >> ((n + k + i) & 3) * 8);
	return ok;
}

int fl_status(void) { uint8_t c = 5, s; return xfer(&c, 1, 0, 0, &s, 1) ? s : -1; }
uint32_t fl_id(void) { return id_; }

static int ready(uint32_t ms)
{
	uint32_t t = TICKS; int s;
	while ((s = fl_status()) & 1) if (s < 0 || TICKS - t > ms * TICKMS) return 0;
	return 1;
}

int fl_open(void)
{
	/* the 4 MB chips the old software knows, from its own list at 0x1000a224 */
	static const uint32_t KNOWN[] = {0xC22536, 0xEF4016, 0xC22016, 0xEF7016, 0xC86016};
	uint8_t c = 0x9F, a[3], b[3]; uint32_t i, v;
	id_ = 0;
	if (SFI(4) & 1) return FL_QPI;                            /* four wire commands are on, this driver does not speak them */
	if (!xfer(&c, 1, 0, 0, a, 3) || !xfer(&c, 1, 0, 0, b, 3)) return FL_BUSY;
	v = (uint32_t)a[0] << 16 | (uint32_t)a[1] << 8 | a[2];
	if (v != ((uint32_t)b[0] << 16 | (uint32_t)b[1] << 8 | b[2])) return FL_ID;
	for (i = 0; i < sizeof KNOWN / sizeof *KNOWN; i++) if (KNOWN[i] == v) { id_ = v; return ready(2000) ? FL_OK : FL_BUSY; }
	return FL_ID;
}

int fl_read(uint32_t addr, uint8_t *d, uint32_t n)
{
	if (!id_) return FL_ID;
	if (addr > FLASH_SIZE || n > FLASH_SIZE - addr) return FL_RANGE;
	while (n) {
		uint8_t h[4]; uint32_t k = n > 128 ? 128 : n;
		h[0] = 3; h[1] = (uint8_t)(addr >> 16); h[2] = (uint8_t)(addr >> 8); h[3] = (uint8_t)addr;
		if (!xfer(h, 4, 0, 0, d, k)) return FL_BUSY;
		addr += k; d += k; n -= k;
	}
	return FL_OK;
}

uint32_t crc32(uint32_t crc, const uint8_t *d, uint32_t n)
{
	int i; crc = ~crc;
	while (n--) { crc ^= *d++; for (i = 0; i < 8; i++) crc = crc >> 1 ^ (0xEDB88320u & (0u - (crc & 1))); }
	return ~crc;
}

#ifdef FLASH_WRITE
static int unlock(void) { uint8_t c = 6; int s; if (!xfer(&c, 1, 0, 0, 0, 0)) return 0; s = fl_status(); return s >= 0 && (s & 3) == 2; }

int fl_sector(uint32_t addr, const uint8_t *d, uint32_t lo, uint32_t hi)
{
	uint8_t h[4], old[128]; uint32_t o, i; int s, erase = 0, same = 1;
	if (!id_) return FL_ID;
	if (addr & (FLASH_SECTOR - 1) || hi > FLASH_SIZE || addr < lo || addr >= hi || FLASH_SECTOR > hi - addr) return FL_RANGE;
	for (o = 0; o < FLASH_SECTOR; o += 128) {
		if ((s = fl_read(addr + o, old, 128)) != FL_OK) return s;
		for (i = 0; i < 128; i++) { if (old[i] != d[o + i]) same = 0; if (d[o + i] & ~old[i]) erase = 1; }
	}
	if (same) return FL_OK;
	if ((s = fl_status()) < 0) return FL_BUSY;
	if (s & 0x3C) return FL_LOCKED;                           /* protected blocks: say so instead of trying to switch it off */
	h[1] = (uint8_t)(addr >> 16);
	if (erase) {
		if (!unlock()) return FL_WREN;
		h[0] = 0x20; h[2] = (uint8_t)(addr >> 8); h[3] = 0;
		if (!xfer(h, 4, 0, 0, 0, 0) || !ready(3000)) return FL_BUSY;
		for (o = 0; o < FLASH_SECTOR; o += 128) {
			if ((s = fl_read(addr + o, old, 128)) != FL_OK) return s;
			for (i = 0; i < 128; i++) if (old[i] != 0xFF) return FL_ERASE;
		}
	}
	for (o = 0; o < FLASH_SECTOR; o += 128) {                 /* half a page each, so it never crosses a page */
		for (i = 0; i < 128 && d[o + i] == 0xFF; i++) ;
		if (i == 128) continue;
		if (!unlock()) return FL_WREN;
		h[0] = 2; h[2] = (uint8_t)((addr + o) >> 8); h[3] = (uint8_t)(addr + o);
		if (!xfer(h, 4, d + o, 128, 0, 0) || !ready(100)) return FL_BUSY;
	}
	for (o = 0; o < FLASH_SECTOR; o += 128) {
		if ((s = fl_read(addr + o, old, 128)) != FL_OK) return s;
		for (i = 0; i < 128; i++) if (old[i] != d[o + i]) return FL_VERIFY;
	}
	return FL_OK;
}

/* ---------- settings ----------
 * A place holds: mark, number (counts up), length, crc of the data, crc of the first 16 bytes, data.
 * The head is written last. If the power goes away before that, the old place still counts. */
#define MARK 0x4C574F53u
static uint32_t slot_at(int k) { return FLASH_FREE + (uint32_t)k * STORE_SLOT; }
static uint32_t get32(const uint8_t *p) { return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static void put32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24); }
static int slot_ok(int k, uint32_t *num, uint32_t *len)
{
	uint8_t b[128]; uint32_t crc = 0, o, want;
	if (fl_read(slot_at(k), b, 20) != FL_OK || get32(b) != MARK || get32(b + 16) != crc32(0, b, 16)) return 0;
	*num = get32(b + 4); *len = get32(b + 8); want = get32(b + 12);
	if (*len > STORE_ROOM) return 0;
	for (o = 0; o < *len; o += 128) { uint32_t n = *len - o > 128 ? 128 : *len - o; if (fl_read(slot_at(k) + 20 + o, b, n) != FL_OK) return 0; crc = crc32(crc, b, n); }
	return crc == want;
}
static int newest(uint32_t *num, uint32_t *len)
{
	uint32_t n[2], l[2]; int a = slot_ok(0, &n[0], &l[0]), b = slot_ok(1, &n[1], &l[1]), k = a && b ? (int32_t)(n[1] - n[0]) > 0 : a ? 0 : b ? 1 : -1;
	if (k >= 0) { *num = n[k]; *len = l[k]; }
	return k;
}
int store_load(uint8_t *d, uint32_t n)
{
	uint32_t num, len; int k = newest(&num, &len);
	return k >= 0 && len == n && fl_read(slot_at(k) + 20, d, n) == FL_OK;
}
int store_save(const uint8_t *d, uint32_t n)
{
	static uint8_t sec[FLASH_SECTOR]; uint8_t h[20], b[128]; uint32_t num = 0, len = 0, o, i, total = n + 20; int k, s;
	if (!id_) return FL_ID;
	if (n > STORE_ROOM) return FL_RANGE;
	k = newest(&num, &len);
	if (k >= 0 && len == n) {                                 /* nothing new: do not wear the flash */
		for (o = 0; o < n; o += 128) { uint32_t m = n - o > 128 ? 128 : n - o; if (fl_read(slot_at(k) + 20 + o, b, m) != FL_OK) break; for (i = 0; i < m && b[i] == d[o + i]; i++) ; if (i < m) break; }
		if (o >= n) return FL_OK;
	}
	k = k == 0;                                               /* the other place, the first one if there was none */
	if (k == 0 && num == 0 && len == 0) k = 0;
	put32(h, MARK); put32(h + 4, num + 1); put32(h + 8, n); put32(h + 12, crc32(0, d, n)); put32(h + 16, crc32(0, h, 16));
	/* first spoil the old head of this place, then all sectors from the last to the first: the head comes last */
	for (i = 0; i < FLASH_SECTOR; i++) sec[i] = 0xFF;
	if ((s = fl_sector(slot_at(k), sec, FLASH_FREE, FLASH_FILES)) != FL_OK) return s;
	for (o = (total - 1) & ~(FLASH_SECTOR - 1); ; o -= FLASH_SECTOR) {
		for (i = 0; i < FLASH_SECTOR; i++) { uint32_t p = o + i; sec[i] = p >= total ? 0xFF : p < 20 ? 0xFF : d[p - 20]; }
		if ((s = fl_sector(slot_at(k) + o, sec, FLASH_FREE, FLASH_FILES)) != FL_OK) return s;
		if (!o) break;
	}
	for (i = 0; i < 20; i++) sec[i] = h[i];                   /* only clears bits, so no second erase */
	return fl_sector(slot_at(k), sec, FLASH_FREE, FLASH_FILES);
}
#endif
