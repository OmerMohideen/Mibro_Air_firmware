/* Timer. */
#include "apps/timer.h"

#include "common.h"
#include "gfx/colours.h"
#include "gfx/drawing.h"
#include "gfx/fonts.h"
#include "gfx/text.h"
#include "system/state.h"
#include "ui/widgets.h"

SMALL_CODE_BEGIN

void draw_timer(void) {
    char b[16], *p;
    u32 s = (timer_ms + 999) / 1000;
    int fresh = !timer_on && timer_ms == (u32)timer_s * 1000;
    header("Timer", YELLOW);
    mmss(b, s);
    big(b, 0, 0, 110);
    if (fresh) {
        pill(36, 128, 52, 34, "-1", DARK, WHITE);
        pill(94, 128, 52, 34, "+1", DARK, WHITE);
        pill(152, 128, 52, 34, "+5", DARK, WHITE);
    } else {
        p = put_s(b, "of ");
        p = num(p, timer_s / 60, 1);
        put_s(p, " min");
        text(&F14, 120, 134, MID, timer_on ? b : "Paused", GREY);
        reset_button(60, 184);
        dot(179, 184, 19, DARK);
        text(&F18, 179, 190, MID, "+1", WHITE);
    }
    main_button(timer_on, fresh ? 0 : part(timer_ms, timer_s * 1000), YELLOW, C(70, 52, 14));
}

SMALL_CODE_END
