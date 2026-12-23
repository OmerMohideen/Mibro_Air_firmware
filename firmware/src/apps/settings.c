/* Settings: scrolling cards, sub-pages, switches. */
#include "apps/settings.h"

#include "apps/calibration.h"
#include "common.h"
#include "gfx/colours.h"
#include "gfx/drawing.h"
#include "gfx/fonts.h"
#include "gfx/text.h"
#include "system/clock.h"
#include "system/motion.h"
#include "system/state.h"
#include "ui/navigation.h"
#include "ui/pages.h"
#include "ui/render.h"
#include "version.h"

SMALL_CODE_BEGIN

/* 1 off, 2 restart, 3 restart into the original; the row that waits for its second tap */
int leave_to;

u32 leave_at;

int armed = -1;

u32 armed_at;

/* one row for each thing; page 2 and 5 are not needed any more */
const Item LIST[7][8] = {{{NAV, S_DISPLAY, "Display"},
                          {STEPPER, 4, "Vibration", &strength},
                          {NAV, S_GOALS, "Goals"},
                          {NAV, S_CLOCK, "Clock"},
                          {SWITCH, 1, "Low Power", &lowp},
                          {ACTION, CALIB, "Adjust Touch"},
                          {NAV, S_POWER, "Power"},
                          {NAV, S_ABOUT, "About"}},
                         {{SUN, 0, "Brightness", &bright, 0, 4, 1},
                          {STEPPER, 5, "Screen off", &sleep_i, 0, 4, 1},
                          {SWITCH, 0, "Always On", &aod},
                          {SWITCH, 2, "Wake", &raise_on}},
                         {{0}},
                         {{STEPPER, 0, "Steps a day", &goal, 2000, 20000, 500},
                          {STEPPER, 2, "Water a day", &wgoal, 1000, 4000, 250},
                          {SWITCH, 3, "Move", &move_on}},
                         {{SWITCH, 0, "24 Hour", &h24},
                          {STEPPER, 6, "Hour", &fix, -1, 1, 1},
                          {STEPPER, 3, "Minute", &fix, -1, 1, 1},
                          {STEPPER, 7, "Day", &fix, -1, 1, 1},
                          {STEPPER, 8, "Month", &fix, -1, 1, 1},
                          {STEPPER, 9, "Year", &fix, -1, 1, 1}},
                         {{LEAVE, 1, "Shut Down"}, {LEAVE, 2, "Restart"}, {LEAVE, 3, "Original"}},
                         {{INFO, 0, "Version"},
                          {INFO, 1, "Battery"},
                          {INFO, 2, "Uptime"},
                          {INFO, 3, "Motion"},
                          {INFO, 4, "Steps"}}};

#define TOP 48 /* where the first row starts, row height, distance from row to row */

#define ROW_H 52

#define PITCH 57

float roll_y[7], roll_to[7];

int held_row = -1;

static int *flip;

u32 flip_at;

int set_id(int p) {
    return p == SETTINGS ? 0 : p >= S_DISPLAY && p < PICK ? p - S_DISPLAY + 1 : -1;
}

COLD static int rows(int id) {
    int n = 0;
    while (n < 8 && LIST[id][n].kind) {
        n++;
    }
    return n;
}

/* scrolled so that row k is in the middle */
COLD static float rest_at(int k) {
    return k < 2 ? 0 : TOP + ROW_H * .5f + PITCH * k - 119.5f;
}

COLD float list_end(int id) {
    return rest_at(rows(id) - 2);
}

COLD int row_at(int id, int y) {
    float f = (y - TOP + roll_y[id] + (PITCH - ROW_H) * .5f) / PITCH;
    int k = fl(f);
    return f >= 0 && k < rows(id) ? k : -1;
}

COLD static u32 fade(u32 c, float f) {
    int q = (int)(clamp01(f) * 256);
    return C((c >> 16 & 255) * q >> 8, (c >> 8 & 255) * q >> 8, (c & 255) * q >> 8);
}

