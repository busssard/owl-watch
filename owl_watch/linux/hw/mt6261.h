/* What all files for the MT6261 share, and where it is from:
 *   usb_t, find_usb()   mediatek_flash (ilyakurdyukov, public domain), payload/entry.c
 *   TICKS               mt6261doom (mb555444, GPL 2 by its README), payload/src/lcdif_mt6261.c
 * Clocks and memory: see loader.c, the values are from the first boot code of this watch. */
#ifndef MT6261_H
#define MT6261_H
#include <stdint.h>
#define R8(a)  (*(volatile uint8_t *)(a))
#define R16(a) (*(volatile uint16_t *)(a))
#define R32(a) (*(volatile uint32_t *)(a))
#define TICKS  R32(0xA0180104u)            /* counts 32768 times per second */

/* the USB calls inside the factory loader of the chip */
typedef struct { int u0[4]; int (*recv8)(void); int (*send8)(int, int); int (*recv16)(void); int (*send16)(int, int);
	int (*recv32)(void); int (*send32)(int, int); int (*recv_buf)(void *, int, int); int (*send_buf)(void *, int, int); } usb_t;
static inline usb_t *find_usb(void)
{
	volatile uint32_t *p = (volatile uint32_t *)0xFFF00000u, *end = p + 0x10000 / 4 - 1;
	for (; p < end; p++) if (p[0] >> 16 == 0xFFF0 && p[1] - p[0] == 48 && (uint32_t)(uintptr_t)p - p[1] == 48) return (usb_t *)(uintptr_t)p[1];
	return 0;
}
static inline void wait_ms(uint32_t ms) { uint32_t t = TICKS, guard = 0; while (TICKS - t < ms * 33u) if (++guard > 30000000u) break; }
#endif
