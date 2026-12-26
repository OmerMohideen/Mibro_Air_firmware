/* The time and date. */
#include "system/clock.h"

#include "apps/settings.h"
#include "common.h"
#include "gfx/text.h"
#include "system/state.h"

SMALL_CODE_BEGIN

/* ---------- the time and other shared data ---------- */
/* what the screen shows; ms: 0..1 within the second */
int hour, minute, second, day, weekday;

float ms;

u32 now, view; /* milliseconds since the start; view stands still during a transition */

u32 tod, tod_ms; /* real time of day in seconds */

float T; /* seconds since this screen appeared */

char clock_[8], date_[8];

const char DAYS[7][4] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};

int month = 1, year = 27;

FAR void next_day(void) {
    int n = month == 2                                              ? 28 + (year % 4 == 0)
            : month == 4 || month == 6 || month == 9 || month == 11 ? 30
                                                                    : 31;
    if (++day > n) {
        day = 1;
        if (++month > 12) {
            month = 1;
            year++;
        }
    }
}

void make_text(void) {
    int h = h24 ? hour : (hour + 11) % 12 + 1;
    char *p = num(clock_, h, h24 ? 2 : 1);
    *p++ = ':';
    num(p, minute, 2);
    for (int i = 0; i < 3; i++) {
        date_[i] = DAYS[weekday][i];
    }
    date_[3] = ' ';
    num(date_ + 4, day, 1);
}

static int month_days(int m, int y) {
    return m == 2 ? 28 + (y % 4 == 0) : m == 4 || m == 6 || m == 9 || m == 11 ? 30 : 31;
}

/* 0 = Sunday */
FAR void set_weekday(void) {
    static const u8 t[12] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
    int y = 2000 + year - (month < 3);
    weekday = (y + y / 4 - y / 100 + y / 400 + t[month - 1] + day) % 7;
}

FAR void set_clock(int what, int d) {
    if (what == 3) {
        tod = (tod / 3600 * 3600) + (tod / 60 % 60 + 60 + d) % 60 * 60;
    }
    if (what == 6) {
        tod = (tod + 86400 + d * 3600) % 86400;
    }
    if (what < 7) {
        tod_ms = 0;
    }
    if (what == 7) {
        int n = month_days(month, year);
        day = (day - 1 + n + d) % n + 1;
    }
    if (what == 8) {
        month = (month + 11 + d) % 12 + 1;
    }
    if (what == 9) {
        year += d;
        if (year < 26) {
            year = 26;
        }
        if (year > 99) {
            year = 99;
        }
    }
    int n = month_days(month, year);
    if (day > n) {
        day = n;
    }
    set_weekday();
}

SMALL_CODE_END
