/* What a tap, a drag and a flick do. */
#include "ui/input.h"

#include "apps/calculator.h"
#include "apps/dice.h"
#include "apps/heart.h"
#include "apps/level.h"
#include "apps/menu.h"
#include "apps/notices.h"
#include "apps/phone.h"
#include "apps/quick_panel.h"
#include "apps/settings.h"
#include "apps/stopwatch.h"
#include "apps/torch.h"
#include "apps/water.h"
#include "common.h"
#include "drivers/bluetooth.h"
#include "drivers/motor.h"
#include "gfx/drawing.h"
#include "system/clock.h"
#include "system/motion.h"
#include "system/phone_link.h"
#include "system/state.h"
#include "ui/faces.h"
#include "ui/navigation.h"
#include "ui/pages.h"
#include "ui/render.h"

SMALL_CODE_BEGIN

static int repeats(int x, int y) {
    int id = set_id(page);
    if (id >= 0) {
        int k = row_at(id, y);
        return k >= 0 && LIST[id][k].kind == STEPPER && LIST[id][k].to != 4 && LIST[id][k].to != 5 &&
               (x < 95 || x > 145);
    }
    return (page == SPORT && !sp_on && y < 165 && (x < 85 || x > 155)) ||
           (page == TIMER && !timer_on && y > 120 && y < 170) || (page == ALARM && y > 125 && y < 174);
}

