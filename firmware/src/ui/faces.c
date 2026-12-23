/* The watch faces, and choosing one. */
#include "ui/faces.h"

#include "common.h"
#include "gfx/colours.h"
#include "gfx/drawing.h"
#include "gfx/fonts.h"
#include "gfx/text.h"
#include "system/clock.h"
#include "system/state.h"
#include "ui/icons.h"
#include "ui/pages.h"
#include "ui/widgets.h"

SMALL_CODE_BEGIN

static void draw_analog(void) {
    for (int i = 0; i < 60; i++) {
        float a = i / 60.f;
        if (i % 5) {
            hand(a, 109, 115, .8f, C(95, 95, 100));
        } else if (i % 15) {
            hand(a, 100, 114, 2.3f, WHITE);
        }
    }
    text(&F28, 120, 33, MID, "12", WHITE);
    text(&F28, 120, 227, MID, "6", WHITE);
    text(&F28, 234, 130, RIGHT, "3", WHITE);
    text(&F28, 7, 130, LEFT, "9", WHITE);
    rings(119.5f, 74, 17, 2.5f);
    text(&F18, 120, 176, MID, date_, ORANGE);
    float m = (minute + second / 60.f) / 60, h = (hour % 12 + m) / 12, s = (second + ms) / 60;
    hand(h, 0, 18, 1.6f, WHITE);
    hand(h, 18, 54, 5, WHITE);
    hand(m, 0, 18, 1.6f, WHITE);
    hand(m, 18, 88, 4.2f, WHITE);
    hand(s, -20, 100, 1, ORANGE);
    dot(119.5f, 119.5f, 5.5f, WHITE);
    dot(119.5f, 119.5f, 3.6f, ORANGE);
    dot(119.5f, 119.5f, 1.4f, 0);
}

static void draw_digital(void) {
    char b[24], *p;
    if (h24) {
        text(&F18, 120, 42, MID, date_, ORANGE);
    } else {
        p = put_s(b, date_);
        put_s(p, hour < 12 ? " AM" : " PM");
        text(&F18, 120, 42, MID, b, ORANGE);
    }
    text(&F64, 120, 102, MID, clock_, WHITE);
    rings(72, 150, 29, 4.3f);
    p = num(b, steps, 1);
    *p++ = '/';
    num(p, goal, 1);
    text(&F18, 114, 141, LEFT, b, PINK);
    p = num(b, active, 1);
    put_s(p, "/30");
    text(&F18, 114, 161, LEFT, b, LIME);
    p = num(b, water, 1);
    *p++ = '/';
    num(p, wgoal, 1);
    text(&F18, 114, 181, LEFT, b, SKY);
    const char *t;
    if (timer_on) {
        t = "Timer";
        mmss(b, (timer_ms + 999) / 1000);
    } else if (al_on) {
        t = "Alarm";
        p = num(b, h24 ? al_h : (al_h + 11) % 12 + 1, h24 ? 2 : 1);
        *p++ = ':';
        p = num(p, al_m, 2);
        if (!h24) {
            put_s(p, al_h < 12 ? " AM" : " PM");
        }
    } else {
        t = "Battery";
        p = num(b, percent < 0 ? 0 : percent, 1);
        put_s(p, usb ? "% charging" : "%");
    }
    line(84, 200, 84, 219, 1.5f, PURPLE, 1);
    text(&F14, 93, 206, LEFT, t, WHITE);
    text(&F14, 93, 222, LEFT, b, PURPLE);
}

/* the chosen face; zoom: 0 full screen, 1 small in the chooser */
int face, zoom_dir;

float zoom;

static const char *const FACE_NAME[FACES] = {"Classic", "Digital", "Activity", "Chrono", "Diver",
                                             "Pilot",   "Info",    "Bold",     "Night"};

#define LUME C(190, 255, 215)

/* a hand with a black edge: stays readable on anything */
static void ohand(float a, float r0, float r1, float hw, u32 c) {
    hand(a, r0, r1, hw + 1.7f, 0);
    hand(a, r0, r1, hw, c);
}

static float ang_h(void) {
    return (hour % 12 + (minute + second / 60.f) / 60) / 12;
}

