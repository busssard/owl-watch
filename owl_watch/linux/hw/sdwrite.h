/* The writing part of sdwrite.bin, for linux/buecher. Included by sdload.c when WRITER is set; sdload.bin itself stays without it and cannot write.
 *
 * It can only ADD files to the FAT16 of the storage chip. The rules are kept here in the watch, so that a mistake on the PC cannot break them:
 *   1  Nothing is written before 'G' was good: one partition, FAT16, both tables the same, closed properly. 'G' reads all this itself and keeps the tables
 *   2  'W' data goes only into clusters that are free in the kept tables
 *   3  'E' a block of a table: only numbers that were 0 may change, and only to "end" or to another cluster that was free
 *   4  'V' a block of a folder: only free places may change. In the root folder only to the folder OWL, else only in OWL and OWL/HOEREN. The new entry
 *          must begin at a cluster that was free before and is marked as used in both tables by now. So a file is seen only when all of it is there
 *   5  Before a table or a folder is changed, the block on the chip must still be as it was read. After each writing it is read back and compared
 *
 * Going on after an interruption ('G' 1): the PC names the clusters of its unfinished work, one bit each. They count as free again only if nothing else is
 * connected with them: each of their numbers is 0, "end" or another one of them, no cluster outside leads into them, and the two tables differ only there. That no
 * folder names them is checked by linux/buecher, which has read all folders.
 *
 * Every command has the 20 bytes of sdload.c, then its data and crc32 of the data. Answer: result, place, how much, time
 *   'G' a    (list)  look at the file system. a 1: the list follows, 8192 bytes. Answer: result, first block, blocks of a cluster, clusters, blocks of a table, first block of table, root, data, crc32 of the table
 *   'W' a b  data    b blocks from a. + 0x10000: many blocks with one command (CMD25), else each alone (CMD24)
 *   'E' a b  block   block a of table b (0 or 1)
 *   'V' a    two blocks: before, after
 * CMD25 has written on a real watch since 26 December 2026. CMD24 was not needed there. */
#define SLOW __attribute__((section(".slow"), noinline, long_call))       /* stays in the memory outside, the room inside the chip is small */
enum { W_OK, W_CRC = 32, W_NOT_READY, W_KIND, W_TABLES, W_OPEN, W_PLACE, W_USED, W_CHANGED, W_RULE, W_VERIFY, W_ORDER, W_SHORT };
static uint32_t *const back = (uint32_t *)0x140000;       /* what was read back */
/* 'W' takes up to 512 KB at once. On the real watch every writing command had a fixed cost of 1.66 s, so fewer and larger ones were four times as fast. We blamed the chip, but it was
 * our own waiting time in put_many() */
#define WMOST 1024u
static uint32_t *const big = (uint32_t *)0x300000;
static uint8_t *const tab0 = (uint8_t *)0x200000, *const tab1 = (uint8_t *)0x240000, *const one = (uint8_t *)0x280000;       /* both tables as they were at 'G', and one block */
static uint32_t *const allow = (uint32_t *)0x281000;      /* the blocks of folders that may change */
#define ALLOWED 260
static struct { uint32_t ready, at, spc, count, spf, fat, dir0, data, nallow; int has_owl; } vol;

static uint32_t half(const uint8_t *t, uint32_t c) { return t[2 * c] | (uint32_t)t[2 * c + 1] << 8; }
static int was_free(uint32_t c) { return c >= 2 && c < vol.count + 2 && !half(tab0, c) && !half(tab1, c); }

/* n bytes from the PC. Straight out of the USB block of the chip: a packet stays there until it is fetched and the PC has to wait. The first writing on a real watch (26 December 2026)
 * had 28 KB a second and lost a packet now and then: whenever nothing had come for 64 looks the service of the factory loader was asked, and that one takes the next packet itself and hands it out
 * byte by byte. So now it is only asked after 50 ms of silence. "old_way" is that first way, for a watch on which the new one does not work: command 'D' with b = 1 */
