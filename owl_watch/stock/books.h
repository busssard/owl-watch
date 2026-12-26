/* Audiobooks and music inside the original software. The core (core/hoeren.h) says what it wants to hear, the original plays the MP3 files from its storage
 * chip and says where it is. Part of port.c, behind sound.h.
 *
 *   list      the newest LISTE*.BIN in e:\OWL\HOEREN, read in pieces between two pictures, into the memory pool of the original. It stays there
 *   places    ORTE.A and ORTE.B in the same folder, one block each, written in turns. If the watch loses its power while one is written, the other is whole.
 *             Written when the core says so: every 10 seconds of listening and whenever it gets quiet
 *   play      the same function as in the music player of the original, from a place in milliseconds. The original looks for the place by walking through
 *             the file from its beginning, that is why the books are cut into short files
 *   dark      the original plays on. We look every 2 seconds instead of every 5
 *   quiet     when we are covered (call, alarm of the original), closed or switched off, and when somebody else takes the speaker. Then it goes on by itself, see hold
 *   nothing   no folder or no list on a chip that answers: the chip is left alone until a PC had it or our screen is opened again. Files come in no other way
 *   computer  while a PC has the storage chip nothing is opened. The list is read again afterwards */
#define B_PIECE   4096
#define B_TIME    (32768 * 25 / 1000)           /* after 25 ms the next tick goes on */
#define B_MOST    (150u * 1024)                 /* 24 books with pictures have 125 KB */
#define B_AGAIN   30000                         /* ms, when the list could not be read */
#define B_ABSENT(e) ((e) == SY_NO_MORE || (e) == SY_NOT_FOUND || (e) == -19)       /* the search says that there is no file, or (-19) no folder. All others mean that the chip did not answer */
#define B_BLOCK   512
#define B_STUCK   12000                         /* ms without a step forward: the end got lost */
enum { B_LOOK, B_READ, B_READY, B_NONE };
static const sy_char B_FOLDER[] = {'e', ':', '\\', 'O', 'W', 'L', '\\', 'H', 'O', 'E', 'R', 'E', 'N', '\\', 0}, B_LISTS[] = {'L', 'I', 'S', 'T', 'E', '*', '.', 'B', 'I', 'N', 0};
static sy_char b_path[64], b_name[32];
static uint32_t b_later, b_at, b_size, b_token, b_heard, b_asked, b_looked, b_moved, b_free, b_block[B_BLOCK / 4];
static uint32_t b_opened; static int b_absent;    /* t_open at the last look. 1: there is nothing to look for */
static int b_state, b_loaded, b_save, b_which, b_order, b_on, b_loud, b_tries;     /* b_order: what the core has asked for. b_on: it plays. b_free: until then somebody else has the speaker */

static const sy_char *b_file(const char *name, const sy_char *wide)
{
	int n = 0, i; for (; B_FOLDER[n]; n++) b_path[n] = B_FOLDER[n];
	for (i = 0; n < 63 && (wide ? wide[i] : (uint8_t)name[i]); i++) b_path[n++] = wide ? wide[i] : (uint8_t)name[i];
	b_path[n] = 0; return b_path;
}
static int b_chip(void) { return !sy_pc_has_chip() && sy_drive_ready(SY_DRIVE_CARD, 0) == 0; }

