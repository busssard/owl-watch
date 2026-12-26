/* User interface functions of the original software (MAUI 11C, 11CW1352MP, version ...31GAMES_V07_20250814).
 * Facts only: addresses, number and order of arguments. Evidence for every line is in notes/ui.md.
 *
 * Grade in square brackets: A = run in an emulator and seen working, B = read from caller and body, C = likely.
 * All code addresses carry the Thumb bit. Call everything here only from the MMI task (module 0x71), that is from a callback
 * of a screen, a timer, a key or the touch screen. Nothing here may be called from an interrupt. */
#ifndef SYM_UI_H
#define SYM_UI_H
#include <stdint.h>

#define UI_FN(type, addr) ((type)(uintptr_t)(addr))

/* ---- structures ---- */

typedef struct { uint16_t id, size; void *user; } UiEvent;                                      /* [A] head of every event */
typedef struct { uint16_t id, size; void *user; uint8_t key, how; } UiKeyEvent;                 /* [A] id UI_EVT_KEY */
typedef struct { uint16_t group, pad0, screen, pad1; void *user; } UiScreenArg;                 /* [A] what entry and exit get */
typedef struct { int16_t x, y; } UiPoint;                                                       /* [A] passed by value in r0 */

typedef struct {                /* [B] picture layer, 0x144 bytes. The base layer is number 0 */
    uint8_t  index, flags;      /* flags: 1 used, 2 double buffer, 4 memory belongs to somebody else */
    uint16_t pad0;
    uint16_t w, h;              /* +4, +6 */
    uint8_t  format, pad1, bits, key_on;    /* +8 UI_FORMAT_..., +0xA bits of a pixel */
    int32_t  x, y;              /* +0xC, +0x10 place on the glass */
    uint32_t pad2[3];
    uint8_t *pixels;            /* +0x20 */
    uint8_t *pixels2;           /* +0x24 only with double buffer */
    int16_t  clip_x1, clip_y1, clip_x2, clip_y2;    /* +0x28 */
} UiLayer;

typedef void (*UiVoid)(void);
typedef void (*UiScreenFn)(UiScreenArg *);
typedef int  (*UiEventFn)(void *event);
typedef void (*UiPenFn)(UiPoint);
typedef void (*UiTimerFn)(void *arg);

/* ---- screens ---- */

#define UI_GROUP_ROOT   5       /* [A] parent of a normal application */
#define UI_SCREEN_FULL  2       /* [A] kind of screen, last argument of ui_screen_enter */

/* Free numbers for our group, screens and timers. No instruction in the image loads a number from 0xEE00 to 0xEEFF. [B] */
#define UI_OWL_GROUP    0xEE00
#define UI_OWL_SCREEN   0xEE01
#define UI_OWL_TIMER    0xEE10

/* group = ui_group_create(UI_GROUP_ROOT, id, proc or 0, user): returns the id. [A] */
#define ui_group_create     UI_FN(uint16_t (*)(uint16_t parent, uint16_t id, UiEventFn proc, void *user), 0x10083E49)
/* flag 1: the group closes itself when its last screen is closed, 0: it stays. [A] */
#define ui_group_enter      UI_FN(uint16_t (*)(uint16_t id, int flag), 0x1007B5AD)
#define ui_group_close      UI_FN(int (*)(uint16_t id), 0x100893B5)                             /* [A] */
#define ui_group_present    UI_FN(int (*)(uint16_t id), 0x100756DD)                             /* [A] */
/* First start of a screen. Calls entry at once if the group is on top, otherwise as soon as it comes to the top. [A] */
#define ui_screen_first     UI_FN(void (*)(uint16_t group, uint16_t screen, UiScreenFn entry, void *user), 0x1006BCBB)
/* First thing to call inside entry. 0 = do not draw, leave at once. leave is called when something covers us or we close.
 * entry is called again when we are back. [A] */
#define ui_screen_enter     UI_FN(int (*)(uint16_t group, uint16_t screen, UiScreenFn leave, UiScreenFn entry, int kind), 0x1007B505)
#define ui_screen_close     UI_FN(int (*)(uint16_t group, uint16_t screen), 0x1007A299)         /* [A] */
#define ui_screen_active    UI_FN(uint16_t (*)(void), 0x1006BB55)                               /* [A] number of the screen on top */
/* 1 while entry only has to paint the picture behind a popup: no timers, keys or touch then. [B] */
#define ui_screen_only_paint UI_FN(int (*)(void), 0x1006BADB)

/* ---- picture ---- */

#define UI_LCD_W 240
#define UI_LCD_H 284
#define UI_FORMAT_RGB565 2      /* [A] red in the high bits, low byte first in memory */

#define UI_BASE_LAYER ((volatile UiLayer *)0xF00D049Cu)     /* [A] 240 x 284, RGB565, no double buffer */
#define UI_BASE_PIXELS_NOW 0x00042560u                      /* [A] what UI_BASE_LAYER->pixels holds, room 0x21C00. Not cached */

