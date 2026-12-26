/* System functions of the original software (MAUI 11C, 11CW1352MP, version ...31GAMES_V07_20250814): files, memory, clock, motor, light,
 * battery, motion sensor, sound, recording, camera. Facts only: addresses, number and order of arguments, no vendor code.
 * Evidence for every line and the open points: notes/system.md
 *
 * Grade in square brackets: A = run in an emulator and seen working, B = read from caller and body, C = likely.
 * "A up to the message" means: our call was run and the message it sends to another task was seen, the other task was not run.
 *
 * All code addresses carry the Thumb bit. Call everything from the MMI task (screen, timer, key, touch callback) unless a line
 * says something else. The MMI task has only 6144 bytes of stack: keep paths and buffers out of the stack. */
#ifndef SYM_SYSTEM_H
#define SYM_SYSTEM_H
#include <stdint.h>

#define SY_FN(type, addr) ((type)(uintptr_t)(addr))

typedef uint16_t sy_char;       /* paths are 16 bit characters, end with 0, back slashes: e:\owl\content.bin */

/* ---------- files: all [A], run against test disks. Below 0 is always an error ---------- */

#define SY_DRIVE_CARD   'e'     /* the storage chip HXSD04G. The software sees it as a memory card */
#define SY_DRIVE_USER   'c'     /* 20 KB in the flash, only 15 KB for files, shared with the vendor */
#define SY_DRIVE_SYSTEM 'z'     /* 112 KB in the flash: IMEI and calibration. Never write there */

enum {                          /* flags of sy_open */
    SY_RW = 0, SY_READ = 0x100, SY_SHARED = 0x200,
    SY_CREATE = 0x10000,        /* open or create */
    SY_NEW = 0x20000            /* create, empty it if it is there */
};
enum {                          /* errors seen */
    SY_NO_MORE = -6,            /* end of a search */
    SY_NOT_FOUND = -9, SY_EXISTS = -36, SY_NOT_ALLOWED = -45    /* write to a file opened with SY_READ */
};

#define sy_open         SY_FN(int (*)(const sy_char *path, uint32_t flags), 0x1008C9CD)                 /* handle > 0 */
#define sy_read         SY_FN(int (*)(int f, void *to, uint32_t n, uint32_t *done), 0x1008210D)         /* 0 good. End of file: 0 and *done smaller */
#define sy_write        SY_FN(int (*)(int f, const void *from, uint32_t n, uint32_t *done), 0x10081C41) /* 0 good */
#define sy_close        SY_FN(int (*)(int f), 0x1008D2BD)
#define sy_seek         SY_FN(int (*)(int f, int offset, int from), 0x10083AF1)     /* from: 0 start, 1 here, 2 end. Returns the new place */
#define sy_size         SY_FN(int (*)(int f, uint32_t *size), 0x10089769)
#define sy_tell         SY_FN(int (*)(int f, uint32_t *place), 0x1006B25F)
#define sy_mkdir        SY_FN(int (*)(const sy_char *path), 0x100BC255)             /* one level at a time */
#define sy_delete       SY_FN(int (*)(const sy_char *path), 0x1007F7A9)
#define sy_rename       SY_FN(int (*)(const sy_char *old, const sy_char *new_full_path), 0x100BDF39)
#define sy_attributes   SY_FN(int (*)(const sy_char *path), 0x100BB4DD)             /* 0x10 folder, 0x20 file, below 0: not there */

typedef struct {                /* one entry as FAT stores it, 32 bytes */
    char     name8_3[11];
    uint8_t  attributes;
    uint8_t  other[16];
    uint32_t size;
    uint32_t own[5];            /* the original writes 52 bytes [A], these are numbers for itself (0x1008CBFA, 0x1008CC22 to 0x1008CC32) */
} sy_entry;
#define sy_find_first   SY_FN(int (*)(const sy_char *pattern, uint32_t with, uint32_t without, sy_entry *e, sy_char *name, uint32_t name_bytes), 0x100BAE51)
#define sy_find_next    SY_FN(int (*)(int h, sy_entry *e, sy_char *name, uint32_t name_bytes), 0x100B74EF)
#define sy_find_close   SY_FN(int (*)(int h), 0x100BA77D)

