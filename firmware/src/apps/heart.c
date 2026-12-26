/* Heart rate screen. */
#include "apps/heart.h"

#include "common.h"
#include "gfx/colours.h"
#include "gfx/drawing.h"
#include "gfx/fonts.h"
#include "gfx/text.h"
#include "system/clock.h"
#include "system/heart_rate.h"
#include "ui/widgets.h"

SMALL_CODE_BEGIN

float heart_roll, heart_to;

static float from;

FAR void heart_drag(int dy, int start) {
    if (start) {
        from = heart_roll;
    }
    heart_roll = clamp01(from - dy / 240.f);
}

FAR int heart_drop(int dy) {
    if (heart_to == 0 && dy >= 0 && heart_roll == 0) {
        return 0;
    }
    heart_to = dy < -35 ? 1 : dy > 35 ? 0 : heart_to;
    return 1;
}

FAR void heart_glide(float s) {
    float d = heart_to - heart_roll;
    heart_roll = fabsf_(d) < .006f ? heart_to : heart_roll + d * minf(1, s * 14);
}

static char *two(char *p, int a, char between, int b) {
    p = num(p, a, 2);
    *p++ = between;
    return num(p, b, 2);
}

/* the last readings as bars, newest on the right */
FAR static void draw_past(void) {
    char b[24], *p;
    int n = 0, low = 999, high = 0;
    header("History", PINK);
    for (; n < PAST && past[n]; n++) {
        int v = past[n] & 255;
        low = v < low ? v : low;
        high = v > high ? v : high;
    }
    if (!n) {
        text(&F18, 120, 118, MID, "No readings yet", WHITE);
        return;
    }
    num(b, past[0] & 255, 1);
    text(&F28, 114, 88, RIGHT, b, WHITE);
    int at = past[0] >> 8 & 2047, d = past[0] >> 19 & 31, m = past[0] >> 24;
    p = b;
    if (d != day || m != month) {
        p = two(p, d, '.', m);
        *p++ = ' ';
    }
    two(p, at / 60, ':', at % 60);
    text(&F14, 122, 88, LEFT, b, GREY);
    for (int i = 0; i < PAST; i++) {
        float x = 202 - i * 11,
              h = i < n ? 8 + 56 * heart_roll * ((past[i] & 255) - low) / (high - low + 1) : 3;
        rrect(x - 3.5f, 166 - h, 7, h, i < n ? 3.5f : 1.5f,
              i ? i < n ? C(150, 30, 65) : C(45, 18, 26) : PINK);
    }
    p = put_s(b, "Low ");
    p = num(p, low, 1);
    p = put_s(p, "   High ");
    num(p, high, 1);
    text(&F18, 120, 192, MID, b, WHITE);
}

FAR static void draw_now(void) {
    header("Heart Rate", PINK);
    char b[8];
    int ok = bpm_good > 1 && bpm;
    if (ok) {
        num(b, bpm, 1);
        big(b, "BPM", PINK, 107);
    } else {
        line(74, 86, 94, 86, 3, GREY, 1);
        line(106, 86, 126, 86, 3, GREY, 1);
        text(&F28, 136, 107, LEFT, "BPM", PINK);
    }
    /* no beat found: no wave, only a dot that shows it is working */
    if (ok) {
        int n = heart_clean(), f = n > 96 ? n - 96 : 0, m = n - f;
        float top = 240, py = 0, y = 0, x = 0;
        for (int i = f; i < n; i++) {
            top = maxf(top, fabsf_(hx[i]));
        }
        u32 dark = C(120, 20, 50);
        line(8, 150, 232, 150, 1, C(60, 14, 26), 1);
        for (int i = f; i < n; i++) {
            x = 14 + (i - f) * 2;
            /* less light comes back when the blood arrives: turned over, a beat points up */
            y = 150 + hx[i] / top * 24;
            if (i > f) {
                line(x - 2, py, x, y, 1.5f, i - f < m / 3 ? dark : PINK, 1);
            }
            py = y;
        }
        dot(x, y, 5, PINK);
        dot(x, y, 3.2f, WHITE);
    } else {
        line(8, 150, 232, 150, 1.2f, C(90, 20, 38), 1);
        if (heart == H_RUN && worn()) {
            dot(20 + hn * 4 % 200, 150, 4, PINK);
        }
    }
    text(&F14, 120, 192, MID,
         heart == H_FAIL  ? "Sensor not found"
         : heart != H_RUN ? "Starting"
         : !worn()        ? "Wear the watch snugly"
         : ok             ? "Estimate only"
                          : "Hold still",
         GREY);
    text(&F14, 120, 211, MID, "Scroll for history", GREY);
}

void draw_heart(void) {
    /* the offset only works while zoomed; this zoom is too small to see */
    int moving = heart_roll > 0 && heart_roll < 1;
    if (moving) {
        Z = 1.00001f;
    }
    if (heart_roll < 1) {
        ZY = moving ? -240 * heart_roll : 0;
        draw_now();
    }
    if (heart_roll > 0) {
        ZY = moving ? 240 - 240 * heart_roll : 0;
        draw_past();
    }
    Z = 1;
    ZY = 0;
}

SMALL_CODE_END
