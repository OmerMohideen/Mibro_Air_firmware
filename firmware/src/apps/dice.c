/* Dice: tap or shake. */
#include "apps/dice.h"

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

int die = 5;

u32 roll_at;

static u32 seed = 12345;

static u32 rnd(void) {
    seed ^= seed << 13;
    seed ^= seed >> 17;
    seed ^= seed << 5;
    return seed;
}

void draw_dice(void) {
    header("Dice", RED);
    float t = (view - roll_at) * .001f, k = roll_at && t < .7f ? 1 - t / .7f : 0;
    int d = k > 0 ? (int)((view - roll_at) / 70 * 7 + die) % 6 + 1 : die;
    float q = 1 - .12f * k, ox = 6 * k * sint(t * 7), h = 46 * q;
    rrect2(119.5f - h + ox, 124 - h, 2 * h, 2 * h, 18, C(250, 250, 255), C(205, 205, 220));
    float e = 25 * q;
    u32 c = C(30, 30, 40);
#define PIP(a, b) dot(119 + ox + (a) * e, 123.5f + (b) * e, 7.5f * q, c)
    if (d & 1) {
        PIP(0, 0);
    }
    if (d > 1) {
        PIP(-1, -1);
        PIP(1, 1);
    }
    if (d > 3) {
        PIP(1, -1);
        PIP(-1, 1);
    }
    if (d == 6) {
        PIP(-1, 0);
        PIP(1, 0);
    }
    text(&F14, 120, 205, MID, "Tap or shake", GREY);
}

void roll(void) {
    union {
        float f;
        u32 u;
    } k;

    k.f = gx + gy * 3 + gz * 7;
    seed ^= now * 2654435761u ^ k.u;
    if (!seed) {
        seed = 1;
    }
    for (int i = 0; i < 4; i++) {
        rnd();
    }
    die = (rnd() >> 8) % 6 + 1;
    roll_at = now;
    buzz(90);
}

SMALL_CODE_END
