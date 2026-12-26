/* Owl Watch inside the original software of the A23, second stage: Owl Watch opens by itself over the home screen of the original.
 * Telephone, charging, clock and all menus remain those of the original. Nothing is written to flash. The only files we write are in e:\OWL: the places in the
 * audiobooks (books.h), settings and drawings (speicher.h) and voice memos (memo.h).
 *
 *   switching on              the original starts, its home screen is seen for 5 seconds, then Owl Watch opens. Button held in this time: it stays away
 *                             until the next switching on, or until it was opened from the list of games and has lived for a minute
 *   restart after a fault     Owl Watch comes back by itself, after the fifth fault in a row the original stays (speicher.h). Every entry of the list of games still opens it
 *   button, short             on the clock the light goes off, elsewhere as in the simulator: one page up. Parents can choose the light for all pages
 *   a sip of water            comes by itself also while the glass is dark, and switches the light on once
 *   button, held 2 seconds    the page for parents
 *   button, held 4 seconds    our own page: go on, the old menus, switch off. With a SIM only from a page behind the PIN, because then 5 seconds are SOS (telefon.h)
 *                             Not in the focus (core/fokus.h), there it stays at the page for the PIN. Switching off after 8 seconds works always
 *   button, held 8 seconds    switches the watch off, but not while SOS is there
 *   old menus                 Owl Watch comes back 3 seconds after somebody has returned to the home screen of the original
 *   call, alarm, low battery  the original covers us (leave) and gives the glass back later (entry)
 *   the glass goes dark       waking within 5 minutes shows the same page again, later the clock (os_back_time)
 *   watch faces             after the built in ones the pictures of the original on the storage chip, read when they are needed (pictures)
 *   page Licht                two switches: the lamp of the watch, and the glass in white at full light. Both go off 5 minutes after the last touch,
 *                             and whenever the page is left or covered
 *
 * Everything runs in the MMI task of the original, called from its touch, key and timer functions. Nothing here waits or loops for long.
 * Left out in this stage: the cameras. */
#include "stock.h"
#include "../core/owl.h"
#include "../core/version.h"
#include <stddef.h>

#define TICK        40              /* ms, about 24 pictures per second */
#define TICK_DARK   5000            /* while the glass is off. It wakes the chip, so not more often than needed */
#define TICK_HEAR   2000            /* while a book plays. Then the chip is awake all the time */
#define LIGHT_LONG  60              /* seconds of light after the last touch where a child looks for long (os_long_light). Elsewhere the time of the original, 20 */
#define BACK_TIME   300000          /* ms in the dark, so long waking leads back to the page that was open. The owner's choice */
#define LIGHT_MAX   300             /* and while the page Licht shines (os_shines) */
/* Two timers call tick(). The fast one makes the pictures, the original stops its kind while the glass is off and lets it go on at once when the light
 * comes. The slow one goes on in the dark, for alarms and the clock. Each tick() starts both again, so the slow one only counts when the fast one is quiet */
#define FAST        0xEE12
#define SLOW        UI_OWL_TIMER
#define COUNTER     (*(volatile uint32_t *)0xA0180104u)     /* of the chip, 32768 per second. Only read, to see how long our functions take */

/* ---------- the small start function. Lies alone at AT_GATE and must not need anything of the program ---------- */
#define GATE __attribute__((section(".gate"), noinline, used))
static const char NAME[8] __attribute__((section(".gate.name"))) = "OWL";
GATE static uint32_t gate_sum(const uint32_t *p, uint32_t bytes) { uint32_t s = 0; for (bytes /= 4; bytes; bytes--) s = (s << 5 | s >> 27) + *p++; return s; }
GATE static const Head *ready(void)             /* is the program whole, and did the last starts go well? */
{
	const Head *h = HEAD;
	return h->magic == HEAD_MAGIC && h->size > sizeof *h && h->size <= AT_CODE_END - AT_CODE && !(h->size & 3)
	    && gate_sum((const uint32_t *)AT_CODE + 3, h->size - 12) == h->sum
	    && h->more_size <= AT_MORE_END - AT_MORE && gate_sum((const uint32_t *)AT_MORE, h->more_size) == h->more_sum
	    && h->data_size <= DATA_MAX && gate_sum((const uint32_t *)AT_DATA, h->data_size) == h->data_sum && guard_fails(h->sum) < GUARD_TRIES ? h : 0;
}
/* Every 2 seconds, above all tasks: does one of our functions hang? Then the chip starts again, and Owl Watch comes back by itself, but not for ever: speicher.h.
 * With a sign: ui_ticks() does not go in step with the interrupt that calls this, and busy is "ticks | 1", so it can lie one tick ahead. Until 26 December 2026 that
 * restarted a healthy watch, see emu/guard.py */
GATE void owl_alive(void *arg) { uint32_t t = AUTO->busy; (void)arg; if (t && (int32_t)(ui_ticks() - t) > NEED_ALIVE) { ST_TORCH_OFF_NOW(); ST_RESTART_NOW(); } }

GATE static int open_it(void)
{
	const Head *h = ready(); volatile Auto *a = AUTO;
	if (h) {
		if (!a->timer) { a->timer = st_timer_create(NAME); st_timer_set(a->timer, owl_alive, 0, NEED_ALIVE / 2, NEED_ALIVE / 2); }      /* once, then it stays */
		guard_set(h->sum, guard_fails(h->sum) + 1); a->busy = ui_ticks() | 1; h->start(); a->busy = 0;
	}
	return h != 0;
}
GATE void owl_gate(void) { AUTO->self = 0; open_it(); }          /* all entries of the list of games. Damaged, or three starts have failed: nothing happens, the list stays */