static float ang_m(void) {
    return (minute + second / 60.f) / 60;
}

static float ang_s(void) {
    return (second + ms) / 60;
}

static void px(float a, float r, float side, float *x, float *y) {
    float s = sint(a), k = -cost(a);
    *x = 119.5f + s * r - k * side;
    *y = 119.5f + k * r + s * side;
}

static char *short_(char *b, int v) {
    char *p;
    if (v < 1000) {
        return num(b, v, 1);
    }
    p = num(b, v / 1000, 1);
    if (v < 10000) {
        *p++ = '.';
        p = num(p, v / 100 % 10, 1);
    }
    return put_s(p, "k");
}

static char *litres(char *b) {
    char *p = num(b, water / 1000, 1);
    *p++ = '.';
    return num(p, water / 100 % 10, 1);
}

static void track(float r0, float r1, u32 c, u32 c5, float w5) {
    for (int i = 0; i < 60; i++) {
        if (i % 5) {
            hand(i / 60.f, r0, r1, .7f, c);
        } else {
            hand(i / 60.f, r0 - (w5 > 1.5f ? 2 : 0), r1, w5, c5);
        }
    }
}

/* rings under the hands */
static void face_activity(void) {
    track(107, 114, C(85, 85, 92), WHITE, 1.7f);
    rings(119.5f, 119.5f, 91, 7.4f);
    text(&F14, 120, 156, MID, date_, WHITE);
    ohand(ang_h(), 0, 54, 4.6f, WHITE);
    ohand(ang_m(), 0, 96, 3.6f, WHITE);
    ohand(ang_s(), -22, 108, .9f, ORANGE);
    dot(119.5f, 119.5f, 5.5f, WHITE);
    dot(119.5f, 119.5f, 3, ORANGE);
}

/* three small dials: battery, steps, water */
static void sub(float x, float y, float v, u32 c, const char *n) {
    dot(x, y, 29, C(58, 58, 64));
    dot(x, y, 28, C(24, 24, 28));
    for (int i = 1; i < 8; i++) {
        float a = .625f + i * .09375f, s = sint(a), k = -cost(a), q = i % 4 ? 23.5f : 21;
        line(x + s * q, y + k * q, x + s * 26, y + k * 26, i % 4 ? .6f : 1, i % 4 ? C(120, 120, 128) : WHITE,
             1);
    }
    text(&F14, (int)(x + .5f), (int)y + 23, MID, n, c);
    float a = .625f + .75f * v, s = sint(a), k = -cost(a);
    line(x - s * 5, y - k * 5, x + s * 18, y + k * 18, 1.3f, c, 1);
    dot(x, y, 3, c);
}

static void face_chrono(void) {
    char b[12];
    track(109, 115, C(110, 110, 118), WHITE, 1.2f);
    for (int i = 0; i < 12; i++) {
        if (i) {
            hand(i / 12.f, 89, 102, 2.5f, WHITE);
        } else {
            hand(-.006f, 87, 102, 2.3f, WHITE);
            hand(.0105f, 87, 102, 2.3f, WHITE);
        }
    }
    int q = percent < 0 ? 0 : percent;
    put_s(num(b, q, 1), "%");
    sub(67.5f, 119.5f, q / 100.f, LIME, b);
    short_(b, steps);
    sub(171.5f, 119.5f, part(steps, goal), PINK, b);
    put_s(litres(b), "L");
    sub(119.5f, 171.5f, part(water, wgoal), SKY, b);
    text(&F18, 120, 75, MID, date_, WHITE);
    float h = ang_h(), m = ang_m();
    ohand(h, 0, 16, 1.6f, WHITE);
    ohand(h, 16, 56, 4.4f, WHITE);
    hand(h, 20, 53, 1.6f, C(70, 70, 78));
    ohand(m, 0, 16, 1.6f, WHITE);
    ohand(m, 16, 92, 3.7f, WHITE);
    hand(m, 20, 89, 1.2f, C(70, 70, 78));
    ohand(ang_s(), -24, 106, .9f, ORANGE);
    dot(119.5f, 119.5f, 5, ORANGE);
    dot(119.5f, 119.5f, 1.8f, 0);
}

