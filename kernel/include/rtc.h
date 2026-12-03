#ifndef RTC_H
#define RTC_H

#include <stdint.h>

typedef struct {
    uint16_t year;
    uint8_t month;
    uint8_t day;
    uint8_t hour;
    uint8_t minute;
    uint8_t second;
} rtc_time_t;

// reads the CMOS clock, assumed to be UTC like qemu's default
void rtc_read(rtc_time_t *t);

// samples the RTC once, rtc_now then counts from there with the PIT
void rtc_init(void);
uint64_t rtc_now(void);

uint64_t rtc_to_unix(const rtc_time_t *t);
void rtc_from_unix(uint64_t secs, rtc_time_t *t);

#endif
