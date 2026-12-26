/* When something rings: timer, alarm, goals. */
#include "apps/alert.h"

#include "apps/notices.h"
#include "common.h"
#include "gfx/colours.h"
#include "gfx/drawing.h"
#include "gfx/fonts.h"
#include "gfx/text.h"
#include "system/clock.h"
#include "system/state.h"
#include "ui/icons.h"
#include "ui/navigation.h"
#include "ui/widgets.h"

SMALL_CODE_BEGIN

/* flat bell, swinging by a (in turns) */
COLD static void bell(float x, float y, float a, float k, u32 c) {
    float s = sint(a), q = cost(a);
#define BX(p, v) (x + ((p) * q - (v) * s) * k)
#define BY(p, v) (y + ((p) * s + (v) * q) * k)
    line(BX(0, -17), BY(0, -17), BX(0, -15), BY(0, -15), 2.6f * k, c, 1);
    line(BX(0, -4), BY(0, -4), BX(0, -3), BY(0, -3), 10.5f * k, c, 1);
    tri(BX(-10.5f, -4), BY(-10.5f, -4), BX(10.5f, -4), BY(10.5f, -4), BX(-13, 9), BY(-13, 9), c);
    tri(BX(10.5f, -4), BY(10.5f, -4), BX(13, 9), BY(13, 9), BX(-13, 9), BY(-13, 9), c);
    line(BX(-15, 9.5f), BY(-15, 9.5f), BX(15, 9.5f), BY(15, 9.5f), 2.4f * k, c, 1);
    line(BX(-2, 16), BY(-2, 16), BX(2, 16), BY(2, 16), 2.6f * k, c, 1);
}

