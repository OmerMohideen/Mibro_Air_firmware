/* What the watch knows: settings, today's counts, battery, timers, workout and sleep. */
#pragma once

#include "common.h"

extern int bright;
extern int sleep_i;
extern int raise_on;
extern int vib_on;
extern int goal;
extern int wgoal;
extern int strength;
extern int h24;
extern int lowp;
extern int fix;
extern int aod;
extern const u8 SLEEP_S[5];
extern int steps;
extern int active;
extern int water;
extern int volts;
extern int percent;
extern int usb;
extern int volts_old;
extern int timer_s;
extern int timer_on;
extern u32 timer_ms;
extern int al_h;
extern int al_m;
extern int al_on;
extern u32 snooze;
extern int asleep;
extern int dark;
extern u32 used;
extern int alert;
extern u32 alert_at;
extern int sw_on;
extern u32 sw_start;
extern u32 sw_total;

u32 sw_time(u32 t);

extern int dnd;
extern int move_on;
extern int steps_hour;
extern int sp_kind;
extern int sp_on;
extern int sp_from;
extern int sp_beats;
extern int sp_n;
extern u32 sp_ms;
extern float sp_kcal;
extern const u8 EFFORT[12];
extern int sl_light;
extern int sl_deep;
extern int quiet;
extern float stir;
extern u32 buzz_end;
extern int buzzing;

void buzz(int t);