/* ---------- places ---------- */
static int b_get(int which)                     /* one block into b_block, 1 if all of it came */
{
	uint32_t got = 0, n = (uint32_t)os_hear_save_size(); int f, ok; doing(D_PLACES); f = sy_open(b_file(which ? "ORTE.B" : "ORTE.A", 0), SY_READ);
	if (f <= 0 || n > B_BLOCK) return 0;
	ok = sy_read(f, b_block, n, &got) == 0 && got == n; sy_close(f); doing(D_CORE); return ok;
}
static int b_take(int which) { if (!b_get(which)) return 0; copy(os_hear_save(), b_block, (uint32_t)os_hear_save_size()); return os_hear_loaded(); }
static void b_places(void)                      /* once after the start. The second number of the block counts the savings */
{
	uint32_t a = b_get(0) ? b_block[1] : 0, b = b_get(1) ? b_block[1] : 0; int first = (int32_t)(b - a) > 0;
	b_loaded = 1; b_which = 0; if (!a && !b) return;
	if (b_take(first)) b_which = !first; else if (b_take(!first)) b_which = first;
}
static void b_write(void)
{
	uint32_t n = (uint32_t)os_hear_save_size(), done = 0; int f;
	if (os_hear_save_now()) b_save = 1;
	if (!b_save || !b_loaded || b_state != B_READY || !b_chip()) return;
	b_save = 0; copy(b_block, os_hear_save(), n); doing(D_PLACES);
	f = sy_open(b_file(b_which ? "ORTE.B" : "ORTE.A", 0), SY_CREATE); if (f <= 0) return;
	doing(D_PLACES); if (sy_write(f, b_block, n, &done) == 0 && done == n) b_which = !b_which;      /* otherwise the same one again, the good one stays */
	doing(D_PLACES); sy_close(f); doing(D_CORE);
}

/* ---------- the list ---------- */
static void b_forget(int free) { os_books(0, 0); if (free && keep.books) sy_free(keep.books, 0, 0, 0); if (free) keep.books = 0; }
static void b_failed(void) { b_forget(1); b_state = B_NONE; b_later = (ms + B_AGAIN) | 1; }
static int b_newest(void)                       /* its name to b_name. The time of a file is in 16 bits for the day and 16 for the hour, as in every FAT */
{
	static sy_entry e; static sy_char w[32]; uint32_t best = 0, t; int i, h = sy_find_first(b_file(0, B_LISTS), 0, 0x18, &e, w, sizeof w), more = h > 0;
	b_name[0] = 0; b_absent = B_ABSENT(h);
	while (more) {
		t = (uint32_t)(e.other[12] | e.other[13] << 8) << 16 | (uint32_t)(e.other[10] | e.other[11] << 8);
		if (!(e.attributes & 0x18) && (!b_name[0] || t >= best)) { best = t; for (i = 0; i < 31 && w[i]; i++) b_name[i] = w[i]; b_name[i] = 0; }
		doing(D_LIST); more = sy_find_next(h, &e, w, sizeof w) == 0;
	}
	if (h > 0) sy_find_close(h);
	return b_name[0] != 0;
}
static void b_list(void)                        /* one step in each tick */
{
	uint32_t from = COUNTER, got, n, size; int f, i, bad = 0;
	if (b_state == B_READY) { if (ms - b_looked >= 1000) { b_looked = ms; if (sy_pc_has_chip()) { b_forget(1); b_state = B_LOOK; } } return; }
	if (b_opened != t_open) { b_opened = t_open; if (b_state == B_NONE) b_state = B_LOOK; }
	if (b_state == B_NONE && b_absent) { if (ms - b_looked >= 1000) { b_looked = ms; if (sy_pc_has_chip()) b_state = B_LOOK; } return; }      /* that only reads a byte in the memory */
	if (finger || page || (b_state == B_NONE && (int32_t)(ms - b_later) < 0) || (b_state != B_READ && ms - b_looked < 500)) return;
	b_looked = ms;
	if (!b_chip()) { b_state = B_LOOK; return; }     /* the PC has it, or no chip: a look twice a second costs nothing */
	if (b_state != B_READ) {
		if (!b_loaded) b_places();
		doing(D_LIST); i = b_newest(); doing(D_CORE); if (!i) { b_failed(); return; }
		b_state = B_READ; b_at = b_size = 0; return;
	}
	doing(D_LIST); if ((f = sy_open(b_file(0, b_name), SY_READ)) <= 0) { b_failed(); return; }
	if (sy_size(f, &size) != 0 || size < 44 || size > B_MOST || size & 3 || (b_at && (size != b_size || sy_seek(f, (int)b_at, 0) != (int)b_at))) bad = 1;
	if (!bad && !b_at) { b_forget(1); b_size = size; if (!(keep.books = sy_alloc(SY_OWL_ID, size, 0, "owl", 2, 1))) bad = 1; }
	while (!bad && b_at < b_size) {
		n = b_size - b_at; if (n > B_PIECE) n = B_PIECE;
		doing(D_LIST); got = 0; if (sy_read(f, (uint8_t *)keep.books + b_at, n, &got) != 0 || got != n) bad = 1;
		b_at += n; if (COUNTER - from > B_TIME) break;
	}
	doing(D_LIST); sy_close(f); doing(D_CORE);
	if (bad) { b_failed(); return; }
	if (b_at >= b_size) { if (os_books(keep.books, b_size)) b_state = B_READY; else b_failed(); }
}

