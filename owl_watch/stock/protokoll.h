/* Why does the watch start again by itself? A trail of the last steps, and a log of the starts, both on the storage chip. Part of port.c, behind all others.
 *
 * THIS IS NO REPORT ABOUT THE CHILD. The trail is one small block that is overwritten all the time. Only when the watch has stopped without being switched off, the last 16 steps go into
 * the log, so that we can see what the program was busy with. There are numbers of pages and parts of the program in it, never a name, a contact, a number called, a text, a drawing or
 * a sound. An ordinary start only leaves its time. Nothing here is sent anywhere, the app on the PC reads it when somebody connects the watch.
 *
 *   trail    e:\OWL\SPUR, 512 bytes. A step is written down in the memory when something changes: page, what runs, light, cable. It goes to the chip at most every 5 seconds, never while a
 *            finger is on the glass. At once, but at most three times in a second, before the calls that we trust least (starting the recorder, starting a book) and when a tap has opened another
 *            page, before that is drawn. If the chip needs long for it, it gets rarer by itself: at most a hundredth of the time
 *   log      e:\OWL\PROTOKOL.DAT, 64 places of 512 bytes, the oldest one is overwritten. One entry some seconds after each start of the program
 *   guard    cannot write a file itself (it runs above all tasks), and the memory forgets everything in a restart (notes/boot.md, 7). So the trail on the chip is all we have
 *   trouble  a failed or a very slow writing, or four faults in a row: this part stays off until the next start. It must never be the reason itself */
#define L_TRAIL   0x5254574Fu                   /* OWTR */
#define L_ENTRY   0x474C574Fu                   /* OWLG */
#define L_STEPS   16
#define L_PLACES  64
#define L_AFTER   3000                          /* ms after the opening, not to make the start longer */
#define L_PAUSE   5000
#define L_TOO_SLOW 2000                         /* ms */
#define L_2026    820540800u                    /* 1 January 2026, as the watch counts. Before it the clock is certainly wrong */
enum { L_HAND, L_CUT, L_FAULT, L_CABLE, L_SHUT };        /* switched on after a proper end. After an end that nobody has seen (battery, or it stood still). Restarted by itself.
                                                          * Restarted after a proper end: the loader of the PC, or the original without us. Too many faults, stays closed */
enum { L_BOOK = 1, L_REC = 2, L_MEMO = 4, L_TONE = 8, L_PIC = 16, L_THINK = 32, L_LAMP = 64, L_LIST = 128, L_CALL = 256, L_FOKUS = 512 };       /* what runs */
typedef struct { uint32_t at; uint16_t secs, where, runs, pool, longest; uint8_t battery, flags; } Step;        /* secs: since the start. pool: largest free block in KB. longest: call in ms. flags: 1 light, 2 cable */
typedef struct {
	uint32_t magic, sum, version, number, restarts, since, began, last;     /* number: of the next entry */
	uint16_t row, secs, saved, writes, slowest, late;                        /* row: value of START that is counted already. late: seconds until the chip was ready */
	uint8_t  ended, n, failed, zero;
	uint16_t slow[D_KINDS];                                                  /* longest call of each kind in ms, see doing() */
	Step     step[L_STEPS];
	uint32_t room[44];
} Trail;
typedef struct { uint32_t magic, sum, number, version, at, restarts, since; uint16_t row; uint8_t kind, battery, flags, zero[7]; Trail old; } Entry;      /* old: without its empty end */
#define L_OLD     (sizeof(Trail) - sizeof ((Trail *)0)->room)
typedef char l_check_trail[sizeof(Trail) == 512 && offsetof(Entry, old) + L_OLD <= 512 ? 1 : -1];
static Trail l_t; static Step l_last; static int l_begun, l_off, l_new; static uint32_t l_wrote, l_pause, l_gap;      /* l_pause: ms between two ordinary writings, l_gap: at least so long before one that cannot wait */
static union { Entry e; uint32_t w[128]; } l_e;

