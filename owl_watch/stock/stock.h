/* Owl Watch inside the original software of the A23: places in flash and memory, and what the small start function checks.
 * The functions of the original are in sym_ui.h, sym_system.h and sym_phone.h, the evidence in notes/. */
#ifndef STOCK_H
#define STOCK_H
#include <stdint.h>
#include "sym_ui.h"
#include "sym_system.h"

/* ---- flash. port.ld, build.sh and image.json know the same numbers ---- */
#define AT_GATE     0x10186A00u     /* the small start functions, up to AT_CODE. They lie in other 4 KB pieces than the program */
#define AT_CODE     0x10187000u     /* the program, runs right there */
#define AT_CODE_END 0x101B37F8u     /* end of the room that the other languages have left. At 0x101B37FB begins a font of the original */
#define AT_MORE     0x100FACE0u     /* second room of the program: here were the sounds of the games of the original */
#define AT_MORE_END 0x1010C97Cu
#define AT_CONTENT  0x903C9000u     /* inhalt.bin, can be replaced alone. Read without cache, only copied from there */
#define CONTENT_MAX 0x4000u
#define AT_DATA     0x903CD000u     /* fonts, copied into memory */
#define DATA_MAX    0x8000u

/* ---- memory taken by the step "memory" of patch.py, 508 KB. With this size the changed code of the original fits into its old place. Most other
 * sizes (448 KB too) need one more byte, then the step moves a piece of packed code, and that was never tried on the real chip ---- */
#define OWL_RAM     0xF01A2B40u
#define OWL_RAM_END 0xF0221B40u
#define NO_CACHE(p) ((void *)((uintptr_t)(p) & 0x0FFFFFFFu))   /* the same memory, but every write is really there before a crash */

/* First words of the program. build.sh fills in sizes and sums, the start function checks them */
typedef struct {
	uint32_t magic, size, sum;      /* size of the whole program, sum of everything behind these three words */
	uint32_t data_size, data_sum;   /* the same for AT_DATA */
	void (*start)(void);
	uint32_t more_size, more_sum;   /* the same for AT_MORE */
} Head;
#define HEAD       ((const Head *)AT_CODE)
#define HEAD_MAGIC 0x314C574Fu      /* OWL1 */

/* First words of our memory. LIMIT: the start of the original uses this memory for unpacking and then fills all of it with zeros (seen in the
 * emulator, random numbers put there before the start were gone). So the counter only counts starts since the watch was switched on or
 * restarted, a crash that restarts the watch is forgotten. That locks nobody out, because nothing of ours ever starts by itself */
typedef struct { uint32_t magic, program, fails, check; } Guard;
#define GUARD       ((volatile Guard *)(OWL_RAM & 0x0FFFFFFFu))
#define GUARD_MAGIC 0x4F574C47u
#define GUARD_TRIES 3               /* after so many starts in a row that neither lasted a minute nor ended cleanly it is not started any more */
static inline __attribute__((always_inline)) void guard_set(uint32_t program, uint32_t fails)
{
	GUARD->check = 0; GUARD->magic = GUARD_MAGIC; GUARD->program = program; GUARD->fails = fails; GUARD->check = GUARD_MAGIC ^ program ^ ~fails;
}
static inline __attribute__((always_inline)) uint32_t guard_fails(uint32_t program)    /* 0 after switching on, after a restart or with another program */
{
	uint32_t n = GUARD->fails;
	return GUARD->magic == GUARD_MAGIC && GUARD->program == program && GUARD->check == (GUARD_MAGIC ^ program ^ ~n) ? n : 0;
}

/* What the small functions at AT_GATE remember between two looks, 64 bytes behind the start of our memory. Zeros after every start of the watch */
typedef struct { uint32_t on, seconds, need, first, busy; void *timer; uint32_t self; } Auto;       /* busy: since when one of our functions runs, 0 none. self: it is opening by itself, nobody has asked for it */
#define AUTO        ((volatile Auto *)((OWL_RAM & 0x0FFFFFFFu) + 0x40))
#define NEED_START  5               /* seconds that the original home must be seen before Owl Watch opens: after switching on, in this time the button stops it */
#define NEED_BACK   3               /* when somebody comes back to the home screen */
#define NEED_AWAY   60              /* after "Altes Menue", if nobody goes on to the menus */
#define UI_OWL_WATCH 0xEE11         /* number of the timer that looks once a second */
#define NEED_ALIVE  870             /* ticks, 4 seconds: a function of ours that takes longer hangs. Normal is below 0.02 seconds */

