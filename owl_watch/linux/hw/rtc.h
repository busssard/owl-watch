/* The clock inside the chip. It runs from the battery while the watch is off, and the old software uses the same one (local time).
 * Times are seconds since 1 January 2000, 00:00, as in os_tick(). Allowed until the end of 2099. */
#ifndef RTC_H
#define RTC_H
#include <stdint.h>
enum {
	RTC_OK,
	RTC_E_BUSY,             /* 1 the clock block does not finish */
	RTC_E_LOST,             /* 2 the clock was without power, it must be set */
	RTC_E_RANGE,            /* 3 after 2099, or an alarm that is not in the future */
	RTC_E_WRITE             /* 4 it does not read back as written */
};
int rtc_get(uint32_t *s);
int rtc_set(uint32_t s);        /* also starts a clock that was lost */
int rtc_alarm_set(uint32_t s);  /* one alarm, to the second. Also switches the watch on. It stays set until rtc_alarm_clear() */
int rtc_alarm_clear(void);
int rtc_alarm_rang(void);       /* 1 once after it rang */
#endif