/* Once a second: has the original home screen been on top for long enough? Touches nothing of the original */
GATE void owl_watch(void *arg)
{
	volatile Auto *a = AUTO; (void)arg;
	{ int open = ui_group_present(UI_OWL_GROUP); ui_timer(UI_OWL_WATCH, open ? 5000 : 1000, owl_watch); if (open) { a->seconds = 0; a->need = NEED_BACK; a->first = 0; return; } }
	if (!ui_home_active()) { a->seconds = 0; if (!a->first) a->need = NEED_BACK; return; }
	if (a->first && ui_button_pressed()) a->on = 0;
	if (!a->on || ++a->seconds < a->need) return;
	a->seconds = a->first = 0; a->need = NEED_BACK; a->self = 1;
	if (!open_it()) a->on = 0;
}
/* Called instead of the function that fills the home object of the original, which is called first and unchanged */
GATE void owl_home(UiHome *home)
{
	volatile Auto *a = AUTO;
	ui_home_init(home);
	a->on = !ui_button_pressed(); a->seconds = 0; a->need = NEED_START; a->first = 1;
	ui_timer(UI_OWL_WATCH, 1000, owl_watch);
}

#if __has_include("gruss.h")      /* private, the build works without it */
#include "gruss.h"
#endif

void owl_start(void);
__attribute__((section(".head"), used)) const Head owl_head = {HEAD_MAGIC, 0, 0, 0, 0, owl_start, 0, 0};

/* ---------- memory that begin() does not clear. Every start of the original clears it, see stock.h: settings and drawings are lost then ---------- */
#define SHELF 0x7000                            /* room for the settings of the core */
static struct {
	Guard guard; uint32_t pad[12]; Auto watch; uint32_t pad2[10];      /* must be first. 64 bytes each, so that no line of the cache holds it together with something else */
	uint32_t boot, ticks, seconds;              /* to see whether the watch was started again meanwhile */
	uint32_t size, sum, data[SHELF / 4];        /* the settings, copied every minute and when we leave. For a new begin() without a restart */
	void *books;                                /* the list of the books in the memory pool. Here, so that a new begin() can give it back */
	uint32_t found;                             /* what the counter on the chip said at the start, protokoll.h */
	uint32_t faults;                            /* in a row, speicher.h. Counted before begin(), so it must not be cleared there */
	const uint32_t *phone[3];                   /* whose functions got the events of calls before ours, telefon.h */
} keep __attribute__((section(".keep")));

static void shelf(void);
static uint32_t sum_of(const uint32_t *p, uint32_t bytes) { uint32_t s = 0; for (bytes /= 4; bytes; bytes--) s = (s << 5 | s >> 27) + *p++; return s; }
typedef struct { uint32_t w[4]; } Four;
static void copy(void *to, const void *from, uint32_t bytes)     /* both at a multiple of 4 */
{
	uint32_t *d = to; const uint32_t *s = from;
	for (; bytes >= 16; bytes -= 16, d += 4, s += 4) *(Four *)d = *(const Four *)s;
	for (; bytes >= 4; bytes -= 4) *d++ = *s++;
}

/* ---------- running state ---------- */
static int open, by_parents /* the button went down on a page behind the PIN */, waking /* the button is down, but nobody has told us */, dark, page, finger, fx, fy, held, was_key, asked_off, fresh, level, old_level, lamp_on;
static uint32_t used, t_light, go_dark;     /* go_dark: when a short press on the clock has asked for the dark */
static uint32_t ms, now, t_clock, t_slow, t_steps, t_shelf, t_key, t_page, t_ring, t_open, last_tick, longest, took_from;
static uint32_t content[CONTENT_MAX / 4], p_saved, l_long, l_born; static int p_bad;      /* p_: speicher.h. l_: protokoll.h, the longest call since the last step, and when the program began */

/* ---------- what is being done now, for the guard and for the log (protokoll.h) ----------
 * Every talk with the storage chip or with the sound of the original can take its time, and only one that hangs is a fault. So the time of the guard begins anew with each of them, and it gets
 * twice as much, 8 seconds. Until version 1.0 several of them shared the same 4 seconds. The longest one of each kind is remembered */
enum { D_NOTHING, D_CORE, D_START, D_READ, D_WRITE, D_FAULTS, D_PLACES, D_LIST, D_BOOK, D_MEMO, D_PLAY, D_PICTURE, D_LOG, D_SOUND, D_PHONE, D_OTHER, D_KINDS };
static int d_now; static uint32_t d_from; static uint16_t d_slow[D_KINDS];
static void doing(int what)
{
	uint32_t t = COUNTER, took = t - d_from;
	if (d_now && took < 32768u * 120) { took = took * 1000 / 32768; if (took > d_slow[d_now]) d_slow[d_now] = (uint16_t)(took > 65535 ? 65535 : took); }
	d_now = what; d_from = t; if (what) AUTO->busy = (ui_ticks() + (what > D_CORE ? NEED_ALIVE : 0)) | 1;
}

