/* The time, kept in memory that a restart does not clear. */
#include "storage/time_record.h"

#include "common.h"
#include "drivers/memory_map.h"
#include "drivers/power.h"
#include "storage/settings_store.h"
#include "storage/system_store.h"
#include "system/clock.h"
#include "system/state.h"

SMALL_CODE_BEGIN

/* once a second */
FAR void time_note(void) {
    static u32 r0, n0, rate;
    u32 r = CLOCK32;
    if (!n0) {
        n0 = now;
        r0 = r;
        rate = 32768;
    }
    if (now - n0 >= 60000) {
        u32 q = (r - r0) / ((now - n0) / 1000);
        if (q > 25000 && q < 45000) {
            rate = q;
        }
        if (now - n0 > 3600000) {
            n0 = now;
            r0 = r;
        }
    }
    KEPT[1] = tod;
    KEPT[2] = keep_today();
    KEPT[3] = r;
    KEPT[4] = rate;
    KEPT[0] = 0x454D4954;
    KEPT[5] = put_hash(0x1234567, (u32 *)KEPT, 5);
}

/* after a restart: the time of the last note plus what the slow clock counted since */
FAR int time_back(void) {
    if (KEPT[0] != 0x454D4954 || KEPT[5] != put_hash(0x1234567, (u32 *)KEPT, 5) || KEPT[4] < 25000) {
        return 0;
    }
    u32 el = (CLOCK32 - KEPT[3]) / KEPT[4];
    if (el > 86400) {
        return 0;
    }
    int k = KEPT[2], same = k == keep_today();
    tod = KEPT[1] + el;
    day = k & 31;
    month = k >> 5 & 15;
    year = k >> 9;
    if (!same) {
        steps = active = water = steps_hour = 0;
    }
    if (tod >= 86400) {
        tod -= 86400;
        next_day();
        steps = active = water = steps_hour = 0;
    }
    set_weekday();
    return 1;
}

SMALL_CODE_END