/* ---------- playing ---------- */
static void books_play(void);
static void books_stop(void) { if (b_on) { b_on = 0; b_token++; doing(D_BOOK); sy_sound_stop(); doing(D_CORE); } b_order = 0; }
static void books_done(int result, void *token) /* from the original, in our task */
{
	int order = b_order;
	if (result == SY_SND_GOOD || (uint32_t)(uintptr_t)token != b_token || !b_on) return;
	begin_time(); ms = sy_ms(); b_on = 0; b_token++; b_order = 0;
	if (result == SY_SND_END) { os_hear_end(order, 1); if (open) books_play(); }        /* the next file at once, not only in the next tick */
	else if (result == SY_SND_STOPPED || result == SY_SND_BUSY) b_free = (ms + 3000) | 1;
	else os_hear_end(order, 0);
	end_time();
}
static void books_play(void)
{
	int want = b_state == B_READY && !other_sound() ? os_hear_want() : 0, r; uint32_t at = 0;     /* what ends a bell or a tone comes later in the same tick, and would end us too */
	if (want != b_order) {
		books_stop(); if (!want) return;
		b_order = want; b_heard = os_hear_from(); b_asked = b_moved = ms; b_loud = os_hear_volume();
		if (!b_chip()) { b_state = B_LOOK; b_forget(1); b_order = 0; return; }
		b_on = 1; l_before(); b_on = 0; doing(D_BOOK);
		if (sy_attributes(b_file(os_hear_file(), 0)) < 0) { b_order = 0; os_hear_end(want, 0); return; }
		doing(D_BOOK); b_on = 1; r = sy_play_part(b_path, b_heard, 0, SY_ONCE, 0, books_done, (void *)(uintptr_t)++b_token, SY_VOLUME(b_loud), 4);      /* 4 as in the music player of the original */
		doing(D_CORE); if (r == 0) return;
		b_on = 0; b_order = 0; if (r == SY_SND_BUSY) b_free = (ms + 3000) | 1; else os_hear_end(want, 0);
		return;
	}
	if (!b_on) return;
	if ((r = os_hear_volume()) != b_loud) { b_loud = r; sy_volume(6, SY_VOLUME(r)); }
	if (ms - b_asked < 1000) return;
	b_asked = ms; doing(D_BOOK); r = sy_sound_place(&at); doing(D_CORE);
	if (r == 0 && at != b_heard) { b_heard = at; b_moved = ms; b_tries = 0; os_hear_at(b_order, at); }
	else if (ms - b_moved > B_STUCK) { want = b_order; books_stop(); if (++b_tries > 2) { b_tries = 0; os_hear_end(want, 0); } else b_free = (ms + 1000) | 1; }      /* once more from the last place, twice */
}
static void books(void)                         /* in every tick behind the core and before sound(), so that what stops here cannot stop a bell that has just begun */
{
	if (b_free && (int32_t)(ms - b_free) >= 0) b_free = 0;
	os_hear_hold(page || b_free);
	books_play(); b_write(); b_list();
}
static void books_off(void) { os_hear_hold(1); books_stop(); b_write(); }      /* our screen is left, or the watch is switched off */