COLD static void small_icon(int p, float x, float y, float f) {
    static const u32 bg[8] = {C(30, 130, 255), C(255, 70, 80),   C(235, 50, 130), C(255, 140, 20),
                              C(240, 180, 20), C(120, 120, 130), C(40, 170, 230), 0};
    int k = p == CALIB ? 6 : p - S_DISPLAY;
    u32 w = fade(WHITE, f);
    dot(x, y, 14, fade(bg[k], f));
    switch (p) {
    case S_DISPLAY:
        dot(x, y, 4, w);
        for (int i = 0; i < 8; i++) {
            float s = sint(i / 8.f), c = cost(i / 8.f);
            line(x + 6.6f * s, y + 6.6f * c, x + 8.8f * s, y + 8.8f * c, .9f, w, 1);
        }
        break;
    case S_VIBRATE:
        rrect(x - 3.5f, y - 6.5f, 8, 14, 2.5f, w);
        line(x - 7, y - 3, x - 7, y + 3, .9f, w, 1);
        line(x + 7, y - 3, x + 7, y + 3, .9f, w, 1);
        break;
    case S_GOALS:
        arc(x, y, 8, 1.4f, 0, .75f, w);
        arc(x, y, 4, 1.4f, 0, .6f, w);
        break;
    case S_CLOCK:
        arc(x, y, 8, 1.1f, 0, 1, w);
        line(x, y, x, y - 5, 1, w, 1);
        line(x, y, x + 3.5f, y + 1.5f, 1, w, 1);
        break;
    case S_POWER:
        rrect(x - 8, y - 4.5f, 14, 10, 2.5f, w);
        line(x + 8, y - 1, x + 8, y + 1.5f, 1, w, 1);
        rrect(x - 6, y - 2.5f, 5, 6, 1, fade(bg[k], f));
        break;
    case CALIB:
        arc(x, y, 7.5f, 1, 0, 1, w);
        dot(x, y, 3, w);
        break;
    case S_ABOUT:
        dot(x, y - 5.5f, 1.7f, w);
        line(x, y - 1, x, y + 6, 1.5f, w, 1);
        break;
    }
}

FAR static void leave_icon(int k, float x, float y, float f) {
    u32 w = fade(WHITE, f);
    dot(x, y, 14, fade(k == 1 ? C(235, 60, 55) : k == 2 ? C(40, 140, 250) : C(120, 120, 130), f));
    if (k < 3) {
        arc(x, y + (k == 1), 6.8f, 1.2f, k == 1 ? .12f : .1f, k == 1 ? .76f : .75f, w);
        if (k == 1) {
            line(x, y - 8, x, y - 1, 1.2f, w, 1);
        } else {
            tri(x - 1, y - 10.5f, x - 1, y - 3, x + 5, y - 6.8f, w);
        }
    } else {
        rrect(x - 5.5f, y - 5.5f, 11, 11, 3.5f, w);
        rrect(x - 3, y - 9, 6, 18, 1.5f, w);
        dot(x, y, 3.6f, fade(C(120, 120, 130), f));
    }
}