/* 1 if the chip was restarted by its watchdog or by the software, 0 after switching on with the button. The original writes it at each start: 0x1000C930
 * reads bits 14 and 15 of the watchdog register 0xA003000C, 0x1004DEB4 is the only reader. All ways of the original to restart after a fault use the
 * watchdog. [B], and run in emu/home.py with the register set by hand */
#define ST_RESTARTED (*(volatile uint8_t *)0xF00C7600u)

/* ---- found while writing port.c ---- */

/* The lamp of the watch. Call it from the MMI task, as the torch page of the original does: pin 8 at once, the light part 5 by a message to the phone task. [A]
 * for the registers, whether the LED shines must be seen on the watch. The original calls it with 0 at every start, on the way to its home screen (0x102E7600) */
#define st_torch        UI_FN(void (*)(int on), 0x10376715u)
/* the same off without a message, for owl_alive(): pin 8 low, light part 5 off */
#define ST_TORCH_OFF_NOW() do { *(volatile uint32_t *)0xA0020308u = 0x100; *(volatile uint32_t *)0xA0700C80u &= ~1u; } while (0)

/* Timer of the kernel itself. Its function is called above all tasks (HISR), so also while a task hangs. Only look at memory and write registers there.
 * [A] emu/home.py. create: once, the memory is never given back. set: function, its argument, first time and repetition in ticks. 14 callers */
#define st_timer_create UI_FN(void *(*)(const char *name), 0x10047DD1u)
#define st_timer_set    UI_FN(void (*)(void *timer, void (*fn)(void *arg), void *arg, uint32_t first, uint32_t every), 0x1008D4E1u)

/* THE WATCHDOG DOES NOT END A TASK THAT HANGS. The original answers it at the end of every interrupt (0x7000826E goes to 0x10090828), so it only sees when
 * the interrupts stop. An endless loop in the MMI task froze the emulated watch for ever. So owl_alive() restarts the chip, with the same
 * register that linux/hw/main.c has used on the real watch */
#define ST_RESTART_NOW() (*(volatile uint16_t *)0xA003001Cu = 0x1209)


/* Sends a part of the glass, corners included. ui_blt() in sym_ui.h takes four numbers but does not use them (0x1008C008 to 0x1008C014: it always
 * sends 0, 0, 239, 283). This is the function below it: up to four layers, then the part. Locks for itself. [A] emu/play.py, seven callers */
#define st_send     UI_FN(int (*)(void *l0, void *l1, void *l2, void *l3, int x1, int y1, int x2, int y2), 0x100906BDu)

/* The light of the glass. Two channels of the power chip let current through it, at 0xA0700C10 and 0xA0700C20: bit 0 on, bits 4 to 6 how much, 4 mA more for each
 * step (table 0x100E83E0). The original leaves both at 24 mA from its start on. 0xA0700C00 is 0: the channels follow the pulses of PWM 3 (0xA0740018 = 3: 13 MHz / 8,
 * 0xA074001C length - 1, 0xA0740020 how long high). Its five levels are lines of a table in memory, times a second and percent, read again each time a level is set
 * (0x1022AE58, 0x1030C1E8). [A] run on the PC, the light itself was not seen */
typedef struct { uint32_t hz; uint8_t percent, pad[3]; } StLevel;
#define ST_LIGHT_LEVELS   (*(StLevel *volatile *)0xF008D6A0u)        /* 5 lines, line 0 is level 1: 20000, 20 */
#define st_light_field    UI_FN(void (*)(int channel, int field, int value), 0x100130FDu)         /* channel 1, 2. Changes only the bits of this field, interrupts off */
#define ST_LIGHT_CURRENT  0x12
#define ST_LIGHT_4MA      0
#define ST_LIGHT_24MA     5

/* How often and how finely the original says where the finger is. A program of the original (0x103D2E38) changes them in the same way for itself and puts them back at its end
 * (0x103D9EFC). [A] run on the PC with a made up finger */
#define st_pen_period     UI_FN(void (*)(int stroke, int other), 0x103660C9)                     /* hundredths of a second. The original: 3, 5. We get the second one */
#define st_pen_steps      UI_FN(void (*)(int move, int stroke, int first, int hold), 0x10375B61) /* in points, "more than". The original: 5, 1, 40, 34 */
#define ST_PEN_PERIOD1    (*(volatile uint16_t *)0xF01482DCu)
#define ST_PEN_PERIOD2    (*(volatile uint16_t *)0xF01482E0u)
#define ST_PEN_MOVE       (*(volatile uint16_t *)0xF0148326u)
#define ST_PEN_FIRST      (*(volatile uint16_t *)0xF0148328u)
#define ST_PEN_LONG       (*(volatile uint16_t *)0xF014832Au)
#define ST_PEN_STROKE     (*(volatile uint16_t *)0xF014832Cu)

#endif
