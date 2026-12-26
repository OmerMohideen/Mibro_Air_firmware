/* The app menu: a field of round icons. */
#include "apps/menu.h"

#include "common.h"
#include "gfx/drawing.h"
#include "ui/icons.h"
#include "ui/pages.h"

SMALL_CODE_BEGIN

const App APP[APPS] = {
    {CLOCK, 0, 0}, {HEART, -2, 0},    {STEPS, 2, 0},   {WATER, -1, -1},  {TIMER, 1, -1},    {ALARM, -1, 1},
    {NOTES, 1, 1}, {SETTINGS, 0, -2}, {LEVEL, -2, 2},  {BATTERY, 3, -1}, {CALC, 4, 0},      {TORCH, 3, 1},
    {DICE, 2, 2},  {SPORT, -3, 1},    {SLEEP, -3, -1}, {PHONE, 0, 2},    {STOPWATCH, 2, -2}};

/* menu position, speed, and where it is heading */
float mx, my, vx, vy, tx_, ty_;

int pressed = -1;

int squeezed;

float squeeze;

/* where icon i is now; returns its radius */
float place(int i, float *x, float *y) {
    /* like a lens: big in the middle, dots at the edge */
    float px = APP[i].hx * GAP * .5f + mx, py = APP[i].row * GAP * .866f + my, d = sqrt_(px * px + py * py),
          q = d > GAP ? (GAP + (d - GAP) * .62f) / d : 1;
    *x = 119.5f + px * q;
    *y = 119.5f + py * q;
    return d < GAP + 4 ? 36 - d * .026f : maxf(34 - (d - GAP - 4) * .49f, d < 150 ? 3.2f : 0);
}

/* the icon under or closest to the finger, or -1; small ones get a little extra room */
COLD int nearest(float x, float y) {
    int best = -1;
    float bd = 14;
    for (int i = 0; i < APPS; i++) {
        float a, b, r = place(i, &a, &b);
        if (r < 5) {
            continue;
        }
        float d = sqrt_((x - a) * (x - a) + (y - b) * (y - b)) - r - (r < 22 ? 6 : 0);
        if (d < bd) {
            bd = d;
            best = i;
        }
    }
    return best;
}

/* after a drag: stop with the closest icon in the middle */
void settle(void) {
    float x = mx + vx * .12f, y = my + vy * .12f, bd = 1e9f;
    for (int i = 0; i < APPS; i++) {
        float a = APP[i].hx * GAP * .5f, b = APP[i].row * GAP * .866f,
              d = (x + a) * (x + a) + (y + b) * (y + b);
        if (d < bd) {
            bd = d;
            tx_ = -a;
            ty_ = -b;
        }
    }
}

void draw_menu(void) {
    for (int i = 0; i < APPS; i++) {
        float x, y, r = place(i, &x, &y);
        icon(APP[i].page, x, y, i == squeezed ? r * (1 - .14f * squeeze) : r);
    }
}

SMALL_CODE_END