COLD void draw_settings(int p) {
    int id = set_id(p), n_ = rows(id);
    static const char *const TITLE[7] = {"Settings", "Display", "", "Goals", "Clock", "Power", "About"};
    char b[20], *q;
    float roll = roll_y[id];
    {
        float f = clamp01(1 - roll / 22);
        int y = (int)(35 - roll);
        if (f > .02f) {
            text(&F18, 120, y, MID, TITLE[id], fade(C(40, 145, 255), f));
            if (id) {
                float x = 119.5f - width(&F18, TITLE[id]) * .5f - 17;
                line(x + 5, y - 13, x, y - 7, 1.6f, fade(C(40, 145, 255), f), 1);
                line(x, y - 7, x + 5, y - 1, 1.6f, fade(C(40, 145, 255), f), 1);
            }
        }
    }
    for (int k = 0; k < n_; k++) {
        const Item *i = &LIST[id][k];
        float y = TOP + k * PITCH - roll, m = y + ROW_H * .5f - .5f;
        if (y > 239 || y + ROW_H < 0) {
            continue;
        }
        /* cards follow the round edge */
        float off = fabsf_(m - 119.5f), far = off + ROW_H * .5f - 9,
              half = far < 113 ? sqrt_(114 * 114 - far * far) : 15;
        if (half > 105) {
            half = 105;
        }
        if (half < 84) {
            half = 84;
        }
        float f = 1 - maxf(0, off - 62) / 60;
        if (f < .25f) {
            f = .25f;
        }
        float x = 119.5f - half, w = 2 * half;
        int one = (int)(m + 7), up = (int)(m - 2), low = (int)(m + 16);
        u32 ink = fade(WHITE, f), dim = fade(C(160, 160, 168), f), on = fade(C(48, 209, 88), f);
        rrect(x, y, w, ROW_H, 19, fade(k == held_row && p == page ? C(72, 72, 78) : C(38, 38, 42), f));
        b[0] = 0;
        switch (i->kind) {
        case NAV:
        case ACTION:
            small_icon(i->to, x + 27, m, f);
            if (i->to == S_DISPLAY) {
                q = put_s(b, "Brightness ");
                num(q, bright + 1, 1);
            }
            if (i->to == S_GOALS) {
                q = num(b, goal, 1);
                put_s(q, " steps");
            }
            if (i->to == S_CLOCK) {
                put_s(b, h24 ? "24 hour" : "12 hour");
            }
            if (i->to == S_POWER) {
                put_s(b, "Off, restart");
            }
            if (i->to == CALIB) {
                put_s(b, "Five dots");
            }
            if (i->to == S_ABOUT) {
                put_s(b, "Version " VERSION);
            }
            text(&F18, (int)x + 50, up, LEFT, i->t, ink);
            text(&F14, (int)x + 50, low, LEFT, b, dim);
            break;
        case SWITCH: {
            float g = *i->v ? 1 : 0;
            if (flip == i->v && view - flip_at < 170) {
                float a = (view - flip_at) / 170.f;
                g = *i->v ? a : 1 - a;
            }
            if (i->to) {
                text(&F18, (int)x + 17, up, LEFT, i->t, ink);
                text(&F14, (int)x + 17, low, LEFT,
                     i->to == 1   ? "Saves battery"
                     : i->to == 2 ? "Raise wrist"
                                  : "Hourly alert",
                     dim);
            } else {
                text(&F18, (int)x + 17, one, LEFT, i->t, ink);
            }
            float sx = x + w - 58, sy = m - 13;
            rrect(sx, sy, 45, 27, 13.5f, g > .5f ? on : fade(C(95, 95, 105), f));
            dot(sx + 13 + 19 * g, sy + 13, 11.2f, ink);
            break;
        }
        case STEPPER:
        case SUN:
            for (int e = 0; e < 2; e++) {
                float c = e ? x + w - 27 : x + 26;
                dot(c, m, 19, fade(C(66, 66, 73), f));
                line(c - 7, m, c + 7, m, 1.7f, ink, 1);
                if (e) {
                    line(c, m - 7, c, m + 7, 1.7f, ink, 1);
                }
            }
            text(&F14, 120, up - 2, MID, i->t, dim);
            if (i->kind == SUN) {
                for (int n = 0; n < 5; n++) {
                    rrect(80 + n * 16.5f, m + 7, 13, 6, 3, n <= bright ? on : fade(C(74, 74, 82), f));
                }
                break;
            }
            if (i->to == 0) {
                num(b, *i->v, 1);
            }
            if (i->to == 4) {
                if (vib_on) {
                    q = num(b, strength, 1);
                    put_s(q, "%");
                } else {
                    put_s(b, "Alarms only");
                }
            }
            if (i->to == 2) {
                q = num(b, *i->v / 1000, 1);
                *q++ = '.';
                q = num(q, *i->v % 1000 / 10, 2);
                put_s(q, " L");
            }
            if (i->to == 3 || i->to == 6) {
                put_s(b, clock_);
            }
            if (i->to == 7) {
                num(b, day, 1);
            }
            if (i->to == 8) {
                num(b, month, 1);
            }
            if (i->to == 9) {
                num(b, 2000 + year, 1);
            }
            if (i->to == 5) {
                static const char *const W[5] = {"10 sec", "20 sec", "30 sec", "1 min", "Never"};
                put_s(b, W[sleep_i]);
            }
            text(i->to == 4 && !vib_on ? &F14 : &F18, 120, low + 1, MID, b, ink);
            break;
        case LEAVE:
            leave_icon(i->to, x + 27, m, f);
            {
                int a = armed == i->to && now - armed_at < 3000;
                text(&F18, (int)x + 50, up, LEFT, i->t, ink);
                text(&F14, (int)x + 50, low, LEFT,
                     leave_to == i->to ? "Bye"
                     : a               ? "Tap again"
                     : i->to == 1      ? "All off"
                     : i->to == 2      ? "Start again"
                                       : "Until next start",
                     a ? C(255, 170, 60) : dim);
            }
            break;
        case INFO:
            text(&F18, (int)x + 17, one, LEFT, i->t, ink);
            if (i->to == 0) {
                put_s(b, VERSION);
            }
            if (i->to == 1) {
                q = num(b, volts / 1000, 1);
                *q++ = '.';
                q = num(q, volts % 1000 / 10, 2);
                put_s(q, " V");
            }
            if (i->to == 2) {
                q = num(b, view / 3600000, 1);
                q = put_s(q, "h ");
                q = num(q, view / 60000 % 60, 1);
                put_s(q, "m");
            }
            if (i->to == 3) {
                put_s(b, motion_ok ? "OK" : "None");
            }
            if (i->to == 4) {
                num(b, steps, 1);
            }
            text(&F18, (int)(x + w) - 16, one, RIGHT, b, dim);
            break;
        }
    }
    float e = list_end(id);
    if (e > 0) {
        float s = clamp01(roll / e), len = .045f;
        arc(119.5f, 119.5f, 116.5f, 1.5f, .2f, .3f, C(45, 45, 50));
        arc(119.5f, 119.5f, 116.5f, 1.5f, .2f + (.1f - len) * s, .2f + (.1f - len) * s + len, WHITE);
    }
}