#define sy_drive_ready  SY_FN(int (*)(int letter, int what), 0x1008DA49)            /* what 0. 0 good. Ask before every use of the card */
#define sy_pc_has_chip  SY_FN(int (*)(void), 0x10367365)                            /* [A] 1 while a PC has the storage chip as a disk. Then all our files are closed, open none. notes/usb.md */
#define sy_get_drive    SY_FN(int (*)(int kind, int number, int otherwise), 0x1006B6AD)  /* (0x10,1,1) gave 'E', (8,2,0x18) gave 'C' */

/* ---------- memory: [A] ----------
 * One pool of 0x20DDAC bytes (2.1 MB) at 0xF01A2B40 for all applications, camera and games. A block stays until it is freed. */
#define SY_POOL         0xF01A2B40u
#define SY_POOL_SIZE    0x0020DDACu
#define SY_OWL_ID       0xEEEE  /* any number that nobody registered: then nobody is asked to give the memory back */

/* picture = 0: normal memory, address 0xF0...... picture = 1: the same memory at its address without cache (0x00......), for buffers
 * that hardware reads. at_end = 1: from the end of the pool, good for blocks that stay for ever. Not filled with zeros. 0 = no room */
#define sy_alloc        SY_FN(void *(*)(uint32_t id, uint32_t size, int picture, const char *file, int line, int at_end), 0x10074C2D)
#define sy_free         SY_FN(void (*)(void *p, int, int, int), 0x10075A99)         /* the other three: 0 */
#define sy_largest      SY_FN(uint32_t (*)(void), 0x100B6E89)                       /* largest block that is free now */
#define sy_uncached     SY_FN(void *(*)(void *p), 0x1006B601)                       /* [B] address without cache of a normal block */

/* ---------- clock ---------- */

typedef struct { uint16_t year; uint8_t month, day, hour, minute, second, weekday; } sy_time;   /* [A] weekday 0 = Sunday */
#define sy_time_get     SY_FN(void (*)(sy_time *t), 0x10377A99)                     /* [A] */
/* [A up to the message] Also tells the vendor's alarms and displays. The clock changes a moment later. Weekday is worked out. Year 2000 to 2127 */
#define sy_time_set     SY_FN(void (*)(const sy_time *t), 0x10370625)
#define sy_weekday      SY_FN(int (*)(int year, int month, int day), 0x1036A43F)    /* [A] as part of the call above */
#define sy_ms           SY_FN(uint32_t (*)(void), 0x103350F5)                       /* [B] milliseconds since the start, steps of 4.6 ms */

/* ---------- motor and light ---------- */

/* Works at once, any task. 6 = motor (0 off, 1 on) [A]. 0 = light of the screen, 0 to 5, each step 20 percent [A in two halves] */
#define SY_PART_LIGHT   0
#define SY_PART_MOTOR   6
#define sy_part         SY_FN(int (*)(int part, int level), 0x1008AC01)
/* The same through the phone task, as the vendor's screens do it. [A up to the message] */
#define sy_part_ask     SY_FN(void (*)(int part, int level), 0x10378FB1)
#define sy_light_on     SY_FN(void (*)(int mode), 0x1037A549)       /* [B] 0 = on until told otherwise, 1 = on for the usual time */
#define sy_light_timer  SY_FN(void (*)(void), 0x1037286D)           /* [B] ends mode 0: the usual time starts now */

/* ---------- battery ---------- */

#define SY_BATTERY_PERCENT  0xF010D3A8u                             /* [A] byte, 0 = not measured yet, then 10 to 100 */
#define sy_battery_ask  SY_FN(void (*)(int stop), 0x103706D1)       /* [B] call with 0 once a minute, measures every third time. The vendor does it too */
#define sy_plugged      SY_FN(int (*)(void), 0x1030ABC1)            /* [A] 1 = cable */
#define sy_charge_state SY_FN(int (*)(int what), 0x1030290D)        /* [A] what 1: is it charging, 7: is it full */
#define sy_battery_bars SY_FN(int (*)(void), 0x102EF739)            /* [A] rough level from the charger driver, 7 = full */

/* ---------- motion sensor ---------- */

/* Asks the chip over I2C, 9 bytes at 400 kHz. x, y, z in counts, the direction is that of the chip. Returns 1 always, zeros if the sensor is
 * switched off in the software. This is what the vendor's games with shaking call. [A with a simulated chip] */
