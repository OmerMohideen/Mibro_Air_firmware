/* Spirit level. */
#include "apps/level.h"

#include "common.h"
#include "gfx/colours.h"
#include "gfx/drawing.h"
#include "gfx/fonts.h"
#include "gfx/text.h"
#include "system/motion.h"
#include "ui/widgets.h"

SMALL_CODE_BEGIN

float zx, zy; /* level: what counts as flat */

float tilt(float *x, float *y) {
    float g = sqrt_(gx * gx + gy * gy + gz * gz);
    if (g < .2f) {
        g = 1;
    }
    *x = gx / g - zx;
    *y = gy / g - zy;
    float s = sqrt_(*x * *x + *y * *y);
    if (s > 1) {
        s = 1;
    }
    return (s + s * s * s / 6 + s * s * s * s * s * .075f + s * s * s * s * s * s * s * .0446f) * 57.3f;
}

COLD void draw_level(void) {
    float x, y, a = tilt(&x, &y);
    int flat = a < 1;
    u32 c = flat ? GREEN : ORANGE;
    char b[12], *p;
    header("Level", GREEN);
    int d = (int)(a * 10 + .5f);
    if (d > 899) {
        d = 899;
    }
    p = num(b, d / 10, 1);
    *p++ = '.';
    num(p, d % 10, 1);
    big(b, "deg", c, 107);
    rrect(40, 128, 160, 56, 28, C(75, 75, 80));
    rrect(42.5f, 130.5f, 155, 51, 25.5f, 0);
    x *= 170;
    y *= 60;
    if (x > 54) {
        x = 54;
    }
    if (x < -54) {
        x = -54;
    }
    if (y > 7) {
        y = 7;
    }
    if (y < -7) {
        y = -7;
    }
    line(99, 136, 99, 175, .8f, C(90, 90, 95), 1);
    line(140, 136, 140, 175, .8f, C(90, 90, 95), 1);
    dot(119.5f + x, 155.5f + y, 17, c);
    text(&F14, 120, 207, MID, !motion_ok ? "Sensor not found" : "Tap to set flat", GREY);
}

SMALL_CODE_END
