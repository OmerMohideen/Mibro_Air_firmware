/* The app icons and the small figures for workouts. */
#include "ui/icons.h"

#include "common.h"
#include "gfx/colours.h"
#include "gfx/drawing.h"
#include "system/clock.h"
#include "system/state.h"
#include "ui/pages.h"

SMALL_CODE_BEGIN

/* small figures made of strokes: from x,y to x,y and half width x10; width 0 = a ring with that radius; 99 =
 * next sport */
static const signed char STROKE[][5] = {{4, -11, 4, -11, 26},
                                        {3, -7, -1, 1, 22},
                                        {-1, 1, 5, 4, 17},
                                        {5, 4, 3, 10, 17},
                                        {-1, 1, -4, 6, 17},
                                        {-4, 6, -10, 6, 17},
                                        {3, -6, 8, -2, 14},
                                        {3, -6, -4, -5, 14},
                                        {-4, -5, -6, -1, 14},
                                        {99},
                                        {3, -12, 3, -12, 24},
                                        {2, -8, -1, -1, 20},
                                        {-1, -1, 4, 2, 16},
                                        {4, 2, 2, 8, 16},
                                        {-1, -1, -4, 4, 16},
                                        {-4, 4, -9, 4, 16},
                                        {2, -7, 7, -4, 13},
                                        {2, -7, -5, -5, 13},
                                        {-11, 11, 10, 11, 14},
                                        {10, 11, 12, -3, 12},
                                        {99},
                                        {1, -12, 1, -12, 26},
                                        {1, -8, 0, 1, 22},
                                        {0, 1, 4, 11, 17},
                                        {0, 1, -5, 11, 17},
                                        {1, -7, 6, -1, 14},
                                        {1, -7, -4, -1, 14},
                                        {99},
                                        {-2, -12, -2, -12, 25},
                                        {-2, -8, -3, 1, 22},
                                        {-3, 1, -5, 11, 17},
                                        {-3, 1, 5, 5, 17},
                                        {-2, -7, 5, -6, 14},
                                        {-2, -7, -8, -3, 14},
                                        {10, 9, 10, 9, 28},
                                        {99},
                                        {-4, -8, -4, -8, 24},
                                        {-4, -4, -4, 4, 20},
                                        {-4, 4, -8, 12, 16},
                                        {-4, 4, 1, 12, 16},
                                        {-4, -3, 3, -6, 14},
                                        {3, -6, 6, -9, 9},
                                        {8, -11, 3, 0, 0},
                                        {10, 0, 10, 0, 14},
                                        {99},
                                        {-5, -10, -5, -10, 24},
                                        {-5, -6, -5, 3, 20},
                                        {-5, 3, -9, 12, 16},
                                        {-5, 3, 0, 12, 16},
                                        {-5, -5, 2, -2, 14},
                                        {2, -2, 5, -3, 9},
                                        {8, -4, 3, 0, 0},
                                        {9, 7, 9, 7, 17},
                                        {99},
                                        {-8, 6, 5, 0, 0},
                                        {8, 6, 5, 0, 0},
                                        {-8, 6, -2, -1, 10},
                                        {-2, -1, 6, -1, 10},
                                        {6, -1, 8, 6, 10},
                                        {-2, -1, 1, 6, 10},
                                        {1, 6, 6, -1, 10},
                                        {4, -12, 4, -12, 22},
                                        {-3, -3, 1, -8, 18},
                                        {1, -8, 6, -4, 12},
                                        {99},
                                        {-12, 9, -3, -8, 14},
                                        {-3, -8, 3, 3, 14},
                                        {2, 1, 5, -3, 14},
                                        {5, -3, 12, 9, 14},
                                        {12, 9, -12, 9, 14},
                                        {99},
                                        {0, 0, 11, 0, 0},
                                        {-11, 0, 11, 0, 9},
                                        {0, -11, 0, 11, 9},
                                        {-7, -8, -4, 0, 9},
                                        {-4, 0, -7, 8, 9},
                                        {7, -8, 4, 0, 9},
                                        {4, 0, 7, 8, 9},
                                        {99},
                                        {-1, -12, -1, -12, 24},
                                        {-1, -8, -2, 0, 20},
                                        {-2, 0, 3, 5, 16},
                                        {-2, 0, -6, 7, 16},
                                        {-8, 9, 8, 8, 12},
                                        {8, 8, 4, 0, 0},
                                        {8, 4, 6, -7, 11},
                                        {-1, -7, 6, -5, 13},
                                        {99},
                                        {0, -10, 0, -10, 26},
                                        {0, -6, 0, 3, 22},
                                        {-10, 8, 0, 4, 17},
                                        {0, 4, 10, 8, 17},
                                        {0, -5, -8, 3, 14},
                                        {0, -5, 8, 3, 14},
                                        {99},
                                        {-7, 0, 7, 0, 16},
                                        {-7, -6, -7, 6, 24},
                                        {7, -6, 7, 6, 24},
                                        {-11, -3, -11, 3, 17},
                                        {11, -3, 11, 3, 17},
                                        {99}};

