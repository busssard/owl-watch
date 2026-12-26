/* Owl Watch core. No operating system, no libc, no floating point.
 * The same files build for the browser simulator and for the watch. */
#ifndef OWL_H
#define OWL_H
#include <stdint.h>
#include "teile.h"

#define W 240                       /* the pages are made for 240 x 240, x to the right, y down */
#define H 240
#define TOP 22                      /* the glass of the A23 shows 240 x 284: 22 rows more above (y from -22) and below (y up to 261) */
#define GLASS_H (H + 2 * TOP)

typedef struct { uint16_t off; uint8_t w, h; int8_t x, y; uint8_t adv; } Glyph;      /* off: where its points begin in data, packed, see tools/make_font.py */
typedef struct { const uint8_t *data; const Glyph *g; int cap; } Font;
extern const Font F14, F18, F26, F44;
extern const int16_t SIN90[91];

#define RGB(h) ((uint16_t)((((h) >> 8) & 0xF800) | (((h) >> 5) & 0x07E0) | (((h) >> 3) & 0x001F)))

/* gfx.c, positions marked 16 are in sixteenths of a pixel */
#ifndef SHEETS
#define SHEETS (MIT_SCHIEBEN ? 3 : 1)      /* pictures of 136 KB each. 2 are enough where memory is short: then only the next page is drawn beforehand */
#endif
extern uint16_t sheets[SHEETS][W * GLASS_H], (*sheet)[W * GLASS_H];     /* this page, and the ones in front of and behind it */
#define glass (*sheet)             /* the picture all drawing goes to */
#define fb (glass + TOP * W)         /* row 0 of the pages. All drawing stops at the edge of the glass, not of the page */
void rect(int x, int y, int w, int h, uint16_t c);
void rrect(int x, int y, int w, int h, int r, uint16_t c);
void disc(int cx, int cy, int r, uint16_t c);
void line16(int x0, int y0, int x1, int y1, int thick16, uint16_t c);
void line(int x0, int y0, int x1, int y1, int thick, uint16_t c);
void poly(const int16_t *xy, int n, uint16_t c);
void ellipse(int cx, int cy, int rx, int ry, uint16_t c);
void bands(void);                    /* repeats the rows 0 and 239 above and below */
void points(const uint8_t *q, int w, int bits, const uint32_t *pal, int x0, int y0, int x1, int y1);
int  text(int x, int cy, const char *s, const Font *f, uint16_t c, int align); /* 0 left, 1 centre, 2 right */
int  text_w(const char *s, const Font *f);
void text_big(int cx, int cy, const char *s, const Font *f, int q, uint16_t c);      /* centred, q eighths as large */
int  isin(int deg);
int  icos(int deg);

int  wrap(int x, int y, int w, int lh, const char *s, const Font *f, uint16_t c); /* centred, returns the number of lines */

/* What the hardware layer calls. This is the whole interface. */
extern const uint32_t INHALT[];       /* the content that is built in */
int       os_content(const void *data, uint32_t room);   /* newer content, must stay in memory. Call it before os_init() */
void      os_init(uint32_t seed);
void      os_tick(uint32_t local_seconds_since_2000, uint32_t ms);
void      os_touch(int x, int y, int down);   /* x 0 to 239, y -22 to 261. Call again with down = 1 while the finger moves */
void      os_home(int down);         /* the round button: 1 pressed, 0 let go. 2: held for two seconds already, for a press that has only woken the glass until then */
int       os_dirty(void);            /* 1 when the frame buffer has changed */
int       os_area(int *x, int *y, int *w, int *h);   /* after os_dirty(): a part that has changed, so that only this has to be sent. Call it until it gives 0. y can be -22 to 261 */
void      os_again(void);            /* somebody else has painted over the picture: draws it once more */
uint16_t *os_fb(void);               /* the upper edge of the glass, 240 x 284. Row y of an area is row y + 22 here */
/* Pages that move with the finger. Call os_shift() after every os_tick(): 1 while something moves. Then the glass shows the rows from *row on in a strip of
 * pages, instead of what os_dirty() has. 0: all is as always, and the page that is there now begins at row 0 again */