#define ui_gdi_lock         UI_FN(UiVoid, 0x1008F6A1)                                           /* [B] may be nested */
#define ui_gdi_unlock       UI_FN(UiVoid, 0x1008F7AD)                                           /* [B] */
#define ui_blt_wait         UI_FN(UiVoid, 0x100741D9)                                           /* [B] wait until the last picture is out */
#define ui_layer_base       UI_FN(int (*)(void **layer), 0x1008422D)                            /* [A] */
#define ui_layer_push       UI_FN(void (*)(void *layer), 0x1006768D)                            /* [A] make active, remember the old one */
#define ui_layer_pop        UI_FN(UiVoid, 0x1006766D)                                           /* [A] */
#define ui_layer_pixels     UI_FN(int (*)(uint8_t **p), 0x1006B6B5)                             /* [A] of the active layer */
#define ui_layer_size       UI_FN(int (*)(int32_t *w, int32_t *h), 0x1006B689)                  /* [A] of the active layer */
#define ui_layer_noclip     UI_FN(UiVoid, 0x1007FC21)                                           /* [B] of the active layer */
/* A layer around memory of our own, size in bytes. The screen engine reads mem itself: give the uncached address (0x00..., not
 * 0xF0...) and empty the cache before ui_blt if you draw through 0xF0.... [A] */
#define ui_layer_wrap       UI_FN(int (*)(int format, int x, int y, int w, int h, void **layer, void *mem, uint32_t size), 0x10079403)
#define ui_layer_free       UI_FN(int (*)(void *layer), 0x1007A46D)                             /* [B] */
/* Which layers make up the picture, lowest first, 0 for none. ui_blt sends the layers set here. [A] */
#define ui_layer_show       UI_FN(int (*)(void *l0, void *l1, void *l2, void *l3), 0x1006C965)
#define ui_layer_show_base  UI_FN(UiVoid, 0x100C07ED)                                           /* [B] only the base layer again */
/* Send a part of the picture to the glass, corners included. Starts the screen engine and comes back, the next call waits for the
 * end of the one before. Sends nothing while the glass sleeps. [A] */
#define ui_blt              UI_FN(int (*)(int x1, int y1, int x2, int y2), 0x1008BFFD)
/* Nested lock against flushing: while it is held ui_blt sends nothing and only remembers the area. Always call in pairs. [B] */
#define ui_blt_lock         UI_FN(UiVoid, 0x1006BD65)
#define ui_blt_unlock       UI_FN(UiVoid, 0x1006BD7D)

/* ---- touch ---- */

/* Set these after ui_screen_enter. They are lost when the screen changes. x 0..239, y 0..283.
 * The software takes 7 off y before it calls us (less near the bottom), see ui_pen_raw_y. [A] */
#define ui_pen_down         UI_FN(void (*)(UiPenFn), 0x10369011)                                /* [A] */
#define ui_pen_up           UI_FN(void (*)(UiPenFn), 0x1036901D)                                /* [A] */
#define ui_pen_move         UI_FN(void (*)(UiPenFn), 0x10369005)                                /* [A] */
#define ui_pen_long         UI_FN(void (*)(UiPenFn), 0x1035A5A1)                                /* [B] finger stays, about 0.6 s [C] */
#define ui_pen_repeat       UI_FN(void (*)(UiPenFn), 0x10354B1D)                                /* [B] */
#define ui_pen_abort        UI_FN(void (*)(UiPenFn), 0x10354B11)                                /* [B] treat like up outside */

/* ---- button ---- */

#define UI_KEY_BUTTON   18      /* [A] the round button (power key) arrives as the END key ... */
#define UI_KEY_BACK     11      /* [A] ... or as this one while certain original menus are open below us, the list of games too. Serve both */
#define UI_KEY_DOWN     0       /* [A] */
#define UI_KEY_UP       1       /* [A] */
#define UI_KEY_LONG     2       /* [A] after 2.5 s [B]. Nothing set for UI_KEY_BUTTON: the software switches the watch off */
#define UI_KEY_REPEAT   3       /* [B] */
#define UI_EVT_KEY      0x22    /* [B] event that a key function of a screen gets */

#define ui_key_set          UI_FN(void (*)(UiVoid fn, uint16_t key, uint16_t how), 0x1037D395)  /* [A] set after ui_screen_enter */
/* One function for all keys of a screen, asked before everything else (tables, "go home", power off). Set it after ui_screen_enter,
 * each time. It gets a UiKeyEvent, first with id UI_EVT_KEY_FIRST. Return 1 there for keys 18 and 11 and the event ends with us,
 * so a long press must then call ui_power_off itself. Without it the button goes home while group 0x9639 (start) is open. [A] */
