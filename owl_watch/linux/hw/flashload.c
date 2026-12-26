/* A small program for the memory inside the chip (0x70008000, 4 KB, plus a 4 KB buffer behind it). It never uses PSRAM or flash
 * code, so it works with an empty or half written flash. Built twice: flash_ro.bin cannot erase or write, the code is not in it.
 *
 * Commands over USB, numbers with the high byte first:
 *   'I'                          -> result, id, status register, SFI control
 *   'C' address length           -> result, crc32
 *   'R' address length (<=4096)  -> result, data, crc32
 *   'U' id^0x5AFEC0DE, area      -> 1 or 0.  area 1: everything below the file system, area 2: also the file system
 *   'W' address data[4096] crc32 -> result     (only in flash_rw.bin, only after 'U')
 *
 * When the cable is pulled the watch restarts, or it would wait here for ever with the watchdog off. Only while it waits for a byte,
 * so never during a piece: a piece that has begun is finished first. */
#include "flash.h"
static uint8_t *const buf = (uint8_t *)0x70009000;

/* Next byte. The loop is the one of the factory loader itself (0xFFF01D1E: ask the USB block until the number at 0x700048F0 is not 0), as in main.c.
 * Cable = 0xA0700A00 bit 5, restart = 0xA003001C (both as in main.c). 300000 rounds without cable are about a second */
static uint32_t get(usb_t *u)
{
	uint32_t gone = 0;
	if ((R16(0xFFF01794u) & 0xFF00) == 0xB500)                /* another factory loader: only wait */
		while (!R32(0x700048F0u)) { ((void (*)(void))0xFFF01795u)(); if (R16(0xA0700A00) & 1u << 5) gone = 0; else if (++gone > 300000) R16(0xA003001C) = 0x1209; }
	return (uint32_t)u->recv8() & 0xFF;
}
static uint32_t get32(usb_t *u) { uint32_t v = 0; int i; for (i = 0; i < 4; i++) v = v << 8 | get(u); return v; }

__attribute__((section(".text._start"), noreturn, target("arm"))) void _start(void)
{
	usb_t *u = find_usb(); int open; uint32_t i;
#ifdef FLASH_WRITE
	uint32_t hi = 0;
#endif
	R32(0xA0030000) = 0x2200;                                 /* watchdog off, power the same as in loader.c, the reasons are there */
	R16(0xA0700A80) = (uint16_t)((R16(0xA0700A80) & ~(1u << 4)) | 1u << 3); R16(0xA0700A28) = (uint16_t)((R16(0xA0700A28) & ~(1u << 15)) | 1u << 14);
	R16(0xA0700A00) &= (uint16_t)~(3u << 3); R16(0xA0700A04) &= (uint16_t)~3u; R16(0xA0700A08) &= 1u << 8;
	open = fl_open();
	u->send32(0x4F574C46, 1);                                 /* "OWLF" */
	for (;;) {
		uint32_t c = get(u);
		if (c == 'I') { u->send32(open, 1); u->send32((int)fl_id(), 1); u->send32(fl_status(), 1); u->send32((int)R32(0xA0140004), 1); }
		else if (c == 'C' || c == 'R') {
			uint32_t a = get32(u), n = get32(u), crc = 0; int s = c == 'R' && n > FLASH_SECTOR ? FL_RANGE : FL_OK;
			if (c == 'R') {
				if (s == FL_OK) s = fl_read(a, buf, n);
				u->send32(s, 1);
				if (s == FL_OK) { for (i = 0; i < n; i++) u->send8(buf[i], 1); u->send32((int)crc32(0, buf, n), 1); }
			} else {
				while (n && s == FL_OK) { uint32_t k = n > FLASH_SECTOR ? FLASH_SECTOR : n; s = fl_read(a, buf, k); crc = crc32(crc, buf, k); a += k; n -= k; }
				u->send32(s, 1); u->send32((int)crc, 1);
			}
		}
#ifdef FLASH_WRITE
		else if (c == 'U') {
			uint32_t key = get32(u), area = get32(u);
			hi = open == FL_OK && key == (fl_id() ^ 0x5AFEC0DEu) ? area == 1 ? FLASH_FILES : area == 2 ? FLASH_SIZE : 0 : 0;
			u->send32(hi != 0, 1);
		} else if (c == 'W') {                                /* nothing is erased before all 4096 bytes are here and right */
			uint32_t a = get32(u), sum;
			for (i = 0; i < FLASH_SECTOR; i++) buf[i] = (uint8_t)get(u);
			sum = get32(u);
			u->send32(sum != crc32(0, buf, FLASH_SECTOR) ? 100 : hi ? fl_sector(a, buf, 0, hi) : FL_RANGE, 1);
		}
#endif
	}
}