/* Copies a part into the base layer of the original and sends it to the glass. x at even places, so that whole words can be copied */
static void send(int x0, int y0, int x1, int y1)
{
	volatile UiLayer *l = UI_BASE_LAYER; uint8_t *to = l->pixels; int y;
	x0 &= ~1; x1 |= 1;
	if (x0 < 0 || y0 < 0 || x1 >= W || y1 >= GLASS_H || x0 > x1 || y0 > y1) return;
	if (l->w != W || l->h != GLASS_H || l->format != UI_FORMAT_RGB565 || !to || ((uintptr_t)to & 3)) return;     /* not the glass we know: rather nothing */
	if (!dark) ui_blt_wait();
	for (y = y0; y <= y1; y++) copy(to + (y * W + x0) * 2, os_fb() + y * W + x0, (uint32_t)(x1 - x0 + 1) * 2);
	if (dark) return;                           /* the glass sleeps. The original sends its layer when it wakes, so the right picture must lie there */
	st_send((void *)(uintptr_t)l, 0, 0, 0, x0, y0, x1, y1);
}
static void send_all(void) { send(0, 0, W - 1, GLASS_H - 1); }

/* ---------- our own page ---------- */
static const struct { int16_t y, h; const char *name; uint32_t bg, fg; } BUTTON[3] = {
	{40, 50, "Weiter", 0x1F8A5B, 0xFFFFFF}, {98, 50, "Altes Menü", 0xFFC22E, 0x1B1A3A}, {156, 50, "Ausschalten", 0xE5533D, 0xFFFFFF}};
static char *put(char *p, const char *s) { while (*s) *p++ = *s++; *p = 0; return p; }
static char *num(char *p, int v)
{
	char d[12]; int n = 0; unsigned u = v < 0 ? (unsigned)-v : (unsigned)v;
	if (v < 0) *p++ = '-';
	do d[n++] = (char)('0' + u % 10); while (u /= 10);
	while (n) *p++ = d[--n];
	*p = 0; return p;
}
static void motion(int *v)                      /* thousandths of g */
{
	int kind = *(volatile uint8_t *)SY_MOTION_KIND, g = kind == 3 ? *(volatile uint16_t *)SY_MOTION_1G_K3 : *(volatile uint16_t *)SY_MOTION_1G; int16_t r[3] = {0, 0, 0};
	v[0] = v[1] = v[2] = 0;
	if (kind < 1 || kind > 3 || !g) return;
	sy_motion(&r[0], &r[1], &r[2]);
	v[0] = r[0] * 1000 / g; v[1] = r[1] * 1000 / g; v[2] = -r[2] * 1000 / g;     /* x right, y down: measured on the watch with our own driver, the original gives the same raw values */
}
static void draw_page(void)                     /* drawn over the picture of the core, which draws its own again at once */
{
	char b[48], *p; int i, v[3], night = !os_light();      /* 0: the clock at night lies below. Then a black page, and the buttons are only edges */
	rect(0, -TOP, W, GLASS_H, night ? 0 : RGB(0x1B1A3A));
	text(120, 20, "Owl Watch " OWL_VERSION, &F18, night ? RGB(0xC86E30) : RGB(0xFFFFFF), 1);
	for (i = 0; i < 3; i++) if (night) { rrect(20, BUTTON[i].y, 200, BUTTON[i].h, 14, RGB(0x8A3A10)); rrect(22, BUTTON[i].y + 2, 196, BUTTON[i].h - 4, 12, 0); text(120, BUTTON[i].y + BUTTON[i].h / 2, BUTTON[i].name, &F18, RGB(0xC86E30), 1); }
	else { rrect(20, BUTTON[i].y, 200, BUTTON[i].h, 14, RGB(BUTTON[i].bg)); text(120, BUTTON[i].y + BUTTON[i].h / 2, BUTTON[i].name, &F18, RGB(BUTTON[i].fg), 1); }
	motion(v);                                  /* a line for the first tests: sensor, longest time in one of our functions, free memory of the original */
	p = num(b, *(volatile uint8_t *)SY_MOTION_KIND); for (i = 0; i < 3; i++) p = num(put(p, " "), v[i]);
	p = num(put(p, "  "), (int)(longest * 1000 / 32768)); p = put(p, " ms "); p = num(p, (int)(sy_largest() / 1024));
	p = num(put(p, " S"), (int)p_saved); if (p_bad) p = num(put(p, "!"), p_bad); if (keep.faults) num(put(p, " F"), (int)keep.faults);      /* S: savings, !: that failed, F: faults in a row */
	text(120, 224, b, &F14, night ? RGB(0x8A3A10) : RGB(0xD9DCEB), 1);
	send_all();
	os_again();
}
static int button_at(int x, int y)
{
	int i;
	for (i = 0; i < 3; i++) if (x >= 20 && x < 220 && y >= BUTTON[i].y - 4 && y < BUTTON[i].y + BUTTON[i].h + 4) return i;
	return -1;
}
static void save_all(void);
static void lamp(int on) { if (on != lamp_on) { lamp_on = on; st_torch(on); } }      /* only where something changes: each call is a message */
static void power_off(void) { if (!asked_off) { asked_off = 1; save_all(); AUTO->busy = 0; lamp(0); ui_power_off(0); } }      /* its goodbye takes seconds, that is no fault */