#define UI_EVT_KEY_FIRST 0x21
#define ui_screen_key_proc  UI_FN(void (*)(uint16_t group, uint16_t screen, UiEventFn proc), 0x1006B3DD)
#define ui_button_pressed   UI_FN(int (*)(void), 0x100601E1)                                    /* [A] reads the pin, works any time */

/* Switch the watch off with the normal goodbye. Every new screen gets this as its long press function until we set our own. [B] */
#define ui_power_off        UI_FN(void (*)(int reason), 0x1036C509)                             /* reason 0 */

/* ---- time ---- */

/* Named timer, runs once, milliseconds. Starting it again restarts it. fn gets the number of the timer as argument. */
#define ui_timer_exact      UI_FN(void (*)(uint16_t id, uint32_t ms, UiTimerFn fn), 0x103E5275) /* [A] wakes the chip in time: animation */
#define ui_timer            UI_FN(void (*)(uint16_t id, uint32_t ms, UiTimerFn fn), 0x10378AD9) /* [A] may be late in standby, saves power */
#define ui_timer_stop       UI_FN(void (*)(uint16_t id), 0x1037D5B9)                            /* [A] */
#define ui_ticks            UI_FN(uint32_t (*)(void), 0x1008D551)                               /* [B] kernel ticks, 4.615 ms each */

/* ---- light ---- */

#define UI_LIGHT_ALWAYS 0
#define UI_LIGHT_SHORT  1       /* off again after the time from the settings */
#define ui_light_on         UI_FN(void (*)(int how), 0x1037A549)                                /* [B] also wakes the glass */
#define ui_light_release    UI_FN(UiVoid, 0x1037286D)                                           /* [B] end of UI_LIGHT_ALWAYS */
#define ui_light_off_now    UI_FN(UiVoid, 0x103FA5E9)                                           /* [B] */
/* The level that UI_LIGHT_... uses, 1 to 5, kept by the original settings. [B] */
#define UI_LIGHT_LEVEL      (*(volatile uint8_t *)(*(volatile uint32_t *)0xF008C92Cu + 5))
#define UI_LIGHT_STATE      (*(volatile uint8_t *)(*(volatile uint32_t *)0xF008C92Cu + 3))      /* [B] 0 off, 1 dimmed, 2 on */

/* ---- places to start us ---- */

/* Table entry of the home screen, normal flash, not packed. Holds the function that fills the home object. [A]
 * Put our own function here. It gets the object, calls UI_HOME_INIT(obj) and may then replace the functions below. */
#define UI_HOOK_HOME        0x1012FC3Cu
#define UI_HOOK_HOME_OLD    0x1040A241u
typedef struct UiHome {
    int16_t  kind;              /* 0 */
    uint16_t pad0;
    uint16_t parent, group;     /* +4, +6 [A] numbers of the groups, group holds the home screen */
    uint32_t pad1[0x78 / 4];
    void (*init)(struct UiHome *, uint16_t parent);     /* +0x80 [A] makes the group */
    void (*start)(struct UiHome *);                     /* +0x84 [A] opens the home screen 0x6D40 */
    void (*close)(struct UiHome *);                     /* +0x88 [B] */
    void (*paint)(struct UiHome *);                     /* +0x8C [A] inside the entry of the home screen, every time it opens */
    void (*left)(struct UiHome *);                      /* +0x90 [A] something covers the home screen: stop timers */
    void (*update)(struct UiHome *);                    /* +0x94 [A] right after paint, and [B] when the network name changes */
    void (*going_home)(struct UiHome *);                /* +0x98 [B] ui_home_show was called while we are covered */
} UiHome;
#define ui_home_init        UI_FN(void (*)(UiHome *), UI_HOOK_HOME_OLD)
#define UI_HOME_GROUP       0x6D3F
#define UI_HOME_SCREEN      0x6D40
#define ui_home_show        UI_FN(UiVoid, 0x1037A461)                                           /* [B] close everything above, go home */
#define ui_home_active      UI_FN(int (*)(void), 0x103759E1)                                    /* [A] */
#define ui_main_menu        UI_FN(UiVoid, 0x10411661)                                           /* [B] the original main menu */

/* First entry of the list of 31 games, normal flash. A function without arguments. [A] Best place for the first tests:
 * the original home screen and menus stay as they are and our program is "game number 1". */
#define UI_HOOK_GAME        0x101C0D1Cu
#define UI_HOOK_GAME_OLD    0x1042B085u
#define UI_GAME_TABLE       ((const uint32_t *)0x101C0D1Cu)     /* 31 functions, ends before 0x101C0D98 */
#define UI_GAME_NAMES       ((const uint16_t *)0x101C0CDCu)     /* 31 numbers of names or pictures, same order [C] */

/* The touch value before the original software took off 7 (exact for y below 262, else within 1). [A] */
static inline int ui_pen_raw_y(int y) { return y < 262 ? y + 7 : (2 * y + UI_LCD_H + 1) / 3; }

#endif
