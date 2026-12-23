/* The time and date. */
#pragma once

#include "common.h"

extern int hour;
extern int minute;
extern int second;
extern int day;
extern int weekday;
extern float ms;
extern u32 now;
extern u32 view;
extern u32 tod;
extern u32 tod_ms;
extern float T;
extern char clock_[8];
extern char date_[8];
extern const char DAYS[7][4];
extern int month;
extern int year;

void next_day(void);

void make_text(void);

/* 0 = Sunday */
void set_weekday(void);

void set_clock(int what, int d);
