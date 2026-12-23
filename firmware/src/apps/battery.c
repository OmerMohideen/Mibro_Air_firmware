/* Battery screen. */
#include "apps/battery.h"

#include "common.h"
#include "gfx/colours.h"
#include "gfx/drawing.h"
#include "gfx/fonts.h"
#include "gfx/text.h"
#include "system/state.h"
#include "ui/widgets.h"

SMALL_CODE_BEGIN

void draw_battery(void) {
    char b[24], *p;
    int q = percent < 0 ? 0 : percent;
    u32 c = lowp ? YELLOW : q <= 15 ? RED : LIME;
    header("Battery", c);
    num(b, q, 1);
    int w = width(&F64, b), x = 120 - (w + 26) / 2;
    text(&F64, x, 117, LEFT, b, WHITE);
    text(&F28, x + w + 4, 117, LEFT, "%", GREY);
    rrect(52, 132, 130, 52, 17, C(75, 75, 80));
    rrect(54.5f, 134.5f, 125, 47, 15, 0);
    rrect(186, 148, 5, 20, 2.5f, C(75, 75, 80));
    float f = 117 * q / 100.f;
    rrect(58, 138, f < 14 ? 14 : f, 40, f < 24 ? f / 2 < 7 ? 7 : f / 2 : 12, c);
    if (usb) {
        tri(121, 142, 108, 161, 119, 161, WHITE);
        tri(115, 174, 128, 155, 117, 155, WHITE);
        tri(119, 155, 117, 161, 121, 161, WHITE);
        tri(117, 155, 120, 155, 119, 161, WHITE);
    }
    p = put_s(b, volts_old ? "At start " : usb ? "Charging " : "On battery ");
    p = num(p, volts / 1000, 1);
    *p++ = '.';
    p = num(p, volts % 1000 / 10, 2);
    put_s(p, " V");
    text(&F14, 120, 207, MID, b, GREY);
}

SMALL_CODE_END