COLD void figure(int n, float x, float y, float k, u32 c) {
    for (const signed char *q = STROKE[0]; n >= 0; q += 5) {
        if (*q == 99) {
            n--;
            continue;
        }
        if (n) {
            continue;
        }
        if (q[4]) {
            line(x + q[0] * k, y + q[1] * k, x + q[2] * k, y + q[3] * k, q[4] * .1f * k, c, 1);
        } else {
            arc(x + q[0] * k, y + q[1] * k, q[2] * k, .95f * k, 0, 1, c);
        }
    }
}

void icon(int p, float x, float y, float r) {
    float k = r / 28;
    if (r < 2.5f) {
        return;
    }
    static const u32 bg[MENU][2] = {{C(245, 245, 250), C(205, 205, 215)}, {C(110, 225, 110), C(35, 170, 70)},
                                    {C(255, 85, 120), C(215, 25, 70)},    {C(80, 205, 255), C(20, 110, 235)},
                                    {C(190, 240, 60), C(90, 180, 30)},    {C(255, 205, 70), C(240, 140, 25)},
                                    {C(195, 130, 255), C(125, 65, 225)},  {C(255, 110, 195), C(215, 45, 140)},
                                    {C(90, 225, 120), C(25, 165, 70)},    {C(120, 122, 130), C(70, 72, 80)},
                                    {C(60, 60, 66), C(26, 26, 30)},       {C(70, 90, 120), C(35, 48, 72)},
                                    {C(150, 152, 162), C(90, 92, 102)},   {C(255, 110, 80), C(210, 45, 35)},
                                    {C(150, 235, 70), C(50, 170, 60)},    {C(130, 110, 255), C(70, 50, 190)},
                                    {C(60, 170, 255), C(20, 90, 225)}};
    rrect2(x - r + .5f, y - r + .5f, 2 * r, 2 * r, r, bg[p][0], bg[p][1]);
#define L(a, b, c, d, w, col) line(x + (a) * k, y + (b) * k, x + (c) * k, y + (d) * k, (w) * k, col, 1)
    switch (p) {
    case CLOCK: {
        float m = (minute + second / 60.f) / 60, h = (hour % 12 + m) / 12, s = (second + ms) / 60;
        for (int i = 0; i < 12; i++) {
            float a = i / 12.f;
            L(20 * sint(a), -20 * cost(a), 22 * sint(a), -22 * cost(a), 1.1f, C(90, 90, 100));
        }
        L(0, 0, 11 * sint(h), -11 * cost(h), 2.2f, C(20, 20, 25));
        L(0, 0, 17 * sint(m), -17 * cost(m), 1.7f, C(20, 20, 25));
        L(0, 0, 18 * sint(s), -18 * cost(s), .8f, ORANGE);
        break;
    }
    case NOTES: /* a speech bubble */
        rrect(x - 13 * k, y - 11 * k, 26 * k, 18 * k, 7 * k, WHITE);
        tri(x - 8 * k, y + 4 * k, x + 1 * k, y + 4 * k, x - 9 * k, y + 13 * k, WHITE);
        for (int i = -1; i < 2; i++) {
            L(i * 6, -2, i * 6, -2, 1.7f, C(35, 170, 70));
        }
        break;
    case HEART:
        L(-5.5f, -3.5f, -5.5f, -3.5f, 6.6f, WHITE);
        L(5.5f, -3.5f, 5.5f, -3.5f, 6.6f, WHITE);
        tri(x - 11 * k, y + .2f * k, x + 11 * k, y + .2f * k, x, y + 13 * k, WHITE);
        L(0, -1, 0, 4, 4, WHITE);
        break;
    case WATER:
        L(0, 4, 0, 4, 8.5f, WHITE);
        tri(x - 7.8f * k, y + 1 * k, x + 7.8f * k, y + 1 * k, x, y - 14 * k, WHITE);
        break;
    case BATTERY:
        rrect(x - 15 * k, y - 8 * k, 27 * k, 16 * k, 4 * k, WHITE);
        L(15, -3, 15, 3, 1.5f, WHITE);
        rrect(x - 12.5f * k, y - 5.5f * k, (4 + 18 * (percent < 0 ? 0 : percent) / 100.f) * k, 11 * k, 2 * k,
              C(80, 170, 30));
        break;
    case TIMER:
        L(-8, -13, 8, -13, 1.8f, WHITE);
        L(-8, 13, 8, 13, 1.8f, WHITE);
        tri(x - 8 * k, y - 11 * k, x + 8 * k, y - 11 * k, x, y + 1 * k, WHITE);
        tri(x - 8 * k, y + 11 * k, x + 8 * k, y + 11 * k, x, y - 1 * k, WHITE);
        break;
    case ALARM:
        L(0, -5, 0, -3, 7.5f, WHITE);
        rrect(x - 7.5f * k, y - 4 * k, 16 * k, 11 * k, 1 * k, WHITE);
        L(-11, 7, 11, 7, 1.8f, WHITE);
        L(0, 11, 0, 11, 2.6f, WHITE);
        L(0, -13, 0, -13, 1.8f, WHITE);
        break;
    case STEPS:
        L(-6, -6, -5, -2, 4, WHITE);
        L(-4.5f, 6, -4.5f, 7, 3, WHITE);
        L(6, -1, 5, 3, 4, WHITE);
        L(4.5f, 11, 4.5f, 12, 3, WHITE);
        break;
    case LEVEL:
        rrect(x - 17 * k, y - 7 * k, 34 * k, 14 * k, 7 * k, WHITE);
        L(2, 0, 2, 0, 4.6f, C(25, 165, 70));
        L(-8, -5, -8, 5, .7f, C(25, 165, 70));
        L(11, -5, 11, 5, .7f, C(25, 165, 70));
        break;
    case CALC:
        L(-13, -7, -3, -7, 1.7f, WHITE);
        L(-8, -12, -8, -2, 1.7f, WHITE);
        L(4, -7, 13, -7, 1.7f, WHITE);
        L(-12, 4, -5, 11, 1.7f, WHITE);
        L(-12, 11, -5, 4, 1.7f, WHITE);
        L(4, 5, 13, 5, 1.7f, YELLOW);
        L(4, 10, 13, 10, 1.7f, YELLOW);
        break;
    case STOPWATCH:
        arc(x, y + 2 * k, 14 * k, 1.8f * k, 0, 1, ORANGE);
        L(0, -15, 0, -17, 2, ORANGE);
        {
            float a = (sw_time(view) % 60000) / 60000.f;
            L(0, 2, 10 * sint(a), 2 - 10 * cost(a), 1.4f, WHITE);
        }
        break;
    case SPORT:
        figure(0, x - k, y + k, k * 1.15f, WHITE);
        break;
    case SLEEP:
        L(-1, 1, -1, 1, 11, WHITE);
        L(5, -4, 5, -4, 9, C(108, 88, 232));
        break;
    case PHONE:
        rrect(x - 8.5f * k, y - 14 * k, 18 * k, 29 * k, 4 * k, WHITE);
        rrect(x - 5.5f * k, y - 10 * k, 12 * k, 18 * k, 1.5f * k, C(35, 120, 238));
        L(0, 11.3f, 0, 11.3f, 1.3f, C(35, 120, 238));
        break;
    case TORCH:
        tri(x - 10 * k, y - 6 * k, x + 10 * k, y - 6 * k, x, y + 7 * k, WHITE);
        L(-9, -8, 9, -8, 2.4f, YELLOW);
        L(0, 1, 0, 13, 3.8f, WHITE);
        break;
    case DICE:
        rrect(x - 12 * k, y - 12 * k, 24 * k, 24 * k, 5 * k, WHITE);
        {
            u32 c = C(210, 45, 35);
            L(-6, -6, -6, -6, 2.4f, c);
            L(6, 6, 6, 6, 2.4f, c);
            L(0, 0, 0, 0, 2.4f, c);
            L(6, -6, 6, -6, 2.4f, c);
            L(-6, 6, -6, 6, 2.4f, c);
        }
        break;
    case SETTINGS:
        for (int i = 0; i < 8; i++) {
            float a = i / 8.f;
            L(9 * sint(a), 9 * cost(a), 14 * sint(a), 14 * cost(a), 2.4f, WHITE);
        }
        arc(x, y, 8 * k, 3.2f * k, 0, 1, WHITE);
        break;
    }
}

SMALL_CODE_END
