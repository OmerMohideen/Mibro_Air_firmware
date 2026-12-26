/* Touch calibration: five taps tell how the touch chip's positions relate to the picture. */
#include "apps/calibration.h"

#include "common.h"
#include "gfx/colours.h"
#include "gfx/drawing.h"
#include "gfx/fonts.h"
#include "gfx/text.h"
#include "system/clock.h"
#include "system/state.h"

SMALL_CODE_BEGIN

#define MY_A 1.095f /* measured on this watch, 23 December */

#define MY_X 19.9f

#define MY_D 1.011f

#define MY_Y -7.5f

float tA = MY_A, tB, tC, tD = MY_D, tX = MY_X, tY = MY_Y; /* screen x = A*x+B*y+X, screen y = C*x+D*y+Y */

int cal_i, cal_n, cal_x, cal_y, cal_on, cal_bad, cal_raw[5][2];

static u32 cal_t;

float cal_sx, cal_sy;

/* top, right, bottom, left, middle */
static const u8 DOT[5][2] = {{120, 45}, {195, 120}, {120, 195}, {45, 120}, {120, 120}};

void map_touch(int *x, int *y) {
    int a = fl(tA * *x + tB * *y + tX + .5f), b = fl(tC * *x + tD * *y + tY + .5f);
    *x = a < 0 ? 0 : a > 239 ? 239 : a;
    *y = b < 0 ? 0 : b > 239 ? 239 : b;
}

/* 1 = the five taps make sense */
static int cal_solve(void) {
#define R(i, k) ((float)cal_raw[i][k])
    float a = (R(1, 0) - R(3, 0)) / 150, b = (R(2, 0) - R(0, 0)) / 150, c = (R(1, 1) - R(3, 1)) / 150,
          d = (R(2, 1) - R(0, 1)) / 150, det = a * d - b * c, m = 0, n = 0;
    for (int i = 0; i < 5; i++) {
        m += R(i, 0) / 5;
        n += R(i, 1) / 5;
    }
    if (fabsf_(det) < .3f || fabsf_(det) > 3) {
        return 0;
    }
    tA = d / det;
    tB = -b / det;
    tC = -c / det;
    tD = a / det;
    tX = 120 - tA * m - tB * n;
    tY = 120 - tC * m - tD * n;
    for (int i = 0; i < 5; i++) {
        float x = tA * R(i, 0) + tB * R(i, 1) + tX - DOT[i][0],
              y = tC * R(i, 0) + tD * R(i, 1) + tY - DOT[i][1];
        if (x * x + y * y > 26 * 26) {
            return 0;
        }
    }
    return 1;
}

void cal_reset(void) {
    tA = MY_A;
    tD = MY_D;
    tX = MY_X;
    tY = MY_Y;
    tB = tC = 0;
}

/* returns 1 when finished */
int cal_step(int touching, int x, int y) {
    if (cal_i < 5) {
        if (touching) {
            cal_on = 1;
            cal_x = x;
            cal_y = y;
            if (++cal_n > 3) {
                int k = cal_n - 3;
                cal_sx += (x - cal_sx) / k;
                cal_sy += (y - cal_sy) / k;
            }
        } else if (cal_on) {
            cal_on = 0;
            if (cal_n > 6) {
                cal_raw[cal_i][0] = (int)(cal_sx + .5f);
                cal_raw[cal_i][1] = (int)(cal_sy + .5f);
                cal_i++;
                buzz(60);
                if (cal_i == 5) {
                    if (!cal_solve()) {
                        cal_reset();
                        if (++cal_bad < 2) {
                            cal_i = 0;
                        }
                    }
                    cal_t = now;
                }
            }
            cal_n = 0;
            cal_sx = cal_sy = 0;
        }
        return 0;
    }
    if (touching) {
        map_touch(&x, &y);
        cal_x = x;
        cal_y = y;
        cal_on = 1;
        cal_t = now;
    } else {
        cal_on = 0;
    }
    return now - cal_t > 4000;
}

COLD void draw_calib(void) {
    char b[16], *p;
    if (cal_i < 5) {
        int x = DOT[cal_i][0], y = DOT[cal_i][1],
            t = cal_i == 4   ? 60
                : cal_i == 0 ? 125
                : cal_i == 2 ? 105
                             : 88;
        dot(x, y, 15, cal_on ? GREEN : SKY);
        dot(x, y, 5, WHITE);
        text(&F18, 120, t, MID, cal_bad && !cal_i ? "Once more please" : "Press the dot", WHITE);
        b[0] = '1' + cal_i;
        put_s(b + 1, " of 5");
        text(&F14, 120, t + 20, MID, b, GREY);
        return;
    }
    text(&F18, 120, 60, MID, cal_bad > 1 ? "Kept the old setting" : "Touch adjusted",
         cal_bad > 1 ? ORANGE : GREEN);
    text(&F14, 120, 80, MID, "Slide your finger:", GREY);
    text(&F14, 120, 96, MID, "the dot should follow", GREY);
    if (cal_on) {
        line(cal_x, 0, cal_x, 239, .6f, C(80, 80, 85), 1);
        line(0, cal_y, 239, cal_y, .6f, C(80, 80, 85), 1);
        dot(cal_x, cal_y, 12, ORANGE);
    }
    p = num(b, cal_x, 1);
    *p++ = ' ';
    num(p, cal_y, 1);
    text(&F14, 120, 190, MID, b, GREY);
}

SMALL_CODE_END