/* a short touch */
static void tap(int x, int y) {
    /* choose this face */
    if (page >= PICK) {
        if (zoom >= 1) {
            face = page - PICK;
            zoom_dir = -1;
            buzz(60);
        }
        return;
    }
    switch (page) {
    case CLOCK: {
        float a, b;
        mx = my = tx_ = ty_ = 0;
        icon_xy(page, &a, &b);
        reveal(MENU, 0, a, b);
        break;
    }
    /* a dot never opens: it glides to the middle and grows */
    case MENU: {
        int i = nearest(x, y);
        if (i >= 0) {
            float a, b, r = place(i, &a, &b);
            if (r < 22) {
                tx_ = -APP[i].hx * GAP * .5f;
                ty_ = -APP[i].row * GAP * .866f;
            } else {
                reveal(APP[i].page, 1, a, b);
            }
        }
        break;
    }
    case NOTES:
        if (!notice_kept() && bt_state == BT_OFF) {
            reveal(PHONE, 1, 119.5f, 119.5f);
        }
        break;
    case WATER:
        if (y > 150) {
            int was = water;
            water += 250;
            if (water > 5000) {
                water = 5000;
            }
            buzz(was < wgoal && water >= wgoal ? 350 : 60);
        }
        break;
    case TIMER: {
        int fresh = !timer_on && timer_ms == (u32)timer_s * 1000;
        if (fresh && y > 122 && y < 167) {
            timer_s += x < 91 ? -60 : x < 149 ? 60 : 300;
            if (timer_s < 60) {
                timer_s = 60;
            }
            if (timer_s > 5940) {
                timer_s = 5940;
            }
            timer_ms = timer_s * 1000;
        } else if (in(x, y, 120, 196, 33)) {
            timer_on = !timer_on;
            buzz(60);
        } else if (!fresh && y > 155) {
            if (x < 100) {
                timer_on = 0;
                timer_ms = timer_s * 1000;
            } else if (x > 140 && timer_s < 5940) {
                timer_s += 60;
                timer_ms += 60000;
            }
            buzz(60);
        }
        break;
    }
    case ALARM:
        if (y > 125 && y < 174) {
            if (x < 70) {
                al_h = (al_h + 23) % 24;
            } else if (x < 120) {
                al_h = (al_h + 1) % 24;
            } else if (x < 170) {
                al_m = (al_m + 59) % 60;
            } else {
                al_m = (al_m + 1) % 60;
            }
        } else if (y >= 174) {
            al_on = !al_on;
            snooze = 0;
            buzz(60);
        }
        break;
    case LEVEL: {
        float g = sqrt_(gx * gx + gy * gy + gz * gz);
        if (g > .2f) {
            zx = gx / g;
            zy = gy / g;
        }
        buzz(60);
        break;
    }
    case CALC:
        if (y < 58) {
            c_a = c_b = 0;
            c_op = c_err = 0;
            c_new = 1;
            break;
        }
        {
            int r = (y - 58) / 40;
            if (r > 3) {
                r = 3;
            }
            int c = r < 3 ? (x - 22) / 49 : (x - 47) / 49;
            if (c < 0 || c > (r < 3 ? 3 : 2)) {
                break;
            }
            calc_key(r * 4 + c);
        }
        break;
    case STOPWATCH: {
        u32 t = sw_time(now);
        if (in(x, y, 120, 196, 33)) {
            if (sw_on) {
                sw_total = t;
                sw_on = 0;
            } else {
                sw_start = now;
                sw_on = 1;
            }
            buzz(60);
        } else if (t && y > 155) {
            if (x < 100) {
                sw_total = 0;
                sw_start = now;
                laps = 0;
                lap_at = 0;
            } else if (x > 140 && sw_on) {
                laps++;
                lap_ms = t - lap_at;
                lap_at = t;
            }
            buzz(60);
        }
        break;
    }
    case TORCH:
        torch = (torch + 1) % 3;
        break;
    case SETTINGS:
    case S_DISPLAY:
    case S_VIBRATE:
    case S_GOALS:
    case S_CLOCK:
    case S_POWER:
    case S_ABOUT:
        set_tap(x, y);
        break;
    case DICE:
        roll();
        break;
    case PHONE:
        if (y > 180 && bt_state != BT_VISIBLE) {
            reveal(SYSTEM, 1, 119.5f, 207);
        } else if (y > 140 && bt_state == BT_CONNECTED) {
            phone_ring(!phone_rings);
            buzz(60);
        } else if (y > 70) {
            if (bt_state == BT_OFF || bt_state == BT_FAILED) {
                bt_start();
            } else {
                bt_stop();
            }
            buzz(60);
        }
        break;
    case SYSTEM:
        if (y < 165) {
            break;
        }
        if (x > 120) {
            leave_to = 3;
            leave_at = now;
            buzz(120);
        } else {
            slide_to(PHONE, 0);
        }
        break;
    case SPORT:
        if (!sp_on) {
            if (y > 165) {
                sp_on = 1;
                sp_ms = 0;
                sp_kcal = 0;
                sp_beats = sp_n = 0;
                sp_from = steps;
                buzz(120);
            } else if (x < 85 || x > 155) {
                sp_kind = (sp_kind + (x < 85 ? 11 : 1)) % 12;
            }
        } else if (y > 165) {
            if (sp_on == 3) {
                sp_on = 0;
            } else if (x < 120) {
                sp_on = 3 - sp_on;
            } else {
                sp_on = 3;
            }
            buzz(60);
        }
        break;
    case PANEL: {
        int k = knob_at(x, y);
        float a = KNOB[k][0], b = KNOB[k][1];
        if (k == 0) {
            vib_on = !vib_on;
        }
        if (k == 1) {
            dnd = !dnd;
        }
        if (k == 4) {
            lowp = !lowp;
        }
        if (k == 3) {
            bright = (bright + 1) % 5;
        }
        if (k == 2) {
            reveal(TORCH, 1, a, b);
        }
        if (k == 5) {
            reveal(PHONE, 1, a, b);
        }
        if (k == 6) {
            reveal(SETTINGS, 1, a, b);
        }
        buzz(60);
        break;
    }
    /* left: snooze or repeat, right: stop */
    case ALERT:
        if (alert < 3 && y < 150) {
            break;
        }
        if (x < 120 && alert == 2) {
            snooze = now + 300000;
        }
        if (x < 120 && alert == 1) {
            timer_on = 1;
            timer_ms = timer_s * 1000;
            reveal(TIMER, 1, 82, 201);
        }
        alert = 0;
        motor(0);
        buzzing = 0;
        break;
    }
}

/* the last eight finger positions */
static u32 pt[8];

UNCLEARED static short px_[8], py_[8];

static int pn;

static void trace(int x, int y) {
    int k = pn - 1 & 7;
    if (!pn || x != px_[k] || y != py_[k]) {
        k = pn & 7;
        pt[k] = now;
        px_[k] = x;
        py_[k] = y;
        pn++;
    }
}