COLD void set_tap(int x, int y) {
    int id = set_id(page), k = row_at(id, y);
    if (k < 0) {
        if (y < TOP) {
            slide_to(parent(page), 0);
        }
        return;
    }
    const Item *i = &LIST[id][k];
    switch (i->kind) {
    case NAV:
        roll_y[set_id(i->to)] = roll_to[set_id(i->to)] = 0;
        slide_to(i->to, 1);
        break;
    case LEAVE:
        if (leave_to) {
            break;
        }
        if (armed == i->to && now - armed_at < 3000) {
            leave_to = i->to;
            leave_at = now;
            buzz(200);
        } else {
            armed = i->to;
            armed_at = now;
            buzz(60);
        }
        break;
    case ACTION:
        page = CALIB;
        show(CALIB);
        last = -1;
        cal_i = cal_n = cal_on = cal_bad = 0;
        cal_sx = cal_sy = 0;
        break;
    case SWITCH:
        *i->v = !*i->v;
        flip = i->v;
        flip_at = now;
        buzz(60);
        break;
    case SUN:
    case STEPPER: {
        int up = x > 145, d = up ? i->by : x < 95 ? -i->by : 0;
        if (!up && x >= 95) {
            break;
        }
        if (i->to == 3 || i->to >= 6) {
            set_clock(i->to, d);
            break;
        }
        /* below the weakest: off */
        if (i->to == 4) {
            if (up) {
                if (!vib_on) {
                    vib_on = 1;
                    strength = 40;
                } else if (strength < 100) {
                    strength += 20;
                }
            } else if (strength > 40 && vib_on) {
                strength -= 20;
            } else {
                vib_on = 0;
            }
            buzz(120);
            break;
        }
        int v = *i->v + d;
        if (v < i->lo) {
            v = i->lo;
        }
        if (v > i->hi) {
            v = i->hi;
        }
        if (v != *i->v) {
            *i->v = v;
            buzz(60);
        }
        break;
    }
    }
}

/* let go: choose the row that will stop in the middle */
COLD void aim_roll(float v) {
    int id = set_id(page);
    float e = list_end(id), to = roll_y[id] + v * .2f, best = 1e9f;
    for (int k = 1; k < rows(id); k++) {
        float q = rest_at(k), d = fabsf_(q - to);
        if (q <= e && d < best) {
            best = d;
            roll_to[id] = q;
        }
    }
}

/* the list follows the finger; afterwards it glides to its place */
COLD void set_roll(int touching, float dy, float s) {
    int id = set_id(page);
    float *r = &roll_y[id], e = list_end(id);
    if (touching) {
        if ((*r < 0 && dy > 0) || (*r > e && dy < 0)) {
            dy *= .4f;
        }
        *r -= dy;
        return;
    }
    float d = roll_to[id] - *r;
    if (fabsf_(d) < .6f) {
        *r = roll_to[id];
    } else {
        *r += d * minf(1, s * 11);
    }
}

SMALL_CODE_END