/* diving watch: turning ring outside, big glowing marks, date window */
static void face_diver(void) {
    char b[8];
    arc(119.5f, 119.5f, 104.5f, 11.5f, 0, 1, C(12, 62, 112));
    tri(110, 5, 129, 5, 119.5f, 22, WHITE);
    for (int i = 1; i < 60; i++) {
        float a = i / 60.f;
        if (i % 10 == 0) {
            num(b, i, 1);
            text(&F18, (int)(120 + 104.5f * sint(a)), (int)(126.5f - 104.5f * cost(a)), MID, b, WHITE);
        } else if (i % 5 == 0) {
            hand(a, 98, 111, 1.6f, WHITE);
        } else if (i < 20) {
            hand(a, 104, 110, .7f, C(170, 200, 225));
        }
    }
    for (int i = 0; i < 60; i++) {
        if (i % 5) {
            hand(i / 60.f, 85, 89, .6f, C(110, 110, 118));
        }
    }
    for (int i = 1; i < 12; i++) {
        float a = i / 12.f;
        if (i % 3) {
            dot(119.5f + 77 * sint(a), 119.5f - 77 * cost(a), 6, LUME);
        } else if (i != 3) {
            hand(a, 68, 83, 4, LUME);
        }
    }
    tri(109, 36, 130, 36, 119.5f, 54, LUME);
    rrect(181, 109, 26, 22, 4, WHITE);
    num(b, day, 1);
    text(&F18, 194, 126, MID, b, 0);
    put_s(num(b, percent < 0 ? 0 : percent, 1), "%");
    text(&F14, 120, 166, MID, b, GREY);
    float h = ang_h(), m = ang_m(), s = ang_s();
    ohand(h, 0, 48, 5.4f, WHITE);
    hand(h, 17, 45, 3, LUME);
    ohand(m, 0, 82, 4.6f, WHITE);
    hand(m, 17, 79, 2.3f, LUME);
    ohand(s, -20, 86, .9f, WHITE);
    float x, y;
    px(s, 60, 0, &x, &y);
    dot(x, y, 4.4f, WHITE);
    dot(x, y, 3, ORANGE);
    dot(119.5f, 119.5f, 6, WHITE);
    dot(119.5f, 119.5f, 2, 0);
}

/* pilot's watch: large numbers, triangle at the top, sword hands */
static void sword(float a, float r, float wide, float w, u32 c) {
    float x0, y0, x1, y1, x2, y2, x3, y3;
    for (int i = 0; i < 2; i++) {
        float e = i ? 0 : 1.8f;
        u32 q = i ? c : 0;
        px(a, 8 - e, 0, &x0, &y0);
        px(a, wide, w + e, &x1, &y1);
        px(a, wide, -w - e, &x2, &y2);
        px(a, r + e * 2, 0, &x3, &y3);
        tri(x0, y0, x1, y1, x2, y2, q);
        tri(x3, y3, x1, y1, x2, y2, q);
        px(a, wide, w - 1, &x1, &y1);
        px(a, wide, 1 - w, &x2, &y2);
        line(x1, y1, x2, y2, .8f, q, 1);
    }
    hand(a, 0, 14, 1.6f, c);
}

static void face_pilot(void) {
    char b[4];
    track(108, 115, C(130, 130, 138), WHITE, 1.9f);
    tri(108, 24, 131, 24, 119.5f, 44, WHITE);
    dot(101, 29, 2.6f, WHITE);
    dot(138, 29, 2.6f, WHITE);
    for (int i = 1; i < 12; i++) {
        float a = i / 12.f;
        num(b, i, 1);
        text(&F28, (int)(120 + 85 * sint(a)), (int)(129.5f - 85 * cost(a)), MID, b, WHITE);
    }
    text(&F14, 120, 168, MID, date_, YELLOW);
    sword(ang_h(), 58, 36, 6.4f, WHITE);
    sword(ang_m(), 100, 66, 5, WHITE);
    ohand(ang_s(), -24, 106, .9f, YELLOW);
    dot(119.5f, 119.5f, 5, YELLOW);
    dot(119.5f, 119.5f, 1.8f, 0);
}