/* ---------- time, sensors, light, sound ---------- */
static void clock(void)                         /* local seconds since 2000 from the clock of the original */
{
	static const uint16_t BEFORE[] = {0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334};
	sy_time t; int y; uint32_t d;
	sy_time_get(&t);
	y = t.year - 2000;
	if (y < 0 || y > 127 || t.month < 1 || t.month > 12) return;
	d = (uint32_t)(y * 365 + (y + 3) / 4) + BEFORE[t.month - 1] + (t.month > 2 && !(y & 3) && y != 100) - (y > 100) + t.day - 1u;
	now = d * 86400u + t.hour * 3600u + t.minute * 60u + t.second;
}
static void set_clock(uint32_t s)               /* a parent has set the clock on our page: the same call as in the settings of the original */
{
	static sy_time t; uint32_t d = s / 86400u; int y = 2000, m = 1, n;
	for (; n = 365 + (y % 4 == 0 && y != 2100), d >= (uint32_t)n; y++) d -= (uint32_t)n;
	for (;; m++) { n = m == 2 ? 28 + (y % 4 == 0 && y != 2100) : 30 + ((m + (m > 7)) & 1); if (d < (uint32_t)n) break; d -= (uint32_t)n; }
	s %= 86400u; t.year = (uint16_t)y; t.month = (uint8_t)m; t.day = (uint8_t)(d + 1); t.hour = (uint8_t)(s / 3600); t.minute = (uint8_t)(s / 60 % 60); t.second = (uint8_t)(s % 60);
	sy_time_set(&t);
}

/* The original looks after the light: on with every touch and key, off after the time in its settings, and for the last seconds before that its level 1. While we are in
 * front it shows our light. Two things are changed for that and put back when we leave, nothing that is stored is touched:
 *   its table of levels in memory: line 2 becomes our light, line 1 the one of the last seconds, and level 2 is chosen. The original itself sets the pulses from this table
 *       at every touch and each time the glass wakes, so it can never undo our light by itself
 *   the current of the two channels, through the function of the original that changes one field of them and nothing else: 24 mA as always, below a tenth of full
 *       light 4 mA, the smallest step of the chip
 * The original sends 20000 pulses a second. Below a tenth it is 3250, or up to 8207 where the numbers fit better: so no pulse is shorter than 3 millionths of a second (the
 * shortest of the original: 10) and the channels can follow. No eye sees 3250 pulses a second */
static int shown = -1, weak;                    /* shown: what light() was asked for last, -1: the light belongs to the original. weak: 4 mA */
static int level_only;                          /* 1: not the table we know. Then only the five levels of the original */
static void line_of(volatile StLevel *l, int light, int milliamp)      /* light: ten thousandths. The pulses are counted in steps of 13 MHz / 8 */
{
	static const uint16_t HZ[3] = {3250, 5453, 8207}; int i, p, want = light * 100 / milliamp * 24, best = 1 << 30, hz = 20000, percent = (light + 50) / 100;      /* want: millionths of the time */
	if (milliamp < 24) for (i = 0; i < 3; i++) for (p = 1; p <= 100; p++) {
		int n = 1625000 / HZ[i], k = n * p / 100, off = k * 1000000 / n - want; if (off < 0) off = -off;
		if (k >= 5 && off < best) { best = off; hz = HZ[i]; percent = p; }
	}
	l->hz = (uint32_t)hz; l->percent = (uint8_t)percent;
}
static void current(int low)
{
	int i; if (low == weak) return;
	for (i = 1; i < 3; i++) st_light_field(i, ST_LIGHT_CURRENT, low ? ST_LIGHT_4MA : ST_LIGHT_24MA);
	weak = low;
}
static void light(int want)                     /* os_level() */
{
	volatile StLevel *l = ST_LIGHT_LEVELS; int low = want < 1000;
	if (want == shown) return;
	if (!level) { old_level = UI_LIGHT_LEVEL; level_only = (uint32_t)(uintptr_t)l >> 22 != 0xF0000000u >> 22 || l[0].hz != 20000 || l[0].percent != 20 || l[1].hz != 20000 || l[1].percent != 40; }
	shown = want;
	if (level_only) level = want < 3000 ? 1 : want < 7000 ? 3 : 5;
	else {
		level = 2; if (low) current(1);         /* the weaker current first, the stronger one last: darker for a moment, never lighter */
		line_of(&l[1], want, low ? 4 : 24); if (low) { l[0].hz = l[1].hz; l[0].percent = l[1].percent; } else line_of(&l[0], want / 3 > 700 ? want / 3 : 700, 24);
		current(low);
	}
	UI_LIGHT_LEVEL = (uint8_t)level;
	if (UI_LIGHT_STATE == 2) ui_light_on(UI_LIGHT_SHORT);
}
static void light_back(void)
{
	volatile StLevel *l = ST_LIGHT_LEVELS; int was = weak;
	if (!level) return;
	if (!level_only) { l[0].hz = l[1].hz = 20000; l[0].percent = 20; l[1].percent = 40; current(0); }
	if (UI_LIGHT_LEVEL == level) UI_LIGHT_LEVEL = (uint8_t)old_level;
	level = 0; shown = -1;
	if (UI_LIGHT_STATE == 2 || (was && UI_LIGHT_STATE)) ui_light_on(UI_LIGHT_SHORT);      /* 1: its last seconds before the glass goes dark. What covers us must be seen */
}

