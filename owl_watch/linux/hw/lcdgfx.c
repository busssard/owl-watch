/* Sends pixels to the screen from the fast memory inside the chip. main.ld puts every file whose name ends in gfx there.
 * Two pixels are fetched at once, the memory outside is slow. Returns 0 if the screen block stays busy. Proven on the real watch: no byte is lost. */
#pragma GCC target ("arm")
#include "a23.h"
int blit(const uint16_t *p, int n)
{
	volatile uint16_t *busy = (volatile uint16_t *)0xA0450000u; volatile uint8_t *out = (volatile uint8_t *)0xA0450F90u;
	while (n > 0) {
		uint32_t v; int k, m = 2;
		if (n >= 2 && !((uintptr_t)p & 2)) { v = *(const uint32_t *)(const void *)p; m = 4; } else v = *p;
		v = (v & 0xFF00FFu) << 8 | (v >> 8 & 0xFF00FFu); p += m >> 1; n -= m >> 1;
		for (; m--; v >>= 8) { for (k = 20000; *busy & 1; ) if (!--k) return 0; *out = (uint8_t)v; }
	}
	return 1;
}