/* digital with three gauges */
static void gauge(float x, int p, float v, u32 c, u32 dark, const char *n) {
    arc(x, 157, 25, 3.2f, .62f, 1.38f, dark);
    if (v > .004f) {
        arc(x, 157, 25, 3.2f, .62f, .62f + .76f * v, c);
    }
    text(&F18, (int)(x + .5f), 163, MID, n, WHITE);
    icon(p, x, 178, 8.5f);
}

static void face_info(void) {
    char b[16], *p;
    text(&F18, 120, 46, MID, date_, ORANGE);
    text(&F64, 120, 107, MID, clock_, WHITE);
    int q = percent < 0 ? 0 : percent;
    num(b, q, 1);
    gauge(56, BATTERY, q / 100.f, LIME, C(46, 56, 12), b);
    short_(b, steps);
    gauge(119.5f, STEPS, part(steps, goal), PINK, C(60, 14, 24), b);
    litres(b);
    gauge(183, WATER, part(water, wgoal), SKY, C(12, 44, 60), b);
    if (al_on) {
        p = put_s(b, "Alarm ");
        p = num(p, h24 ? al_h : (al_h + 11) % 12 + 1, h24 ? 2 : 1);
        *p++ = ':';
        num(p, al_m, 2);
    } else {
        p = num(b, active, 1);
        put_s(p, " min active");
    }
    text(&F14, 120, 212, MID, b, al_on ? PURPLE : GREY);
}

/* two big numbers; the edge counts the seconds */
static void face_bold(void) {
    char b[8];
    int h = h24 ? hour : (hour + 11) % 12 + 1;
    num(b, h, 2);
    textz(&F64, 119.5f, 113, MID, b, WHITE, 1.72f);
    num(b, minute, 2);
    textz(&F64, 119.5f, 204, MID, b, ORANGE, 1.72f);
    b[0] = DAYS[weekday][0];
    b[1] = DAYS[weekday][1];
    b[2] = DAYS[weekday][2];
    b[3] = 0;
    text(&F14, 31, 125, MID, b, GREY);
    num(b, day, 1);
    text(&F18, 209, 126, MID, b, WHITE);
    for (int i = 0; i < 60; i++) {
        hand(i / 60.f, 112, 116, 1.1f, i <= second ? ORANGE : C(52, 52, 58));
    }
}

/* only red, for the dark */
static void face_night(void) {
    char b[8];
    u32 r = C(215, 30, 20), d = C(130, 18, 12);
    for (int i = 0; i < 60; i++) {
        hand(i / 60.f, i % 5 ? 110 : 106, 115, i % 5 ? .8f : 1.7f, i <= minute ? r : C(62, 10, 7));
    }
    text(&F18, 120, 74, MID, date_, d);
    textz(&F64, 119.5f, 141, MID, clock_, r, 1.12f);
    put_s(num(b, percent < 0 ? 0 : percent, 1), "%");
    text(&F18, 120, 175, MID, b, d);
}

void draw_face(int f) {
    switch (f) {
    case 0:
        draw_analog();
        break;
    case 1:
        draw_digital();
        break;
    case 2:
        face_activity();
        break;
    case 3:
        face_chrono();
        break;
    case 4:
        face_diver();
        break;
    case 5:
        face_pilot();
        break;
    case 6:
        face_info();
        break;
    case 7:
        face_bold();
        break;
    default:
        face_night();
    }
}

COLD void draw_pick(int f) {
    float z = zoom * zoom * (3 - 2 * zoom);
    Z = 1 - .34f * z;
    ZY = -15 * z;
    draw_face(f);
    if (z > .02f) {
        arc(119.5f, 119.5f, 121, 2, 0, 1, f == face ? C(40, 145, 255) : C(85, 85, 92));
    }
    Z = 1;
    ZY = 0;
    if (zoom >= 1) {
        text(&F18, 120, 211, MID, FACE_NAME[f], WHITE);
        for (int i = 0; i < FACES; i++) {
            dot(119.5f + (i - (FACES - 1) * .5f) * 11, 225, i == f ? 3.2f : 2.2f,
                i == f ? WHITE : C(95, 95, 102));
        }
    }
}

SMALL_CODE_END
