/* Alarm clock. */
#include "apps/alarm.h"

#include "common.h"
#include "gfx/colours.h"
#include "gfx/drawing.h"
#include "gfx/fonts.h"
#include "gfx/text.h"
#include "system/clock.h"
#include "system/state.h"
#include "ui/widgets.h"

SMALL_CODE_BEGIN

COLD void draw_alarm(void) {
    char b[24], *p;
    header("Alarm", PURPLE);
    p = num(b, h24 ? al_h : (al_h + 11) % 12 + 1, h24 ? 2 : 1);
    *p++ = ':';
    num(p, al_m, 2);
    big(b, h24 ? 0 : al_h < 12 ? "am" : "pm", PURPLE, 107);
    if (al_on) {
        int m = (al_h * 60 + al_m - (int)(tod / 60) + 1440) % 1440;
        if (!m) {
            m = 1440;
        }
        p = put_s(b, "In ");
        if (m > 59) {
            p = num(p, m / 60, 1);
            p = put_s(p, " h ");
        }
        p = num(p, m % 60, 1);
        put_s(p, " min");
    }
    text(&F14, 120, 126, MID, al_on ? b : "Off", GREY);
    for (int i = 0; i < 2; i++) {
        float x = i ? 126 : 26;
        rrect(x, 136, 88, 34, 17, DARK);
        minus_(x + 14.5f, 152.5f);
        plus_(x + 73, 152.5f);
        text(&F14, (int)x + 44, 158, MID, i ? "min" : "hour", GREY);
    }
    rrect(92.5f, 181, 55, 31, 15.5f, al_on ? C(48, 209, 88) : C(95, 95, 105));
    dot(al_on ? 131.5f : 108, 196, 13, WHITE);
}

SMALL_CODE_END
