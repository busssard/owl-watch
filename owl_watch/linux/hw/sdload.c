/* Reads the storage chip for linux/bilder. Runs from memory only and cannot write: sd.c is compiled in here, and because nobody calls
 * sd_write() its writing part is thrown away. sdload_build.sh proves that in the finished file, or it does not deliver one.
 *
 * loader.c starts the memory and puts this file at 0x20000. It moves itself to 0x70008000 inside the chip (twenty times as fast), and its stack is
 * there too: the one of the factory loader has only 1280 bytes. Charging, overheat protection and watchdog stay as loader.c leaves them.
 *
 * A command is 20 bytes: "OWLS", command, a, b, crc32, numbers with the high byte first. Anything else is skipped, so lost bytes do no harm.
 *   'I'              what is running. b comes back, so the PC knows that this is the answer to its question
 *   'O'              start the storage chip (again) and tell its name and size
 *   'D' a            speed: 23.6 MHz / a
 *   'T' a b          reads b blocks from a without sending them: result, crc32, time. For comparing the ways to read
 *   'R' a b          sends b blocks from a, 128 at a time, each piece with its own list of damaged blocks and crc32
 *   'X'              storage chip off
 * b + 0x10000 means many blocks with one question (CMD18), else each block alone (CMD17), the way that worked on the real watch on 25 Dec 2026.
 *
 * With -DWRITER it becomes sdwrite.bin for linux/buecher, which can add files and nothing else: see sdwrite.h.
 *
 * When the cable is pulled the watch restarts into the old software, also in the middle of sending. The watchdog of the chip is not used for that:
 * re-mt6261 (docs/SCHEDULER.md) saw it freeze a phone instead of restarting it. */
#include "sd.c"

#ifdef WRITER
#define VERSION 0x104                                    /* so that nobody mixes up the two */
#else
#define VERSION 1
#endif
#define PIECE 128u                                       /* blocks. The list of damaged ones has four words */
static uint32_t *const buf = (uint32_t *)0x100000;       /* memory outside: 8 words of head, the blocks, crc32 */
static uint32_t table[256], out8[16]; static usb_t *usb; static int own, state = SD_E_CLOSED; static unsigned want = 4;

/* The USB functions of the factory loader of the MT6261, found in its code: 0xFFF01CB0 sends what is waiting, 0xFFF01F72 fetches a packet. send() below is
 * a copy of the first one that also looks at the cable. All this is only used if the code from 0xFFF01400 to 0xFFF020FF has the sum that was looked at */
#define SERVICE ((void (*)(void))0xFFF01795u)
#define FILL    ((void (*)(uint32_t, uint32_t, const void *))0xFFF015E3u)
#define START   ((void (*)(uint32_t))0xFFF0170Fu)
#define FETCH   ((void (*)(void))0xFFF01F73u)
#define SENT    R8(0x70004194u)
#define WAITING R32(0x700048F0u)
#define CODE_SUM 0x47D5FA86u

static uint32_t crc(uint32_t c, const uint32_t *p, uint32_t words)
{
	while (words--) { c ^= *p++; c = table[c & 255] ^ c >> 8; c = table[c & 255] ^ c >> 8; c = table[c & 255] ^ c >> 8; c = table[c & 255] ^ c >> 8; }
	return c;
}
/* one round of waiting. Cable = bit 5 of 0xA0700A00, restart = 0xA003001C, both as in main.c. 300000 rounds without cable are about a second */
static void wait_usb(uint32_t *gone) { SERVICE(); if (R16(0xA0700A00) & 1u << 5) *gone = 0; else if (++*gone > 300000) R16(0xA003001C) = 0x1209; }

