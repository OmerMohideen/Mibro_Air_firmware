/* Stopwatch. */
#include "apps/stopwatch.h"

#include "common.h"
#include "gfx/colours.h"
#include "gfx/drawing.h"
#include "gfx/fonts.h"
#include "gfx/text.h"
#include "system/clock.h"
#include "system/state.h"
#include "ui/widgets.h"

SMALL_CODE_BEGIN

int laps;

u32 lap_at, lap_ms;

void draw_stopwatch(void) {
    /* fixed places, so the numbers do not jump about */
    header("Stopwatch", ORANGE);
    u32 t = sw_time(view);
    char b[24], *p, c[4] = ".";
    mmss(b, t / 1000 % 6000);
    num(c + 1, t / 10 % 100, 2);
    if (t < 600000) {
        text(&F64, 167, 110, RIGHT, b, WHITE);
        text(&F28, 169, 110, LEFT, c, ORANGE);
    } else {
        text(&F64, 120, 110, MID, b, WHITE);
    }
    if (laps) {
        p = put_s(b, "Lap ");
        p = num(p, laps, 1);
        p = put_s(p, "  ");
        p = mmss(p, lap_ms / 1000);
        *p++ = '.';
        num(p, lap_ms / 10 % 100, 2);
    }
    text(&F14, 120, 136, MID, laps ? b : sw_on ? "Running" : t ? "Stopped" : "Ready", GREY);
    if (t) {
        reset_button(60, 184);
        dot(179, 184, 19, DARK);
        text(&F14, 179, 189, MID, "Lap", sw_on ? WHITE : GREY);
    }
    main_button(sw_on, (t / 1000 % 60) / 60.f, ORANGE, C(70, 36, 12));
}

SMALL_CODE_END