#if MIT_KLANG                                            /* the core makes every sound, also the bell of the alarm */
#include "sound.h"
/* The breathing exercise wants the glass dark, an alarm wants it bright */
static void lights(void)
{
	static int off;
	if (os_lights_off()) { if (!off && !dark) ui_light_off_now(); off = 1; } else { if (off && dark) ui_light_on(UI_LIGHT_SHORT); off = 0; }
	if (os_alarm() && ms - t_ring >= 2000) { t_ring = ms; ui_light_on(UI_LIGHT_SHORT); }
}
#else                                                    /* without the sound tools (core/teile.h) a bell from here is smaller */
static int ringing;
/* The alarm: two soft strokes of a bell, one and a half seconds, 8000 values per second as a WAV file in memory. This watch has no motor */
#define RATE  8000
#define TONES (RATE * 3 / 2)
static struct { uint32_t head[11]; int16_t v[TONES]; } bell;
static int chime;                               /* how many values are ready. Made in pieces of 1000, so that no function takes long */
static void make_bell(void)
{
	static const uint16_t HZ[2] = {784, 587};
	int i, n;
	if (chime >= TONES) return;
	if (!chime) {
		static const uint32_t HEADER[11] = {0x46464952u, 36 + TONES * 2, 0x45564157u, 0x20746D66u, 16, 0x00010001u, RATE, RATE * 2, 0x00100002u, 0x61746164u, TONES * 2};
		copy(bell.head, HEADER, sizeof HEADER);
	}
	for (n = 0; n < 1000 && chime < TONES; n++, chime++) {
		int k = chime / (TONES / 2), t = chime % (TONES / 2), loud = 9000;
		loud = t < 80 ? loud * t / 80 : loud * (TONES / 2 - t) / (TONES / 2); loud = loud * (TONES / 2 - t) / (TONES / 2);
		i = isin((int)((uint32_t)t * HZ[k] % RATE * 360 / RATE)) + isin((int)((uint32_t)t * HZ[k] * 2 % RATE * 360 / RATE)) / 4;
		bell.v[chime] = (int16_t)(i * loud / 20480);
	}
}
static void ring(int how)                       /* 0 quiet, 1 softly, 2 loudly. Played once every two seconds: if we stop, it stops */
{
	if (!how) { if (ringing) { ringing = 0; sy_sound_stop(); } return; }
	if (chime < TONES) { make_bell(); return; }
	if (ringing && ms - t_ring < 2000) return;
	ringing = 1; t_ring = ms; ui_light_on(UI_LIGHT_SHORT);
	sy_play_memory(&bell, sizeof bell, SY_SND_WAV, SY_ONCE, 0, 0, SY_VOLUME(how == 1 ? 8 : 15), 4);     /* 4 as in both places of the original that call this */
}
static void lights(void)
{
	ring(os_alarm()); make_bell();
	if (os_chime() && chime >= TONES && !ringing) sy_play_memory(&bell, sizeof bell, SY_SND_WAV, SY_ONCE, 0, 0, SY_VOLUME(4), 4);      /* the sip of water: the same bell, once and much softer */
}
static void sound_off(void) { ring(0); }
static void sound(void) { }
#endif
static void begin_time(void), end_time(void), l_before(void), l_opened(void), l_end(void), l_shut(uint32_t found);
/* the functions of the telephone keep the old way: they are called from inside of the original and put the time of the guard back themselves */
static void p_alive(void) { AUTO->busy = ui_ticks() | 1; }
#if MIT_HOEREN
#if MIT_KLANG
static int memo_on(void);
static int other_sound(void) { return w_on || memo_on(); }
#else
static int memo_on(void);
static int other_sound(void) { return ringing || memo_on(); }
#endif
#include "books.h"
#else
static void books(void) { }
static void books_off(void) { }
#define b_on 0
static void books_stop(void) { }
static int b_chip(void) { return !sy_pc_has_chip() && sy_drive_ready(SY_DRIVE_CARD, 0) == 0; }
#endif
#include "speicher.h"
#include "memo.h"
#include "telefon.h"
#if MIT_HOEREN
static int memo_on(void) { return m_on; }
#endif

/* ---------- the pictures of the original on the storage chip, as watch faces ----------
 * Read by the functions of the original in the same task as its own screens do it. A file is open only inside one call of this function, so there is
 * nothing to give back when we are covered, closed or dark: the next look goes on where the last one stopped. */
