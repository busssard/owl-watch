/* What must be there again after the watch was off: the settings of the parents, drawings, notes, games, the list of the memos. One block of the core (os_save()),
 * on the storage chip of the watch. Part of port.c, behind books.h.
 *
 *   files     e:\\OWL\\UHR.A and UHR.B, written in turns: a head with number and sum, then the block. If the power goes while one is written, the other one is whole
 *   written   as soon as the glass gets dark, when we are covered, closed or switched off, and once a minute while somebody uses the watch. Only if something has changed
 *   read      once, when the program starts new. If the chip is not ready then, it is asked again, and nothing is written before it has been read
 *   faults    e:\\OWL\\START counts the starts after a restart by the watchdog that did not last a minute. The memory forgets everything in a restart (notes/boot.md, 7),
 *             the chip does not. From the third one on running games are put away, from the fourth one on we start without the saved block and leave it alone, and
 *             after the fifth one Owl Watch does not open by itself any more, until the watch was switched off or somebody opens it from the list of games
 *   computer  while a PC has the chip nothing is opened */
#define P_MAGIC  0x53574C4Fu                    /* OLWS */
#define P_CAREFUL 3
#define P_WITHOUT 4
#define P_ENOUGH 5
typedef struct { uint32_t magic, size, count, sum; } SaveHead;
enum { P_ASK, P_OK, P_NEVER };                  /* nobody could read yet, read (or nothing there), leave the files alone */
static int p_state, p_which; static uint32_t p_count, p_sum, p_asked;      /* and in port.c, for our own page: p_saved how many went well since the start, p_bad failed writings in a row  */

static const sy_char *p_path(const char *name)
{
	static const char DIR[] = "e:\\OWL\\"; static sy_char w[40]; int n = 0, i;
	for (; DIR[n]; n++) w[n] = (uint8_t)DIR[n];
	if (!name) n--;                              /* the folder itself */
	for (i = 0; name && name[i] && n < 39; i++) w[n++] = (uint8_t)name[i];
	w[n] = 0; return w;
}
static int p_folder(void) { return sy_attributes(p_path(0)) >= 0 || sy_mkdir(p_path(0)) == 0; }

/* ---------- the block ---------- */
static uint32_t p_size(void) { return ((uint32_t)os_save_size() + 3) & ~3u; }
static int p_head(int which, SaveHead *h)       /* 1: there is a head that could be ours */
{
	uint32_t got = 0; int f, ok; doing(D_READ);
	if ((f = sy_open(p_path(which ? "UHR.B" : "UHR.A"), SY_READ)) <= 0) return 0;
	ok = sy_read(f, h, sizeof *h, &got) == 0 && got == sizeof *h && h->magic == P_MAGIC && h->size == p_size(); doing(D_READ); sy_close(f); doing(D_CORE); return ok;
}
static int p_get(int which, const SaveHead *h)  /* the block into keep.data, 1 if it is whole */
{
	uint32_t got = 0; int f, ok; doing(D_READ);
	if ((f = sy_open(p_path(which ? "UHR.B" : "UHR.A"), SY_READ)) <= 0) return 0;
	ok = sy_seek(f, sizeof *h, 0) == (int)sizeof *h && sy_read(f, keep.data, h->size, &got) == 0 && got == h->size && sum_of(keep.data, h->size) == h->sum; doing(D_READ); sy_close(f); doing(D_CORE); return ok;
}
static int p_read(void)                         /* the newest whole one. 1: it is in the core now */
{
	static SaveHead h[2]; int a = p_head(0, &h[0]), b = p_head(1, &h[1]), i = a && b ? (int32_t)(h[1].count - h[0].count) > 0 : b, k;
	keep.size = 0;                               /* its room is used now */
	for (k = a + b; k > 0; k--, i = !i) if ((i ? b : a) && p_get(i, &h[i])) {
		copy(os_save(), keep.data, h[i].size); p_count = h[i].count; p_sum = h[i].sum; p_which = !i;
		return os_loaded();
	}
	return 0;
}
static void p_write(void)
{
	static SaveHead h; uint32_t done = 0, n = p_size(); int f, ok;
	if (p_state != P_OK || p_bad > 5 || n > SHELF || !b_chip()) return;
	shelf(); if (keep.sum == p_sum) return;
	doing(D_WRITE); if (!p_folder()) { p_bad++; return; }
	h.magic = P_MAGIC; h.size = n; h.count = p_count + 1; h.sum = keep.sum;
	doing(D_WRITE); f = sy_open(p_path(p_which ? "UHR.B" : "UHR.A"), SY_CREATE); if (f <= 0) { p_bad++; return; }
	ok = sy_write(f, &h, sizeof h, &done) == 0 && done == sizeof h; doing(D_WRITE);
	ok = ok && sy_write(f, keep.data, n, &done) == 0 && done == n; doing(D_WRITE);
	ok = sy_close(f) >= 0 && ok; doing(D_CORE);
	if (!ok) { p_bad++; return; }                /* the same file again next time, the good one stays */
	p_bad = 0; p_count++; p_sum = keep.sum; p_which = !p_which; p_saved++;
}
/* ---------- the counter of the faults ---------- */
static uint32_t p_tries(void) { uint32_t v[2] = {0, 0}, got = 0; int f; doing(D_FAULTS); f = sy_open(p_path("START"), SY_READ); if (f <= 0) return 0; if (sy_read(f, v, 8, &got) || got != 8 || v[1] != ~v[0]) v[0] = 0; sy_close(f); doing(D_CORE); return v[0]; }
static void p_tried(uint32_t n)
{
	uint32_t v[2], done; int f; v[0] = n; v[1] = ~n; doing(D_FAULTS);
	if (!p_folder() || (f = sy_open(p_path("START"), SY_CREATE)) <= 0) return;
	doing(D_FAULTS); sy_write(f, v, 8, &done); doing(D_FAULTS); sy_close(f); keep.faults = n; doing(D_CORE);
}
static void p_ask(void)                         /* at the start, and again every second until the chip is ready */
{
	if (p_state != P_ASK || !b_chip()) return;
	if (keep.faults >= P_WITHOUT) { p_state = P_NEVER; return; }
	if (!ST_RESTARTED && (keep.found = p_tries()) != 0) p_tried(0);   /* switched on by hand: counted anew */
	p_state = P_OK; if (p_read() && keep.faults >= P_CAREFUL) os_careful();
}

static int p_may_start(void)                    /* before begin(). 0: not now */
{
	uint32_t n; keep.faults = keep.found = 0; if (!ST_RESTARTED) return 1;     /* switched on by hand */
	if (!b_chip()) return !AUTO->self;           /* nobody can count: only when somebody opens it. By itself it is asked again in a few seconds */
	n = p_tries(); if (n >= P_ENOUGH && AUTO->self) { AUTO->on = 0; if (n == P_ENOUGH) { p_tried(n + 1); l_shut(n + 1); } return 0; }      /* counted first: if the log is what goes wrong, it is not tried again */
	p_tried(n + 1); keep.found = n + 1; return 1;
}
static void p_lasted(void) { if (keep.faults && b_chip()) p_tried(0); }      /* a minute without a fault */

static void saver(void)                         /* in every tick, behind the core */
{
	static int was; if (p_state == P_ASK && ms - p_asked >= 1000 && !finger) { p_asked = ms; p_ask(); if (p_state != P_ASK) { os_dirty(); os_again(); } }
	if (dark && !was) p_write();
	was = dark;
}
