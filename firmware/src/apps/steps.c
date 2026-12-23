/* Steps screen. */
#include "apps/steps.h"

#include "common.h"
#include "gfx/colours.h"
#include "gfx/drawing.h"
#include "gfx/fonts.h"
#include "gfx/text.h"
#include "system/clock.h"
#include "system/motion.h"
#include "system/state.h"
#include "ui/widgets.h"

SMALL_CODE_BEGIN

void draw_steps(void) {
    char b[20], *p;
    float g = clamp01(T * 1.4f);
    g *= 2 - g;
    header("Steps", PINK);
    num(b, steps, 1);
    big(b, 0, 0, 110);
    p = put_s(b, "of ");
    p = num(p, goal, 1);
    put_s(p, " today");
    text(&F14, 120, 128, MID, steps >= goal ? "Goal reached" : b, GREY);
    rrect(38, 142, 164, 18, 9, C(60, 14, 24));
    float w = 164 * part(steps, goal) * g;
    rrect(38, 142, w < 18 ? 18 : w, 18, 9, PINK);
    int m = steps * 7 / 10;
    p = num(b, m / 1000, 1);
    *p++ = '.';
    p = num(p, m % 1000 / 10, 2);
    put_s(p, " km");
    text(&F18, 112, 188, RIGHT, b, SKY);
    p = num(b, active, 1);
    put_s(p, " min");
    text(&F18, 130, 188, LEFT, b, LIME);
    text(&F14, 120, 210, MID,
         !motion_ok                           ? "Sensor not found"
         : walk >= 8 && view - step_at < 2500 ? "Walking"
                                              : "Standing still",
         GREY);
}

SMALL_CODE_END