#define PIC_ROOM   (72u * 1024)                 /* the largest of the 64 files has 65980 bytes */
#define PIC_PIECE  4096
#define PIC_TIME   (32768 * 25 / 1000)          /* after 25 ms the next tick goes on */
#define PIC_SLOW   (32768 * 3 / 2)              /* one look took 1.5 seconds: the chip is ill, leave it alone */
#define PIC_AGAIN  60000                        /* ms, when something could not be read */
static uint8_t pic_two[2][PIC_ROOM] __attribute__((aligned(64)));
static int pic_look, pic_now, pic_off, pic_bad; /* the next file whose folder is looked for, the picture that is being read, 1 no more tries, failures in a row */
static uint32_t pic_at, pic_size, pic_later;    /* read until here, bytes of the file, when to look again (0 never) */
static uint8_t *pic_to;
static const sy_char *pic_path(int n, int folder)
{
	static sy_char w[80]; const char *s = os_picture_file(n); int i, cut = 0;
	w[0] = SY_DRIVE_CARD; w[1] = ':'; w[2] = '\\';
	for (i = 0; s[i] && i < 76; i++) { w[3 + i] = (uint8_t)s[i]; if (s[i] == '\\') cut = 3 + i; }
	w[folder ? cut : 3 + i] = 0; return w;
}
static void pic_failed(int all) { if (all) { os_picture_there(-1, 0); pic_bad = 0; } pic_later = (ms + PIC_AGAIN) | 1; pic_now = -1; }
static void pictures(void)
{
	uint32_t from = COUNTER, got, n, size; uint8_t *to; int f, want, bad = 0;
	if (dark || page || finger || pic_off) return;
	if (pic_later && (int32_t)(ms - pic_later) >= 0) { pic_later = 0; pic_look = 0; }
	if (pic_look < OS_PICTURES) {                /* six folders, one in each tick */
		doing(D_PICTURE); if (sy_drive_ready(SY_DRIVE_CARD, 0) != 0) { pic_look = OS_PICTURES; pic_failed(1); }       /* no chip, or a PC has it */
		else {
			const sy_char *w = pic_path(pic_look, 1); int there; static sy_char last[80]; int i;
			for (i = 0; (last[i] = w[i]) != 0; i++) ;
			doing(D_PICTURE); there = sy_attributes(w); there = there > 0 && (there & 0x10);
			do { os_picture_there(pic_look++, there); w = pic_path(pic_look < OS_PICTURES ? pic_look : 0, 1); for (i = 0; w[i] && w[i] == last[i]; i++) ; } while (pic_look < OS_PICTURES && w[i] == last[i]);
		}
	} else if ((want = os_picture_want(&to)) < 0) pic_now = -1;
	else {
		doing(D_PICTURE); if (want != pic_now || to != pic_to) { pic_now = want; pic_to = to; pic_at = 0; }
		if (sy_drive_ready(SY_DRIVE_CARD, 0) != 0) pic_failed(1);
		else if ((f = sy_open(pic_path(want, 0), SY_READ)) <= 0) bad = 1;
		else {
			if (sy_size(f, &size) != 0 || size < 24 || size > PIC_ROOM || (pic_at && (size != pic_size || sy_seek(f, (int)pic_at, 0) != (int)pic_at))) bad = 1;
			pic_size = size;
			while (!bad && pic_at < pic_size) {
				n = pic_size - pic_at; if (n > PIC_PIECE) n = PIC_PIECE;
				doing(D_PICTURE); got = 0; if (sy_read(f, to + pic_at, n, &got) != 0 || got != n) bad = 1;
				pic_at += n; if (COUNTER - from > PIC_TIME) break;
			}
			sy_close(f);
			if (!bad && pic_at >= pic_size) { pic_now = -1; pic_bad = 0; os_picture(want, to, pic_size); }
		}
		if (bad) { os_picture(want, to, 0); pic_failed(++pic_bad >= 3); }       /* three in a row: it is the chip, not the file */
	}
	doing(D_CORE); if (COUNTER - from > PIC_SLOW) { os_picture_there(-1, 0); pic_off = 1; }
}

#include "protokoll.h"

/* ---------- start, going on, putting aside ---------- */
extern uint32_t __data[], __data_end[], __bss[], __bss_end[]; extern const uint32_t __data_from[];
static void shelf(void)                         /* a copy of the settings */
{
	uint32_t n = (uint32_t)os_save_size();
	if (n > SHELF) return;
	n = (n + 3) & ~3u;
	keep.sum = ~keep.sum; copy(keep.data, os_save(), n); keep.size = n; keep.sum = sum_of(keep.data, n);
	copy(NO_CACHE(&keep.size), &keep.size, n + 8);
}
static void remember(void) { keep.ticks = ui_ticks(); keep.seconds = now; keep.boot = HEAD->sum ^ keep.ticks; }
static int same_start(void)                     /* 1 if the watch was not switched off or restarted since: clock and tick counter have gone on by the same time */
{
	uint32_t s = (ui_ticks() - keep.ticks) / 13 * 60 / 1000, d;
	if (keep.boot != (HEAD->sum ^ keep.ticks)) return 0;
	clock(); d = now - keep.seconds; d = d > s ? d - s : s - d;
	return d <= 8 + s / 2000;
}
static void begin(void)
{
	uint32_t *p, n = (uint32_t)os_save_size();
	telefon_begins(); doing(D_START);
	copy(__data, __data_from, (uint32_t)((uintptr_t)__data_end - (uintptr_t)__data));
	for (p = __bss; p < __bss_end; p++) *p = 0;
	copy(content, (const void *)AT_CONTENT, CONTENT_MAX);
	os_content(content, CONTENT_MAX);           /* a damaged packet is refused, then the questions inside the program are used */
	doing(D_START); clock(); os_init(ui_ticks() ^ now);
	n = (n + 3) & ~3u;
	if (guard_fails(HEAD->sum) < 2 && keep.size == n && n <= SHELF && keep.sum == sum_of(keep.data, n)) { copy(os_save(), keep.data, n); os_loaded(); }       /* after two failed starts better without them */
	else { p_state = P_ASK; p_ask(); }
	os_phone(0); os_camera(0); os_voice(MIT_MEMO); os_back_time(BACK_TIME);
	if (keep.books) { sy_free(keep.books, 0, 0, 0); keep.books = 0; }
#if MIT_KLANG
	os_sound_rate(S_RATE);
#endif
	os_picture_room(pic_two, PIC_ROOM); pic_now = -1; l_born = sy_ms();
	fresh = 1;
}

static void save_all(void) { memo_off(); books_off(); p_write(); l_end(); }      /* we are covered, closed or switched off */