COLD void draw_alert(void) {
    char b[24], *p;
    float t = (view - alert_at) * .001f;
    if (alert == NOTICE) {
        draw_notice(0);
        return;
    }
    if (alert == LOW_BATTERY) {
        arc(119.5f, 119.5f, 111, 5, 0, 1, C(70, 14, 18));
        arc(119.5f, 119.5f, 111, 5, 0, maxf(percent * .01f, .01f), RED);
        /* an empty battery; what is left in it blinks */
        rrect(99, 52, 38, 22, 6, RED);
        rrect(102, 55, 32, 16, 4, 0);
        rrect(138, 59, 4, 8, 2, RED);
        if ((int)(t * 2.5f) % 2 == 0) {
            rrect(104, 57, 7, 12, 3, RED);
        }
        num(b, percent, 1);
        big(b, "%", RED, 142);
        text(&F18, 120, 178, MID, "Low battery", WHITE);
        return;
    }
    if (alert == CHARGING) {
        /* the ring fills and the number counts along; then a light runs round it, and the lightning beats */
        float e = 1 - clamp01(t * 1.1f), q = (1 - e * e * e) * percent / 100, a = (t - .7f) * .9f;
        a -= fl(a);
        a *= q + .12f;
        arc(119.5f, 119.5f, 111, 5, 0, 1, C(20, 60, 30));
        arc(119.5f, 119.5f, 111, 5, 0, q, LIME);
        if (t > .7f && a - .12f < q) {
            arc(119.5f, 119.5f, 111, 5, maxf(a - .12f, 0), minf(a, q), C(235, 255, 170));
        }
        bolt(119.5f, 65, 1.3f * clamp01(t * 4) + .14f * sint(t * 1.2f), LIME);
        num(b, (int)(q * 100 + .5f), 1);
        big(b, "%", LIME, 142);
        text(&F18, 120, 178, MID, percent < 100 ? "Charging" : "Charged", WHITE);
        return;
    }
    if (alert == 5) {
        header("Move", GREEN);
        dot(119.5f, 104, 38, C(14, 52, 26));
        figure(2, 119.5f, 104, 1.75f, GREEN);
        text(&F18, 120, 162, MID, "Time to move", WHITE);
        dot(119.5f, 197, 22, GREEN);
        line(110, 197, 117, 204, 2.4f, 0, 1);
        line(117, 204, 130, 190, 2.4f, 0, 1);
        return;
    }
    /* like an incoming call */
    if (alert == 1) {
        header("Timer", YELLOW);
        float q = t * .7f;
        q -= fl(q);
        arc(119.5f, 98, 34.5f + q * 6, 1.2f, 0, 1,
            C((int)(200 * (1 - q)), (int)(150 * (1 - q)), (int)(35 * (1 - q))));
        dot(119.5f, 98, 32, C(58, 46, 16));
        float beat_ = t * .8f;
        beat_ -= fl(beat_);
        bell(119.5f, 98, beat_ < .6f ? .03f * sint(t * 4) * (1 - beat_ / .6f) : 0, 1.12f, YELLOW);
        text(&F18, 120, 154, MID, "Time is up", WHITE);
        p = num(b, timer_s / 60, 1);
        put_s(p, timer_s == 60 ? " minute" : " minutes");
        text(&F14, 120, 171, MID, b, GREY);
        dot(82, 201, 22, DARK);
        arc(82, 201, 8, 1.7f, .12f, .88f, WHITE);
        tri(72, 192, 80.5f, 191, 76, 198.5f, WHITE);
        dot(158, 201, 22, YELLOW);
        cross_(157.5f, 200.5f, 6.5f, 0);
        return;
    }
    if (alert == 2) {
        text(&F18, 120, 38, MID, "Alarm", PURPLE);
        big(clock_, h24 ? 0 : hour < 12 ? "am" : "pm", PURPLE, 97);
        text(&F14, 120, 117, MID, date_, GREY);
        /* the voice message bars, ringing outwards */
        static const u8 bar[25] = {4,  6,  9,  7,  12, 9,  14, 11, 17, 13, 19, 15, 21,
                                   15, 19, 13, 17, 11, 14, 9,  12, 7,  9,  6,  4};
        for (int i = 0; i < 25; i++) {
            int o = i > 12 ? i - 12 : 12 - i;
            float w = .5f + .5f * sint(t * 1.3f - o * .11f), h = 2 + bar[i] * (.25f + .75f * w);
            float x = 47.5f + i * 6;
            line(x, 144 - h * .8f, x, 144 + h * .8f, 1.5f, w > .42f ? PURPLE : C(74, 48, 104), 1);
        }
        dot(82, 197, 22, DARK);
        text(&F18, 82, 202, MID, "zz", WHITE);
        dot(158, 197, 22, PURPLE);
        cross_(157.5f, 196.5f, 6.5f, 0);
        return;
    }
    {
        int st = alert == 3;
        u32 c = st ? PINK : SKY;
        float g = clamp01(t * 1.2f);
        g *= 2 - g;
        header(st ? "Steps" : "Hydration", c);
        if (st) {
            num(b, (int)(goal * g + .5f), 1);
            big(b, 0, 0, 110);
        } else {
            int v = (int)(wgoal * g + .5f) / 10;
            p = num(b, v / 100, 1);
            *p++ = '.';
            num(p, v % 100 / (v % 10 ? 1 : 10), 1);
            big(b, "L", SKY, 110);
        }
        text(&F14, 120, 128, MID, "Goal reached", GREY);
        rrect(38, 142, 164, 18, 9, st ? C(60, 14, 24) : C(12, 44, 60));
        float w = 164 * g;
        rrect(38, 142, w < 18 ? 18 : w, 18, 9, c);
        dot(119.5f, 196, 22, c);
        float k = clamp01((t - .7f) * 4);
        if (k > 0) {
            line(110, 196, 110 + 7 * minf(1, k * 2), 196 + 7 * minf(1, k * 2), 2.4f, 0, 1);
        }
        if (k > .5f) {
            line(117, 203, 117 + 13 * (k * 2 - 1), 203 - 14 * (k * 2 - 1), 2.4f, 0, 1);
        }
    }
}

SMALL_CODE_END