static uint32_t next(void)
{
	uint32_t gone = 0;
	if ((R16(0xFFF01794u) & 0xFF00) == 0xB500) while (!WAITING) {        /* as in flashload.c */
		wait_usb(&gone);
		if (own && !WAITING) { R8(0xA090000Eu) = R8(R32(0x700041ACu)); if (R8(0xA0900014u) & 1) FETCH(); }        /* came while we were sending: the loader forgets such a packet */
	}
	return (uint32_t)usb->recv8() & 0xFF;
}
static void send(const uint32_t *p, uint32_t words)
{
	if (!own) { usb->send_buf((void *)(uintptr_t)p, (int)(words * 4), 0); return; }              /* another factory loader: let it do all */
	while (words) {
		uint32_t i, n = words > 16 ? 16 : words, gone = 0, ep = R8(R32(0x700041A8u));
		for (i = 0; i < n; i++) out8[i] = p[i];
		SENT = 0; FILL(ep, n * 4, out8); START(ep); while (!SENT) wait_usb(&gone);
		p += n; words -= n;
	}
}
static uint32_t swap(uint32_t v) { return v << 24 | (v & 0xFF00) << 8 | (v >> 8 & 0xFF00) | v >> 24; }
static void answer(uint32_t *w, uint32_t n)              /* w[0] is free for the mark, and there is room for one more */
{
	uint32_t i; w[0] = 0x4F574C52;                       /* "OWLR" */
	for (i = 0; i < n; i++) w[i] = swap(w[i]);
	w[n] = swap(~crc(~0u, w, n)); send(w, n + 1);
}

static int many(uint32_t lba, uint32_t n, uint32_t *d)   /* 0x1092 is the word of stock, 0x1022b288 */
{
	uint32_t t, k = 0, s, c; int e;
	flush(); e = ask(0x1092, place(lba));
	for (; n && !e; n--) {
		uint32_t *end = d + 128;
		for (t = TICKS, s = 0; d < end || !(s & 1); ) {
			if (d < end && (c = MS(STA) >> 4 & 15) != 0) { while (c-- && d < end) *d++ = MS(DAT); continue; }
			s |= MS(DATSTA);
			if (s & 0x3FC) { e = SD_E_DATACRC; break; }
			if (s & 2 || late(t, &k, 1650)) { e = SD_E_DATATIME; break; }
		}
	}
	flush(); until(SDSTA, 2, 0, 550); (void)MS(CMDSTA); (void)MS(DATSTA);        /* stop, as stock 0x103120f8 and 0x10326764: it waits only for bit 1 */
	MS(ARG) = 0; MS(CMD) = 0x438C; for (t = TICKS, k = 0; !(MS(CMDSTA) & 7) && !late(t, &k, 550); ) ;
	flush(); flush();
	if (ready(250) && ready(250) && !e) e = SD_E_BUSY;     /* the first question may still report the old error */
	if (e) recover();
	return e;
}
/* n blocks, the damaged ones as bits in bad[4] and filled with zeros. After eight damaged ones the rest is left out, the PC asks
 * again in smaller pieces. The answer is the last error, and 0x100 if the quick way did not work */
static int blocks(uint32_t lba, uint32_t n, int quick, uint32_t *d, uint32_t *bad)
{
	uint32_t i, k, lost = 0; int e, last = SD_OK, slow = 0;
	for (i = 0; i < 4; i++) bad[i] = 0;
	if (state == SD_OK && quick && lba < sd.blocks && n <= sd.blocks - lba) { if (many(lba, n, d) == SD_OK) return SD_OK; slow = 0x100; }
	for (i = 0; i < n; i++, d += 128) {
		e = lost > 8 ? last : sd_read(lba + i, d);
		if (e) { last = e; lost++; bad[i >> 5] |= 1u << (i & 31); for (k = 0; k < 128; k++) d[k] = 0; }
		if (sd.open && sd.div != want) speed(want);       /* sd_read() gets slower with every try */
	}
	return last | slow;
}

#ifdef WRITER
#include "sdwrite.h"
#endif