#if MIT_KLANG
static int l_tones(void) { return w_on; }
#else
static int l_tones(void) { return ringing; }
#endif
#if MIT_HOEREN
static int l_list(void) { return b_state == B_READ; }
#else
static int l_list(void) { return 0; }
#endif
static uint32_t l_sum(const void *p) { return ~sum_of((const uint32_t *)p + 2, 512 - 8); }
static uint32_t l_ms(uint32_t from) { uint32_t t = COUNTER - from; return t > 32768u * 60 ? 60000 : t * 1000 / 32768; }
static int l_put(const char *name, uint32_t at, const void *d)       /* 512 bytes. at: ~0 at the end */
{
	uint32_t done = 0, size = 0, t = COUNTER; int f, ok;
	doing(D_LOG); f = sy_open(p_path(name), SY_CREATE); ok = f > 0;
	doing(D_LOG); if (ok && at) ok = sy_size(f, &size) == 0 && (at > size ? (at = size & ~511u) : at, sy_seek(f, (int)at, 0) == (int)at);
	ok = ok && sy_write(f, d, 512, &done) == 0 && done == 512;
	doing(D_LOG); if (f > 0) ok = sy_close(f) >= 0 && ok;
	doing(D_CORE); t = l_ms(t); if (t > l_t.slowest) l_t.slowest = (uint16_t)t;
	l_pause = t * 100 > L_PAUSE ? t * 100 : L_PAUSE; l_gap = t * 20 > 300 ? t * 20 : 300; if (!ok || t > L_TOO_SLOW) l_off = 1;
	return ok;
}
static int l_get(const char *name, uint32_t at, void *d)
{
	uint32_t got = 0; int f, ok; doing(D_LOG); if ((f = sy_open(p_path(name), SY_READ)) <= 0) { doing(D_CORE); return 0; }
	ok = (!at || sy_seek(f, (int)at, 0) == (int)at) && sy_read(f, d, 512, &got) == 0 && got == 512; doing(D_LOG); sy_close(f); doing(D_CORE); return ok && ((uint32_t *)d)[1] == l_sum(d);
}
static void l_write(void)                       /* the trail to its block */
{
	if (l_off || !l_begun || !b_chip()) return;
	l_t.last = now; l_t.secs = (uint16_t)((ms - l_born) / 1000); l_t.row = (uint16_t)keep.faults; l_t.saved = (uint16_t)p_saved; l_t.failed = (uint8_t)p_bad; l_t.writes++;
	copy(l_t.slow, d_slow, sizeof l_t.slow); l_t.magic = L_TRAIL; l_t.sum = l_sum(&l_t); l_new = 0; l_put("SPUR", 0, &l_t); l_wrote = ms;
}
static void l_step(void)                        /* what is it like now? A new step if something is different */
{
	Step s; int i; s.at = now; s.secs = (uint16_t)((ms - l_born) / 1000); s.where = (uint16_t)(page ? 999 : os_where());
	s.runs = (uint16_t)((b_on ? L_BOOK : 0) | (m_order >> 8 == 1 ? L_REC : m_order ? L_MEMO : 0) | (l_tones() ? L_TONE : 0) | (pic_now >= 0 ? L_PIC : 0) | (os_thinks() ? L_THINK : 0) | (lamp_on ? L_LAMP : 0) | (l_list() ? L_LIST : 0) | (telefon_busy() ? L_CALL : 0) | (os_fokus() ? L_FOKUS : 0));
	s.battery = *(volatile uint8_t *)SY_BATTERY_PERCENT; s.flags = (uint8_t)((dark ? 0 : 1) | (sy_plugged() ? 2 : 0)); s.pool = 0; s.longest = 0;
	if (l_t.n && s.where == l_last.where && s.runs == l_last.runs && s.flags == l_last.flags) return;
	s.pool = (uint16_t)(sy_largest() / 1024); s.longest = (uint16_t)(l_long * 1000 / 32768 > 65535 ? 65535 : l_long * 1000 / 32768); l_long = 0; l_last = s;
	if (l_t.n == L_STEPS) { for (i = 1; i < L_STEPS; i++) l_t.step[i - 1] = l_t.step[i]; l_t.n--; }
	l_t.step[l_t.n++] = s; l_t.ended = 0; l_new = 1;
}
static void l_before(void) { if (l_begun && !l_off && !finger) { l_step(); if (l_new && ms - l_wrote >= l_gap) l_write(); } }     /* before a call that could end badly */
/* A tap has changed the page, and nothing of the new one is drawn yet: now, or a page that cannot be drawn would never be in the trail. Only while the chip is quick, the child waits for this */
static void l_opened(void) { if (l_begun && !l_off && !finger && l_pause <= L_PAUSE && os_where() != l_last.where) l_before(); }
static void l_end(void) { if (!l_begun || l_off) return; l_step(); l_t.ended = 1; l_write(); }                                  /* covered, closed or switched off: whatever comes now is not our fault */

