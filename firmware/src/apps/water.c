/* Hydration screen. */
#include "apps/water.h"

#include "common.h"
#include "gfx/colours.h"
#include "gfx/drawing.h"
#include "gfx/fonts.h"
#include "gfx/text.h"
#include "system/clock.h"
#include "system/state.h"
#include "ui/widgets.h"

SMALL_CODE_BEGIN

float water_shown;

static u32 sea(int y) {
    int q = (int)(clamp01((y - 128) / 112.f) * 255);
    return C(50 - q * 20 / 255, 195 - q * 110 / 255, 255);
}

float wtop;

SMALL_CODE_END

void draw_water(void) {
    float up = clamp01(T * 1.2f);
    up = up * (2 - up);
    float top = 240 - up * (48 + 64 * sqrt_(minf(1, water_shown / wgoal)));
    wtop = top;
    int y0 = fl(top) - 8, y1 = fl(top) + 5;
    if (y0 < YA) {
        y0 = YA;
    }
    if (y1 > YB) {
        y1 = YB;
    }
    static float w1[61], w2[61];
    for (int i = 0; i < 61; i++) {
        w1[i] = top + 4 * sint(i * 4 / 190.f + T * .35f);
        w2[i] = top - 3 + 4 * sint(i * 4 / 160.f - T * .28f + .4f);
    }
    for (int y = y0; y <= y1; y++) {
        u32 back = spread(C(16, 70, 92)), c = ink565(sea(y)), cs = spread(sea(y));
        u16 *R_ = &S[y * 240];
        for (int x = CL[y]; x <= CR[y]; x++) {
            int i = x >> 2;
            float f = (x & 3) * .25f, a = y - w1[i] - (w1[i + 1] - w1[i]) * f + .5f;
            if (a >= 1) {
                R_[x] = (u16)c;
                continue;
            }
            float b = y - w2[i] - (w2[i + 1] - w2[i]) * f + .5f;
            if (b > 0) {
                blot(R_ + x, back, clamp01(b));
            }
            if (a > 0) {
                blot(R_ + x, cs, a);
            }
        }
    }
    for (int y = y1 + 1 < YA ? YA : y1 + 1; y <= YB; y++) {
        if (CL[y] <= CR[y] && y > top) {
            fill(CL[y], CR[y], y, sea(y));
        }
    }
    header("Hydration", SKY);
    char b[8], *p = num(b, water / 1000, 1);
    *p++ = '.';
    int c = water % 1000 / 10;
    if (c % 10) {
        num(p, c, 2);
    } else {
        num(p, c / 10, 1);
    }
    int w = width(&F64, b), x = 120 - (w + 22) / 2;
    text(&F64, x, 107, LEFT, b, WHITE);
    text(&F28, x + w + 8, 107, LEFT, "L", SKY);
    {
        char g[20] = "of ";
        p = num(g + 3, wgoal / 1000, 1);
        *p++ = '.';
        p = num(p, wgoal % 1000 / 10, 2);
        if (p[-1] == '0') {
            p--;
        }
        put_s(p, " L today");
        text(&F14, 120, 124, MID, water >= wgoal ? "Goal reached" : g, GREY);
    }
    rrect(68, 164, 104, 38, 19, 0);
    text(&F18, 120, 189, MID, "+ 250 ml", WHITE);
}