int       os_shift(int *row);
const uint16_t *os_line(int row);    /* the 240 pixels of one row of the strip */
uint16_t *os_spare(void);            /* room for one whole picture, free while nothing moves */
void      os_touch_at(int x, int y, int down, uint32_t ms);   /* os_touch() with its time, same clock as os_tick(). Better when sending takes long */
uint8_t  *os_save(void);             /* settings and today's log, to keep in flash */
int       os_save_size(void);
int       os_loaded(void);           /* call after writing os_save(): 1 if it was valid */
int       os_alarm(void);            /* 0 quiet, 1 ring softly, 2 ring loudly (motor and speaker) */
int       os_note(void);             /* 0 quiet, otherwise a note in Hz that should sound softly now, without the motor: the police car of Mastermind. An alarm goes first. 0 too while os_sound() is asked */
int       os_level(void);            /* how light the glass shall be, in ten thousandths of full light, 17 to 10000. The parents have two sliders, one for the day and one for the clock at night */
int       os_light(void);            /* the same in large steps, 1 to 3, and 0 for the clock at night */
void      os_dark(int dark);         /* 1 as soon as the glass is off, 0 when it is on again: the core goes back to the clock, except while something rings, talks or records */
int       os_torch(void);            /* 1 while the page Licht is open and its switch "Lampe" is on: the lamp of the watch, if it has one */
int       os_shines(void);           /* 1 while one of the two switches there is on: then the glass should stay on for 5 minutes after the last touch, and the page switches both off */
int       os_fokus(void);            /* 1 while the focus runs: then the hardware layer offers no other way out than switching off, see fokus.h */
int       os_off_now(void);          /* 1 once: a short press of the button, switch the light of the glass off now. Then tell it with os_dark(1). Ask after every os_tick(). Hardware that cannot do it does not ask, then the button leads one page back or to the menu */
int       os_wake(void);             /* 1 while a page is there that has come by itself and should be seen, a sip of water: when it turns 1 switch the light of the glass on, once. An alarm and a call do not say it here */
int       os_chime(void);            /* 1 once: a single soft stroke of a bell, for hardware that does not fetch os_sound() */
int       os_long_light(void);       /* 1 where a child looks for a long time without touching: painting, a question, dice, a running timer. Then the glass should stay on longer */
uint32_t  os_new_time(void);         /* not 0 when a parent has just set the clock */
void      os_camera(int present);    /* 1 if the hardware layer can deliver pictures */
int       os_camera_side(void);      /* which camera the child wants to see: 0 the one that looks away, 1 the one that looks at the child */
void      os_voice(int present);     /* 1 if the hardware layer can record and play memos, + 2 if it can hand over samples for the piano, see os_record() */
void      os_voice_over(int good);   /* 1: the memo was played to its end. 0: recording or playing did not work, nothing is kept */
void      os_back_time(uint32_t ms); /* so long after the glass went dark waking leads back to the page that was open. 0, as after the start of the program: always to the clock */
int       os_where(void);            /* the number of the page that is open, and whether a game is thinking: only for the log of the faults, see stock/protokoll.h */
int       os_thinks(void);
void      os_restarts(uint32_t n, uint32_t since);   /* how often the watch had to start again by itself, since when (seconds since 2000). The parents see it under "Akku" */
void      os_careful(void);          /* after several faults in a row, behind os_loaded(): puts running games and the picture on the clock away, keeps the rest */
int       os_voice_state(void);      /* 0 quiet, 0x100 + place: record there, 0x200 + place: play it, 0x300: record for the piano, see os_record() */
void      os_steps(uint32_t total);  /* running total of the motion sensor */
int       os_wants_shake(void);      /* 1 while the dice are on the screen: only then the sensor must be watched */
void      os_motion(int x, int y, int z, uint32_t ms);   /* measured acceleration in thousandths of g, x right, y down, and the time in ms as in os_tick(). While os_wants_shake() every 20 to 40 ms, in order, also while a picture is being sent: the dice fly with it, however slow the screen is */
void      os_shake(void);            /* the watch was shaken, for hardware that cannot tell more */
void      os_battery(int percent, int plugged);   /* percent below 0: unknown. Call it about once a second, the core makes a slow average of it */
const char *os_name(void);           /* the name that the parents gave the watch, can be empty */