static void flick(float *u, float *v) {
    *u = *v = 0;
    if (pn < 2) {
        return;
    }
    int a = pn - 1 & 7, b = a;
    if (now - pt[a] > 110) {
        return;
    }
    for (int k = 2; k <= pn && k <= 8; k++) {
        int c = pn - k & 7;
        if (pt[a] - pt[c] > 100 && b != a) {
            break;
        }
        b = c;
    }
    /* pixels a second when the finger left; 0 if it had stopped */
    float t = (pt[a] - pt[b]) * .001f;
    if (t < .02f) {
        t = .02f;
    }
    *u = (px_[a] - px_[b]) / t;
    *v = (py_[a] - py_[b]) / t;
}

/* the button to light up under the finger, or -1 */
static int under(float x, float y) {
    return page == MENU ? nearest(x, y) : page == PANEL ? knob_at(x, y) : -1;
}

/* once per picture */
void step(u32 dt, int touching, int x, int y) {
    /* where the finger started */
    static int sx, sy, lx, ly, drag, held, fn;
    static float fx, fy;
    static u32 rep;
    static u32 t0;
    float s = dt * .001f;
    if (s > .1f) {
        s = .1f;
    }
    if (pressed >= 0) {
        squeezed = pressed;
    }
    squeeze += ((pressed >= 0) - squeeze) * minf(1, s * 20);
    if (move != STILL || (pressed < 0 && squeeze < .02f)) {
        squeeze = 0;
    }
    water_shown += (water - water_shown) * minf(1, s * 6);

    if (touching && !finger) {
        finger = 1;
        sx = lx = x;
        sy = ly = y;
        t0 = now;
        drag = held = 0;
        vx = vy = 0;
        pn = 0;
        trace(x, y);
        fx = x;
        fy = y;
        fn = 1;
        if (move == STILL) {
            pressed = under(x, y);
        }
    } else if (touching) {
        int dx = x - sx, dy = y - sy, ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
        /* lists prefer up and down */
        trace(x, y);
        int list = set_id(page) >= 0, had = drag, far = page == MENU ? 17 : page == PANEL ? 20 : 12;
        if (!drag && (list ? ay > 9 || (ax > 16 && ax > ay * 2) : ax > far || ay > far)) {
            drag = ax > (list ? ay * 2 : ay) ? 1 : 2;
            pressed = -1;
            if (drag == 1 && move == STILL && page != MENU) {
                if (home(page)) {
                    if (dx > 0) {
                        notice_shown = 0;
                        other = NOTES;
                        move = SLIDE;
                        pos = 0;
                    }
                } else if (page >= PICK) {
                    int n = page - PICK + (dx < 0 ? 1 : -1);
                    if (zoom >= 1 && n >= 0 && n < FACES) {
                        other = PICK + n;
                        move = SLIDE;
                        pos = 0;
                    }
                } else if (dx > 0 && page != ALERT) {
                    other = parent(page);
                    move = SLIDE;
                    pos = 0;
                }
            }
        }
        if (move == SLIDE && drag == 1 && finger == 1) {
            pos = dx;
            goal_ = 0;
            if (page >= PICK) {
                if ((other > page) == (pos > 0)) {
                    pos = 0;
                }
            } else if (pos < 0) {
                pos = 0;
            }
        }
        if (page == MENU && move == STILL && drag) {
            mx += x - lx;
            my += y - ly;
        }
        if (page == HEART && move == STILL && drag == 2) {
            heart_drag(dy, !had);
        }
        /* hold the clock: choose a face */
        if (!drag && !held && move == STILL && page == CLOCK && now - t0 > 550) {
            held = 1;
            drag = 3;
            page = PICK + face;
            zoom = 0;
            zoom_dir = 1;
            last = -1;
            buzz(80);
        }
        /* hold: take one glass back */
        if (!drag && !held && move == STILL && page == WATER && y > 150 && now - t0 > 650) {
            held = 1;
            water = water > 250 ? water - 250 : 0;
            buzz(120);
        }
        if (!drag && move == STILL && now - t0 > 450 && now - rep > 110 && repeats(sx, sy)) {
            rep = now;
            held = 1;
            tap(sx, sy);
        }
        /* average of the whole touch: steadier than one point */
        if (!drag) {
            fn++;
            fx += (x - fx) / fn;
            fy += (y - fy) / fn;
            if (move == STILL) {
                pressed = under(fx, fy);
            }
        }
        if (set_id(page) >= 0 && move == STILL) {
            if (drag == 2) {
                set_roll(1, y - ly, s);
            }
            held_row = drag ? -1 : row_at(set_id(page), y);
        }
        lx = x;
        ly = y;
    } else if (finger) {
        finger = 0;
        pressed = held_row = -1;
        int dy = ly - sy;
        flick(&vx, &vy);
        if (page == MENU && drag) {
            vx = vx > 1500 ? 1500 : vx < -1500 ? -1500 : vx;
            vy = vy > 1500 ? 1500 : vy < -1500 ? -1500 : vy;
            settle();
        }
        if (set_id(page) >= 0 && drag == 2) {
            aim_roll(-vy);
        }
        float flung = vx;
        if (page != MENU || !drag) {
            vx = vy = 0; /* only the menu keeps moving */
        }
        if (!drag && !held && move == STILL && now - t0 < 900) {
            tap((int)(fx + .5f), (int)(fy + .5f));
        } else if (drag == 2 && move == STILL && page == HEART && heart_drop(dy)) {
        } else if (move == SLIDE) {
            /* where it would glide to: a short flick is enough, and a flick back cancels */
            float to = pos + flung * .12f;
            goal_ = pos > 0 && to > 55 ? 240 : pos < 0 && to < -55 ? -240 : 0;
        } else if (drag == 2 && move == STILL && page != MENU && set_id(page) < 0 && (dy < -35 || dy > 35)) {
            /* up: open the menu */
            float a, b;
            if (page == NOTES && (dy < 0 || notice_shown)) {
                notice_shown += dy > 0 ? -1 : notice_shown < notice_kept() - 1;
            } else if (home(page) && dy < 0) {
                mx = my = tx_ = ty_ = vx = vy = 0;
                icon_xy(page, &a, &b);
                reveal(MENU, 0, a, b);
            } else if (home(page)) {
                reveal(PANEL, 1, 119.5f, 0);
            } /* down from the clock: quick panel */
            else if (page == PANEL) {
                if (dy < 0) {
                    go_home();
                    cy = 239;
                }
            } else if (dy > 0 && page != ALERT && page < PICK) {
                go_home();
            }
        }
    } /* down: back to the clock */

    if (set_id(page) >= 0 && !finger && move == STILL) {
        set_roll(0, 0, s);
    }
    if (page == HEART && !finger) {
        heart_glide(s);
    }
    if (page >= PICK && zoom_dir && move == STILL) {
        zoom += zoom_dir * s * 4.5f;
        if (zoom >= 1) {
            zoom = 1;
            zoom_dir = 0;
        }
        if (zoom <= 0) {
            zoom = 0;
            zoom_dir = 0;
            page = CLOCK;
            opened[CLOCK] = now - 2000;
            last = -1;
        }
    }
    /* glide to rest */
    if (page == MENU && !finger) {
        /* a spring: keeps the speed of the finger, and swings a little past the icon. Small steps keep it
         * steady when a picture took long */
        for (int k = dt > 100 ? 100 : (int)dt; k > 0; k -= 8) {
            float h = minf(k, 8) * .001f;
            vx += ((tx_ - mx) * 260 - vx * 24) * h;
            vy += ((ty_ - my) * 260 - vy * 24) * h;
            mx += vx * h;
            my += vy * h;
        }
        float a = tx_ - mx, b = ty_ - my;
        if (a * a + b * b < .3f && vx * vx + vy * vy < 200) {
            mx = tx_;
            my = ty_;
            vx = vy = 0;
        }
    }
    if (move == SLIDE && !finger) {
        float d = goal_ - pos, q = d * minf(1, s * 14);
        if (q > 0 && q < 3) {
            q = 3;
        }
        if (q < 0 && q > -3) {
            q = -3;
        }
        if (fabsf_(d) <= 3.5f) {
            if (goal_ != 0) {
                page = other;
            }
            move = STILL;
            pos = 0;
        } else {
            pos += q;
        }
    }
    if (move == REVEAL) {
        pos += s * 3.2f;
        if (pos >= 1) {
            pos = 0;
            move = STILL;
            show(page);
        }
    }
}

SMALL_CODE_END
