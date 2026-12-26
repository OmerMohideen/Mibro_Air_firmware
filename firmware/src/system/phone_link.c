/* Talking with the phone's Mibro app, in the original's own language.

   A message: AB, its length (two bytes), then FF, a number that says what it is, 80 or another mark, and
   values. It travels in packets of up to 20 bytes; every packet after the first begins with a counter: 0,
   1, 2... docs/HARDWARE.md, section 11, has the list. Software updates from the app (AD, AE) are ignored. */
#include "system/phone_link.h"

#include "apps/notices.h"
#include "common.h"
#include "drivers/battery.h"
#include "drivers/bluetooth.h"
#include "drivers/motor.h"
#include "storage/settings_store.h"
#include "storage/time_record.h"
#include "system/clock.h"
#include "system/heart_rate.h"
#include "system/state.h"
#include "ui/navigation.h"
#include "ui/pages.h"

SMALL_CODE_BEGIN

int phone_count;

FAR_DATA static u8 heard[132]; /* the start of a message; the rest is counted but not kept */
static int in_need, in_have, in_next;
static u8 clock_new[7];
static volatile u8 clock_ready, find;

FAR static void answer(const u8 *data, int n) {
    u8 m[20] = {0xAB, 0, n};
    for (int i = 0; i < n; i++) {
        m[3 + i] = data[i];
    }
    bt_send(m, 3 + n);
}

Stretch move_time = {1, 9 * 60, 22 * 60};

static Stretch dnd_time;

int phone_alarm[5];

static int
    alarms_old; /* the first alarm that the app sends after it comes replaces all, as in the original */

COLD int within(const Stretch *s, int m) {
    return s->from == s->to || (m - s->from + 1440) % 1440 < (s->to - s->from + 1440) % 1440;
}

/* on, from (hour, minute), until (hour, minute). Returns 0 if it makes no sense */
COLD static int stretch(Stretch *s) {
    const u8 *p = heard + 3;
    if (in_need < 8 || p[1] > 23 || p[2] > 59 || p[3] > 23 || p[4] > 59) {
        return 0;
    }
    s->on = p[0] != 0;
    s->from = p[1] * 60 + p[2];
    s->to = p[3] * 60 + p[4];
    return 1;
}

COLD static int alarm_bits(int i, int set, u32 v) {
    u32 old = 0;
    for (int b = 0; b < 19; b++) {
        int at = i * 19 + b;
        old |= ((u32)phone_alarm[at / 32] >> at % 32 & 1) << b;
        if (set) {
            phone_alarm[at / 32] = (phone_alarm[at / 32] & ~(1u << at % 32)) | (v >> b & 1) << at % 32;
        }
    }
    return old;
}

COLD int phone_minute(int m) {
    int rings_ = 0;
    if (dnd_time.on && dnd_time.from != dnd_time.to) {
        dnd = m == dnd_time.from ? 1 : m == dnd_time.to ? 0 : dnd;
    }
    for (int i = 0; i < 8; i++) {
        int v = alarm_bits(i, 0, 0), repeat = v >> 11;
        /* bit 0 = Monday ... bit 6 = Sunday, bit 7 = only once */
        if ((v & 2047) == m && repeat & (1 << (weekday + 6) % 7 | 0x80)) {
            rings_ = 1;
            if (repeat & 0x80) {
                alarm_bits(i, 1, 0);
            }
        }
    }
    return rings_;
}

/* what the app sets: alarms, the reminder to move, do not disturb */
COLD static void setting(int what) {
    const u8 *p = heard + 3;
    if (what == 0x73) { /* which, on, hour, minute, repeat */
        if (in_need < 8 || p[0] > 7 || p[2] > 23 || p[3] > 59) {
            return;
        }
        if (alarms_old) {
            alarms_old = 0;
            for (int i = 0; i < 5; i++) {
                phone_alarm[i] = 0;
            }
        }
        alarm_bits(p[0], 1, p[1] ? p[2] * 60 + p[3] + (p[4] << 11) : 0);
    } else if (what == 0x75) {
        if (stretch(&move_time)) {
            move_on = move_time.on;
        }
    } else {
        int was = dnd_time.on;
        if (stretch(&dnd_time)) {
            if (dnd_time.on) {
                dnd = within(&dnd_time, tod / 60);
            } else if (was) {
                dnd = 0;
            }
        }
    }
}