/* Audiobooks and music. The core decides what is played, from where, how loud and for how long, the hardware layer only plays it and says where it is */
int         os_books(const void *list, uint32_t room);   /* LISTE.BIN of tools/hoerbuch.py, at a multiple of 4, must stay in memory. 1 if it is whole. Before this memory is changed: os_books(0, 0) */
int         os_hear_want(void);                /* 0 quiet, otherwise the number of an order. A new number: stop, then play os_hear_file() from os_hear_from() */
const char *os_hear_file(void);                /* in the folder of the books: "KATZE3A7\\004.MP3" */
uint32_t    os_hear_from(void);                /* milliseconds from the beginning of this file */
int         os_hear_volume(void);              /* 1 to 16, ask again and again: it gets softer before the end */
void        os_hear_at(int order, uint32_t ms);     /* the real place in the file, about once a second. Only this counts as heard */
void        os_hear_end(int order, int how);        /* 1 the file is at its end, 0 it cannot be played. Ask os_hear_want() right after it, the next file may follow */
void        os_hear_hold(int on);              /* 1 when the original software needs the speaker, covers us or is about to switch off, 0 when it is over: the book goes on */
int         os_hear_save_now(void);            /* 1 once: write os_hear_save() down now. At least every 10 seconds of listening, so it is a small block by itself */
uint8_t    *os_hear_save(void);                /* places, time of today and the settings for listening. Less than 512 bytes, with its own check sum */
int         os_hear_save_size(void);
int         os_hear_loaded(void);              /* after writing it back, behind os_init() and os_loaded(): 1 if it was valid */

int       os_lights_off(void);       /* 1: switch the light of the glass off now, the breathing goes on without it. A touch, the button or os_dark(0) ends that */

/* Sound. The core makes every sample, the hardware layer fetches them in blocks of any length: 16 bit, one channel. */
void      os_sound_rate(int hz);     /* 8000 or 16000 samples a second. Once after os_init(). 0 or never: no speaker, then nothing waits for a sound */
int       os_sound(int16_t *to, int n, uint32_t at, uint32_t heard);
	/* writes the samples at, at + 1 ... at + n - 1. heard: number of the sample that leaves the speaker just now. The numbers go on with the time, in silence
	 * too (for example ms * 8), and may begin anywhere. Ask in every tick, right after os_tick(), with n 0 if there is room for none. It gives
	 *   0  silent from here on, the speaker may be switched off
	 *   1  there is more to come
	 *   2  something has begun: fetch again whatever has not been heard yet, from the nearest number that can still be changed. The same number gives the
	 *      same sample as before, so the new part fits to the old one without a click. Who cannot do that goes on as with 1, it only comes later
	 *   3  the same, but something has only ended */
uint32_t  os_sound_gap(uint32_t from, uint32_t to, int silence);   /* the latest number between from and to where a silence of so many samples begins, 0: none is known. For who can only play whole pieces */
int       os_tone(int *hz);          /* instead of os_sound(), for hardware that knows only one plain tone: 0 silent, 1 soft, 2 loud */
void      os_record(const int16_t *v, int n);      /* the microphone, 8000 samples a second, while os_voice_state() was 0x300 (at most two seconds) or all at once after it. n 0: that was all */
uint8_t  *os_tape(int *bytes, int *fresh);         /* the recorded voice, 8 KB, checks itself. Keep it apart from os_save(): write it to a file when fresh is 1, read it back to this place before the first os_tick() */

/* Watch faces from the pictures on the storage of the watch, see bilder.h. Without these calls there are only the built in ones */
#define OS_PICTURES 64
void        os_picture_room(void *two, uint32_t each);   /* at the start: memory for two files. A larger file cannot be shown */
void        os_picture_there(int n, int yes);            /* which ones this watch has. n below 0: all of them */
const char *os_picture_file(int n);                      /* path without the letter of the drive */
int         os_picture_want(uint8_t **to);               /* which one is needed now, and where its file must be put. -1: none. Ask it again and again */
void        os_picture(int n, const uint8_t *from, uint32_t size);     /* the file lies there now. size 0: it cannot be read */

/* Telephone. The core decides who may be called and for how long, the hardware layer only carries it out. */
void        os_phone(int present);             /* 1 only if calls really work: without it nothing of the telephone is shown */
int         os_call_want(void);                /* 0 no call: hang up or refuse, 1 dial os_call_number(), 2 talk: answer the incoming call, 3 it rings, the child has not decided yet */
const char *os_call_number(void);              /* always +49151..., from the saved contacts */
void        os_call_event(int what);           /* 1 connected, 2 ended by the other side, 3 not reached */
int         os_call_incoming(const char *number);   /* 1 shown to the child, 0 unknown or not now: reject it */
int         os_call_known(const char *number);      /* the same question without showing anything, for the time when somebody else has the glass */
int         os_call_allowed(const char *number);    /* the last look before dialling: 1 only for a whole number of the saved contacts that is no emergency number, during SOS only for those marked "immer" */
int         os_sos(void);                           /* 1 while SOS counts down or calls */
int         os_parents(void);                       /* 1 while a page behind the PIN is open */
#endif