static void l_entry(int kind, uint32_t found)   /* found: what START says */
{
	Entry *e = &l_e.e; int had, i; uint32_t more, best = 0;
	doing(D_LOG); if (!p_folder()) { l_off = 1; doing(D_CORE); return; }
	had = l_get("SPUR", 0, &l_t) && l_t.magic == L_TRAIL && l_t.n <= L_STEPS;
	if (!had) {                                  /* the first time, or the block was torn: the log itself knows how far we were */
		for (i = 0; i < (int)(sizeof l_t / 4); i++) ((uint32_t *)&l_t)[i] = 0;
		for (i = 0; i < L_PLACES && l_get("PROTOKOL.DAT", (uint32_t)i * 512, &l_e) && e->magic == L_ENTRY; i++) if (e->number >= best) { best = e->number; l_t.number = e->number + 1; l_t.restarts = e->restarts; l_t.since = e->since; l_t.row = e->row; }
	}
	if (kind == L_HAND && had && !l_t.ended) kind = L_CUT;
	if (kind == L_FAULT && (had ? l_t.ended : !l_t.number)) kind = L_CABLE;      /* nothing there at all: the first start after this version came over the cable */
	more = found > l_t.row ? found - l_t.row : kind == L_FAULT; if (kind == L_CABLE) more = 0;
	if (!l_t.since && now > L_2026) l_t.since = now;
	for (i = 0; i < 128; i++) l_e.w[i] = 0;
	if (had && (kind == L_FAULT || kind == L_CUT)) for (i = 0; i < (int)(L_OLD / 4); i++) ((uint32_t *)&e->old)[i] = ((const uint32_t *)&l_t)[i];      /* only now the steps are kept */
	l_t.restarts += more; e->magic = L_ENTRY; e->number = l_t.number; e->version = OWL_NUMBER; e->at = now; e->restarts = l_t.restarts; e->since = l_t.since; e->row = (uint16_t)found; e->kind = (uint8_t)kind;
	e->battery = *(volatile uint8_t *)SY_BATTERY_PERCENT; e->flags = (uint8_t)((sy_plugged() ? 2 : 0) | (had ? 0 : 4)); e->sum = l_sum(e);
	if (!l_put("PROTOKOL.DAT", l_t.number % L_PLACES * 512, e)) return;
	l_t.number++; l_t.version = OWL_NUMBER; l_t.began = now; l_t.n = l_t.ended = l_t.failed = 0; l_t.writes = l_t.slowest = 0; l_t.row = (uint16_t)found;
	for (i = 0; i < (int)sizeof l_t.step / 4; i++) ((uint32_t *)l_t.step)[i] = 0;
}
static void l_shut(uint32_t found) { clock(); l_entry(L_SHUT, found); l_t.ended = 1; l_t.magic = L_TRAIL; l_t.sum = l_sum(&l_t); l_put("SPUR", 0, &l_t); }      /* from p_may_start(), our program does not run then */
static void l_watch(void)                       /* in every tick, behind everything else */
{
	if (l_off) return;
	if (!l_begun) {
		if (ms - t_open < L_AFTER || finger || p_state == P_ASK) return;
		if (keep.faults >= P_WITHOUT) { l_off = 1; return; }
		l_begun = 1; l_entry(ST_RESTARTED ? L_FAULT : L_HAND, keep.found); if (l_off) return;
		l_t.late = (uint16_t)((ms - l_born) / 1000); os_restarts(l_t.restarts, l_t.since); l_step(); l_write(); return;
	}
	{ static uint32_t seen; if (ms - seen < 250 && (page || os_where() == l_last.where)) return; seen = ms; }      /* four looks a second are enough */
	l_step(); if (l_new && !finger && ms - l_wrote >= l_pause) l_write();
}