int phone_rings;
static volatile u8 ring_said;

COLD void phone_ring(int on) {
    phone_rings = on;
}

COLD int phone_due(void) {
    return ring_said != phone_rings;
}

COLD void phone_say(void) {
    u8 m[4] = {0xFF, 0x7D, 0x80, phone_rings};
    ring_said = phone_rings;
    answer(m, 4);
}

FAR static void reply(int what) {
    switch (what) {
    case 0x73:
    case 0x75:
    case 0x76:
        setting(what);
        break;
    case 0x51: { /* today: steps, kcal, sleep */
        int kcal = steps / 25;
        u8 m[14] = {0xFF,        0x51,      8,    steps >> 16,   steps >> 8,    steps,
                    0,           kcal >> 8, kcal, sl_light / 60, sl_light % 60, sl_deep / 60,
                    sl_deep % 60};
        answer(m, 14);
        break;
    }
    case 0x71:
        find = 1;
        break;
    case 0x72: /* kind, 2 = with text (else a setting), text */
        if (in_need > 5 && heard[4] == 2) {
            notice_add(heard[3], heard + 5, (in_need < (int)sizeof heard ? in_need : (int)sizeof heard) - 5,
                       0);
        }
        break;
    case 0x91: {
        u8 m[5] = {0xFF, 0x91, 0x80, usb, percent < 0 ? 0 : percent};
        answer(m, 5);
        break;
    }
    case 0x92: { /* version and what the watch can do: the original's answer */
        static const u8 VERSION[17] = {0xFF, 0x92, 0xC0, 2,    10, 0,    0x81, 0x3D, 0,
                                       0,    0,    0,    0x28, 0,  0x62, 7,    0x80};
        static const u8 ABLE[17] = {0xFF, 0x9B, 0, 15, 1};
        answer(VERSION, 17);
        answer(ABLE, 17);
        break;
    }
    case 0x93: /* year (two bytes), month, day, hour, minute, second */
        if (in_need >= 11) {
            for (int i = 0; i < 7; i++) {
                clock_new[i] = heard[4 + i];
            }
            clock_ready = 1;
        }
        break;
    }
}

FAR static void message(void) {
    phone_count++;
    reply(heard[1]);
}

FAR void phone_hello(void) {
    bt_note(0xE8000000);
    alarms_old = 1;
    phone_rings = ring_said = 0;
    reply(0x91);
    reply(0x92);
}

FAR void phone_packet(const u8 *p, int n) {
    int from = 1;
    if (n < 1) {
        return;
    }
    if (p[0] == 0xAB && n >= 3) {
        in_need = p[1] << 8 | p[2];
        in_have = in_next = 0;
        from = 3;
    } else if (in_have >= in_need || p[0] != in_next++) {
        in_need = 0; /* not understood */
        return;
    }
    for (int i = from; i < n; i++, in_have++) {
        if (in_have < (int)sizeof heard) {
            heard[in_have] = p[i];
        }
    }
    if (in_have >= in_need && in_need >= 2 && heard[0] == 0xFF) {
        message();
        in_need = 0;
    }
}

void phone_work(void) {
    if (page != PHONE) {
        phone_rings = 0;
    }
    if (clock_ready) {
        clock_ready = 0;
        const u8 *c = clock_new;
        int y = (c[0] << 8 | c[1]) - 2000;
        if (y >= 26 && y < 100 && c[2] - 1u < 12 && c[3] - 1u < 31 && c[4] < 24 && c[5] < 60 && c[6] < 60) {
            year = y;
            month = c[2];
            day = c[3];
            tod = c[4] * 3600 + c[5] * 60 + c[6];
            set_clock(6, 0); /* also corrects the day and the weekday */
            lost = 0;
            time_note();
        }
    }
    if (find) {
        find = 0;
        asleep = dark = 0;
        used = now;
        motor(strength);
        buzzing = 1;
        buzz_end = now + 1500;
    }
}

SMALL_CODE_END
