/* Parts that several screens share: title, buttons, rings, big numbers. */
#include "ui/widgets.h"

#include "common.h"
#include "gfx/colours.h"
#include "gfx/drawing.h"
#include "gfx/fonts.h"
#include "gfx/text.h"
#include "system/clock.h"
#include "system/heart_rate.h"
#include "system/state.h"
#include "ui/faces.h"
#include "ui/navigation.h"
#include "ui/pages.h"

SMALL_CODE_BEGIN

float part(int v, int of) {
    return v <= 0 ? 0 : v >= of ? 1 : (float)v / of;
}

float grown(void) {
    float e = 1 - clamp01(T * 1.4f);
    return 1 - e * e * e;
}

/* steps, active minutes, water: all real */
void rings(float x, float y, float r, float hw) {
    static const u32 on[3] = {PINK, LIME, SKY}, off[3] = {C(60, 14, 24), C(46, 56, 12), C(12, 44, 60)};
    float v[3] = {part(steps, goal), part(active, 30), part(water, wgoal)};
    float g = page == CLOCK && face < 2 && !asleep ? grown() : 1;
    for (int i = 0; i < 3; i++) {
        float q = r - i * (hw * 2 + 1.2f);
        arc(x, y, q, hw, 0, 1, off[i]);
        arc(x, y, q, hw, 0, v[i] * g, on[i]);
    }
}

void header(const char *t, u32 c) {
    text(&F18, 120, 35, MID, t, c);
    text(&F14, 120, 53, MID, clock_, WHITE);
}

void hand(float a, float r0, float r1, float hw, u32 c) {
    float s = sint(a), k = -cost(a);
    line(119.5f + s * r0, 119.5f + k * r0, 119.5f + s * r1, 119.5f + k * r1, hw, c, 1);
}

void pill(float x, float y, float w, float h, const char *t, u32 bg, u32 fg) {
    rrect(x, y, w, h, h * .5f, bg);
    if (t) {
        text(&F18, (int)(x + w * .5f + .5f), (int)(y + h * .5f + 6.5f), MID, t, fg);
    }
}

void play_icon(float x, float y, int on, u32 c) {
    if (on) {
        line(x - 4.5f, y - 7, x - 4.5f, y + 7, 2.2f, c, 1);
        line(x + 4.5f, y - 7, x + 4.5f, y + 7, 2.2f, c, 1);
    } else {
        tri(x - 5, y - 9, x - 5, y + 9, x + 10, y, c);
    }
}

/* the round button with a progress ring */
void main_button(int on, float part_, u32 c, u32 dark) {
    arc(119.5f, 196, 25, 1.7f, 0, 1, dark);
    arc(119.5f, 196, 25, 1.7f, 0, part_, c);
    dot(119.5f, 196, 21, DARK);
    play_icon(119.5f, 196, on, WHITE);
}

COLD void reset_button(float x, float y) {
    dot(x, y, 19, DARK);
    arc(x, y, 7.5f, 1.4f, .12f, .88f, WHITE);
    tri(x - 9.5f, y - 8.5f, x - 1.5f, y - 9.5f, x - 5.5f, y - 2.5f, WHITE);
}

/* one big white number with a coloured unit */
void big(const char *b, const char *unit, u32 c, int y) {
    int w = width(&F64, b), u = unit ? width(&F28, unit) + 6 : 0, x = 120 - (w + u) / 2;
    text(&F64, x, y, LEFT, b, WHITE);
    if (unit) {
        text(&F28, x + w + 6, y, LEFT, unit, c);
    }
}

void minus_(float x, float y) {
    line(x - 6, y, x + 6, y, 1.5f, WHITE, 1);
}

void plus_(float x, float y) {
    minus_(x, y);
    line(x, y - 6, x, y + 6, 1.5f, WHITE, 1);
}

char *mmss(char *p, u32 s) {
    p = num(p, s / 60, s < 600 ? 1 : 2);
    *p++ = ':';
    return num(p, s % 60, 2);
}

COLD void cross_(float x, float y, float r, u32 c) {
    line(x - r, y - r, x + r, y + r, 2, c, 1);
    line(x - r, y + r, x + r, y - r, 2, c, 1);
}

COLD void two_buttons(u32 c) {
    dot(82, 197, 22, DARK);
    cross_(81.5f, 196.5f, 6.5f, WHITE);
    dot(158, 197, 22, c);
    line(149, 197, 155, 203, 2.2f, 0, 1);
    line(155, 203, 167, 190, 2.2f, 0, 1);
}

COLD void chevron(float x, float y, int d, u32 c) {
    line(x - 4 * d, y - 8, x + 4 * d, y, 2, c, 1);
    line(x + 4 * d, y, x - 4 * d, y + 8, 2, c, 1);
}

COLD void bolt(float x, float y, float k, u32 c) {
    static const signed char P[4][6] = {
        {3, -16, -10, 3, 1, 3}, {-3, 16, 10, -3, -1, -3}, {1, -3, -1, 3, 3, 3}, {-1, -3, 2, -3, 1, 3}};
    for (int i = 0; i < 4; i++) {
        const signed char *p = P[i];
        tri(x + p[0] * k, y + p[1] * k, x + p[2] * k, y + p[3] * k, x + p[4] * k, y + p[5] * k, c);
    }
}

COLD void charge_sign(void) {
    arc(119.5f, 119.5f, 118, 1.5f, 0, 1, C(20, 60, 30));
    arc(119.5f, 119.5f, 118, 1.5f, 0, percent / 100.f, LIME);
    dot(119.5f, 231, 9, 0);
    /* it beats; always-on shows one picture a second, so there it stays still */
    bolt(119.5f, 230, asleep ? .45f : .45f + .1f * sint(view % 1400 / 1400.f), LIME);
}

COLD void facts3(int avg) {
    char b[12], *p;
    static const u32 K[3] = {PINK, SKY, ORANGE};
    int st = steps - sp_from, walks = sp_kind < 3 || sp_kind == 7, m = st * (sp_kind < 2 ? 100 : 70) / 100;
    const char *u[3] = {"BPM", walks ? "km" : "steps", "kcal"};
    for (int i = 0; i < 3; i++) {
        if (i == 0) {
            int v = avg ? sp_n ? sp_beats / sp_n : 0 : bpm_good > 1 ? bpm : 0;
            if (v) {
                num(b, v, 1);
            } else {
                put_s(b, "--");
            }
        } else if (i == 2) {
            num(b, (int)sp_kcal, 1);
        } else if (walks) {
            p = num(b, m / 1000, 1);
            *p++ = '.';
            num(p, m % 1000 / 10, 2);
        } else {
            num(b, st, 1);
        }
        text(&F18, 56 + i * 64, 142, MID, b, WHITE);
        text(&F14, 56 + i * 64, 159, MID, u[i], K[i]);
    }
}

SMALL_CODE_END