/* ---------- called again and again ---------- */
static void leave(UiScreenArg *a);
static void entry(UiScreenArg *a);
static void tick(void *arg);
static void go_out(void)                        /* to the old menus. Above the home screen its main menu opens, above the list of games that list is there again */
{
	page = 0; AUTO->need = NEED_AWAY; AUTO->first = 0;
	ui_group_close(UI_OWL_GROUP);
	if (ui_home_active()) ui_main_menu();
}

static void core_tick(void)
{
	uint32_t t;
	ms = sy_ms();
	if (fresh || ms - t_clock >= 250) { t_clock = ms; clock(); }
	if (fresh || ms - t_slow >= 1000) {
		int p = *(volatile uint8_t *)SY_BATTERY_PERCENT;
		t_slow = ms; os_battery(p ? p : -1, sy_plugged());
		if (fresh || ms - t_steps >= 5000) { t_steps = ms; os_steps(sy_steps_today(0)); }
	}
	fresh = 0;
	os_tick(now, ms);
	if ((t = os_new_time()) != 0) { now = t; t_clock = ms + 1000; set_clock(t); os_tick(now, ms); }      /* it takes a moment until the clock of the original follows */
}
static void show(void) { int x, y, w, h; if (!page && os_dirty()) while (os_area(&x, &y, &w, &h)) send(x, y + TOP, x + w - 1, y + TOP + h - 1); }     /* what has changed goes to the glass */
static void work(void) { if (page) { memo(); books(); return; } core_tick(); telefon(); memo(); books(); sound(); show(); }          /* the core has got something to do: let it, and show it */

/* A drawing finger. The touch chip reports about 100 places a second, the original reads each of them and keeps the last one. But it hands on only 20 a second, none before the
 * finger has gone more than 40 points, and then only after more than 5. Good for its lists, but a line comes late and in jumps. While we are in front: 100 a second, from
 * the second point on. The chip is not read more often for that, the timer of the original only looks at the kept place more often (0x100172B0, no talk on the bus) */
static uint16_t pen_was[6];
static void fine_pen(int on)
{
	if (on) { pen_was[0] = ST_PEN_PERIOD1; pen_was[1] = ST_PEN_PERIOD2; pen_was[2] = ST_PEN_MOVE; pen_was[3] = ST_PEN_STROKE; pen_was[4] = ST_PEN_FIRST; pen_was[5] = ST_PEN_LONG; st_pen_period(1, 1); st_pen_steps(1, 1, 1, pen_was[5]); }
	else { st_pen_period(pen_was[0], pen_was[1]); st_pen_steps(pen_was[2], pen_was[3], pen_was[4], pen_was[5]); }
}
static void begin_time(void) { took_from = COUNTER; doing(D_CORE); }
static void end_time(void) { uint32_t t = COUNTER - took_from; if (t < 32768u * 60) { if (t > longest) longest = t; if (t > l_long) l_long = t; } doing(D_NOTHING); AUTO->busy = 0; }

static void again(int fast) { if (fast) ui_timer_exact(FAST, TICK, tick); ui_timer(SLOW, telefon_busy() ? 1000 : b_on ? TICK_HEAR : TICK_DARK, tick); }

static void tick(void *arg)
{
	int all = 0;
	if (!open) return;
	begin_time(); ms = sy_ms(); last_tick = ms;
	if ((UI_LIGHT_STATE == 0) != dark) { dark = !dark; if (dark) page = 0; os_dark(dark); all = 1; }     /* off: the clock into the layer of the original. On: to the glass */
	/* The press that wakes the glass is swallowed by the original. Held for two seconds it leads to the page for parents all the same: who cannot read the glass at night must
	 * not have to know that he has to press twice */
	if (held || !ui_button_pressed()) waking = 0; else if (!waking) { waking = 1; t_key = ms; }
	if (waking && ms - t_key >= 2000) { waking = 0; held = 1; by_parents = was_key = asked_off = 0; os_home(2); }
	if (held && !ui_button_pressed()) { if (++was_key > 5) { held = 0; if (!page) os_home(0); } } else was_key = 0;     /* the end of the pressing got lost */
	if (held && !page && ms - t_key >= 4000 && !os_fokus() && telefon_page(by_parents)) { os_home(0); os_home(1); os_home(0); work(); page = 1; t_page = ms; sound_off(); if (os_level() < 2000) light(2000); draw_page(); }      /* the core goes from the page for parents to its clock */
	if (held && ms - t_key >= 8000 && !telefon_stays_on()) power_off();
	if (page && !held && ms - t_page > 20000) { page = 0; send_all(); }      /* forgotten */
	work();
	if (all) send_all();
	lamp(!page && !dark && os_torch());
	if (!page) {
		light(os_level()); lights();
		if (go_dark && ms - go_dark >= 60) { go_dark = 0; if (!dark && !held && !finger) ui_light_off_now(); }      /* it takes half a second, then the next tick() tells the core */
		{ static int woke; int w = os_wake(); if (w && !woke && dark) ui_light_on(UI_LIGHT_SHORT); woke = w; }      /* a sip of water: the light comes once, then the times of the original count */
		if (!dark && ms - used < (uint32_t)((os_shines() ? LIGHT_MAX : LIGHT_LONG) - 20) * 1000u && ms - t_light >= 5000 && os_long_light()) { t_light = ms; ui_light_on(UI_LIGHT_SHORT); }       /* each time the 15 + 5 seconds of the original begin again */
		if (os_wants_shake() && !dark) { int v[3]; motion(v); if (v[0] | v[1] | v[2]) os_motion(v[0], v[1], v[2], ms); }
	}
	pictures(); saver(); l_watch();
	if (ms - t_shelf >= 60000 && !finger) { t_shelf = ms; if (dark) shelf(); else p_write(); if (ms - t_open >= 60000) { guard_set(HEAD->sum, 0); AUTO->on = 1; p_lasted(); } }      /* a minute without a fault: a good start, from now on it may open by itself */
	remember(); end_time();
	if (open) again(!dark || all || (uint32_t)(uintptr_t)arg != FAST);      /* all: the glass has just gone dark. The fast timer must wait then, or waking is only seen by the slow one */
}

