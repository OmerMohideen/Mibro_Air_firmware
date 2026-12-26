/* Keeping settings and counts through a power off: two 4 KB blocks in the unused end of the picture chip.
   The chip the watch starts from is never written. The only addresses allowed are KEEP_AT..KEEP_AT+8191. */
#include "storage/settings_store.h"

#include "apps/calibration.h"
#include "common.h"
#include "drivers/bluetooth.h"
#include "drivers/flash.h"
#include "drivers/memory_map.h"
#include "drivers/timing.h"
#include "system/clock.h"
#include "system/heart_rate.h"
#include "system/phone_link.h"
#include "system/state.h"
#include "ui/faces.h"
#include "ui/navigation.h"

SMALL_CODE_BEGIN

#define KEEP_AT 0x7F0000u

int *const KEEP[] = {&bright, &sleep_i, &raise_on, &vib_on, &goal, &wgoal, &strength, &h24, &lowp, &aod,
                     &move_on, &dnd, &face, &al_on, &al_h, &al_m, &timer_s, &sp_kind, (int *)&tA, (int *)&tB,
                     (int *)&tC, (int *)&tD, (int *)&tX, (int *)&tY,
                     /* these four count only for the same day */
                     &sl_light, &sl_deep, &steps, &active, &water, &steps_hour,
                     /* the pulse history; new values go at the end, so older saves stay readable */
                     &past[0], &past[1], &past[2], &past[3], &past[4], &past[5], &past[6], &past[7], &past[8],
                     &past[9], &past[10], &past[11], &past[12], &past[13], &past[14], &past[15],
                     /* the key of the paired phone: KEY_FROM, seven values */
                     &bt_bond[0], &bt_bond[1], &bt_bond[2], &bt_bond[3], &bt_bond[4], &bt_bond[5],
                     &bt_bond[6],
                     /* the alarms of the app */
                     &phone_alarm[0], &phone_alarm[1], &phone_alarm[2], &phone_alarm[3], &phone_alarm[4]};

#define KEY_FROM 46

/* where a value is in the page: from 8 on, and the last three in what was left in front */
#define PLACE(i) ((i) < 55 ? 8 + (i) : (i) - 50)

/* the four values of one day */
#define DAY_FROM 26
#define DAY_TO   29

static u32 keep_no, keep_sum;

static void keep_read(int n) {
    sf0(0x0B000000 | (KEEP_AT + n * 256), page_, 256 << 16 | 0x2801);
}

/* the only place that writes or erases */
FAR static void keep_change(u32 cmd, u32 at, void *p, u32 how) {
    if (!KEEP_ALLOWED || !keep_ok || at < KEEP_AT || at >= KEEP_AT + 8192) {
        return;
    }
    sf0(0x06000000, 0, 0x0802);
    sf0(cmd << 24 | at, p, how);
    sf0_ready();
}

static u32 keep_check(const u32 *p, int n) {
    u32 h = 0x1234567;
    for (int i = 0; i < n; i++) {
        h = (h ^ p[i]) * 16777619u, h ^= h >> 15;
    }
    return h;
}

/* empty, a good save, a broken save, not mine */
FAR static int page_kind(void) {
    int blank = 1;
    for (int i = 0; i < 64; i++) {
        if (page_[i] != ~0u) {
            blank = 0;
        }
    }
    return blank                                                          ? 0
           : page_[0] == 0x4F42494D && page_[63] == keep_check(page_, 63) ? 1
           : page_[0] == 0x4F42494D                                       ? 2
                                                                          : 3;
}

u32 keep_today(void) {
    return year * 512 + month * 32 + day;
}

FAR static u32 keep_values(u32 *p) {
    for (int i = 0; i < KEEPS; i++) {
        p[i] = *KEEP[i];
    }
    return keep_check(p, KEEPS);
}