#define sy_motion       SY_FN(int (*)(int16_t *x, int16_t *y, int16_t *z), 0x10356745)
#define sy_motion_on    SY_FN(int (*)(int on), 0x1030ABA5)          /* [B] the step counter of the vendor switches it on at the start */
#define SY_MOTION_KIND  0xF00F5E9Du                                 /* [A] byte: 1 QMA6981, 2 QMA7981, 3 QMA6100, 0 nobody answered */
#define SY_MOTION_CHIP  0xF00F5E9Cu                                 /* [A] byte: chip number read at the start */
#define SY_MOTION_1G    0xF00F5EA0u                                 /* [A] 16 bit: counts for 1 g of kinds 1 and 2 (64 and 2048) */
#define SY_MOTION_1G_K3 0xF00F5EBCu                                 /* [A] 16 bit: the same for kind 3 (2048) */

#define sy_steps_chip   SY_FN(int (*)(uint32_t *steps), 0x103CF7FD) /* [A with a simulated chip] counter in the chip. 1 good */
#define sy_steps_today  SY_FN(uint32_t (*)(int zero), 0x1036CA35)   /* [B] argument 0: steps of today as the vendor shows them */

/* ---------- sound ---------- */

enum {                          /* kinds of sound */
    SY_SND_AMR = 3, SY_SND_MP3 = 5, SY_SND_PCM8K = 7, SY_SND_WAV = 13, SY_SND_MIDI = 17
};
enum { SY_LOOP = 1, SY_ONCE = 2 };     /* [A] emu/books.py: with 1 a file begins again for ever and no end is reported, with 2 comes SY_SND_END. Until 25 December 2026 they stood here the wrong way round */
#define SY_SPEAKER      6       /* what the vendor's games use. 4 is used by the downloaded games */
#define SY_VOLUME(n)    (0xC0 | (n))    /* n 0 to 16 */

enum {                          /* results that the callback gets [A] */
    SY_SND_GOOD = 0, SY_SND_FAILED = -9001, SY_SND_BUSY = -9002, SY_SND_DISK_FULL = -9003,
    SY_SND_END = -9005,         /* played to its end */
    SY_SND_STOPPED = -9006      /* stopped, or somebody else needs the speaker (a call) */
};
typedef void (*sy_sound_done)(int result, void *user);

/* Return 0 = started. [A up to the message] */
#define sy_play_file    SY_FN(int (*)(const sy_char *path, int how, void *zero, sy_sound_done done, void *user, int volume, int speaker), 0x1036EF03)
#define sy_play_memory  SY_FN(int (*)(const void *data, uint32_t size, int kind, int how, sy_sound_done done, void *user, int volume, int speaker), 0x103A9ABD)
#define sy_sound_stop   SY_FN(int (*)(void), 0x10378709)            /* [B] stops playing and recording */
#define sy_volume       SY_FN(void (*)(int kind, int volume), 0x1037593D)   /* [B] while it plays: kind 6, SY_VOLUME(n) */

/* For long files. Places in milliseconds. A jump walks through the MP3 file frame by frame in steps of 2 KB from its beginning, so keep files short.
 * The walk (0x103FB584) and the MP3 decoder (0x1033CF4C) were run in the emulator with files of tools/hoerbuch.py: right frame, same sound as ffmpeg [A] */
#define sy_play_part    SY_FN(int (*)(const sy_char *path, uint32_t from, uint32_t to, int how, void *zero, sy_sound_done done, void *user, int volume, int speaker), 0x1036CE0D)   /* [B] to 0: to the end */
#define sy_sound_pause  SY_FN(int (*)(sy_sound_done done, void *user), 0x1036F1F9)  /* [B] */
#define sy_sound_resume SY_FN(int (*)(sy_sound_done done, void *user), 0x1036F26D)  /* [B] */
#define sy_sound_go     SY_FN(int (*)(uint32_t ms), 0x10382B25)                     /* [B] jump while it plays */
#define sy_sound_place  SY_FN(int (*)(uint32_t *ms), 0x1036EE75)                    /* [B] where it is now */
#define sy_sound_length SY_FN(int (*)(const sy_char *path, uint32_t *ms), 0x10371115)   /* [B] */

/* ---------- recording ---------- */

/* kind SY_SND_AMR or SY_SND_WAV, quality 0 (the vendor's recorder takes 3). The folder must exist. 0 = started. [A up to the message] */
#define sy_record       SY_FN(int (*)(const sy_char *path, int kind, int quality, sy_sound_done done, void *user), 0x10375963)
#define sy_record_stop  SY_FN(int (*)(void), 0x10375895)            /* [B] closes the file, the callback gets SY_SND_STOPPED */

