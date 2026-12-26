/* Last night's sleep. */
#include "apps/sleep.h"

#include "common.h"
#include "gfx/colours.h"
#include "gfx/drawing.h"
#include "gfx/fonts.h"
#include "gfx/text.h"
#include "system/motion.h"
#include "system/state.h"
#include "ui/widgets.h"

SMALL_CODE_BEGIN

COLD void draw_sleep(void) {
    char b[16], *p;
    int t = sl_light + sl_deep;
    header("Sleep", PURPLE);
    int h = t / 60, m = t % 60;
    num(b, h, 1);
    char c[4];
    num(c, m, 1);
    int x = 120 - (width(&F64, b) + width(&F64, c) + 42) / 2;
    text(&F64, x, 110, LEFT, b, WHITE);
    x += width(&F64, b) + 3;
    text(&F18, x, 110, LEFT, "h", PURPLE);
    x += 18;
    text(&F64, x, 110, LEFT, c, WHITE);
    x += width(&F64, c) + 3;
    text(&F18, x, 110, LEFT, "m", PURPLE);
    text(&F14, 120, 130, MID, !motion_ok ? "Sensor not found" : t ? "Last night" : "Wear it to bed", GREY);
    rrect(38, 144, 164, 18, 9, C(58, 38, 84));
    if (t) {
        float w = 164 * grown() * sl_deep / t;
        if (w >= 18) {
            rrect(38, 144, w, 18, 9, PURPLE);
        }
    }
    for (int i = 0; i < 2; i++) {
        int v = i ? sl_light : sl_deep;
        p = num(b, v / 60, 1);
        p = put_s(p, "h ");
        p = num(p, v % 60, 1);
        put_s(p, "m");
        text(&F18, i ? 164 : 76, 187, MID, b, WHITE);
        text(&F14, i ? 164 : 76, 205, MID, i ? "Light" : "Deep", i ? C(140, 105, 185) : PURPLE);
    }
}

SMALL_CODE_END