__attribute__((used, noreturn)) static void run(usb_t *u)
{
	static uint32_t f[5]; uint32_t i, k, w[20]; usb = u;
	for (i = 0; i < 256; i++) { uint32_t c = i; for (k = 0; k < 8; k++) c = c & 1 ? c >> 1 ^ 0xEDB88320u : c >> 1; table[i] = c; }
	own = ~crc(~0u, (const uint32_t *)0xFFF01400u, 0xD00 / 4) == CODE_SUM;
	for (;;) {
		uint32_t a, b, n, quick;
		do {                                             /* the last 20 bytes, until they are a command */
			uint8_t *p = (uint8_t *)f; uint32_t c = next();
			for (i = 0; i < 19; i++) p[i] = p[i + 1];
			p[19] = (uint8_t)c;
		} while (f[0] != 0x534C574Fu || ~crc(~0u, f, 4) != swap(f[4]));
		a = swap(f[2]); b = swap(f[3]); n = b & 0xFFFF; quick = b >> 16 & 1; f[0] = 0;
		switch (swap(f[1])) {
		case 'I': w[1] = b; w[2] = VERSION; w[3] = (uint32_t)own; w[4] = (uint32_t)state; w[5] = sd.blocks; answer(w, 6); break;
		case 'O':
			sd_close(); wait_ms(20); state = sd_open(0, 0); want = sd.div;
			w[1] = (uint32_t)state; w[2] = sd.blocks; w[3] = sd.supply; w[4] = sd.status; w[5] = sd.ocr; w[6] = sd.div;
			for (i = 0; i < 4; i++) { w[7 + i] = sd.cid[3 - i]; w[11 + i] = sd.csd[3 - i]; }
			answer(w, 15); break;
		case 'D': if (state == SD_OK && a && a < 256) speed(want = a); w[1] = want;
#ifdef WRITER
			old_way = b == 1;
#endif
			answer(w, 2); break;
		case 'T': {
			uint32_t bad[4], t; if (n > PIECE) n = PIECE;
			for (i = 0; i < n * 128; i++) buf[i] = 0x4F574C53;        /* or data from the last test would look right */
			t = TICKS;
			w[1] = state != SD_OK ? (uint32_t)state : (uint32_t)(quick ? many(a, n, buf) : blocks(a, n, 0, buf, bad)); w[3] = TICKS - t;
			w[2] = ~crc(~0u, buf, n * 128); answer(w, 4); break; }
		case 'R':
			while (n) {
				uint32_t t = TICKS, bad[4]; k = n > PIECE ? PIECE : n;
				buf[2] = swap((uint32_t)blocks(a, k, (int)quick, buf + 8, bad)); for (i = 0; i < 4; i++) buf[4 + i] = swap(bad[i]);
				buf[0] = swap(0x4F574C42u); buf[1] = swap(a); buf[3] = swap(TICKS - t);        /* "OWLB", place, last error, time */
				buf[8 + k * 128] = swap(~crc(~0u, buf, 8 + k * 128)); send(buf, 9 + k * 128);
				a += k; n -= k;
			}
			break;
#ifdef WRITER
		case 'G':
			vol.ready = 0; w[1] = a == 1 && (i = (uint32_t)load_data(buf, 8192)) != 0 ? i : (uint32_t)guard(a == 1 ? (const uint8_t *)buf : 0); w[2] = vol.at; w[3] = vol.spc; w[4] = vol.count; w[5] = vol.spf; w[6] = vol.fat; w[7] = vol.dir0; w[8] = vol.data;
			w[9] = vol.ready ? ~crc(~0u, (const uint32_t *)(const void *)tab0, vol.spf * 128) : 0; answer(w, 10); break;
		case 'W': case 'E': case 'V': {
			uint32_t t = TICKS, c = swap(f[1]), k = c == 'W' ? n : c == 'V' ? 2 : 1; int e;
			if (k > (c == 'W' ? WMOST : PIECE)) k = c == 'W' ? WMOST : PIECE;
			e = load_data(c == 'W' ? big : buf, k * 512); w[4] = TICKS - t; t = TICKS;
			if (!e) e = c == 'W' ? data(a, n, (int)quick) : c == 'E' ? table_block(a, n) : folder_block(a);
			w[1] = (uint32_t)e; w[2] = a; w[3] = n; w[5] = TICKS - t; answer(w, 6); break; }
#endif
		case 'X': sd_close(); state = SD_E_CLOSED; w[1] = 0; answer(w, 2); break;
		default: break;
		}
	}
}

/* starts in ARM mode at any address, moves everything to its place inside the chip and empties the variables */
__attribute__((section(".text._start"), naked, noreturn, used, externally_visible, target("arm"))) void _start(void)
{
	__asm__("sub r1, pc, #8\n\tldr r2, =__start\n\tldr r3, =__data_end\n1:\tcmp r2, r3\n\tldrlo r12, [r1], #4\n\tstrlo r12, [r2], #4\n\tblo 1b\n\t"
		"ldr r3, =__bss_end\n\tmov r12, #0\n2:\tcmp r2, r3\n\tstrlo r12, [r2], #4\n\tblo 2b\n\tmov sp, #0x70000000\n\tadd sp, sp, #0xA000\n\tldr r12, =run\n\tbx r12\n\t.ltorg");
}