static int old_way;
static int take(uint8_t *d, uint32_t n)
{
	uint32_t gone = 0, idle = 0, t = TICKS;
	while (n) {
		if (WAITING || !own) { if (!own && (R16(0xFFF01794u) & 0xFF00) == 0xB500 && !WAITING) { wait_usb(&gone); if (TICKS - t > 65536) return 0; continue; } *d++ = (uint8_t)usb->recv8(); n--; t = TICKS; continue; }
		R8(0xA090000Eu) = R8(R32(0x700041ACu));
		if (R8(0xA0900014u) & 1) {
			uint32_t c = R8(0xA0900016u), i, from = 0xA0900020u + 4u * R8(R32(0x700041ACu));
			if (c > n) { FETCH(); continue; }              /* more than we want: the factory loader keeps it */
			for (i = 0; i < c; i++) d[i] = R8(from);
			d += c; n -= c; R8(0xA0900014u) = 0; idle = 0; t = TICKS;
		} else if (++idle > 64 && (old_way || TICKS - t > 1638)) { idle = 0; wait_usb(&gone); if (TICKS - t > 65536) return 0; }      /* two seconds without a byte */
	}
	return 1;
}
static int load_data(uint32_t *to, uint32_t bytes)       /* data and its crc32 */
{
	uint8_t *p = (uint8_t *)to;
	if (!take(p, bytes + 4)) return W_SHORT;
	return ~crc(~0u, to, bytes / 4) == swap(to[bytes / 4]) ? W_OK : W_CRC;
}
static int put_many(uint32_t lba, uint32_t n, const uint32_t *d)      /* 0x3099: CMD25, built like 0x1092 and 0x2898. The word of stock is 0x3399 */
{
	uint32_t t, k = 0, s = 0, i; int e;
	if ((e = ready(550)) != 0) return e;
	flush(); if ((e = ask(0x3099, place(lba))) != 0) return e;
	for (; n && !e; n--) for (t = TICKS, s = 0, i = 0; i < 128 || !(s & 1); ) {
		if (i < 128 && !(MS(STA) & 1)) { MS(DAT) = *d++; i++; continue; }
		s |= MS(DATSTA);
		if (s & 0x3FC) { e = SD_E_DATACRC; break; }
		if (s & 2 || late(t, &k, 1650)) { e = SD_E_DATATIME; break; }
	}
	until(SDSTA, 0x11, 0, 20); (void)MS(CMDSTA); MS(ARG) = 0; MS(CMD) = 0x438C;       /* every block was confirmed above. These bits only end after the stop: until 26 December 2026 we waited 1650 ms for them here, each time in vain. Stop, then the chip is busy until everything lies in it */
	for (t = TICKS, k = 0; !(MS(CMDSTA) & 7) && !late(t, &k, 550); ) ;
	if (!until(SDSTA, 0x11, 0, 1650) && !e) e = SD_E_BUSY;
	flush(); if (ready(550) && ready(550) && !e) e = SD_E_BUSY;
	if (e) recover();
	return e;
}
static int put_and_look(uint32_t lba, uint32_t n, int quick, const uint32_t *d)
{
	uint32_t i, k, bad[4]; int e = SD_OK;
	if (quick) e = put_many(lba, n, d); else for (i = 0; i < n && !e; i++) if ((e = put(lba + i, (const uint8_t *)(d + i * 128))) != 0) recover();
	if (sd.div != want) speed(want);
	if (e) return e;
	for (; n; n -= k, lba += k, d += k * 128) {
		k = n > PIECE ? PIECE : n; if ((e = blocks(lba, k, quick, back, bad) & 0xFF) != 0) return e;
		for (i = 0; i < k * 128; i++) if (back[i] != d[i]) return W_VERIFY;
	}
	return W_OK;
}

