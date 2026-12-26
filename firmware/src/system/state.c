/* What the watch knows: settings, today's counts, battery, timers, workout and sleep. */
#include "system/state.h"

#include "apps/notices.h"
#include "common.h"
#include "drivers/motor.h"
#include "system/clock.h"

SMALL_CODE_BEGIN

/* settings */
int bright = 3, sleep_i = 1, raise_on = 1, vib_on = 1, goal = 8000, wgoal = 2500, strength = 80, h24 = 1,
    lowp, fix, aod = 1;

const u8 SLEEP_S[5] = {10, 20, 30, 60, 0};

int steps, active, water; /* today: steps, active minutes, ml */

int volts, percent = -1, usb, volts_old; /* battery */

int timer_s = 300, timer_on;

u32 timer_ms = 300000;

/* alarm */
int al_h = 7, al_m, al_on;

u32 snooze;

/* used: when someone last touched the watch */
int asleep, dark;

u32 used;

/* 1 timer, 2 alarm */
int alert;

u32 alert_at;

/* stopwatch */
int sw_on;

u32 sw_start, sw_total;

u32 sw_time(u32 t) {
    return sw_total + (sw_on && t > sw_start ? t - sw_start : 0);
}

int dnd, move_on = 0, steps_hour; /* do not disturb; reminder to move; the steps when it last saw a walk */

/* workout: 1 running, 2 paused, 3 finished */
int sp_kind, sp_on, sp_from, sp_beats, sp_n;

u32 sp_ms;

float sp_kcal;

/* usual effort of each sport x10 (MET); calories assume 65 kg */
const u8 EFFORT[12] = {98, 90, 35, 70, 55, 73, 75, 60, 65, 50, 25, 45};

/* sleep: minutes; how much the watch moved this minute */
int sl_light, sl_deep, quiet;

float stir;

u32 buzz_end;

int buzzing;

void buzz(int t) {
    if ((vib_on && !dnd) || (alert && alert < NOTICE)) {
        motor(strength);
        buzzing = 1;
        buzz_end = now + t;
    }
}

SMALL_CODE_END