/* the next empty page; when a block is full the other, older one is cleared */
FAR void keep_save(void) {
    u32 v[KEEPS], sum = keep_values(v);
    if (!keep_ok || !KEEP_ALLOWED || (sum == keep_sum && KEEP_LOG[0] == 3)) {
        return;
    }
    int n = (keep_page + 1) & 31;
    if (n % 16 == 0) {
        int used_ = 0;
        for (int i = 0; i < 16; i++) {
            keep_read(n + i);
            int k = page_kind();
            if (k == 3) {
                keep_ok = 0;
                KEEP_LOG[0] = 0x83;
                return;
            }
            used_ |= k;
        }
        if (used_) {
            keep_change(0x20, KEEP_AT + n * 256, 0, 0x2002);
        }
    }
    /* not empty: try the following page next time */
    keep_read(n);
    if (page_kind()) {
        keep_page = n;
        return;
    }
    for (int i = 0; i < 64; i++) {
        page_[i] = 0;
    }
    page_[0] = 0x4F42494D;
    page_[1] = keep_no + 1;
    page_[2] = keep_today();
    page_[3] = tod;
    page_[4] = KEEPS;
    for (int i = 0; i < KEEPS; i++) {
        page_[PLACE(i)] = v[i];
    }
    page_[63] = keep_check(page_, 63);
    u32 want = page_[63];
    keep_change(0x02, KEEP_AT + n * 256, page_, 256 << 16 | 0x2002);
    for (int i = 0; i < 64; i++) {
        page_[i] = 0;
    }
    keep_read(n);
    keep_page = n;
    if (keep_ok && page_kind() == 1 && page_[63] == want) {
        keep_no++;
        keep_sum = sum;
        KEEP_LOG[0] = 3;
        KEEP_LOG[1] = keep_no;
    } else {
        static int bad;
        KEEP_LOG[0] = 0x84;
        if (++bad > 2) {
            keep_ok = 0;
        }
    }
}

int lost; /* started without the PC: the time of the last save is used until it is set */

FAR void keep_load(void) {
    KEEP_LOG[0] = KEEP_LOG[1] = 0;
    /* a key from before a new TRY is newer than the saved one */
    int newer = bt_bond[7] == BOND_MARK;
    if (!newer) {
        for (int i = 0; i < 7; i++) {
            bt_bond[i] = 0;
        }
    }
    if (REG(0x40001010) & 1) {
        KEEP_LOG[0] = 0x86;
        return;
    }
    keep_ok = 1;
    sf0(0xAB000000, 0, 0x0802);
    wait_us(100);
    if ((sf0(0x9F000000, 0, 0x2001) & 0xFFFFFF) != 0x5E4017) {
        keep_ok = 0;
        KEEP_LOG[0] = 0x85;
        return;
    }
    int best = -1;
    for (int i = 0; i < 32 && keep_ok; i++) {
        keep_read(i);
        int k = page_kind();
        if (k == 3) {
            keep_ok = 0;
            KEEP_LOG[0] = 0x83;
            return;
        }
        if (k == 1 && (best < 0 || page_[1] > keep_no)) {
            best = i;
            keep_no = page_[1];
        }
    }
    KEEP_LOG[0] = 2;
    if (best < 0) {
        return;
    }
    keep_page = best;
    keep_read(best);
    if (page_kind() != 1) {
        return;
    }
    if (lost) {
        int k = page_[2];
        tod = page_[3] % 86400;
        day = k & 31;
        month = k >> 5 & 15;
        year = k >> 9;
        if (month < 1 || month > 12) {
            month = 1;
        }
        if (day < 1) {
            day = 1;
        }
        if (year < 26 || year > 99) {
            year = 27;
        }
        set_weekday();
    }
    int same_day = page_[2] == keep_today();
    for (int i = 0; i < KEEPS && i < (int)page_[4]; i++) {
        if ((i < DAY_FROM || i > DAY_TO || same_day) && !(newer && i >= KEY_FROM && i < KEY_FROM + 7)) {
            *KEEP[i] = page_[PLACE(i)];
        }
    }
    if (face < 0 || face >= FACES) {
        face = 0;
    }
    if (bright < 0 || bright > 4) {
        bright = 3;
    }
    if (sleep_i < 0 || sleep_i > 4) {
        sleep_i = 1;
    }
    if (timer_s < 60 || timer_s > 5999 * 60) {
        timer_s = 300;
    }
    timer_ms = timer_s * 1000;
    if (sp_kind < 0 || sp_kind > 11) {
        sp_kind = 0;
    }
    {
        u32 v[KEEPS];
        keep_sum = keep_values(v);
    }
    KEEP_LOG[0] = 1;
    KEEP_LOG[1] = keep_no;
}

/* save shortly after the start, when the screen dims, and every 10 minutes in between */
void keep_tick(void) {
    static u32 at;
    static int was;
    if ((asleep && !was) || (now - at > 600000 && !finger) || (!at && now > 500)) {
        at = now;
        keep_save();
    }
    was = asleep;
}

SMALL_CODE_END
