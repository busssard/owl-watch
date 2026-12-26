/* Serial flash of the A23, 4 MB, through the SFI block of the MT6261. */
#ifndef FLASH_H
#define FLASH_H
#include "mt6261.h"
#define FLASH_SIZE   0x400000u
#define FLASH_SECTOR 0x1000u
/* The map of this watch, read from the headers inside backup/firmware_original.bin (see flash_plan.md) */
#define FLASH_ROM    0x00A000u     /* below: start table and the two bootloaders */
#define FLASH_FREE   0x3C9000u     /* 48 KB that the old software never uses, all 0xFF */
#define FLASH_FILES  0x3D5000u     /* from here to the end: file system with IMEI and radio calibration. Never for us */

enum { FL_OK = 0, FL_BUSY = 1, FL_ID = 2, FL_QPI = 3, FL_LOCKED = 4, FL_RANGE = 5, FL_ERASE = 6, FL_VERIFY = 7, FL_WREN = 8 };

int      fl_open(void);                                       /* checks the chip, everything else refuses before this gave FL_OK */
uint32_t fl_id(void);                                         /* 0xEF4016 and so on, 0 before fl_open() */
int      fl_status(void);                                     /* status register, or -1 */
int      fl_read(uint32_t addr, uint8_t *d, uint32_t n);      /* through commands, so nothing old can come from a read buffer */
uint32_t crc32(uint32_t crc, const uint8_t *d, uint32_t n);   /* start with 0 */
#ifdef FLASH_WRITE
int      fl_sector(uint32_t addr, const uint8_t *d, uint32_t lo, uint32_t hi);   /* 4 KB: erase only if needed, write, read back. Only inside lo..hi */
/* settings: two places of 24 KB in the free area, the newer whole one counts */
#define STORE_SLOT   0x6000u
#define STORE_ROOM   (STORE_SLOT - 20u)
int      store_load(uint8_t *d, uint32_t n);                  /* 1 found, 0 nothing usable */
int      store_save(const uint8_t *d, uint32_t n);            /* FL_OK or the reason. n at most STORE_ROOM */
#endif
#endif