SLOW static int fetch(uint32_t lba, uint32_t n, uint8_t *d) { uint32_t bad[4], k; int e; for (; n; n -= k, lba += k, d += k * 512) { k = n > PIECE ? PIECE : n; if ((e = blocks(lba, k, 0, (uint32_t *)(void *)d, bad)) != 0) return e & 0xFF; } return SD_OK; }
SLOW static uint32_t find(uint32_t lba, uint32_t n, const char *name, int *found)       /* a folder with this name among n blocks. Gives its first cluster */
{
	uint8_t *const b = one; uint32_t i, k;
	for (*found = 0; n; n--, lba++) {
		if (sd_read(lba, b)) { *found = -1; return 0; }
		for (i = 0; i < 512; i += 32) {
			if (!b[i]) return 0;
			for (k = 0; k < 11 && b[i + k] == (uint8_t)name[k]; k++) ;
			if (k == 11 && !(b[i + 11] & 8)) { *found = b[i + 11] & 0x10 ? 1 : -1; return le(b + i + 26, 2); }       /* a file with the name of our folder: refuse */
		}
	}
	return 0;
}
SLOW static int folder(uint32_t c, uint32_t *lba, uint32_t *n)      /* its blocks may get new entries. Only the first cluster, 256 files */
{
	uint32_t i;
	if (c < 2 || c >= vol.count + 2 || half(tab0, c) < 2) return 0;
	*lba = vol.data + (c - 2) * vol.spc; *n = vol.spc; for (i = 0; i < vol.spc && vol.nallow < ALLOWED; i++) allow[vol.nallow++] = *lba + i;
	return 1;
}
SLOW static int guard(const uint8_t *ours)
{
	uint8_t *const b = one; uint32_t i, n = 0, total, used = 0, q = 0, k = 0, c; int e, f;
	vol.ready = vol.nallow = 0; vol.has_owl = 0;
	if (state != SD_OK) return W_NOT_READY;
	if (sd.locked) return SD_E_LOCKED;
	if ((e = sd_read(0, b)) != 0) return e;
	if (b[510] != 0x55 || b[511] != 0xAA) return W_KIND;
	for (i = 446; i < 510; i += 16) if (b[i + 4]) { if (used++ || (b[i + 4] != 4 && b[i + 4] != 6 && b[i + 4] != 14)) return W_KIND; vol.at = le(b + i + 8, 4); n = le(b + i + 12, 4); }
	if (!used || !vol.at || vol.at >= sd.blocks || n > sd.blocks - vol.at) return W_KIND;
	if ((e = sd_read(vol.at, b)) != 0) return e;
	total = le(b + 19, 2) ? le(b + 19, 2) : le(b + 32, 4); vol.spc = b[13]; vol.spf = le(b + 22, 2); i = le(b + 17, 2);
	if (b[510] != 0x55 || b[511] != 0xAA || le(b + 11, 2) != 512 || b[16] != 2 || !vol.spc || vol.spc & (vol.spc - 1) || !le(b + 14, 2) || !vol.spf || vol.spf > 256 || !i || i & 15 || total > n) return W_KIND;
	vol.fat = vol.at + le(b + 14, 2); vol.dir0 = vol.fat + 2 * vol.spf; vol.data = vol.dir0 + i / 16; if (vol.data >= vol.at + total) return W_KIND;
	vol.count = (vol.at + total - vol.data) / vol.spc; if (vol.count < 4085 || vol.count > 65524 || vol.count + 2 > vol.spf * 256) return W_KIND;
	if ((e = fetch(vol.fat, vol.spf, tab0)) != 0 || (e = fetch(vol.fat + vol.spf, vol.spf, tab1)) != 0) return e;
#define OURS(x) (ours && (x) >= 2 && (x) < vol.count + 2 && ours[(x) >> 3] >> ((x) & 7) & 1)
	for (i = 0; i < vol.count + 2; i++) {
		uint32_t x = half(tab0, i), y = half(tab1, i);
		if (OURS(i)) { if ((x && x != 0xFFFF && !OURS(x)) || (y && y != 0xFFFF && !OURS(y)) || (x && y && x != y)) return W_USED; }
		else if (OURS(x) || OURS(y)) return W_USED;
	}
	if (ours) for (i = 2; i < vol.count + 2; i++) if (OURS(i)) tab0[2 * i] = tab0[2 * i + 1] = tab1[2 * i] = tab1[2 * i + 1] = 0;
	for (i = 0; i < vol.spf * 512; i++) if (tab0[i] != tab1[i]) return W_TABLES;
	if (half(tab0, 0) != (0xFF00u | b[21]) || half(tab0, 1) < 0xFFF8) return W_OPEN;
	for (i = vol.dir0; i < vol.data && vol.nallow < 64; i++) allow[vol.nallow++] = i;
	c = find(vol.dir0, vol.data - vol.dir0, "OWL        ", &f); if (f < 0) return W_KIND;
	if (f && !OURS(c)) {                                  /* one of ours: the last step was done already, folder_block() will see that */
		vol.has_owl = 1; if (!folder(c, &q, &k)) return W_KIND;
		c = find(q, k, "HOEREN     ", &f); if (f < 0 || (f && !OURS(c) && !folder(c, &q, &k))) return W_KIND;
	}
	vol.ready = 1; return W_OK;
}
SLOW static int data(uint32_t lba, uint32_t n, int quick)
{
	uint32_t i;
	if (!vol.ready) return W_NOT_READY;
	if (!n || n > WMOST || lba < vol.data || lba - vol.data >= vol.count * vol.spc || n > vol.count * vol.spc - (lba - vol.data)) return W_PLACE;
	for (i = 0; i < n; i++) if (!was_free((lba + i - vol.data) / vol.spc + 2)) return W_USED;
	return put_and_look(lba, n, quick, big);
}
SLOW static int table_block(uint32_t k, uint32_t copy)
{
	const uint8_t *now = (const uint8_t *)buf, *was; uint32_t i, a, v; int same = 1, done = 1;
	if (!vol.ready) return W_NOT_READY;
	if (k >= vol.spf || copy > 1) return W_PLACE;
	was = (copy ? tab1 : tab0) + k * 512;
	for (i = 0; i < 256; i++) {
		a = half(was, i); v = half(now, i); if (a == v) continue;
		if (a || k * 256 + i < 2 || k * 256 + i >= vol.count + 2) return W_USED;
		if (v != 0xFFFF && !was_free(v)) return W_RULE;
	}
	if ((i = (uint32_t)sd_read(vol.fat + copy * vol.spf + k, back)) != 0) return (int)i;
	for (i = 0; i < 128; i++) { if (back[i] != ((const uint32_t *)(const void *)was)[i]) same = 0; if (back[i] != buf[i]) done = 0; }
	if (!same && !done) return W_CHANGED;                 /* done: written already, by a try that was interrupted */
	return done ? W_OK : put_and_look(vol.fat + copy * vol.spf + k, 1, 0, buf);
}
SLOW static int marked(uint32_t c) { uint8_t *const b = one; uint32_t i; for (i = 0; i < 2; i++) if (sd_read(vol.fat + i * vol.spf + c / 256, b) || !half(b, c % 256)) return 0; return 1; }
SLOW static int folder_block(uint32_t lba)
{
	static const char OWL[] = "OWL        "; const uint8_t *was = (const uint8_t *)buf, *now = was + 512; uint32_t i, k, c; int same = 1, done = 1, root = lba < vol.data;
	if (!vol.ready) return W_NOT_READY;
	for (i = 0; i < vol.nallow && allow[i] != lba; i++) ;
	if (i == vol.nallow) return W_PLACE;
	if ((i = (uint32_t)sd_read(lba, back)) != 0) return (int)i;
	for (i = 0; i < 128; i++) { if (back[i] != buf[i]) same = 0; if (back[i] != buf[128 + i]) done = 0; }
	if (done) return W_OK;                                /* by a try that was interrupted */
	if (!same) return W_CHANGED;
	for (i = 0; i < 512; i += 32) {
		const uint8_t *a = was + i, *e = now + i;
		for (k = 0; k < 32 && a[k] == e[k]; k++) ;
		if (k == 32) continue;
		if (a[0] && a[0] != 0xE5) return W_USED;
		for (k = 0; k < 11; k++) if (!((e[k] >= 'A' && e[k] <= 'Z') || (e[k] >= '0' && e[k] <= '9') || (e[k] == ' ' && k))) return W_RULE;
		c = le(e + 26, 2);
		if ((e[11] != 0x10 && e[11] != 0x20) || e[20] || e[21] || !was_free(c)) return W_RULE;
		if (root) { if (vol.has_owl || e[11] != 0x10) return W_RULE; for (k = 0; k < 11; k++) if (e[k] != (uint8_t)OWL[k]) return W_RULE; }
		if (!marked(c)) return W_ORDER;
	}
	return put_and_look(lba, 1, 0, buf + 128);
}