static void pen(UiPoint p, int down)
{
	if (!open) return;
	begin_time(); used = ms = sy_ms();
	if (page) {
		if (down && finger != 2) { asked_off = 0; finger = 2; fx = p.x; fy = p.y; }
		else if (!down && finger == 2) {
			int i = button_at(fx, fy - TOP);
			finger = 0; t_page = ms;
			if (i != button_at(p.x, p.y - TOP)) i = -1;
			if (i == 0) { page = 0; send_all(); }
			if (i == 1) go_out();
			if (i == 2) power_off();
		}
	} else if (down || finger == 1) {
		int goes_on = down && finger == 1;      /* the finger moves: only the line goes to the glass, clock and sensors can wait for tick() */
		finger = down; os_touch(p.x, p.y - TOP, down); if (!down) l_opened(); if (goes_on) show(); else work(); light(os_level());
	}
	end_time();
}
static void pen_down(UiPoint p) { pen(p, 1); }
static void pen_up(UiPoint p) { pen(p, 0); }
static void pen_gone(UiPoint p) { (void)p; if (finger == 1) os_touch(-1000, -1000, 0); finger = 0; }        /* lifted far away: no tap */

static void key_down(void)
{
	if (!open || held) return;
	begin_time(); used = ms = sy_ms(); held = 1; waking = was_key = asked_off = 0; t_key = ms; by_parents = os_parents();
	if (!page) { core_tick(); os_home(1); }
	end_time();
}
static void key_up(void)
{
	if (!open || !held) return;
	begin_time(); held = 0; t_page = ms = sy_ms();
	if (!page) { os_home(0); l_opened(); work(); if (os_off_now()) go_dark = ms | 1; }
	/* The original switches the light on for each key too, one tick behind us (0x103df206, seen in emu/alltag.py). So the light goes off a moment later, in tick() */
	end_time();
}
/* The original would switch off here, after 2.5 seconds. We do that after 8 seconds in tick(). If tick() does not run any more, this is the way out */
static void key_long(void) { if (sy_ms() - last_tick > TICK_DARK + 1500) ui_power_off(0); }

/* The original asks this first for each key, before its own rules: with the table of functions alone the button would go to "go home" as long as the group
 * of the power on picture is open (0x10237CC8). 1: used, nobody else gets it. The button is key 18, above some menus of the original key 11 */
static int key(void *event)
{
	const UiKeyEvent *e = event;
	if (e->key != UI_KEY_BUTTON && e->key != UI_KEY_BACK) return 0;
	if (e->how == UI_KEY_DOWN) key_down(); else if (e->how == UI_KEY_UP) key_up(); else if (e->how == UI_KEY_LONG) key_long();
	return 1;
}

/* ---------- the screen ---------- */
static void leave(UiScreenArg *a)               /* covered or closed: everything of ours stops here */
{
	UiPoint p = {0, 0}; (void)a;
	ui_timer_stop(FAST); ui_timer_stop(SLOW);
	if (!open) return;
	begin_time(); pen_gone(p);
	if (held) { held = 0; if (!page) os_home(0); }
	save_all(); sound_off(); lamp(0); light_back(); fine_pen(0); open = 0; page = 0; telefon_leaves();
	shelf(); remember(); guard_set(HEAD->sum, 0); end_time();
}
static void entry(UiScreenArg *a)
{
	(void)a;
	if (!ui_screen_enter(UI_OWL_GROUP, UI_OWL_SCREEN, leave, entry, UI_SCREEN_FULL)) return;
	begin_time(); dark = UI_LIGHT_STATE == 0; os_dark(dark);
	core_tick(); os_dirty(); send_all(); end_time();
	if (ui_screen_only_paint()) return;         /* only the picture behind a small window of the original */
	ui_pen_down(pen_down); ui_pen_move(pen_down); ui_pen_up(pen_up); ui_pen_abort(pen_gone);
	ui_screen_key_proc(UI_OWL_GROUP, UI_OWL_SCREEN, key);
	telefon_opens(); open = 1; page = held = waking = finger = asked_off = 0; last_tick = t_open = t_shelf = used = ms;
	fine_pen(1);
	light(os_level()); again(1);
}
void owl_start(void)                            /* the start function has checked and counted already */
{
	uint16_t g;
	if (ui_group_present(UI_OWL_GROUP)) return;
	if (!same_start()) { if (!p_may_start()) { guard_set(HEAD->sum, 0); return; } begin(); }
	remember();
	g = ui_group_create(UI_GROUP_ROOT, UI_OWL_GROUP, 0, 0);
	ui_group_enter(g, 1);
	ui_screen_first(g, UI_OWL_SCREEN, entry, 0);
}
