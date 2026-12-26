/* Motion sensor: steps, tilt, shake, raise to wake. */
#include "system/motion.h"

#include "common.h"
#include "drivers/i2c.h"
#include "drivers/memory_map.h"
#include "gfx/drawing.h"
#include "system/clock.h"
#include "system/state.h"

SMALL_CODE_BEGIN

float gx, gy, gz = 1;

int motion_ok, shaken, raised; /* raised: 1 = the arm came up, -1 = it went down */

/* how the watch was held when last touched */
static float seenx, seeny, seenz;

static int seen;

int walk, minute_steps;

u32 step_at;

/* 25 times a second, in g */
static void motion(float x, float y, float z) {
    static float slow = 1, fast = 1;
    static int up, away, near_, shakes;
    gx += (x - gx) * .12f;
    gy += (y - gy) * .12f;
    gz += (z - gz) * .12f;
    float m = sqrt_(x * x + y * y + z * z);
    slow += (m - slow) * .04f;
    fast += (m - fast) * .4f;
    float v = fast - slow;
    stir += fabsf_(m - slow);
    if (v > .055f) {
        up = 1;
    }
    /* one swing of the walk has ended */
    if (v < -.02f && up) {
        up = 0;
        u32 d = now - step_at;
        if (d > 260) {
            if (d > 1700) {
                walk = 0;
            }
            walk++;
            int n = walk == 8 ? 8 : walk > 8 ? 1 : 0;
            steps += n;
            minute_steps += n;
            step_at = now;
        }
    }
    if (fabsf_(m - slow) > .8f) {
        shakes += 4;
    } else if (shakes) {
        shakes--;
    }
    if (shakes > 14) {
        shakes = 0;
        shaken = 1;
    }
    float g = sqrt_(gx * gx + gy * gy + gz * gz),
          c = g > .3f && seen ? (gx * seenx + gy * seeny + gz * seenz) / g : 0;
    if (!asleep) {
        away = 0;
        near_ = seen && c < .5f ? near_ + 1 : 0;
        if (near_ > 20) {
            raised = -1;
            near_ = 0;
        }
    } else if (c < .6f) {
        away = 1;
        near_ = 0;
    } else if (c > .92f && away) {
        if (++near_ > 4) {
            raised = 1;
            away = 0;
        }
    } else {
        near_ = 0;
    }
}

void remember_view(void) {
    float g = sqrt_(gx * gx + gy * gy + gz * gz);
    if (motion_ok && g > .7f) {
        seenx = gx / g;
        seeny = gy / g;
        seenz = gz / g;
        seen = 1;
    }
}

void motion_start(void) {
    static const u8 set[7][2] = {{0x2E, 0},    {0x20, 0x47}, {0x21, 0x00}, {0x22, 0},
                                 {0x23, 0x88}, {0x24, 0},    {0x25, 0}};
    u8 id = 0;
    motion_ok = bus_get(MOTION, 0x0F, &id, 1) && id == 0x11;
    if (motion_ok) {
        for (int i = 0; i < 7; i++) {
            bus_put(MOTION, set[i][0], set[i][1]);
        }
    }
}

void motion_read(void) {
    u8 b[6];
    if (!motion_ok || !bus_get(MOTION, 0xA8, b, 6)) {
        return;
    }
    motion((short)(b[0] | b[1] << 8) / 16384.f, (short)(b[2] | b[3] << 8) / 16384.f,
           (short)(b[4] | b[5] << 8) / 16384.f);
}

SMALL_CODE_END