/* ---------- camera: all calls wait until the media task has answered ----------
 * Order: write SY_CAM_NUMBER, sy_cam_on, sy_cam_preview, sy_cam_photo, sy_cam_photo_end, sy_cam_preview_stop, sy_cam_off.
 * To switch: sy_cam_preview_stop, sy_cam_off, write the other number, sy_cam_on, sy_cam_preview. The vendor's button does the same.
 * Needs a group of the user interface on top (its memory pays for the pictures) and up to 0.65 MB in the pool. */

/* [A] 16 bit, 0 or 1: which of the two cameras. Write it only while they are off. The vendor's menu always starts with 1.
 * The pictures of the two are mirrored against each other, by the camera itself. Which one looks at the wearer: see notes/system.md */
#define SY_CAM_NUMBER   0xF010C168u
/* [A] the two sleep lines, high = asleep. The driver sets them itself, nothing to do for us */
#define SY_CAM_PIN_0    26
#define SY_CAM_PIN_1    9

typedef struct {                /* [B] */
    void    *layer;             /* +0 layer that gets the picture (UiLayer *) */
    uint32_t show1, show2;      /* +4, +8 which layers go to the glass: 0x80000000 = base layer */
    uint8_t  to_glass;          /* +0xC 1 */
    uint8_t  key_on;            /* +0xD 0 */
    uint16_t key;               /* +0xE 0 */
} sy_cam_view;

typedef struct {                /* [B] 0x44 bytes. First sy_cam_defaults, then the four sizes */
    uint16_t looks[6];          /* +0 brightness, colours and so on */
    uint16_t photo_w, photo_h;  /* +0xC, +0xE: the vendor has 240 x 284, 160 x 120, 240 x 320 */
    uint16_t view_w, view_h;    /* +0x10, +0x12: the vendor's test uses 240 and 284 */
    uint16_t looks2;            /* +0x14 */
    uint16_t turn;              /* +0x16 0 */
    uint8_t  more[0x2C];
} sy_cam_set;

#define sy_cam_defaults SY_FN(void (*)(sy_cam_set *s), 0x103D599F)                          /* [B] */
#define sy_cam_on       SY_FN(int (*)(uint32_t group), 0x10326E1D)                          /* [A up to the message] whose memory pays, 0 = group on top. NOT the camera */
#define sy_cam_preview  SY_FN(int (*)(sy_cam_view *v, sy_cam_set *s, void *zero), 0x10326B69)   /* [B] */
#define sy_cam_photo    SY_FN(int (*)(const sy_char *path), 0x10326CAD)                     /* [A up to the message] 0 good */
#define sy_cam_jpeg     SY_FN(int (*)(void **jpeg, uint32_t *size), 0x10326CD1)             /* [B] the picture in memory, right after a photo */
#define sy_cam_photo_end SY_FN(int (*)(void), 0x10326CBF)                                   /* [A up to the message] */
#define sy_cam_preview_stop SY_FN(int (*)(void), 0x10326B6F)                                /* [A up to the message] */
#define sy_cam_off      SY_FN(void (*)(void), 0x103C0245)                                   /* [A up to the message] */

/* ---------- pictures into memory: [B] ----------
 * JPEG and the other kinds the software knows, from a file (is_file 1, src = path, src_size = bytes of the path) or from memory (is_file 0) into a buffer of
 * w * h * 2 bytes, 16 bit colours, no layer needed. x, y and the c values: 0 0 and four times -1. zero is 0, kind is 2. 0 = good */
#define sy_picture_decode SY_FN(int (*)(int x, int y, int w, int h, int c1, int c2, int c3, int c4, const void *src, uint32_t src_size, \
                                int is_file, int zero1, int zero2, void *to, uint32_t to_size, int zero3, int kind), 0x1006B309)
#define sy_picture_size SY_FN(int (*)(const sy_char *path, int *w, int *h), 0x100BAC95)     /* [B] */

/* ---------- text for a PC ---------- */

/* Goes to the trace port and only if a maker's tool has switched this kind on. For our tests a text file on e: is better. [B] */
#define sy_trace        SY_FN(void (*)(int kind, const char *format, ...), 0x1008F8CF)

#endif
