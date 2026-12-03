#include <stdint.h>

#include "io.h"
#include "pit.h"
#include "rtc.h"

#define CMOS_ADDR 0x70
#define CMOS_DATA 0x71

#define REG_SECONDS 0x00
#define REG_MINUTES 0x02
#define REG_HOURS 0x04
#define REG_DAY 0x07
#define REG_MONTH 0x08
#define REG_YEAR 0x09
#define REG_STATUS_A 0x0A
#define REG_STATUS_B 0x0B

#define STATUS_A_UPDATING 0x80
#define STATUS_B_24H 0x02
#define STATUS_B_BINARY 0x04

static uint64_t boot_unix = 0;
static uint64_t boot_uptime_ms = 0;

static uint8_t cmos_read(uint8_t reg) {
    outb(CMOS_ADDR, reg);
    return inb(CMOS_DATA);
}

static int updating(void) {
    return cmos_read(REG_STATUS_A) & STATUS_A_UPDATING;
}

static void read_raw(rtc_time_t *t) {
    while (updating()) {
    }
    t->second = cmos_read(REG_SECONDS);
    t->minute = cmos_read(REG_MINUTES);
    t->hour = cmos_read(REG_HOURS);
    t->day = cmos_read(REG_DAY);
    t->month = cmos_read(REG_MONTH);
    t->year = cmos_read(REG_YEAR);
}

static uint8_t from_bcd(uint8_t v) {
    return (uint8_t)((v >> 4) * 10 + (v & 0x0F));
}

void rtc_read(rtc_time_t *t) {
    rtc_time_t again;

    // the clock can tick between two reads, so read until two in a row agree
    read_raw(t);
    for (;;) {
        read_raw(&again);
        if (again.second == t->second && again.minute == t->minute && again.hour == t->hour &&
            again.day == t->day && again.month == t->month && again.year == t->year) {
            break;
        }
        *t = again;
    }

    uint8_t status_b = cmos_read(REG_STATUS_B);
    int pm = t->hour & 0x80;
    t->hour &= 0x7F;

    if (!(status_b & STATUS_B_BINARY)) {
        t->second = from_bcd(t->second);
        t->minute = from_bcd(t->minute);
        t->hour = from_bcd(t->hour);
        t->day = from_bcd(t->day);
        t->month = from_bcd(t->month);
        t->year = from_bcd((uint8_t)t->year);
    }

    if (!(status_b & STATUS_B_24H)) {
        t->hour %= 12;
        if (pm) {
            t->hour += 12;
        }
    }

    // no century register without parsing ACPI's FADT, and nobody boots this before 2000
    t->year += 2000;
}

// days_from_civil / civil_from_days from Howard Hinnant's date algorithms,
// shifted so the year starts in March and Feb 29 is the last day of it
static int64_t days_from_civil(int64_t y, unsigned m, unsigned d) {
    y -= m <= 2;
    int64_t era = (y >= 0 ? y : y - 399) / 400;
    unsigned yoe = (unsigned)(y - era * 400);
    unsigned doy = (153 * (m > 2 ? m - 3 : m + 9) + 2) / 5 + d - 1;
    unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + (int64_t)doe - 719468;
}

uint64_t rtc_to_unix(const rtc_time_t *t) {
    int64_t days = days_from_civil(t->year, t->month, t->day);
    return (uint64_t)days * 86400 + (uint64_t)t->hour * 3600 + (uint64_t)t->minute * 60 + t->second;
}

void rtc_from_unix(uint64_t secs, rtc_time_t *t) {
    int64_t z = (int64_t)(secs / 86400) + 719468;
    uint64_t rem = secs % 86400;

    int64_t era = z / 146097;
    unsigned doe = (unsigned)(z - era * 146097);
    unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    unsigned mp = (5 * doy + 2) / 153;
    unsigned m = mp < 10 ? mp + 3 : mp - 9;

    t->year = (uint16_t)((int64_t)yoe + era * 400 + (m <= 2));
    t->month = (uint8_t)m;
    t->day = (uint8_t)(doy - (153 * mp + 2) / 5 + 1);
    t->hour = (uint8_t)(rem / 3600);
    t->minute = (uint8_t)(rem / 60 % 60);
    t->second = (uint8_t)(rem % 60);
}

void rtc_init(void) {
    rtc_time_t t;

    rtc_read(&t);
    boot_unix = rtc_to_unix(&t);
    boot_uptime_ms = pit_get_uptime_ms();
}

uint64_t rtc_now(void) {
    return boot_unix + (pit_get_uptime_ms() - boot_uptime_ms) / 1000;
}
