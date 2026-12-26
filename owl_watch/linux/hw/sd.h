/* The storage chip HXSD04G. It answers like an SD card. Nothing is written unless sd_open() was given a range.
 *
 *   sd_open(0, 0)            find the chip, read only. This is the normal way
 *   sd_read(lba, d)          one block of 512 bytes, d may be at any address
 *   sd_free(&f, &n, &blank)  blocks behind the last partition. blank is 1 when nine blocks spread over it hold only 00 or only FF
 *   sd_open(f, n)            the same, and sd_write() is allowed inside f to f + n - 1. Refused unless all of it is behind the last
 *                          partition. After SD_E_DENIED, SD_E_LAYOUT or SD_E_FULL reading still works
 *   sd_write(lba, d)         writes one block, waits for the chip and compares
 *   sd_close()               chip off
 *
 * The rest of the chip belongs to the old software of the watch (pictures and sounds). Rules for whoever writes:
 *   do not write when blank is 0, unless the block carries your own mark
 *   take blocks from the end of the free space, far from the partition, because the chip may rewrite neighbours together */
#ifndef SD_H
#define SD_H
#include <stdint.h>
enum {
	SD_OK,
	SD_E_STUCK,             /* 1  the controller itself does not answer: clock or address wrong */
	SD_E_NOCARD,            /* 2  controller works, nothing answers: pins or supply wrong, or no chip */
	SD_E_KIND,              /* 3  something answers, but it is no SD card for this voltage (MMC for example) */
	SD_E_BUSY,              /* 4  the chip stays busy */
	SD_E_SILENT,            /* 5  no answer to a command */
	SD_E_CMDCRC,            /* 6  answer damaged */
	SD_E_STATUS,            /* 7  the chip reports an error, see sd.status */
	SD_E_DATATIME,          /* 8  data did not come or did not go in time */
	SD_E_DATACRC,           /* 9  data damaged */
	SD_E_RANGE,             /* 10 behind the end of the chip */
	SD_E_DENIED,            /* 11 writing not allowed here. Nothing was sent */
	SD_E_LOCKED,            /* 12 the chip is write protected */
	SD_E_VERIFY,            /* 13 written, but it reads back differently */
	SD_E_LAYOUT,            /* 14 block 0 is no partition table that is understood, so nothing counts as free */
	SD_E_FULL,              /* 15 no space behind the last partition */
	SD_E_CLOSED             /* 16 sd_open() was not called or failed */
};
typedef struct {            /* only to look at */
	uint32_t blocks;        /* size in blocks of 512 bytes */
	uint32_t first, count;  /* where writing is allowed, count 0: nowhere */
	uint32_t cid[4], csd[4];/* name and properties of the chip, [3] is the front */
	uint32_t ocr, rca, status, supply;
	uint8_t open, locked, big, div;
} Sd;
extern Sd sd;
int sd_open(uint32_t first, uint32_t count); void sd_close(void);
int sd_read(uint32_t lba, void *d); int sd_write(uint32_t lba, const void *d);
int sd_free(uint32_t *first, uint32_t *count, int *blank);
#endif
